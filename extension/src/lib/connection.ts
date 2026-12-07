// The one native messaging port to mirantepages-host, held by the service
// worker. See docs/plans/m4-browser-extension.md, part 4, "Connection".

import {
  ErrorCode,
  HOST_NAME,
  PROTOCOL_VERSION,
  REQUEST_TIMEOUT_MS,
  RequestError,
  protocolMajor,
  type IncomingMessage,
  type Workspace,
} from "./protocol";

/**
 * - connecting: the port is open, but the app has not answered hello yet.
 * - hostMissing: Chrome cannot find or may not start the host.
 * - appNotRunning: the host runs, but cannot reach the app; or the port closed.
 * - connected: the app answered hello with the same protocol.
 * - mismatch: the app answered hello with another protocol.
 */
export type ConnectionState = "connecting" | "hostMissing" | "appNotRunning" | "connected" | "mismatch";

export interface ConnectionStatus {
  state: ConnectionState;
  /** From the app's hello answer, once there is one. */
  appVersion?: string;
  appProtocol?: number;
  workspace?: Workspace | null;
}

/** The delay before the first reconnect; it doubles after each, up to the most. */
export const RECONNECT_FIRST_MS = 2_000;
export const RECONNECT_MOST_MS = 30_000;

export interface ConnectionOptions {
  /** chrome.runtime.connectNative. */
  connectNative: (application: string) => chrome.runtime.Port;
  /** chrome.runtime.lastError's message, read in onDisconnect. */
  lastErrorMessage: () => string | undefined;
  extensionVersion: string;
  /** Called on every change of status. */
  onStatus?: (status: ConnectionStatus) => void;
  /** Called after the app answered hello with the same protocol. */
  onHello?: () => void;
  /**
   * Answers a request of the app's (a message with an id), with the answer's
   * fields. Throwing a RequestError answers with its code.
   */
  onRequest?: (message: IncomingMessage) => Promise<Record<string, unknown>>;
  /** Called for a message of the app's that is not a request, such as workspaceChanged. */
  onEvent?: (message: IncomingMessage) => void;
}

interface Pending {
  type: string;
  resolve: (answer: IncomingMessage) => void;
  reject: (error: RequestError) => void;
  timer: ReturnType<typeof setTimeout>;
}

/** Says whether Chrome's error on a closed port means that the host is not registered. */
export function isHostMissingError(message: string | undefined): boolean {
  if (!message) return false;
  return /native messaging host not found|access to the specified native messaging host is forbidden/i.test(
    message,
  );
}

export class Connection {
  private readonly options: ConnectionOptions;
  private port: chrome.runtime.Port | null = null;
  private nextId = 1;
  private readonly pending = new Map<string, Pending>();
  private reconnectDelay = RECONNECT_FIRST_MS;
  private reconnectTimer: ReturnType<typeof setTimeout> | undefined;
  private current: ConnectionStatus = { state: "connecting" };

  constructor(options: ConnectionOptions) {
    this.options = options;
  }

  get status(): ConnectionStatus {
    return this.current;
  }

  get connected(): boolean {
    return this.current.state === "connected";
  }

  /** The delay of the next reconnect, for tests. */
  get nextReconnectDelay(): number {
    return this.reconnectDelay;
  }

  /** Opens the port. */
  start(): void {
    if (this.port || this.reconnectTimer !== undefined) return;
    this.connect();
  }

  /**
   * Sends a request with a new id, and gives its answer. Fails with a
   * RequestError for an error answer, after the time limit, or when the port
   * closes first.
   */
  request(type: string, fields: Record<string, unknown> = {}): Promise<IncomingMessage> {
    const port = this.port;
    if (!port) {
      return Promise.reject(new RequestError(ErrorCode.disconnected, "Mirante Pages is not running."));
    }
    const id = `ext-${this.nextId++}`;
    return new Promise<IncomingMessage>((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new RequestError(ErrorCode.timeout, "Mirante Pages did not answer in time."));
      }, REQUEST_TIMEOUT_MS);
      this.pending.set(id, { type, resolve, reject, timer });
      try {
        port.postMessage({ ...fields, type, id });
      } catch {
        clearTimeout(timer);
        this.pending.delete(id);
        reject(new RequestError(ErrorCode.disconnected, "Mirante Pages is not running."));
      }
    });
  }

  private connect(): void {
    this.reconnectTimer = undefined;
    this.setStatus({ state: "connecting" });
    let port: chrome.runtime.Port;
    try {
      port = this.options.connectNative(HOST_NAME);
    } catch (error) {
      this.closed(error instanceof Error ? error.message : String(error));
      return;
    }
    this.port = port;
    port.onMessage.addListener((message: unknown) => {
      if (this.port === port) this.receive(message);
    });
    port.onDisconnect.addListener(() => {
      // Read lastError here, or Chrome reports it as unchecked.
      const error = this.options.lastErrorMessage();
      if (this.port === port) this.closed(error);
    });
  }

  private closed(error: string | undefined): void {
    this.port = null;
    this.failPending(() => true, ErrorCode.disconnected, "Mirante Pages is not running.");
    this.setStatus({ state: isHostMissingError(error) ? "hostMissing" : "appNotRunning" });
    const delay = this.reconnectDelay;
    this.reconnectDelay = Math.min(this.reconnectDelay * 2, RECONNECT_MOST_MS);
    this.reconnectTimer = setTimeout(() => this.connect(), delay);
  }

  private receive(raw: unknown): void {
    if (typeof raw !== "object" || raw === null || Array.isArray(raw)) return;
    const message = raw as IncomingMessage;

    if (typeof message.replyTo === "string") {
      const pending = this.pending.get(message.replyTo);
      if (!pending) return;
      this.pending.delete(message.replyTo);
      clearTimeout(pending.timer);
      if (message.type === "error") {
        // The host answers so only while it cannot reach the app.
        if (message.code === ErrorCode.appNotRunning && this.current.state === "connected") {
          this.setStatus({ state: "appNotRunning" });
        }
        pending.reject(
          new RequestError(
            typeof message.code === "string" ? message.code : ErrorCode.badRequest,
            typeof message.message === "string" ? message.message : undefined,
          ),
        );
      } else {
        pending.resolve(message);
      }
      return;
    }

    if (message.type === "appStatus") {
      if (message.running === true) {
        void this.hello();
      } else {
        // Requests sent to the app are lost; startApp is the host's own.
        this.failPending((p) => p.type !== "startApp", ErrorCode.appNotRunning, "Mirante Pages is not running.");
        this.setStatus({ state: "appNotRunning" });
      }
      return;
    }

    if (message.id !== undefined && message.id !== null) {
      void this.answer(message);
      return;
    }

    this.options.onEvent?.(message);
  }

  private async answer(message: IncomingMessage): Promise<void> {
    const port = this.port;
    let reply: Record<string, unknown>;
    if (!this.options.onRequest) {
      reply = { type: "error", code: ErrorCode.unknownType, message: "Unknown request." };
    } else {
      try {
        reply = { ...(await this.options.onRequest(message)), type: message.type };
      } catch (error) {
        const code = error instanceof RequestError ? error.code : ErrorCode.badRequest;
        const text = error instanceof Error ? error.message : String(error);
        reply = { type: "error", code, message: text };
      }
    }
    if (port && this.port === port) {
      try {
        port.postMessage({ ...reply, replyTo: message.id });
      } catch {
        // The port closed meanwhile; closed() handles it.
      }
    }
  }

  private async hello(): Promise<void> {
    const port = this.port;
    this.setStatus({ state: "connecting" });
    try {
      const answer = await this.request("hello", {
        protocol: PROTOCOL_VERSION,
        extensionVersion: this.options.extensionVersion,
      });
      if (this.port !== port) return;
      const appProtocol = typeof answer.protocol === "number" ? answer.protocol : 0;
      const workspace = (answer.workspace ?? null) as Workspace | null;
      const appVersion = typeof answer.appVersion === "string" ? answer.appVersion : "";
      if (protocolMajor(appProtocol) !== protocolMajor(PROTOCOL_VERSION)) {
        this.setStatus({ state: "mismatch", appProtocol, appVersion, workspace });
        return;
      }
      this.reconnectDelay = RECONNECT_FIRST_MS;
      this.setStatus({ state: "connected", appProtocol, appVersion, workspace });
      this.options.onHello?.();
    } catch (error) {
      if (this.port !== port) return;
      const code = error instanceof RequestError ? error.code : "";
      if (code !== ErrorCode.disconnected) this.setStatus({ state: "appNotRunning" });
    }
  }

  private failPending(which: (pending: Pending) => boolean, code: string, text: string): void {
    for (const [id, pending] of [...this.pending]) {
      if (!which(pending)) continue;
      this.pending.delete(id);
      clearTimeout(pending.timer);
      pending.reject(new RequestError(code, text));
    }
  }

  private setStatus(status: ConnectionStatus): void {
    const before = this.current;
    this.current = status;
    if (
      before.state !== status.state ||
      before.appVersion !== status.appVersion ||
      before.appProtocol !== status.appProtocol ||
      JSON.stringify(before.workspace) !== JSON.stringify(status.workspace)
    ) {
      this.options.onStatus?.(status);
    }
  }
}
