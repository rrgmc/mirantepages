// What the service worker does: it holds the connection and the waiting
// queue, answers the pages' requests and the app's, and sends from the
// context menus and the keyboard shortcut. background.ts only wires it to
// Chrome's events.

import { toItems } from "./choose";
import { Connection } from "./connection";
import {
  TREE_CACHE_KEY,
  type AddItemsResponse,
  type DestinationsResponse,
  type Failure,
  type OpenInAppResponse,
  type PageRequest,
  type StartAppResponse,
  type StatusInfo,
  type StatusResponse,
} from "./messages";
import { openTabs, parseOpenTabs } from "./openTabs";
import {
  ErrorCode,
  RequestError,
  errorText,
  isUnreachable,
  type AddItemsAnswer,
  type IncomingMessage,
  type Item,
  type Target,
} from "./protocol";
import { InboxQueue } from "./queue";
import { isDestinations } from "./tree";

export const MENU_PAGE = "send-to-inbox-page";
export const MENU_LINK = "send-to-inbox-link";
export const MENU_ACTION = "send-to-inbox-action";
export const COMMAND_SEND_TO_INBOX = "send-to-inbox";
const MENU_TITLE = "Send to Mirante Pages Inbox";

/** The parts of the chrome object the service uses. */
export interface ServiceApi {
  runtime: Pick<typeof chrome.runtime, "connectNative" | "getManifest" | "sendMessage" | "lastError">;
  storage: { local: chrome.storage.StorageArea; session: chrome.storage.StorageArea };
  action: Pick<typeof chrome.action, "setBadgeText" | "setBadgeBackgroundColor">;
  tabs: Pick<typeof chrome.tabs, "query" | "create" | "group">;
  tabGroups: Pick<typeof chrome.tabGroups, "update">;
  windows: Pick<typeof chrome.windows, "getLastFocused" | "create" | "update">;
  contextMenus: Pick<typeof chrome.contextMenus, "create" | "removeAll">;
}

type Response = StatusResponse | DestinationsResponse | AddItemsResponse | StartAppResponse | OpenInAppResponse;

function failure(error: unknown): Failure {
  if (error instanceof RequestError) {
    return { ok: false, code: error.code, message: errorText(error.code, error.message) };
  }
  const message = error instanceof Error ? error.message : String(error);
  return { ok: false, code: "failed", message };
}

export class Service {
  readonly connection: Connection;
  readonly queue: InboxQueue;
  private readonly api: ServiceApi;
  private readonly extensionVersion: string;
  /** The outcome of queued sends whose sender waits for it. */
  private readonly awaited = new Map<string, { answer?: AddItemsAnswer; error?: unknown }>();

  constructor(api: ServiceApi) {
    this.api = api;
    const manifest = api.runtime.getManifest();
    this.extensionVersion = manifest.version_name ?? manifest.version;
    this.queue = new InboxQueue({ storage: api.storage.local, action: api.action });
    this.connection = new Connection({
      connectNative: (application) => api.runtime.connectNative(application),
      lastErrorMessage: () => api.runtime.lastError?.message,
      extensionVersion: this.extensionVersion,
      onStatus: () => void this.broadcastStatus(),
      onHello: () => void this.flushQueue(),
      onRequest: (message) => this.appRequest(message),
      onEvent: (message) => this.appEvent(message),
    });
  }

  /** Connects to the host and shows the waiting count. */
  start(): void {
    this.connection.start();
    void this.queue.refreshBadge();
  }

  async status(): Promise<StatusInfo> {
    return {
      ...this.connection.status,
      extensionVersion: this.extensionVersion,
      waiting: await this.queue.pageCount(),
    };
  }

  /** Answers a request from the popup or the import page. */
  async handle(request: PageRequest): Promise<Response> {
    try {
      switch (request.kind) {
        case "status":
          return { ok: true, status: await this.status() };
        case "listDestinations":
          return await this.listDestinations();
        case "addItems":
          if ("inbox" in request.target) {
            return await this.sendToInbox(request.items, request.target.suggestedName);
          }
          return { ok: true, answer: await this.addItems(request.target, request.items) };
        case "startApp": {
          const answer = await this.connection.request("startApp");
          return { ok: true, running: answer.running === true };
        }
        case "openInApp":
          await this.connection.request("openInApp", { tabGroupId: request.tabGroupId });
          return { ok: true };
        default:
          return { ok: false, code: ErrorCode.unknownType, message: "Unknown request." };
      }
    } catch (error) {
      return failure(error);
    }
  }

  /**
   * Sends to the Inbox. While the app cannot be reached, or earlier sends
   * still wait, the send joins the waiting queue instead.
   */
  async sendToInbox(items: Item[], suggestedName?: string): Promise<AddItemsResponse> {
    if (this.connection.connected && (await this.queue.pageCount()) === 0) {
      try {
        return { ok: true, answer: await this.addItems(inboxTarget(suggestedName), items) };
      } catch (error) {
        if (!(error instanceof RequestError) || !isUnreachable(error.code)) return failure(error);
      }
    }
    const entry = await this.queue.add(items, suggestedName);
    this.awaited.set(entry.key, {});
    try {
      if (this.connection.connected) await this.flushQueue();
      const result = this.awaited.get(entry.key) ?? {};
      const stillWaiting = (await this.queue.entries()).some((queued) => queued.key === entry.key);
      if (!stillWaiting && result.answer) return { ok: true, answer: result.answer };
      if (!stillWaiting && result.error !== undefined) return failure(result.error);
      return { ok: true, queued: true, waiting: await this.queue.pageCount() };
    } finally {
      this.awaited.delete(entry.key);
    }
  }

  /** Sends the waiting queue, in order. */
  flushQueue(): Promise<void> {
    return this.queue.flush(async (entry) => {
      const result = this.awaited.get(entry.key);
      try {
        const answer = await this.addItems(inboxTarget(entry.suggestedName), entry.items);
        if (result) result.answer = answer;
        return answer;
      } catch (error) {
        if (result) result.error = error;
        throw error;
      }
    });
  }

  private async addItems(target: Target, items: Item[]): Promise<AddItemsAnswer> {
    const answer = await this.connection.request("addItems", { target, items });
    return {
      tabGroupId: typeof answer.tabGroupId === "string" ? answer.tabGroupId : undefined,
      inbox: answer.inbox === true,
      added: typeof answer.added === "number" ? answer.added : items.length,
      skipped: typeof answer.skipped === "number" ? answer.skipped : 0,
    };
  }

  private async listDestinations(): Promise<DestinationsResponse> {
    const answer = await this.connection.request("listDestinations");
    const destinations = { groups: answer.groups, recent: answer.recent ?? [] };
    if (!isDestinations(destinations)) {
      return { ok: false, code: ErrorCode.badRequest, message: "Mirante Pages sent a tree the extension cannot read." };
    }
    await this.api.storage.session.set({ [TREE_CACHE_KEY]: destinations });
    return { ok: true, destinations };
  }

  /** Answers a request of the app's. */
  async appRequest(message: IncomingMessage): Promise<Record<string, unknown>> {
    if (message.type === "openTabs") {
      const opened = await openTabs(this.api, parseOpenTabs(message));
      return { opened };
    }
    throw new RequestError(ErrorCode.unknownType, `The extension does not know "${String(message.type)}".`);
  }

  /** Handles an event of the app's. */
  appEvent(message: IncomingMessage): void {
    if (message.type === "workspaceChanged") {
      void this.api.storage.session.remove(TREE_CACHE_KEY);
      if (this.connection.connected) void this.flushQueue();
    }
  }

  /** Makes the context menu entries; call it from chrome.runtime.onInstalled. */
  installMenus(): void {
    // The callback forms: contextMenus returns promises only from Chrome 123.
    const checked = () => void this.api.runtime.lastError;
    this.api.contextMenus.removeAll(() => {
      checked();
      this.api.contextMenus.create({ id: MENU_PAGE, title: MENU_TITLE, contexts: ["page"] }, checked);
      this.api.contextMenus.create({ id: MENU_LINK, title: MENU_TITLE, contexts: ["link"] }, checked);
      this.api.contextMenus.create({ id: MENU_ACTION, title: MENU_TITLE, contexts: ["action"] }, checked);
    });
  }

  /** Sends what a context menu entry was used on to the Inbox. */
  async menuClicked(info: chrome.contextMenus.OnClickData, tab?: chrome.tabs.Tab): Promise<AddItemsResponse | null> {
    let items: Item[];
    if (info.menuItemId === MENU_LINK) {
      // Chrome gives no link text yet; the app uses the address's host for an empty title.
      const linkText = (info as { linkText?: unknown }).linkText;
      items = toItems([{ url: info.linkUrl }]).items.map((item) => ({
        url: item.url,
        title: typeof linkText === "string" ? linkText.trim() : "",
      }));
    } else if (info.menuItemId === MENU_PAGE || info.menuItemId === MENU_ACTION) {
      items = toItems([tab ?? { url: info.pageUrl }]).items;
    } else {
      return null;
    }
    if (items.length === 0) return null;
    return this.sendToInbox(items);
  }

  /** Runs a keyboard shortcut. */
  async command(command: string, tab?: chrome.tabs.Tab): Promise<AddItemsResponse | null> {
    if (command !== COMMAND_SEND_TO_INBOX) return null;
    const current = tab ?? (await this.api.tabs.query({ active: true, lastFocusedWindow: true }))[0];
    if (!current) return null;
    const { items } = toItems([current]);
    if (items.length === 0) return null;
    return this.sendToInbox(items);
  }

  private async broadcastStatus(): Promise<void> {
    try {
      await this.api.runtime.sendMessage({ kind: "statusChanged", status: await this.status() });
    } catch {
      // No page is open to hear it.
    }
  }
}

function inboxTarget(suggestedName?: string): Target {
  return suggestedName ? { inbox: true, suggestedName } : { inbox: true };
}
