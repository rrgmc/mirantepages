// Inbox sends that wait for the app, kept in chrome.storage.local, with the
// count of waiting pages on the toolbar button's badge. See
// docs/browser-extension.md, "The popup", and the plan's "Waiting queue".

import { ErrorCode, RequestError, isUnreachable, type AddItemsAnswer, type Item } from "./protocol";

export const QUEUE_KEY = "inboxQueue";

/** One waiting addItems request to the Inbox. */
export interface QueuedSend {
  key: string;
  suggestedName?: string;
  items: Item[];
}

export interface QueueOptions {
  storage: chrome.storage.StorageArea;
  action: Pick<typeof chrome.action, "setBadgeText" | "setBadgeBackgroundColor">;
}

/**
 * Says whether a failed send stays in the queue: the app cannot be reached,
 * did not answer, or cannot take it now but may later. Other errors, such as
 * badRequest, would fail every time, so the send is dropped.
 */
export function keepsInQueue(code: string): boolean {
  return (
    isUnreachable(code) ||
    code === ErrorCode.timeout ||
    code === ErrorCode.noWorkspace ||
    code === ErrorCode.readOnly ||
    code === ErrorCode.protocolMismatch
  );
}

export class InboxQueue {
  private readonly options: QueueOptions;
  private lock: Promise<unknown> = Promise.resolve();
  private flushing: Promise<void> | null = null;
  private counter = 0;

  constructor(options: QueueOptions) {
    this.options = options;
  }

  /** The waiting sends, oldest first. */
  async entries(): Promise<QueuedSend[]> {
    const stored = await this.options.storage.get(QUEUE_KEY);
    const value = stored[QUEUE_KEY];
    return Array.isArray(value) ? (value as QueuedSend[]) : [];
  }

  /** How many pages wait. */
  async pageCount(): Promise<number> {
    return countPages(await this.entries());
  }

  /** Adds a send at the end, and updates the badge. */
  async add(items: Item[], suggestedName?: string): Promise<QueuedSend> {
    const entry: QueuedSend = { key: `${Date.now()}-${this.counter++}`, items };
    if (suggestedName) entry.suggestedName = suggestedName;
    await this.change((queue) => [...queue, entry]);
    return entry;
  }

  /** Shows the count of waiting pages on the badge. */
  async refreshBadge(): Promise<void> {
    await this.showCount(await this.pageCount());
  }

  /**
   * Sends the waiting requests in order with send(). Each leaves the queue
   * only when its answer arrives. It stops at the first send that fails with
   * an error that keeps it waiting. Calls made while a flush runs share it.
   */
  flush(send: (entry: QueuedSend) => Promise<AddItemsAnswer>): Promise<void> {
    if (!this.flushing) {
      this.flushing = this.runFlush(send).finally(() => {
        this.flushing = null;
      });
    }
    return this.flushing;
  }

  private async runFlush(send: (entry: QueuedSend) => Promise<AddItemsAnswer>): Promise<void> {
    for (;;) {
      const [first] = await this.entries();
      if (!first) return;
      try {
        await send(first);
      } catch (error) {
        const code = error instanceof RequestError ? error.code : ErrorCode.badRequest;
        if (keepsInQueue(code)) return;
        // It would fail every time: drop it, as below, and go on.
      }
      await this.change((queue) => queue.filter((entry) => entry.key !== first.key));
    }
  }

  /** Changes the stored queue, one change at a time, and updates the badge. */
  private change(update: (queue: QueuedSend[]) => QueuedSend[]): Promise<void> {
    const next = this.lock.then(async () => {
      const queue = update(await this.entries());
      await this.options.storage.set({ [QUEUE_KEY]: queue });
      await this.showCount(countPages(queue));
    });
    this.lock = next.catch(() => undefined);
    return next;
  }

  private async showCount(count: number): Promise<void> {
    await this.options.action.setBadgeText({ text: count > 0 ? String(count) : "" });
    if (count > 0) await this.options.action.setBadgeBackgroundColor({ color: "#436bd7" });
  }
}

function countPages(queue: QueuedSend[]): number {
  return queue.reduce((sum, entry) => sum + entry.items.length, 0);
}
