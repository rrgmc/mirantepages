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
  type FindPagesResponse,
  type OpenInAppResponse,
  type PageRequest,
  type StartAppResponse,
  type StatusInfo,
  type StatusResponse,
  type WaitReason,
} from "./messages";
import { openTabs, parseOpenTabs } from "./openTabs";
import {
  ErrorCode,
  RequestError,
  START_APP_TIMEOUT_MS,
  chunkItems,
  errorText,
  isUnreachable,
  type AddItemsAnswer,
  type IncomingMessage,
  type Item,
  type Place,
  type Target,
} from "./protocol";
import { InboxQueue, type QueuedSend } from "./queue";
import { isPlaceLists } from "./saved";
import { SelfUpdate } from "./selfUpdate";
import { isDestinations } from "./tree";

export const MENU_PAGE = "send-to-inbox-page";
export const MENU_LINK = "send-to-inbox-link";
export const MENU_ACTION = "send-to-inbox-action";
export const COMMAND_SEND_TO_INBOX = "send-to-inbox";
const MENU_TITLE = "Send to Mirante Pages Inbox";

/** The parts of the chrome object the service uses. */
export interface ServiceApi {
  runtime: Pick<
    typeof chrome.runtime,
    "connectNative" | "getContexts" | "getManifest" | "lastError" | "reload" | "sendMessage"
  >;
  storage: { local: chrome.storage.StorageArea; session: chrome.storage.StorageArea };
  action: Pick<typeof chrome.action, "setBadgeText" | "setBadgeBackgroundColor">;
  tabs: Pick<typeof chrome.tabs, "query" | "create" | "group">;
  tabGroups: Pick<typeof chrome.tabGroups, "update">;
  windows: Pick<typeof chrome.windows, "getLastFocused" | "create" | "update">;
  contextMenus: Pick<typeof chrome.contextMenus, "create" | "removeAll">;
}

type Response =
  | StatusResponse
  | DestinationsResponse
  | AddItemsResponse
  | FindPagesResponse
  | StartAppResponse
  | OpenInAppResponse;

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
  private readonly selfUpdate: SelfUpdate;
  private readonly api: ServiceApi;
  private readonly extensionVersion: string;
  /** The outcome of queued sends whose sender waits for it. */
  private readonly awaited = new Map<string, { answer?: AddItemsAnswer; error?: unknown }>();

  constructor(api: ServiceApi) {
    this.api = api;
    const manifest = api.runtime.getManifest();
    this.extensionVersion = manifest.version_name ?? manifest.version;
    this.queue = new InboxQueue({ storage: api.storage.local, action: api.action });
    this.selfUpdate = new SelfUpdate({
      runtime: api.runtime,
      storage: api.storage.local,
      extensionVersion: this.extensionVersion,
    });
    this.connection = new Connection({
      connectNative: (application) => api.runtime.connectNative(application),
      lastErrorMessage: () => api.runtime.lastError?.message,
      extensionVersion: this.extensionVersion,
      onStatus: (status) => {
        const answered = status.state === "connected" || status.state === "mismatch";
        if (answered) this.selfUpdate.appConnected(status.appVersion ?? "");
        else this.selfUpdate.appGone();
        void this.broadcastStatus();
      },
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
      reloads: await this.selfUpdate.pending,
    };
  }

  /** Answers a request from the popup or the import page. */
  handle(request: PageRequest): Promise<Response> {
    return this.selfUpdate.during(() => this.answerPage(request));
  }

  private async answerPage(request: PageRequest): Promise<Response> {
    try {
      switch (request.kind) {
        case "status":
          // A page that asks may follow the user registering the host: try at once.
          this.connection.reconnectNow();
          return { ok: true, status: await this.status() };
        case "listDestinations":
          return await this.listDestinations();
        case "addItems": {
          const target = request.target;
          if ("inbox" in target) return await this.sendToInbox(request.items, target.suggestedName);
          return { ok: true, answer: await this.sendToTabGroup(target, request.items) };
        }
        case "findPages":
          return await this.findPages(request.urls);
        case "startApp": {
          const answer = await this.connection.request("startApp", {}, START_APP_TIMEOUT_MS);
          return { ok: true, running: answer.running === true };
        }
        case "openInApp":
          await this.connection.request("openInApp", { ...request.target });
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
  sendToInbox(items: Item[], suggestedName?: string): Promise<AddItemsResponse> {
    return this.selfUpdate.during(() => this.sendOrQueue(items, suggestedName));
  }

  private async sendOrQueue(items: Item[], suggestedName?: string): Promise<AddItemsResponse> {
    // The app takes at most 500 items per request: each chunk is a request of its own.
    const chunks = chunkItems(items);
    const sent: AddItemsAnswer = { inbox: true, added: 0, skipped: 0 };
    let next = 0;
    if (this.connection.connected && (await this.queue.pageCount()) === 0) {
      for (; next < chunks.length; next++) {
        try {
          addAnswer(sent, await this.addItems(inboxTarget(suggestedName), chunks[next]!));
        } catch (error) {
          if (!(error instanceof RequestError) || !isUnreachable(error.code)) return failure(error);
          break;
        }
      }
      if (next === chunks.length) return { ok: true, answer: sent };
    }

    // The rest waits in the queue, behind earlier sends.
    const entries = await this.queue.addChunks(chunks.slice(next), suggestedName);
    for (const entry of entries) this.awaited.set(entry.key, {});
    try {
      let blockedBy: string | null = null;
      if (this.connection.connected) blockedBy = await this.flushQueue();
      const waitingKeys = new Set((await this.queue.entries()).map((queued) => queued.key));
      let queuedPages = 0;
      let firstError: unknown;
      for (const entry of entries) {
        const result = this.awaited.get(entry.key) ?? {};
        if (waitingKeys.has(entry.key)) queuedPages += entry.items.length;
        else if (result.answer) addAnswer(sent, result.answer);
        else if (result.error !== undefined && firstError === undefined) firstError = result.error;
      }
      if (firstError !== undefined && queuedPages === 0 && sent.added === 0) return failure(firstError);
      if (queuedPages === 0) return { ok: true, answer: sent };
      return {
        ok: true,
        answer: sent.added > 0 || sent.skipped > 0 ? sent : undefined,
        queued: true,
        queuedPages,
        waitReason: this.connection.connected ? waitReason(blockedBy) : "appNotRunning",
        waiting: await this.queue.pageCount(),
      };
    } finally {
      for (const entry of entries) this.awaited.delete(entry.key);
    }
  }

  /** Sends the waiting queue, in order; gives the code that stopped it, or null. */
  flushQueue(): Promise<string | null> {
    return this.selfUpdate.during(() => this.queue.flush((entry) => this.sendQueued(entry)));
  }

  private async sendQueued(entry: QueuedSend): Promise<AddItemsAnswer> {
    const result = this.awaited.get(entry.key);
    try {
      const answer = await this.addItems(inboxTarget(entry.suggestedName), entry.items);
      if (result) result.answer = answer;
      return answer;
    } catch (error) {
      if (result) result.error = error;
      throw error;
    }
  }

  /**
   * Sends to a tab group, at most 500 items per request, in order. For a new
   * tab group, the first request makes it and the rest go to the id its
   * answer gives.
   */
  async sendToTabGroup(target: Exclude<Target, { inbox: true }>, items: Item[]): Promise<AddItemsAnswer> {
    const chunks = chunkItems(items);
    const sent: AddItemsAnswer = { added: 0, skipped: 0 };
    let current: Target = target;
    for (const [index, chunk] of chunks.entries()) {
      const answer = await this.addItems(current, chunk);
      addAnswer(sent, answer);
      if (answer.tabGroupId) {
        sent.tabGroupId = answer.tabGroupId;
        current = { tabGroupId: answer.tabGroupId };
      } else if ("newTabGroup" in current && index < chunks.length - 1) {
        throw new RequestError(ErrorCode.badRequest, "Mirante Pages did not say which tab group it made.");
      }
    }
    if (sent.tabGroupId === undefined && "tabGroupId" in target) sent.tabGroupId = target.tabGroupId;
    return sent;
  }

  private async addItems(target: Target, items: Item[]): Promise<AddItemsAnswer> {
    const answer = await this.connection.request("addItems", { target, items });
    return {
      tabGroupId: typeof answer.tabGroupId === "string" ? answer.tabGroupId : undefined,
      itemId: firstString(answer.itemIds),
      inbox: answer.inbox === true,
      added: typeof answer.added === "number" ? answer.added : items.length,
      skipped: typeof answer.skipped === "number" ? answer.skipped : 0,
    };
  }

  /** Asks where the addresses are saved, at most 500 per request. */
  private async findPages(urls: string[]): Promise<FindPagesResponse> {
    const found: Place[][] = [];
    for (const chunk of chunkItems(urls)) {
      if (chunk.length === 0) continue;
      const answer = await this.connection.request("findPages", { urls: chunk });
      if (!isPlaceLists(answer.found, chunk.length)) {
        return { ok: false, code: ErrorCode.badRequest, message: "Mirante Pages sent places the extension cannot read." };
      }
      found.push(...answer.found);
    }
    return { ok: true, found };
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
      const opened = await this.selfUpdate.during(() => openTabs(this.api, parseOpenTabs(message)));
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
    return this.selfUpdate.during(() => this.sendCurrentTab(tab));
  }

  private async sendCurrentTab(tab?: chrome.tabs.Tab): Promise<AddItemsResponse | null> {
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

function addAnswer(sum: AddItemsAnswer, answer: AddItemsAnswer): void {
  sum.added += answer.added;
  sum.skipped += answer.skipped;
  sum.itemId ??= answer.itemId;
}

/** The first entry of a list of ids, if it is text. */
function firstString(value: unknown): string | undefined {
  return Array.isArray(value) && typeof value[0] === "string" ? value[0] : undefined;
}

/** Why the queue waits while the app runs, from the code that stopped it. */
function waitReason(code: string | null): WaitReason {
  if (code === ErrorCode.noWorkspace) return "noWorkspace";
  if (code === ErrorCode.readOnly) return "readOnly";
  return "appNotRunning";
}
