// Large sends, why sends wait, startApp's time limit and connecting on a
// status request.

import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { chunkItems } from "../src/lib/protocol";
import { QUEUE_KEY } from "../src/lib/queue";
import { Service } from "../src/lib/service";
import { sentMessage } from "../src/lib/statusText";
import { createFakeChrome, settle } from "./fakeChrome";

type Fake = ReturnType<typeof createFakeChrome>;

const page = (n: number) => ({ url: `https://example.com/${n}`, title: `Page ${n}` });
const pagesFrom = (start: number, count: number) => Array.from({ length: count }, (_, i) => page(start + i));

function setup(fake: Fake = createFakeChrome()) {
  const service = new Service(fake.chrome);
  service.start();
  return { fake, service };
}

async function connected() {
  const context = setup();
  context.fake.runtime.port.helloApp();
  await settle();
  return context;
}

/** Answers each addItems request as it comes, as the app would. */
async function answerAddItems(fake: Fake, fields: (request: Record<string, any>) => object): Promise<void> {
  const answered = new Set<string>();
  for (let round = 0; round < 20; round++) {
    await settle();
    const open = fake.runtime.port.requests("addItems").filter((request) => !answered.has(request.id));
    if (open.length === 0) return;
    for (const request of open) {
      answered.add(request.id);
      fake.runtime.port.receive({ type: "addItems", replyTo: request.id, ...fields(request) });
    }
  }
}

const inboxAnswer = (request: Record<string, any>) => ({ inbox: true, added: request.items.length, skipped: 0 });

beforeEach(() => {
  vi.useFakeTimers();
});

afterEach(() => {
  vi.useRealTimers();
});

describe("sends of more than 500 pages", () => {
  it("chunks items by 500, in order", () => {
    expect(chunkItems([])).toEqual([[]]);
    expect(chunkItems(pagesFrom(0, 500)).map((chunk) => chunk.length)).toEqual([500]);
    expect(chunkItems(pagesFrom(0, 1_001)).map((chunk) => chunk.length)).toEqual([500, 500, 1]);
  });

  it("splits an Inbox send into requests of at most 500, in order, and counts them all", async () => {
    const { fake, service } = await connected();
    const pending = service.sendToInbox(pagesFrom(0, 1_100), "Big");
    await answerAddItems(fake, inboxAnswer);
    expect(await pending).toEqual({ ok: true, answer: { inbox: true, added: 1_100, skipped: 0 } });
    const requests = fake.runtime.port.requests("addItems");
    expect(requests.map((request) => request.items.length)).toEqual([500, 500, 100]);
    expect(requests.map((request) => request.items[0].url)).toEqual([
      "https://example.com/0",
      "https://example.com/500",
      "https://example.com/1000",
    ]);
    expect(requests.every((request) => request.target.suggestedName === "Big")).toBe(true);
  });

  it("queues each part of a large Inbox send as its own entry, and sends them in order", async () => {
    const { fake, service } = setup();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    const response = await service.sendToInbox(pagesFrom(0, 600));
    expect(response).toMatchObject({ ok: true, queued: true, queuedPages: 600, waiting: 600 });
    const queue = fake.local.data[QUEUE_KEY] as { items: unknown[] }[];
    expect(queue.map((entry) => entry.items.length)).toEqual([500, 100]);
    expect(fake.badge.text).toBe("600");

    fake.runtime.port.helloApp();
    await answerAddItems(fake, inboxAnswer);
    expect(fake.runtime.port.requests("addItems").map((request) => request.items.length)).toEqual([500, 100]);
    expect(fake.badge.text).toBe("");
  });

  it("queues the parts left when the app goes away halfway, and counts what was sent", async () => {
    const { fake, service } = await connected();
    const pending = service.sendToInbox(pagesFrom(0, 1_200));
    await settle();
    fake.runtime.port.answer("addItems", { inbox: true, added: 500, skipped: 0 });
    await settle();
    fake.runtime.port.receive({ type: "error", replyTo: fake.runtime.port.requests("addItems")[1]!.id, code: "appNotRunning" });
    const response = await pending;
    expect(response).toMatchObject({
      ok: true,
      answer: { inbox: true, added: 500, skipped: 0 },
      queued: true,
      queuedPages: 700,
      waitReason: "appNotRunning",
    });
    expect((fake.local.data[QUEUE_KEY] as { items: unknown[] }[]).map((entry) => entry.items.length)).toEqual([
      500, 200,
    ]);
    expect(sentMessage(response as Parameters<typeof sentMessage>[0], "the Inbox", 1_200, 0)).toBe(
      "Sent 500 pages to the Inbox; 700 pages will go to the Inbox when Mirante Pages runs.",
    );
  });

  it("splits a waiting entry of more than 500 pages, stored before, when it sends it", async () => {
    const fake = createFakeChrome();
    fake.local.data[QUEUE_KEY] = [{ key: "old", items: pagesFrom(0, 700) }];
    setup(fake);
    fake.runtime.port.helloApp();
    await answerAddItems(fake, inboxAnswer);
    expect(fake.runtime.port.requests("addItems").map((request) => request.items.length)).toEqual([500, 200]);
    expect(fake.local.data[QUEUE_KEY]).toEqual([]);
  });

  it("sends every part to the same tab group", async () => {
    const { fake, service } = await connected();
    const pending = service.handle({ kind: "addItems", target: { tabGroupId: "tg-logs" }, items: pagesFrom(0, 600) });
    await answerAddItems(fake, (request) => ({ tabGroupId: "tg-logs", added: request.items.length - 1, skipped: 1 }));
    expect(await pending).toEqual({ ok: true, answer: { tabGroupId: "tg-logs", added: 598, skipped: 2 } });
    expect(fake.runtime.port.requests("addItems").map((request) => [request.target, request.items.length])).toEqual([
      [{ tabGroupId: "tg-logs" }, 500],
      [{ tabGroupId: "tg-logs" }, 100],
    ]);
  });

  it("makes a new tab group with the first part, and sends the rest to the id it gives", async () => {
    const { fake, service } = await connected();
    const target = { newTabGroup: { taskId: "t-trip", name: "Big", colour: "blue" } };
    const pending = service.handle({ kind: "addItems", target, items: pagesFrom(0, 1_001) });
    await answerAddItems(fake, (request) => ({ tabGroupId: "tg-new", added: request.items.length, skipped: 0 }));
    expect(await pending).toEqual({ ok: true, answer: { tabGroupId: "tg-new", added: 1_001, skipped: 0 } });
    expect(fake.runtime.port.requests("addItems").map((request) => [request.target, request.items.length])).toEqual([
      [target, 500],
      [{ tabGroupId: "tg-new" }, 500],
      [{ tabGroupId: "tg-new" }, 1],
    ]);
  });

  it("still makes a new tab group with no pages", async () => {
    const { fake, service } = await connected();
    const target = { newTabGroup: { taskId: "t-trip", name: "Empty", colour: "blue" } };
    const pending = service.handle({ kind: "addItems", target, items: [] });
    await answerAddItems(fake, () => ({ tabGroupId: "tg-new", added: 0, skipped: 0 }));
    expect(await pending).toMatchObject({ ok: true, answer: { tabGroupId: "tg-new", added: 0 } });
    expect(fake.runtime.port.requests("addItems")).toHaveLength(1);
  });
});

describe("why sends wait", () => {
  for (const code of ["noWorkspace", "readOnly"] as const) {
    it(`says the queue waits for ${code} while the app runs`, async () => {
      const { fake, service } = setup();
      await service.sendToInbox([page(1)]);
      fake.runtime.port.helloApp();
      await settle();
      fake.runtime.port.receive({ type: "error", replyTo: fake.runtime.port.requests("addItems")[0]!.id, code });
      await settle();

      const pending = service.sendToInbox([page(2)]);
      await settle();
      const retry = fake.runtime.port.requests("addItems")[1]!;
      expect(retry.items).toEqual([page(1)]);
      fake.runtime.port.receive({ type: "error", replyTo: retry.id, code });
      const response = await pending;
      expect(response).toMatchObject({ ok: true, queued: true, queuedPages: 1, waitReason: code, waiting: 2 });
      expect(sentMessage(response as Parameters<typeof sentMessage>[0], "the Inbox", 1, 0)).toBe(
        code === "noWorkspace"
          ? "1 page will go to the Inbox when a workspace is open in Mirante Pages."
          : "1 page will go to the Inbox when the workspace open in Mirante Pages can be changed.",
      );
    });
  }
});

describe("starting the app and asking for the status", () => {
  it("waits 25 seconds for startApp", async () => {
    const { fake, service } = setup();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    let response: unknown;
    void service.handle({ kind: "startApp" }).then((value) => (response = value));
    await vi.advanceTimersByTimeAsync(20_000);
    expect(response).toBeUndefined();
    await vi.advanceTimersByTimeAsync(5_000);
    expect(response).toMatchObject({ ok: false, code: "timeout" });
  });

  it("connects at once when a page asks for the status and no port is open", async () => {
    const { fake, service } = setup();
    fake.runtime.port.close("Specified native messaging host not found.");
    await vi.advanceTimersByTimeAsync(2_000);
    fake.runtime.port.close("Specified native messaging host not found.");
    expect(fake.runtime.ports).toHaveLength(2);

    const response = await service.handle({ kind: "status" });
    expect(fake.runtime.ports).toHaveLength(3);
    expect(response).toMatchObject({ ok: true, status: { state: "connecting" } });

    // With a port open, asking again does not connect again.
    await service.handle({ kind: "status" });
    expect(fake.runtime.ports).toHaveLength(3);
  });
});
