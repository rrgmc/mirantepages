import { describe, expect, it } from "vitest";
import type { StatusInfo } from "../src/lib/messages";
import { errorText } from "../src/lib/protocol";
import { UPDATES_ITSELF, moveIndex, sentMessage, statusProblem, versionNote } from "../src/lib/statusText";

const status = (fields: Partial<StatusInfo>): StatusInfo => ({
  state: "connected",
  extensionVersion: "0.1.0",
  reloads: false,
  waiting: 0,
  ...fields,
});

describe("what the pages say", () => {
  it("describes each state", () => {
    expect(statusProblem(status({}))).toBeNull();
    expect(statusProblem(status({ state: "appNotRunning" }))).toEqual({
      text: "Mirante Pages is not running.",
      canStart: true,
    });
    expect(statusProblem(status({ state: "hostMissing" }))?.text).toBe(
      "The Mirante Pages helper is not registered. Open Mirante Pages and check Settings.",
    );
    expect(statusProblem(status({ state: "mismatch", appProtocol: 2 }))?.text).toContain("chrome://extensions");
    expect(statusProblem(status({ state: "mismatch", appProtocol: 0 }))?.text).toContain("Update Mirante Pages");
  });

  it("asks to reload the extension when the versions differ", () => {
    expect(versionNote(status({ appVersion: "0.1.0" }))).toBeNull();
    expect(versionNote(status({ appVersion: "0.2.0" }))).toBe("Reload the extension at chrome://extensions.");
    expect(versionNote(status({ state: "appNotRunning", appVersion: "0.2.0" }))).toBeNull();
  });

  it("says that the extension updates itself while its reload waits", () => {
    expect(versionNote(status({ appVersion: "0.2.0", reloads: true }))).toBe(UPDATES_ITSELF);
    const newer = statusProblem(status({ state: "mismatch", appProtocol: 2, reloads: true }))?.text;
    expect(newer).toContain(UPDATES_ITSELF);
    expect(newer).not.toContain("chrome://extensions");
  });

  it("says what was sent", () => {
    expect(sentMessage({ answer: { tabGroupId: "x", added: 6, skipped: 0 } }, "Review MR 13500", 6, 0)).toBe(
      "Sent 6 pages to Review MR 13500",
    );
    expect(sentMessage({ answer: { inbox: true, added: 1, skipped: 1 } }, "the Inbox", 2, 1)).toBe(
      "Sent 1 page to the Inbox (2 skipped)",
    );
    expect(sentMessage({ queued: true }, "the Inbox", 3, 0)).toBe(
      "3 pages will go to the Inbox when Mirante Pages runs.",
    );
  });

  it("gives clear texts for errors", () => {
    expect(errorText("appNotRunning")).toBe("Mirante Pages is not running.");
    expect(errorText("noWorkspace", "x")).toBe("No workspace is open in Mirante Pages.");
    expect(errorText("readOnly", "x")).toBe("The workspace open in Mirante Pages cannot be changed.");
    expect(errorText("unknownTabGroup", "The tab group is gone.")).toBe("The tab group is gone.");
    expect(errorText("tooLarge")).toBe("Mirante Pages answered with an error (tooLarge).");
  });

  it("moves through the list without leaving it", () => {
    expect(moveIndex(-1, 1, 3)).toBe(0);
    expect(moveIndex(-1, -1, 3)).toBe(2);
    expect(moveIndex(0, -1, 3)).toBe(0);
    expect(moveIndex(2, 1, 3)).toBe(2);
    expect(moveIndex(1, 1, 3)).toBe(2);
    expect(moveIndex(0, 1, 0)).toBe(-1);
  });
});
