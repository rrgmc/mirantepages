// A fake of the parts of the chrome object the extension uses, in memory.

type Listener = (...args: any[]) => unknown;

export class FakeEvent {
  readonly listeners: Listener[] = [];

  addListener(listener: Listener): void {
    this.listeners.push(listener);
  }

  removeListener(listener: Listener): void {
    const index = this.listeners.indexOf(listener);
    if (index >= 0) this.listeners.splice(index, 1);
  }

  hasListener(listener: Listener): boolean {
    return this.listeners.includes(listener);
  }

  emit(...args: unknown[]): void {
    for (const listener of [...this.listeners]) listener(...args);
  }
}

export class FakePort {
  readonly name: string;
  readonly sent: Record<string, any>[] = [];
  readonly onMessage = new FakeEvent();
  readonly onDisconnect = new FakeEvent();
  open = true;
  private readonly runtime: FakeRuntime;

  constructor(name: string, runtime: FakeRuntime) {
    this.name = name;
    this.runtime = runtime;
  }

  postMessage(message: unknown): void {
    if (!this.open) throw new Error("Attempting to use a disconnected port object");
    this.sent.push(JSON.parse(JSON.stringify(message)));
  }

  disconnect(): void {
    this.open = false;
  }

  /** The host sends a message. */
  receive(message: unknown): void {
    if (this.open) this.onMessage.emit(message, this);
  }

  /** The port closes from the host's side, with Chrome's error if given. */
  close(error?: string): void {
    if (!this.open) return;
    this.open = false;
    this.runtime.lastError = error ? { message: error } : undefined;
    this.onDisconnect.emit(this);
    this.runtime.lastError = undefined;
  }

  /** The requests sent with this type. */
  requests(type: string): Record<string, any>[] {
    return this.sent.filter((message) => message.type === type && typeof message.id === "string");
  }

  /** Answers the latest request of a type. */
  answer(type: string, fields: Record<string, unknown> = {}): void {
    const request = this.requests(type).at(-1);
    if (!request) throw new Error(`No ${type} request to answer`);
    this.receive({ ...fields, type, replyTo: request.id });
  }

  /** Says the app is running, and answers hello as an app of this protocol. */
  helloApp(protocol = 1, appVersion = "0.1.0"): void {
    this.receive({ type: "appStatus", running: true });
    this.answer("hello", { protocol, appVersion, workspace: { id: "w1", name: "Work" } });
  }
}

export class FakeRuntime {
  id = "dnhfgobemfcoaoakclcnjdgeiiilgkgg";
  lastError: { message: string } | undefined = undefined;
  readonly ports: FakePort[] = [];
  readonly broadcasts: unknown[] = [];
  readonly onMessage = new FakeEvent();
  readonly onInstalled = new FakeEvent();
  manifest: Record<string, unknown> = { manifest_version: 3, name: "Mirante Pages", version: "0.1.0" };
  /** The extension's open pages, as getContexts gives them. */
  contexts: { contextType: string }[] = [];
  /** How often the extension reloaded itself. */
  reloads = 0;
  /** When set, connectNative throws this. */
  connectError: string | undefined;
  /** Answers to sendMessage, for the pages' tests. */
  answerMessage: ((message: unknown) => unknown) | undefined;

  get port(): FakePort {
    const port = this.ports.at(-1);
    if (!port) throw new Error("No port");
    return port;
  }

  connectNative(application: string): FakePort {
    if (this.connectError) throw new Error(this.connectError);
    const port = new FakePort(application, this);
    this.ports.push(port);
    return port;
  }

  getManifest(): Record<string, unknown> {
    return this.manifest;
  }

  async getContexts(filter: { contextTypes?: string[] }): Promise<{ contextType: string }[]> {
    return this.contexts.filter((context) => filter.contextTypes?.includes(context.contextType) ?? true);
  }

  reload(): void {
    this.reloads++;
  }

  getURL(path: string): string {
    return `chrome-extension://${this.id}/${path}`;
  }

  async sendMessage(message: unknown): Promise<unknown> {
    this.broadcasts.push(message);
    if (this.answerMessage) return this.answerMessage(message);
    throw new Error("Could not establish connection. Receiving end does not exist.");
  }
}

export class FakeStorageArea {
  data: Record<string, unknown> = {};

  async get(keys?: string | string[] | null): Promise<Record<string, unknown>> {
    const copy = (value: unknown) => (value === undefined ? undefined : JSON.parse(JSON.stringify(value)));
    if (keys === undefined || keys === null) return copy(this.data);
    const result: Record<string, unknown> = {};
    for (const key of Array.isArray(keys) ? keys : [keys]) {
      if (key in this.data) result[key] = copy(this.data[key]);
    }
    return result;
  }

  async set(items: Record<string, unknown>): Promise<void> {
    for (const [key, value] of Object.entries(items)) this.data[key] = JSON.parse(JSON.stringify(value));
  }

  async remove(keys: string | string[]): Promise<void> {
    for (const key of Array.isArray(keys) ? keys : [keys]) delete this.data[key];
  }
}

export interface FakeTab {
  id: number;
  windowId: number;
  index: number;
  url?: string;
  title?: string;
  active: boolean;
  highlighted: boolean;
  groupId: number;
}

export interface FakeGroup {
  id: number;
  windowId: number;
  title?: string;
  color: string;
  collapsed: boolean;
}

export interface FakeWindow {
  id: number;
  type: string;
  focused: boolean;
}

export class FakeBrowser {
  windows: FakeWindow[] = [];
  tabs: FakeTab[] = [];
  groups: FakeGroup[] = [];
  lastFocusedId: number | undefined;
  /** The window "currentWindow" means. */
  currentId: number | undefined;
  private nextTab = 100;
  private nextGroup = 500;
  private nextWindow = 10;

  addWindow(type = "normal"): FakeWindow {
    const window = { id: this.nextWindow++, type, focused: false };
    this.windows.push(window);
    if (type === "normal") this.lastFocusedId = window.id;
    this.currentId ??= window.id;
    return window;
  }

  addTab(windowId: number, fields: Partial<FakeTab> = {}): FakeTab {
    const index = this.tabs.filter((tab) => tab.windowId === windowId).length;
    const tab: FakeTab = {
      id: this.nextTab++,
      windowId,
      index,
      active: false,
      highlighted: false,
      groupId: -1,
      ...fields,
    };
    this.tabs.push(tab);
    return tab;
  }

  addGroup(windowId: number, title: string | undefined, color: string, tabs: FakeTab[]): FakeGroup {
    const group: FakeGroup = { id: this.nextGroup++, windowId, title, color, collapsed: false };
    this.groups.push(group);
    for (const tab of tabs) tab.groupId = group.id;
    return group;
  }

  tabsApi() {
    return {
      query: async (info: Record<string, unknown>) =>
        this.tabs
          .filter((tab) => {
            const windowId =
              info.currentWindow ? this.currentId : info.lastFocusedWindow ? this.lastFocusedId : info.windowId;
            if (windowId !== undefined && tab.windowId !== windowId) return false;
            if (info.active !== undefined && tab.active !== info.active) return false;
            if (info.highlighted !== undefined && tab.highlighted !== info.highlighted) return false;
            if (info.groupId !== undefined && tab.groupId !== info.groupId) return false;
            return true;
          })
          .map((tab) => ({ ...tab })),
      create: async (properties: { windowId?: number; url?: string; active?: boolean }) => {
        const windowId = properties.windowId ?? this.lastFocusedId;
        if (windowId === undefined) throw new Error("No window");
        if (properties.active) for (const tab of this.tabs) if (tab.windowId === windowId) tab.active = false;
        return { ...this.addTab(windowId, { url: properties.url, active: properties.active ?? true }) };
      },
      group: async (options: { tabIds: number | number[]; createProperties?: { windowId?: number } }) => {
        const ids = Array.isArray(options.tabIds) ? options.tabIds : [options.tabIds];
        const tabs = this.tabs.filter((tab) => ids.includes(tab.id));
        const windowId = options.createProperties?.windowId ?? tabs[0]!.windowId;
        return this.addGroup(windowId, undefined, "grey", tabs).id;
      },
    };
  }

  tabGroupsApi() {
    return {
      get: async (id: number) => {
        const group = this.groups.find((candidate) => candidate.id === id);
        if (!group) throw new Error(`No group with id: ${id}.`);
        return { ...group, shared: false };
      },
      query: async (info: { windowId?: number }) =>
        this.groups
          .filter((group) => info.windowId === undefined || group.windowId === info.windowId)
          .map((group) => ({ ...group, shared: false })),
      update: async (id: number, properties: { title?: string; color?: string }) => {
        const group = this.groups.find((candidate) => candidate.id === id);
        if (!group) throw new Error(`No group with id: ${id}.`);
        if (properties.title !== undefined) group.title = properties.title;
        if (properties.color !== undefined) group.color = properties.color;
        return { ...group, shared: false };
      },
    };
  }

  windowsApi() {
    return {
      getLastFocused: async () => {
        const window = this.windows.find((candidate) => candidate.id === this.lastFocusedId);
        if (!window) throw new Error("No last-focused window");
        return { ...window };
      },
      create: async (data: { url?: string | string[]; focused?: boolean }) => {
        const window = this.addWindow();
        const urls = data.url === undefined ? [] : Array.isArray(data.url) ? data.url : [data.url];
        const tabs = urls.map((url, index) => this.addTab(window.id, { url, active: index === 0 }));
        window.focused = data.focused ?? true;
        return { ...window, tabs: tabs.map((tab) => ({ ...tab })) };
      },
      update: async (id: number, info: { focused?: boolean }) => {
        const window = this.windows.find((candidate) => candidate.id === id);
        if (!window) throw new Error(`No window with id: ${id}.`);
        if (info.focused) {
          for (const other of this.windows) other.focused = false;
          window.focused = true;
          this.lastFocusedId = id;
        }
        return { ...window };
      },
    };
  }
}

export function createFakeChrome() {
  const runtime = new FakeRuntime();
  const browser = new FakeBrowser();
  const local = new FakeStorageArea();
  const session = new FakeStorageArea();
  const badge = { text: "", colour: "" };
  const menus: { id: string; title: string; contexts: string[] }[] = [];

  const api = {
    runtime,
    storage: { local, session },
    action: {
      setBadgeText: async (details: { text: string }) => {
        badge.text = details.text;
      },
      setBadgeBackgroundColor: async (details: { color: string }) => {
        badge.colour = details.color;
      },
    },
    tabs: browser.tabsApi(),
    tabGroups: browser.tabGroupsApi(),
    windows: browser.windowsApi(),
    contextMenus: {
      create: (properties: { id: string; title: string; contexts: string[] }, callback?: () => void) => {
        menus.push(properties);
        queueMicrotask(() => callback?.());
        return properties.id;
      },
      removeAll: (callback?: () => void) => {
        menus.length = 0;
        queueMicrotask(() => callback?.());
      },
    },
  };

  return {
    runtime,
    browser,
    local,
    session,
    badge,
    menus,
    /** The fake, typed as the chrome object for the code under test. */
    chrome: api as unknown as typeof chrome,
  };
}

/** Lets pending promise callbacks run. */
export async function settle(): Promise<void> {
  for (let i = 0; i < 100; i++) await Promise.resolve();
}
