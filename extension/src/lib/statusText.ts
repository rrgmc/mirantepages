// What the popup and the import page say about the connection.

import type { StatusInfo, WaitReason } from "./messages";
import { pages } from "./choose";
import { PROTOCOL_VERSION, protocolMajor, type AddItemsAnswer } from "./protocol";

export const RELOAD_EXTENSION = "Reload the extension at chrome://extensions";
/** While a reload waits; see selfUpdate.ts. */
export const UPDATES_ITSELF = "The extension updates itself once its popup and import page are closed.";

/**
 * The problem to show, or null when the app is connected and matches. For a
 * connected app of another version, a note to reload the extension.
 */
export function statusProblem(status: StatusInfo): { text: string; canStart: boolean } | null {
  switch (status.state) {
    case "connected":
      return null;
    case "connecting":
      return { text: "Connecting to Mirante Pages…", canStart: false };
    case "hostMissing":
      return {
        text: "The Mirante Pages helper is not registered. Open Mirante Pages and check Settings.",
        canStart: false,
      };
    case "appNotRunning":
      return { text: "Mirante Pages is not running.", canStart: true };
    case "mismatch": {
      const app = protocolMajor(status.appProtocol ?? 0);
      const ours = protocolMajor(PROTOCOL_VERSION);
      return app > ours
        ? {
            text: `Mirante Pages is newer than this extension. ${status.reloads ? UPDATES_ITSELF : `${RELOAD_EXTENSION}.`}`,
            canStart: false,
          }
        : { text: "This extension is newer than Mirante Pages. Update Mirante Pages.", canStart: false };
    }
  }
}

/** The note when the app and the extension are of different versions. */
export function versionNote(status: StatusInfo): string | null {
  if (status.state !== "connected") return null;
  if (!status.appVersion || status.appVersion === status.extensionVersion) return null;
  return status.reloads ? UPDATES_ITSELF : `${RELOAD_EXTENSION}.`;
}

/** The index after moving by delta through count rows, kept inside them. */
export function moveIndex(current: number, delta: number, count: number): number {
  if (count <= 0) return -1;
  if (current < 0) return delta > 0 ? 0 : count - 1;
  return Math.max(0, Math.min(count - 1, current + delta));
}

/**
 * The text after sending: "Sent 6 pages to Review MR 13500", with how many
 * tabs were skipped, or that the pages wait for the app.
 */
export function sentMessage(
  response: { answer?: AddItemsAnswer; queued?: boolean; queuedPages?: number; waitReason?: WaitReason },
  destination: string,
  itemCount: number,
  skippedHere: number,
): string {
  let sent = "";
  if (response.answer) {
    const skipped = skippedHere + response.answer.skipped;
    sent = `Sent ${pages(response.answer.added)} to ${destination}`;
    if (skipped > 0) sent += ` (${skipped} skipped)`;
  }
  if (!response.queued && response.answer) return sent;

  const waiting = `${pages(response.queuedPages ?? itemCount)} ${waitText(response.waitReason ?? "appNotRunning")}`;
  return sent ? `${sent}; ${waiting}` : waiting;
}

/** Why pages wait: the end of "6 pages will go to the Inbox when …". */
function waitText(reason: WaitReason): string {
  switch (reason) {
    case "noWorkspace":
      return "will go to the Inbox when a workspace is open in Mirante Pages.";
    case "readOnly":
      return "will go to the Inbox when the workspace open in Mirante Pages can be changed.";
    case "appNotRunning":
      return "will go to the Inbox when Mirante Pages runs.";
  }
}
