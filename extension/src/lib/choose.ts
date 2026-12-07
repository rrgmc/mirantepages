// Choosing what to send: this tab, the selected tabs or the current tab's
// Chrome tab group. See docs/browser-extension.md, "What it can send".

import { isChromeColour, isSendable, type ChromeColour, type Item } from "./protocol";

/** chrome.tabGroups.TAB_GROUP_ID_NONE. */
export const NO_GROUP = -1;

export type ChoiceKind = "tab" | "selected" | "group";

/** The fields of a Chrome tab this code reads. */
export interface TabInfo {
  url?: string;
  pendingUrl?: string;
  title?: string;
  index?: number;
  groupId?: number;
}

export interface SendChoice {
  kind: ChoiceKind;
  label: string;
  items: Item[];
  /** How many tabs were left out, such as chrome:// pages. */
  skipped: number;
  /** For a Chrome tab group: its name and colour. */
  group?: { name: string; colour: ChromeColour };
}

export interface SendChoices {
  choices: SendChoice[];
  /** The kind chosen at first. */
  defaultKind: ChoiceKind;
}

/** The tabs' sendable addresses and titles, in order, and how many were left out. */
export function toItems(tabs: TabInfo[]): { items: Item[]; skipped: number } {
  const items: Item[] = [];
  let skipped = 0;
  for (const tab of tabs) {
    const url = tab.url || tab.pendingUrl;
    if (isSendable(url)) {
      items.push({ url, title: tab.title || url });
    } else {
      skipped++;
    }
  }
  return { items, skipped };
}

function byIndex(tabs: TabInfo[]): TabInfo[] {
  return [...tabs].sort((a, b) => (a.index ?? 0) - (b.index ?? 0));
}

function plural(count: number, one: string, many: string): string {
  return `${count} ${count === 1 ? one : many}`;
}

/**
 * The choices that apply, and the default: the tab group when the tab is in
 * one, else the selected tabs when there are several, else this tab.
 */
export function buildChoices(
  active: TabInfo,
  highlighted: TabInfo[],
  group?: { title?: string; color: string; tabs: TabInfo[] },
): SendChoices {
  const choices: SendChoice[] = [{ kind: "tab", label: "This tab", ...toItems([active]) }];

  if (highlighted.length > 1) {
    choices.push({
      kind: "selected",
      label: `${plural(highlighted.length, "selected tab", "selected tabs")}`,
      ...toItems(byIndex(highlighted)),
    });
  }

  if (group) {
    const name = group.title ?? "";
    const count = plural(group.tabs.length, "tab", "tabs");
    choices.push({
      kind: "group",
      label: name ? `Tab group "${name}" (${count})` : `Tab group (${count})`,
      ...toItems(byIndex(group.tabs)),
      group: { name, colour: isChromeColour(group.color) ? group.color : "grey" },
    });
  }

  const defaultKind: ChoiceKind = group ? "group" : highlighted.length > 1 ? "selected" : "tab";
  return { choices, defaultKind };
}

export interface ChooseApi {
  tabs: Pick<typeof chrome.tabs, "query">;
  tabGroups: Pick<typeof chrome.tabGroups, "get">;
}

/** Reads the current window's tabs and gives the choices, or none without an active tab. */
export async function findSendChoices(api: ChooseApi): Promise<SendChoices | null> {
  const [active] = await api.tabs.query({ active: true, currentWindow: true });
  if (!active) return null;
  const highlighted = await api.tabs.query({ highlighted: true, currentWindow: true });

  let group: { title?: string; color: string; tabs: TabInfo[] } | undefined;
  if (active.groupId !== undefined && active.groupId !== NO_GROUP) {
    try {
      const found = await api.tabGroups.get(active.groupId);
      const tabs = await api.tabs.query({ groupId: active.groupId });
      group = { title: found.title, color: found.color, tabs };
    } catch {
      group = undefined;
    }
  }
  return buildChoices(active, highlighted, group);
}

/** "6 pages", "1 page". */
export function pages(count: number): string {
  return plural(count, "page", "pages");
}
