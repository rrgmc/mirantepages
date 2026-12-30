import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { TREE_CACHE_KEY } from "../src/lib/messages";
import { InboxQueue, QUEUE_KEY } from "../src/lib/queue";
import { MENU_ACTION, MENU_LINK, MENU_PAGE, Service } from "../src/lib/service";
import { RequestError } from "../src/lib/protocol";
import { createFakeChrome, settle } from "./fakeChrome";
import { sampleDestinations } from "./fixtures";

function setup() {
  const fake = createFakeChrome();
  const service = new Service(fake.chrome);
  service.start();
  return { fake, service };
}

const page = (n: number) => ({ url: `https://example.com/${n}`, title: `Page ${n}` });

beforeEach(() => {
  vi.useFakeTimers();
});

afterEach(() => {
  vi.useRealTimers();
});

describe("InboxQueue", () => {
  it("keeps sends in order, counts their pages on the badge, and drops a send that would always fail", async () => {
    const fake = createFakeChrome();
    const queue = new InboxQueue({ storage: fake.chrome.storage.local, action: fake.chrome.action });
    await queue.add([page(1), page(2)], "Group A");
    await queue.add([page(3)]);
    await queue.add([page(4)]);
    expect(fake.badge.text).toBe("4");
    expect((await queue.entries()).map((entry) => entry.suggestedName)).toEqual(["Group A", undefined, undefined]);

    const sent: string[] = [];
    await queue.flush(async (entry) => {
      sent.push(entry.items[0]!.url);
      if (entry.items[0]!.url.endsWith("/3")) throw new RequestError("badRequest", "Bad.");
      if (entry.items[0]!.url.endsWith("/4")) throw new RequestError("noWorkspace", "No workspace.");
      return { inbox: true, added: entry.items.length, skipped: 0 };
    });
    expect(sent).toEqual(["https://example.com/1", "https://example.com/3", "https://example.com/4"]);
    expect((await queue.entries()).map((entry) => entry.items[0]!.url)).toEqual(["https://example.com/4"]);
    expect(fake.badge.text).toBe("1");
  });
});

describe("Service and the waiting queue", () => {
  it("queues Inbox sends while the app cannot be reached, and shows the count", async () => {
    const { fake, service } = setup();
    fake.runtime.port.receive({ type: "appStatus", running: false });

    const first = await service.sendToInbox([page(1), page(2)], "Docs");
    const second = await service.sendToInbox([page(3)]);
    const queued = { ok: true, answer: undefined, queued: true, waitReason: "appNotRunning" };
    expect(first).toEqual({ ...queued, queuedPages: 2, waiting: 2 });
    expect(second).toEqual({ ...queued, queuedPages: 1, waiting: 3 });
    expect(fake.badge.text).toBe("3");
    expect(fake.runtime.port.requests("addItems")).toHaveLength(0);
    expect(fake.local.data[QUEUE_KEY]).toHaveLength(2);
  });

  it("sends the queue in order after hello, each after the answer to the one before", async () => {
    const { fake, service } = setup();
    await service.sendToInbox([page(1), page(2)], "Docs");
    await service.sendToInbox([page(3)]);

    const port = fake.runtime.port;
    port.helloApp();
    await settle();
    expect(port.requests("addItems")).toHaveLength(1);
    expect(port.requests("addItems")[0]).toMatchObject({
      target: { inbox: true, suggestedName: "Docs" },
      items: [page(1), page(2)],
    });

    port.answer("addItems", { inbox: true, added: 2, skipped: 0 });
    await settle();
    expect(fake.badge.text).toBe("1");
    expect(port.requests("addItems")).toHaveLength(2);
    expect(port.requests("addItems")[1]).toMatchObject({ target: { inbox: true }, items: [page(3)] });

    port.answer("addItems", { inbox: true, added: 1, skipped: 0 });
    await settle();
    expect(fake.badge.text).toBe("");
    expect(fake.local.data[QUEUE_KEY]).toEqual([]);
  });

  it("keeps a send when the connection drops before its answer, and sends it again later", async () => {
    const { fake, service } = setup();
    await service.sendToInbox([page(1)]);
    fake.runtime.port.helloApp();
    await settle();
    expect(fake.runtime.port.requests("addItems")).toHaveLength(1);

    fake.runtime.port.close("Native host has exited.");
    await settle();
    expect(fake.badge.text).toBe("1");
    expect(fake.local.data[QUEUE_KEY]).toHaveLength(1);

    await vi.advanceTimersByTimeAsync(2_000);
    expect(fake.runtime.ports).toHaveLength(2);
    fake.runtime.port.helloApp();
    await settle();
    expect(fake.runtime.port.requests("addItems")).toHaveLength(1);
    fake.runtime.port.answer("addItems", { inbox: true, added: 1, skipped: 0 });
    await settle();
    expect(fake.badge.text).toBe("");
  });

  it("keeps a send when the app goes away before its answer", async () => {
    const { fake, service } = setup();
    await service.sendToInbox([page(1)]);
    fake.runtime.port.helloApp();
    await settle();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    await settle();
    expect(fake.local.data[QUEUE_KEY]).toHaveLength(1);
    fake.runtime.port.helloApp();
    await settle();
    expect(fake.runtime.port.requests("addItems")).toHaveLength(2);
  });

  it("restores the badge from storage at start", async () => {
    const fake = createFakeChrome();
    fake.local.data[QUEUE_KEY] = [{ key: "k", items: [page(1), page(2)] }];
    new Service(fake.chrome).start();
    await settle();
    expect(fake.badge.text).toBe("2");
  });
});

describe("Service sending", () => {
  async function connected() {
    const context = setup();
    context.fake.runtime.port.helloApp();
    await settle();
    return context;
  }

  it("sends to the Inbox at once while connected", async () => {
    const { fake, service } = await connected();
    const response = service.handle({ kind: "addItems", target: { inbox: true }, items: [page(1)] });
    await settle();
    fake.runtime.port.answer("addItems", { inbox: true, added: 1, skipped: 0 });
    expect(await response).toEqual({
      ok: true,
      answer: { inbox: true, added: 1, skipped: 0, tabGroupId: undefined },
    });
    expect(fake.badge.text).toBe("");
  });

  it("queues an Inbox send that finds the app gone", async () => {
    const { fake, service } = await connected();
    const response = service.sendToInbox([page(1)]);
    await settle();
    const request = fake.runtime.port.requests("addItems")[0]!;
    fake.runtime.port.receive({ type: "error", replyTo: request.id, code: "appNotRunning", message: "" });
    expect(await response).toMatchObject({ ok: true, queued: true });
    expect(fake.badge.text).toBe("1");
    expect(service.connection.status.state).toBe("appNotRunning");
  });

  it("sends to a tab group, and fails clearly when the app is not running", async () => {
    const { fake, service } = setup();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    const pending = service.handle({ kind: "addItems", target: { tabGroupId: "tg-logs" }, items: [page(1)] });
    await settle();
    const request = fake.runtime.port.requests("addItems")[0]!;
    fake.runtime.port.receive({ type: "error", replyTo: request.id, code: "appNotRunning" });
    expect(await pending).toEqual({ ok: false, code: "appNotRunning", message: "Mirante Pages is not running." });
    expect(fake.local.data[QUEUE_KEY]).toBeUndefined();
  });

  it("passes on the first item the app made in a tab group, across chunks", async () => {
    const { fake, service } = await connected();
    const items = Array.from({ length: 501 }, (_, n) => page(n));
    const pending = service.handle({ kind: "addItems", target: { tabGroupId: "tg-logs" }, items });
    await settle();
    fake.runtime.port.answer("addItems", { tabGroupId: "tg-logs", itemIds: ["i-1", "i-2"], added: 500, skipped: 0 });
    await settle();
    fake.runtime.port.answer("addItems", { tabGroupId: "tg-logs", itemIds: ["i-3"], added: 1, skipped: 0 });
    expect(await pending).toEqual({
      ok: true,
      answer: { tabGroupId: "tg-logs", itemId: "i-1", added: 501, skipped: 0 },
    });

    // An older app names no items.
    const older = service.handle({ kind: "addItems", target: { tabGroupId: "tg-logs" }, items: [page(1)] });
    await settle();
    fake.runtime.port.answer("addItems", { tabGroupId: "tg-logs", added: 1, skipped: 0 });
    expect(await older).toEqual({ ok: true, answer: { tabGroupId: "tg-logs", added: 1, skipped: 0 } });
  });

  it("shows clear texts for noWorkspace and readOnly", async () => {
    const { fake, service } = await connected();
    for (const [code, text] of [
      ["noWorkspace", "No workspace is open in Mirante Pages."],
      ["readOnly", "The workspace open in Mirante Pages cannot be changed."],
      ["unknownTask", "The task is gone."],
    ]) {
      const pending = service.handle({
        kind: "addItems",
        target: { newTabGroup: { taskId: "t", name: "N", colour: "blue" } },
        items: [page(1)],
      });
      await settle();
      fake.runtime.port.receive({
        type: "error",
        replyTo: fake.runtime.port.requests("addItems").at(-1)!.id,
        code,
        message: code === "unknownTask" ? "The task is gone." : "x",
      });
      expect(await pending).toEqual({ ok: false, code, message: text });
    }
  });

  it("caches the tree in session storage, and clears it when the workspace changes", async () => {
    const { fake, service } = await connected();
    const pending = service.handle({ kind: "listDestinations" });
    await settle();
    fake.runtime.port.answer("listDestinations", { ...sampleDestinations() });
    expect(await pending).toEqual({ ok: true, destinations: sampleDestinations() });
    expect(fake.session.data[TREE_CACHE_KEY]).toEqual(sampleDestinations());

    fake.runtime.port.receive({ type: "workspaceChanged" });
    await settle();
    expect(fake.session.data[TREE_CACHE_KEY]).toBeUndefined();
  });

  it("reports the status with the waiting count, and tells open pages when it changes", async () => {
    const { fake, service } = setup();
    await service.sendToInbox([page(1)]);
    fake.runtime.port.receive({ type: "appStatus", running: false });
    await settle();
    expect(await service.handle({ kind: "status" })).toEqual({
      ok: true,
      status: { state: "appNotRunning", extensionVersion: "0.1.0", waiting: 1, reloads: false },
    });
    expect(fake.runtime.broadcasts.at(-1)).toMatchObject({ kind: "statusChanged", status: { state: "appNotRunning" } });
  });

  it("asks where pages are saved, 500 addresses per request", async () => {
    const { fake, service } = await connected();
    const urls = Array.from({ length: 501 }, (_, n) => page(n).url);
    const place = { tabGroupId: "tg-logs", name: "Logs", path: ["Work", "backend", "SW-1234"] };
    const pending = service.handle({ kind: "findPages", urls });
    await settle();
    fake.runtime.port.answer("findPages", { found: urls.slice(0, 500).map((_, n) => (n === 0 ? [place] : [])) });
    await settle();
    fake.runtime.port.answer("findPages", { found: [[{ inbox: true }]] });
    const response = await pending;
    const requests = fake.runtime.port.requests("findPages");
    expect(requests.map((request) => request.urls.length)).toEqual([500, 1]);
    expect(response.ok).toBe(true);
    if (!response.ok || !("found" in response)) return;
    expect(response.found).toHaveLength(501);
    expect(response.found[0]).toEqual([place]);
    expect(response.found[500]).toEqual([{ inbox: true }]);
  });

  it("refuses places it cannot read, and passes on an app that does not know findPages", async () => {
    const { fake, service } = await connected();
    const bad = service.handle({ kind: "findPages", urls: [page(1).url] });
    await settle();
    fake.runtime.port.answer("findPages", { found: [] });
    expect(await bad).toMatchObject({ ok: false, code: "badRequest" });

    const old = service.handle({ kind: "findPages", urls: [page(1).url] });
    await settle();
    const request = fake.runtime.port.requests("findPages").at(-1)!;
    fake.runtime.port.receive({ type: "error", replyTo: request.id, code: "unknownType", message: "Unknown." });
    expect(await old).toMatchObject({ ok: false, code: "unknownType" });
  });

  it("asks the app to show a tab group at an item, or the Inbox at an entry", async () => {
    const { fake, service } = await connected();
    const atItem = service.handle({ kind: "openInApp", target: { tabGroupId: "tg-logs", itemId: "it-1" } });
    await settle();
    expect(fake.runtime.port.requests("openInApp").at(-1)).toMatchObject({ tabGroupId: "tg-logs", itemId: "it-1" });
    fake.runtime.port.answer("openInApp");
    expect(await atItem).toEqual({ ok: true });

    const inbox = service.handle({ kind: "openInApp", target: { inbox: true, entryId: "en-1" } });
    await settle();
    expect(fake.runtime.port.requests("openInApp").at(-1)).toMatchObject({ inbox: true, entryId: "en-1" });
    fake.runtime.port.answer("openInApp");
    expect(await inbox).toEqual({ ok: true });
  });

  it("asks the host to start the app", async () => {
    const { fake, service } = setup();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    const pending = service.handle({ kind: "startApp" });
    await settle();
    fake.runtime.port.answer("startApp", { running: true });
    expect(await pending).toEqual({ ok: true, running: true });
  });

  it("opens the app's pages when it asks", async () => {
    const { fake } = await connected();
    const window = fake.browser.addWindow();
    fake.runtime.port.receive({ type: "openTabs", id: "app-1", urls: ["https://a.example/", "https://b.example/"] });
    await settle();
    expect(fake.runtime.port.sent.at(-1)).toEqual({ type: "openTabs", replyTo: "app-1", opened: 2 });
    expect(fake.browser.tabs.filter((tab) => tab.windowId === window.id)).toHaveLength(2);
  });
});

describe("Context menus and the shortcut", () => {
  it("makes the three menu entries", async () => {
    const { fake, service } = setup();
    service.installMenus();
    await settle();
    expect(fake.menus.map((menu) => [menu.id, menu.contexts])).toEqual([
      [MENU_PAGE, ["page"]],
      [MENU_LINK, ["link"]],
      [MENU_ACTION, ["action"]],
    ]);
    expect(new Set(fake.menus.map((menu) => menu.title))).toEqual(new Set(["Send to Mirante Pages Inbox"]));
  });

  it("sends a link's address, a page and the action's tab to the Inbox", async () => {
    const { fake, service } = setup();
    const tab = { url: "https://page.example/", title: "The page" } as chrome.tabs.Tab;
    await service.menuClicked({ menuItemId: MENU_LINK, linkUrl: "https://link.example/", editable: false }, tab);
    await service.menuClicked({ menuItemId: MENU_PAGE, pageUrl: tab.url, editable: false }, tab);
    await service.menuClicked({ menuItemId: MENU_ACTION, editable: false }, tab);
    expect(await service.menuClicked({ menuItemId: MENU_LINK, linkUrl: "mailto:a@b.c", editable: false }, tab)).toBeNull();
    const queued = fake.local.data[QUEUE_KEY] as { items: unknown[] }[];
    expect(queued.map((entry) => entry.items)).toEqual([
      [{ url: "https://link.example/", title: "" }],
      [{ url: "https://page.example/", title: "The page" }],
      [{ url: "https://page.example/", title: "The page" }],
    ]);
  });

  it("sends the current tab to the Inbox with the shortcut", async () => {
    const { fake, service } = setup();
    const window = fake.browser.addWindow();
    fake.browser.addTab(window.id, { url: "https://current.example/", title: "Current", active: true });
    await service.command("send-to-inbox");
    expect(await service.command("other")).toBeNull();
    expect((fake.local.data[QUEUE_KEY] as { items: unknown[] }[])[0]?.items).toEqual([
      { url: "https://current.example/", title: "Current" },
    ]);
  });
});
