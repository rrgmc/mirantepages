// Reloads the extension after the app was updated. Chrome keeps the manifest,
// the service worker and the pages it has read from the extension's folder
// until the extension reloads, also when an update of the app replaced the
// files. See docs/browser-extension.md, "Updating the extension".

/** In chrome.storage.local: the app's version the extension last reloaded for. */
export const RELOADED_FOR_KEY = "reloadedFor";

/** How long to wait after hello before the first look whether the extension is quiet: an empty queue is found so by then. */
export const RELOAD_FIRST_MS = 100;
/** How long to wait before looking again. */
export const RELOAD_RETRY_MS = 2_000;

export interface SelfUpdateOptions {
  runtime: Pick<typeof chrome.runtime, "getContexts" | "reload">;
  /** chrome.storage.local. */
  storage: chrome.storage.StorageArea;
  extensionVersion: string;
}

export class SelfUpdate {
  private readonly options: SelfUpdateOptions;
  /** Whether a reload waits for a quiet moment. */
  private waiting: Promise<boolean> = Promise.resolve(false);
  /** Counts the connections, so that work for an earlier one stops. */
  private connection = 0;
  /** How many pieces of work run now. */
  private working = 0;
  private timer: ReturnType<typeof setTimeout> | undefined;

  constructor(options: SelfUpdateOptions) {
    this.options = options;
  }

  /** Whether the extension will reload once it is quiet. */
  get pending(): Promise<boolean> {
    return this.waiting;
  }

  /** The app answered hello with this version. */
  appConnected(appVersion: string): void {
    this.appGone();
    const connection = this.connection;
    this.waiting = this.wantsReload(appVersion).catch(() => false);
    void this.waiting.then((wanted) => {
      if (wanted) this.lookIn(RELOAD_FIRST_MS, appVersion, connection);
    });
  }

  /** The app cannot be reached; its next hello decides again. */
  appGone(): void {
    this.connection++;
    clearTimeout(this.timer);
    this.waiting = Promise.resolve(false);
  }

  /** Does work that a reload must not interrupt, such as sending pages. */
  async during<T>(work: () => Promise<T>): Promise<T> {
    this.working++;
    try {
      return await work();
    } finally {
      this.working--;
    }
  }

  /**
   * Says whether to reload for the app's version: when it differs from the
   * extension's, and only once for each version. When Chrome loaded the
   * extension from another folder than the app's, a reload changes nothing,
   * and without this rule the extension would reload forever.
   */
  private async wantsReload(appVersion: string): Promise<boolean> {
    if (!appVersion) return false;
    const { storage, extensionVersion } = this.options;
    const reloadedFor = (await storage.get(RELOADED_FOR_KEY))[RELOADED_FOR_KEY];
    if (appVersion !== extensionVersion) return reloadedFor !== appVersion;
    if (reloadedFor !== undefined) await storage.remove(RELOADED_FOR_KEY);
    return false;
  }

  private async reloadWhenQuiet(appVersion: string, connection: number): Promise<void> {
    const { runtime, storage } = this.options;
    try {
      if (this.working === 0 && !(await this.hasOpenPage()) && connection === this.connection) {
        // Without a stored version there is no reload, since it could repeat.
        await storage.set({ [RELOADED_FOR_KEY]: appVersion });
        if (this.working === 0) {
          runtime.reload();
          return;
        }
        // Work began meanwhile, so this was no reload.
        await storage.remove(RELOADED_FOR_KEY);
      }
    } catch {
      if (connection === this.connection) this.waiting = Promise.resolve(false);
      return;
    }
    this.lookIn(RELOAD_RETRY_MS, appVersion, connection);
  }

  private lookIn(delay: number, appVersion: string, connection: number): void {
    if (connection !== this.connection) return;
    this.timer = setTimeout(() => void this.reloadWhenQuiet(appVersion, connection), delay);
  }

  /** Says whether the popup or the import page is open: a reload would close it. */
  private async hasOpenPage(): Promise<boolean> {
    const contextTypes = ["POPUP", "TAB"] as chrome.runtime.ContextType[];
    return (await this.options.runtime.getContexts({ contextTypes })).length > 0;
  }
}
