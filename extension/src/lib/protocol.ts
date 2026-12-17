// The messages between the extension and the app, as docs/browser-extension.md
// describes under "Protocol".

export const HOST_NAME = "com.rrgmc.mirantepages";
export const PROTOCOL_VERSION = 1;

/** How long a request waits for its answer. */
export const REQUEST_TIMEOUT_MS = 15_000;

/** How long startApp waits: the host itself waits up to 20 seconds for the app. */
export const START_APP_TIMEOUT_MS = 25_000;

/** The most items the app takes in one addItems request. */
export const MAX_ITEMS_PER_REQUEST = 500;

/** Splits items into requests of at most MAX_ITEMS_PER_REQUEST, in order; no items give one empty chunk. */
export function chunkItems<T>(items: T[], size = MAX_ITEMS_PER_REQUEST): T[][] {
  if (items.length === 0) return [[]];
  const chunks: T[][] = [];
  for (let start = 0; start < items.length; start += size) chunks.push(items.slice(start, start + size));
  return chunks;
}

/** One page to add: an address and a title. */
export interface Item {
  url: string;
  title: string;
}

/** Where addItems puts its items. */
export type Target =
  | { inbox: true; suggestedName?: string }
  | { tabGroupId: string }
  | { newTabGroup: { taskId: string; name: string; colour: string } };

export interface Workspace {
  id: string;
  name: string;
}

export interface HelloAnswer {
  protocol: number;
  appVersion: string;
  workspace: Workspace | null;
}

export interface AddItemsAnswer {
  tabGroupId?: string;
  /** The first item made in the tab group; older apps do not say. */
  itemId?: string;
  inbox?: boolean;
  added: number;
  skipped: number;
}

export interface DestTabGroup {
  id: string;
  name: string;
  colour: string;
}

export interface DestTask {
  id: string;
  name: string;
  tabGroups: DestTabGroup[];
}

export interface DestProject {
  id: string;
  name: string;
  tasks: DestTask[];
}

export interface DestGroup {
  id: string;
  name: string;
  colour: string;
  projects: DestProject[];
}

/**
 * A place that holds a page, from findPages: a tab group, with the names of
 * its group, project and task, or the Inbox. An app that knows openInApp's
 * itemId and entryId also names the first item, or Inbox entry, holding it.
 */
export type Place =
  | { tabGroupId: string; name: string; path: string[]; itemId?: string }
  | { inbox: true; entryId?: string };

/** What openInApp shows: a tab group, at an item if given, or the Inbox, at an entry if given. */
export type OpenTarget = { tabGroupId: string; itemId?: string } | { inbox: true; entryId?: string };

/** The answer to listDestinations. */
export interface Destinations {
  groups: DestGroup[];
  recent: string[];
}

/** A message from the app or the host. */
export interface IncomingMessage {
  type?: unknown;
  id?: unknown;
  replyTo?: unknown;
  [field: string]: unknown;
}

/** The error codes of the protocol, and two of the extension's own. */
export const ErrorCode = {
  badRequest: "badRequest",
  unknownType: "unknownType",
  protocolMismatch: "protocolMismatch",
  noWorkspace: "noWorkspace",
  readOnly: "readOnly",
  unknownTabGroup: "unknownTabGroup",
  unknownTask: "unknownTask",
  tooManyItems: "tooManyItems",
  appNotRunning: "appNotRunning",
  tooLarge: "tooLarge",
  /** The extension's own: no answer came in time. */
  timeout: "timeout",
  /** The extension's own: the port to the host closed, or there is none. */
  disconnected: "disconnected",
} as const;

/** A request that failed: an error answer, a time limit or a closed port. */
export class RequestError extends Error {
  readonly code: string;

  constructor(code: string, message?: string) {
    super(message || code);
    this.name = "RequestError";
    this.code = code;
  }
}

/** Says whether an error means only that the app cannot be reached now. */
export function isUnreachable(code: string): boolean {
  return code === ErrorCode.appNotRunning || code === ErrorCode.disconnected;
}

/** A text for people for an error code and the app's message. */
export function errorText(code: string, message?: string): string {
  switch (code) {
    case ErrorCode.appNotRunning:
    case ErrorCode.disconnected:
      return "Mirante Pages is not running.";
    case ErrorCode.noWorkspace:
      return "No workspace is open in Mirante Pages.";
    case ErrorCode.readOnly:
      return "The workspace open in Mirante Pages cannot be changed.";
    case ErrorCode.timeout:
      return "Mirante Pages did not answer in time.";
    case ErrorCode.protocolMismatch:
      return message || "Mirante Pages and the extension do not match. Update the older one.";
    default:
      return message && message !== code ? message : `Mirante Pages answered with an error (${code}).`;
  }
}

/** Chrome's tab group colours. */
export const CHROME_COLOURS = [
  "grey",
  "blue",
  "red",
  "yellow",
  "green",
  "pink",
  "purple",
  "cyan",
  "orange",
] as const;

export type ChromeColour = (typeof CHROME_COLOURS)[number];

export function isChromeColour(name: unknown): name is ChromeColour {
  return typeof name === "string" && (CHROME_COLOURS as readonly string[]).includes(name);
}

/**
 * The colour of a Chrome tab group's chip, light and dark, as the app's
 * GroupColours.cpp has them. An unknown name gives grey.
 */
export function chromeColourHex(name: string, dark: boolean): string {
  const table: Record<ChromeColour, [string, string]> = {
    grey: ["#5f6369", "#dfe2e9"],
    blue: ["#436bd7", "#a8bcff"],
    red: ["#db1b2b", "#ff928b"],
    yellow: ["#ffd036", "#ffdd7a"],
    green: ["#188129", "#87eb84"],
    pink: ["#c809a8", "#ff96de"],
    purple: ["#9d39f3", "#cb93ff"],
    cyan: ["#007b83", "#88e3eb"],
    orange: ["#ff9436", "#ffb379"],
  };
  const pair = table[isChromeColour(name) ? name : "grey"];
  return dark ? pair[1] : pair[0];
}

/** Says whether an address may be sent: only http and https. */
export function isSendable(url: string | undefined): url is string {
  if (!url) return false;
  try {
    const scheme = new URL(url).protocol;
    return scheme === "http:" || scheme === "https:";
  } catch {
    return false;
  }
}

/** The major number of a protocol version. */
export function protocolMajor(version: number): number {
  return Math.floor(version);
}
