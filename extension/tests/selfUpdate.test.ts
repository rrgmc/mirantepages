import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { QUEUE_KEY } from "../src/lib/queue";
import { RELOADED_FOR_KEY, RELOAD_FIRST_MS, RELOAD_RETRY_MS } from "../src/lib/selfUpdate";
import { Service } from "../src/lib/service";
import { createFakeChrome, settle } from "./fakeChrome";

type Fake = ReturnType<typeof createFakeChrome>;

/** Starts the service worker, as Chrome does again after each reload; the storage stays. */
function start(fake: Fake): Service {
  const service = new Service(fake.chrome);
  service.start();
  return service;
}

/** Lets the extension look whether it is quiet. */
async function nextLook(): Promise<void> {
  await vi.advanceTimersByTimeAsync(RELOAD_RETRY_MS);
  await settle();
}

const page = (n: number) => ({ url: `https://example.com/${n}`, title: `Page ${n}` });

// The extension's own version is 0.1.0.
let fake: Fake;
let service: Service;

beforeEach(() => {
  vi.useFakeTimers();
  fake = createFakeChrome();
  service = start(fake);
});

afterEach(() => {
  vi.useRealTimers();
});

describe("The extension's reload after an update of the app", () => {
  it("does not reload for an app of the same version, or one that does not say its version", async () => {
    fake.runtime.port.helloApp(1, "0.1.0");
    await nextLook();
    fake.runtime.port.helloApp(1, "");
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);
    expect(fake.local.data).not.toHaveProperty(RELOADED_FOR_KEY);
  });

  it("reloads once for each version of the app", async () => {
    fake.runtime.port.helloApp(1, "0.2.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
    expect(fake.local.data[RELOADED_FOR_KEY]).toBe("0.2.0");

    // Chrome read the same old version again, from another folder.
    service = start(fake);
    fake.runtime.port.helloApp(1, "0.2.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
    expect((await service.status()).reloads).toBe(false);

    fake.runtime.port.helloApp(1, "0.3.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(2);
  });

  it("forgets the version once both match, so a later difference reloads again", async () => {
    fake.local.data[RELOADED_FOR_KEY] = "0.1.0";
    fake.runtime.port.helloApp(1, "0.1.0");
    await settle();
    expect(fake.local.data).not.toHaveProperty(RELOADED_FOR_KEY);
  });

  it("reloads for an app with another protocol", async () => {
    fake.runtime.port.helloApp(2, "0.2.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
  });

  it("does not reload when it cannot store the version", async () => {
    vi.spyOn(fake.local, "set").mockRejectedValue(new Error("Full"));
    fake.runtime.port.helloApp(1, "0.2.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);
    expect((await service.status()).reloads).toBe(false);
  });

  it("sends the waiting queue first", async () => {
    await service.sendToInbox([page(1)]);
    fake.runtime.port.helloApp(1, "0.2.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);

    fake.runtime.port.answer("addItems", { inbox: true, added: 1, skipped: 0 });
    await nextLook();
    expect(fake.local.data[QUEUE_KEY]).toEqual([]);
    expect(fake.runtime.reloads).toBe(1);
  });

  it("keeps a queue the app cannot take now", async () => {
    await service.sendToInbox([page(1)]);
    fake.runtime.port.helloApp(1, "0.2.0");
    await settle();
    const request = fake.runtime.port.requests("addItems").at(-1)!;
    fake.runtime.port.receive({ type: "error", code: "noWorkspace", replyTo: request.id });
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
    expect(fake.local.data[QUEUE_KEY]).toHaveLength(1);
  });

  it("waits for a send that began while it waited, and for all its requests", async () => {
    fake.runtime.contexts = [{ contextType: "POPUP" }];
    fake.runtime.port.helloApp(1, "0.2.0");
    await settle();
    const items = Array.from({ length: 501 }, (_, n) => page(n));
    const sent = service.handle({ kind: "addItems", target: { tabGroupId: "tg1" }, items });
    fake.runtime.contexts = [];
    await nextLook();
    fake.runtime.port.answer("addItems", { tabGroupId: "tg1", added: 500, skipped: 0 });
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);

    fake.runtime.port.answer("addItems", { tabGroupId: "tg1", added: 1, skipped: 0 });
    expect(await sent).toMatchObject({ ok: true, answer: { added: 501 } });
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
  });

  it("does not reload when a send begins at the last moment", async () => {
    const set = fake.local.set.bind(fake.local);
    let sent: Promise<unknown> | undefined;
    vi.spyOn(fake.local, "set").mockImplementation(async (items) => {
      await set(items);
      if (RELOADED_FOR_KEY in items) sent ??= service.sendToInbox([page(1)]);
    });
    fake.runtime.port.helloApp(1, "0.2.0");
    await vi.advanceTimersByTimeAsync(RELOAD_FIRST_MS);
    await settle();
    expect(sent).toBeDefined();
    expect(fake.runtime.reloads).toBe(0);
    expect(fake.local.data).not.toHaveProperty(RELOADED_FOR_KEY);

    fake.runtime.port.answer("addItems", { inbox: true, added: 1, skipped: 0 });
    await sent;
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
  });

  it.each(["POPUP", "TAB"])("waits while an extension page is open (%s), and says so", async (contextType) => {
    fake.runtime.contexts = [{ contextType }, { contextType: "BACKGROUND" }];
    fake.runtime.port.helloApp(1, "0.2.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);
    expect(fake.local.data).not.toHaveProperty(RELOADED_FOR_KEY);
    expect(fake.runtime.broadcasts.at(-1)).toMatchObject({ status: { state: "connected", reloads: true } });

    fake.runtime.contexts = [{ contextType: "BACKGROUND" }];
    await nextLook();
    expect(fake.runtime.reloads).toBe(1);
  });

  it("gives up waiting when the app goes away, and decides again at its next hello", async () => {
    fake.runtime.contexts = [{ contextType: "POPUP" }];
    fake.runtime.port.helloApp(1, "0.2.0");
    await settle();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    fake.runtime.contexts = [];
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);
    expect((await service.status()).reloads).toBe(false);

    fake.runtime.port.helloApp(1, "0.1.0");
    await nextLook();
    expect(fake.runtime.reloads).toBe(0);
  });
});
