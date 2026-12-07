// The app's openTabs request: open pages as tabs, grouped when asked. See
// docs/plans/m4-browser-extension.md, part 4, "Requests from the app".

import { ErrorCode, RequestError, isChromeColour, isSendable, type IncomingMessage } from "./protocol";

export interface OpenTabsApi {
  tabs: Pick<typeof chrome.tabs, "create" | "group">;
  tabGroups: Pick<typeof chrome.tabGroups, "update">;
  windows: Pick<typeof chrome.windows, "getLastFocused" | "create" | "update">;
}

export interface OpenTabsRequest {
  urls: string[];
  group?: { name: string; colour: string };
}

/** Reads an openTabs request's fields, or fails with badRequest. */
export function parseOpenTabs(message: IncomingMessage): OpenTabsRequest {
  const urls = message.urls;
  if (!Array.isArray(urls) || urls.some((url) => typeof url !== "string")) {
    throw new RequestError(ErrorCode.badRequest, "urls must be an array of strings.");
  }
  const request: OpenTabsRequest = { urls: urls as string[] };
  const group = message.group;
  if (group !== undefined && group !== null) {
    if (typeof group !== "object") throw new RequestError(ErrorCode.badRequest, "group must be an object.");
    const { name, colour } = group as { name?: unknown; colour?: unknown };
    request.group = {
      name: typeof name === "string" ? name : "",
      colour: typeof colour === "string" ? colour : "grey",
    };
  }
  return request;
}

async function lastFocusedNormalWindow(api: OpenTabsApi): Promise<chrome.windows.Window | undefined> {
  try {
    const window = await api.windows.getLastFocused({ windowTypes: ["normal"] });
    return window && window.type === "normal" && window.id !== undefined ? window : undefined;
  } catch {
    return undefined;
  }
}

/**
 * Opens each http or https address as a tab, in order, in the last focused
 * normal window, or in a new window when there is none. With a group, groups
 * the new tabs and sets its title and colour. Focuses the window with the
 * first new tab active. Gives how many tabs it opened.
 */
export async function openTabs(api: OpenTabsApi, request: OpenTabsRequest): Promise<number> {
  const urls = request.urls.filter((url) => isSendable(url));
  if (urls.length === 0) return 0;

  let windowId: number;
  let tabIds: number[];
  const window = await lastFocusedNormalWindow(api);
  if (window && window.id !== undefined) {
    windowId = window.id;
    tabIds = [];
    for (const [index, url] of urls.entries()) {
      const tab = await api.tabs.create({ windowId, url, active: index === 0 });
      if (tab.id !== undefined) tabIds.push(tab.id);
    }
    await api.windows.update(windowId, { focused: true });
  } else {
    const created = await api.windows.create({ url: urls, focused: true, type: "normal" });
    if (!created || created.id === undefined) throw new Error("Chrome did not open a window.");
    windowId = created.id;
    tabIds = (created.tabs ?? []).map((tab) => tab.id).filter((id): id is number => id !== undefined);
  }

  if (request.group && tabIds.length > 0) {
    const groupId = await api.tabs.group({
      tabIds: tabIds as [number, ...number[]],
      createProperties: { windowId },
    });
    await api.tabGroups.update(groupId, {
      title: request.group.name,
      color: isChromeColour(request.group.colour) ? request.group.colour : "grey",
    });
  }
  return tabIds.length;
}
