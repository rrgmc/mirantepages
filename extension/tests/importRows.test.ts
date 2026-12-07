import { describe, expect, it } from "vitest";
import { buildImportRows, importRequest, loadImportRows, runImport, type ImportOutcome } from "../src/lib/importRows";
import type { AddItemsResponse } from "../src/lib/messages";
import type { Item, Target } from "../src/lib/protocol";
import { createFakeChrome } from "./fakeChrome";
import { sampleDestinations } from "./fixtures";

function browserWithGroups() {
  const fake = createFakeChrome();
  const w1 = fake.browser.addWindow();
  const w2 = fake.browser.addWindow();
  const loose = fake.browser.addTab(w1.id, { url: "https://loose.example/" });
  const l1 = fake.browser.addTab(w1.id, { url: "https://logs.example/1", title: "Logs 1" });
  const l2 = fake.browser.addTab(w1.id, { url: "chrome://history", title: "History" });
  const r1 = fake.browser.addTab(w1.id, { url: "https://review.example/", title: "Review" });
  const t1 = fake.browser.addTab(w2.id, { url: "https://trip.example/", title: "Trip" });
  // Made in another order than they appear in the windows.
  fake.browser.addGroup(w2.id, "Holiday", "green", [t1]);
  fake.browser.addGroup(w1.id, "Research", "mauve", [r1]);
  fake.browser.addGroup(w1.id, "LOGS", "red", [l1, l2]);
  return { fake, loose };
}

describe("the import page's rows", () => {
  it("lists every open tab group with colour, name, tab count and window, matching names in the app", async () => {
    const { fake } = browserWithGroups();
    const rows = await loadImportRows(fake.chrome, sampleDestinations());
    expect(rows.map((row) => [row.name, row.colour, row.tabCount, row.windowNumber])).toEqual([
      ["LOGS", "red", 2, 1],
      ["Research", "grey", 1, 1],
      ["Holiday", "green", 1, 2],
    ]);
    expect(rows[0]?.match?.id).toBe("tg-logs");
    expect(rows[1]?.match).toBeUndefined();
    expect(rows[0]?.items).toEqual([{ url: "https://logs.example/1", title: "Logs 1" }]);
    expect(rows[0]?.skipped).toBe(1);
  });

  it("matches nothing without a tree", () => {
    const rows = buildImportRows([{ id: 1, title: "Logs", color: "red", windowId: 3 }], []);
    expect(rows).toEqual([
      { groupId: 1, name: "Logs", colour: "red", tabCount: 0, windowNumber: 1, items: [], skipped: 0 },
    ]);
  });

  it("gives no rows when Chrome has no tab groups", async () => {
    const fake = createFakeChrome();
    fake.browser.addTab(fake.browser.addWindow().id, { url: "https://a/" });
    expect(await loadImportRows(fake.chrome)).toEqual([]);
  });

  it("makes a new tab group in a task, or sends to the Inbox with the name", async () => {
    const { fake } = browserWithGroups();
    const [logs] = await loadImportRows(fake.chrome);
    expect(importRequest(logs!, { taskId: "t-trip" })).toEqual({
      target: { newTabGroup: { taskId: "t-trip", name: "LOGS", colour: "red" } },
      items: [{ url: "https://logs.example/1", title: "Logs 1" }],
    });
    expect(importRequest(logs!, { inbox: true }).target).toEqual({ inbox: true, suggestedName: "LOGS" });
    expect(importRequest({ ...logs!, name: "" }, { inbox: true }).target).toEqual({ inbox: true });
  });

  it("sends one request per chosen row, in order, and reports each outcome", async () => {
    const { fake } = browserWithGroups();
    const [logs, research, holiday] = await loadImportRows(fake.chrome);
    const requests: { target: Target; items: Item[] }[] = [];
    const responses: AddItemsResponse[] = [
      { ok: true, answer: { tabGroupId: "new", added: 1, skipped: 0 } },
      { ok: false, code: "unknownTask", message: "The task is gone." },
      { ok: true, queued: true, queuedPages: 1, waitReason: "noWorkspace", waiting: 1 },
    ];
    const outcomes: [string, ImportOutcome][] = [];
    await runImport(
      [
        { row: logs!, destination: { taskId: "t-sw1234" } },
        { row: research!, destination: { taskId: "t-gone" } },
        { row: holiday!, destination: { inbox: true } },
      ],
      async (request) => {
        requests.push(request);
        return responses[requests.length - 1]!;
      },
      (row, outcome) => outcomes.push([row.name, outcome]),
    );
    expect(requests.map((request) => request.target)).toEqual([
      { newTabGroup: { taskId: "t-sw1234", name: "LOGS", colour: "red" } },
      { newTabGroup: { taskId: "t-gone", name: "Research", colour: "grey" } },
      { inbox: true, suggestedName: "Holiday" },
    ]);
    expect(outcomes).toEqual([
      ["LOGS", { state: "done", added: 1, skipped: 1 }],
      ["Research", { state: "failed", message: "The task is gone." }],
      ["Holiday", { state: "queued", reason: "noWorkspace" }],
    ]);
  });
});
