// The messages between the extension's pages (the popup and the import page)
// and the service worker, through chrome.runtime.sendMessage(). Only the
// service worker holds the native port.

import type { ConnectionStatus } from "./connection";
import type { AddItemsAnswer, Destinations, Item, OpenTarget, Place, Target } from "./protocol";

export type PageRequest =
  | { kind: "status" }
  | { kind: "listDestinations" }
  | { kind: "addItems"; target: Target; items: Item[] }
  | { kind: "findPages"; urls: string[] }
  | { kind: "startApp" }
  | { kind: "openInApp"; target: OpenTarget };

// Every kind of PageRequest, once: the compiler refuses a kind left out, so
// the service worker answers each one.
const PAGE_REQUEST_KINDS: Record<PageRequest["kind"], true> = {
  status: true,
  listDestinations: true,
  addItems: true,
  findPages: true,
  startApp: true,
  openInApp: true,
};

/** Says whether a message from one of the extension's pages is a request the service worker answers. */
export function isPageRequest(message: unknown): message is PageRequest {
  if (typeof message !== "object" || message === null) return false;
  const kind = (message as { kind?: unknown }).kind;
  return typeof kind === "string" && Object.hasOwn(PAGE_REQUEST_KINDS, kind);
}

/** What the popup needs to know about the connection. */
export interface StatusInfo extends ConnectionStatus {
  extensionVersion: string;
  /** Pages waiting for the app. */
  waiting: number;
  /** The extension will reload, to update itself, once its pages are closed and nothing is being sent. */
  reloads: boolean;
}

export type Failure = { ok: false; code: string; message: string };

export type StatusResponse = { ok: true; status: StatusInfo };
export type DestinationsResponse = { ok: true; destinations: Destinations } | Failure;
/** Why waiting Inbox sends wait. */
export type WaitReason = "appNotRunning" | "noWorkspace" | "readOnly";

/**
 * answer: what the app added, summed over the requests sent.
 * queued: some or all of the Inbox send waits, queuedPages of its pages, for
 * waitReason. waiting: all pages waiting, for the badge.
 */
export type AddItemsResponse =
  | {
      ok: true;
      answer?: AddItemsAnswer;
      queued?: boolean;
      queuedPages?: number;
      waitReason?: WaitReason;
      waiting?: number;
    }
  | Failure;
/** found: the places of each address asked about, in order; an empty list when it is not saved. */
export type FindPagesResponse = { ok: true; found: Place[][] } | Failure;
export type StartAppResponse = { ok: true; running: boolean } | Failure;
export type OpenInAppResponse = { ok: true } | Failure;

/** The broadcast the service worker sends to open pages when the status changes. */
export interface StatusChanged {
  kind: "statusChanged";
  status: StatusInfo;
}

export function isStatusChanged(message: unknown): message is StatusChanged {
  return typeof message === "object" && message !== null && (message as { kind?: unknown }).kind === "statusChanged";
}

type ResponseOf<R extends PageRequest> = R extends { kind: "status" }
  ? StatusResponse
  : R extends { kind: "listDestinations" }
    ? DestinationsResponse
    : R extends { kind: "addItems" }
      ? AddItemsResponse
      : R extends { kind: "findPages" }
        ? FindPagesResponse
        : R extends { kind: "startApp" }
          ? StartAppResponse
          : OpenInAppResponse;

/** Sends a request to the service worker and gives its response. */
export async function ask<R extends PageRequest>(
  runtime: Pick<typeof chrome.runtime, "sendMessage">,
  request: R,
): Promise<ResponseOf<R>> {
  try {
    const response = (await runtime.sendMessage(request)) as ResponseOf<R> | undefined;
    if (response) return response;
  } catch {
    // The service worker could not be reached; answer as below.
  }
  return { ok: false, code: "disconnected", message: "The extension's service worker did not answer." } as ResponseOf<R>;
}

/** The cached destination tree, in chrome.storage.session. */
export const TREE_CACHE_KEY = "destinations";
