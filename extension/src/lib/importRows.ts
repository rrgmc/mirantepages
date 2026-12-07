// The import page's rows: Chrome's open tab groups, and the addItems request
// for each. See docs/browser-extension.md, "Importing Chrome's tab groups".

import { toItems, type TabInfo } from "./choose";
import type { AddItemsResponse, WaitReason } from "./messages";
import { isChromeColour, type ChromeColour, type Destinations, type Item, type Target } from "./protocol";
import { findTabGroupByName, type TabGroupEntry } from "./tree";

export interface ImportRow {
  groupId: number;
  name: string;
  colour: ChromeColour;
  tabCount: number;
  /** 1 for the first window that has tab groups, and so on. */
  windowNumber: number;
  items: Item[];
  skipped: number;
  /** A tab group in the app with the same name, ignoring case. */
  match?: TabGroupEntry;
}

/** Where a row goes: the Inbox, or a new tab group in a task. */
export type ImportDestination = { inbox: true } | { taskId: string };

interface GroupInfo {
  id: number;
  title?: string;
  color: string;
  windowId: number;
}

interface TabOfGroup extends TabInfo {
  groupId?: number;
  windowId?: number;
}

/**
 * One row per tab group, by window and then by position in the window. The
 * windows are numbered in the order of their ids, which is the order Chrome
 * made them.
 */
export function buildImportRows(groups: GroupInfo[], tabs: TabOfGroup[], destinations?: Destinations): ImportRow[] {
  const windowIds = [...new Set(groups.map((group) => group.windowId))].sort((a, b) => a - b);
  const tabsOf = new Map<number, TabOfGroup[]>();
  for (const tab of tabs) {
    if (tab.groupId === undefined || tab.groupId < 0) continue;
    const list = tabsOf.get(tab.groupId) ?? [];
    list.push(tab);
    tabsOf.set(tab.groupId, list);
  }
  for (const list of tabsOf.values()) list.sort((a, b) => (a.index ?? 0) - (b.index ?? 0));

  const firstIndex = (group: GroupInfo) => tabsOf.get(group.id)?.[0]?.index ?? 0;
  const ordered = [...groups].sort((a, b) => a.windowId - b.windowId || firstIndex(a) - firstIndex(b));

  return ordered.map((group) => {
    const groupTabs = tabsOf.get(group.id) ?? [];
    const name = group.title ?? "";
    const row: ImportRow = {
      groupId: group.id,
      name,
      colour: isChromeColour(group.color) ? group.color : "grey",
      tabCount: groupTabs.length,
      windowNumber: windowIds.indexOf(group.windowId) + 1,
      ...toItems(groupTabs),
    };
    const match = destinations ? findTabGroupByName(destinations, name) : undefined;
    if (match) row.match = match;
    return row;
  });
}

/** The addItems request for a row: a new tab group with its name and colour, or the Inbox. */
export function importRequest(row: ImportRow, destination: ImportDestination): { target: Target; items: Item[] } {
  if ("taskId" in destination) {
    return {
      target: { newTabGroup: { taskId: destination.taskId, name: row.name, colour: row.colour } },
      items: row.items,
    };
  }
  return { target: row.name ? { inbox: true, suggestedName: row.name } : { inbox: true }, items: row.items };
}

export type ImportOutcome =
  | { state: "done"; added: number; skipped: number }
  | { state: "queued"; reason: WaitReason }
  | { state: "failed"; message: string };

/**
 * Imports the chosen rows one after another, one addItems request each, and
 * reports each row's outcome as it comes.
 */
export async function runImport(
  chosen: { row: ImportRow; destination: ImportDestination }[],
  send: (request: { target: Target; items: Item[] }) => Promise<AddItemsResponse>,
  report: (row: ImportRow, outcome: ImportOutcome) => void,
): Promise<void> {
  for (const { row, destination } of chosen) {
    const response = await send(importRequest(row, destination));
    if (!response.ok) {
      report(row, { state: "failed", message: response.message });
    } else if (response.queued || !response.answer) {
      report(row, { state: "queued", reason: response.waitReason ?? "appNotRunning" });
    } else {
      report(row, { state: "done", added: response.answer.added, skipped: row.skipped + response.answer.skipped });
    }
  }
}

export interface ImportApi {
  tabs: Pick<typeof chrome.tabs, "query">;
  tabGroups: Pick<typeof chrome.tabGroups, "query">;
}

/** Reads every open Chrome tab group, in all windows, and gives the rows. */
export async function loadImportRows(api: ImportApi, destinations?: Destinations): Promise<ImportRow[]> {
  const groups = await api.tabGroups.query({});
  if (groups.length === 0) return [];
  const tabs = await api.tabs.query({});
  return buildImportRows(groups, tabs, destinations);
}
