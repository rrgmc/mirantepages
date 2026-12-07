import { afterEach, beforeEach, describe, expect, it, vi } from "vitest";
import { Connection, isHostMissingError, type ConnectionStatus } from "../src/lib/connection";
import { HOST_NAME, RequestError, type IncomingMessage } from "../src/lib/protocol";
import { createFakeChrome, settle } from "./fakeChrome";

function setup(onRequest?: (message: IncomingMessage) => Promise<Record<string, unknown>>) {
  const fake = createFakeChrome();
  const statuses: ConnectionStatus[] = [];
  const hellos: number[] = [];
  const events: IncomingMessage[] = [];
  const connection = new Connection({
    connectNative: (application) => fake.chrome.runtime.connectNative(application),
    lastErrorMessage: () => fake.runtime.lastError?.message,
    extensionVersion: "0.1.0",
    onStatus: (status) => statuses.push(status),
    onHello: () => hellos.push(1),
    onRequest,
    onEvent: (message) => events.push(message),
  });
  return { fake, connection, statuses, hellos, events };
}

async function rejection(promise: Promise<unknown>): Promise<RequestError> {
  try {
    await promise;
  } catch (error) {
    if (error instanceof RequestError) return error;
    throw error;
  }
  throw new Error("The promise did not fail");
}

beforeEach(() => {
  vi.useFakeTimers();
});

afterEach(() => {
  vi.useRealTimers();
});

describe("Connection", () => {
  it("connects to the host and says hello once the app runs", async () => {
    const { fake, connection, hellos } = setup();
    connection.start();
    expect(fake.runtime.ports).toHaveLength(1);
    expect(fake.runtime.port.name).toBe(HOST_NAME);
    expect(connection.status.state).toBe("connecting");
    expect(fake.runtime.port.sent).toEqual([]);

    fake.runtime.port.receive({ type: "appStatus", running: true });
    expect(fake.runtime.port.sent).toEqual([{ type: "hello", id: "ext-1", protocol: 1, extensionVersion: "0.1.0" }]);

    fake.runtime.port.answer("hello", { protocol: 1, appVersion: "0.2.0", workspace: { id: "w", name: "Work" } });
    await settle();
    expect(connection.status).toEqual({
      state: "connected",
      appProtocol: 1,
      appVersion: "0.2.0",
      workspace: { id: "w", name: "Work" },
    });
    expect(hellos).toHaveLength(1);
  });

  it("reports the app not running", async () => {
    const { fake, connection, statuses } = setup();
    connection.start();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    expect(connection.status.state).toBe("appNotRunning");
    expect(statuses.map((status) => status.state)).toEqual(["appNotRunning"]);
  });

  it("reports a protocol mismatch", async () => {
    const { fake, connection, hellos } = setup();
    connection.start();
    fake.runtime.port.helloApp(2, "9.0.0");
    await settle();
    expect(connection.status.state).toBe("mismatch");
    expect(connection.status.appProtocol).toBe(2);
    expect(hellos).toHaveLength(0);
  });

  it("reports a missing host when Chrome cannot find it", async () => {
    const { fake, connection } = setup();
    connection.start();
    fake.runtime.port.close("Specified native messaging host not found.");
    expect(connection.status.state).toBe("hostMissing");
    expect(isHostMissingError("Access to the specified native messaging host is forbidden.")).toBe(true);
    expect(isHostMissingError("Native host has exited.")).toBe(false);
    expect(isHostMissingError("Native host has exited.", true)).toBe(true);
    expect(isHostMissingError("Failed to start native messaging host.", true)).toBe(true);
    expect(isHostMissingError("Failed to start native messaging host.", false)).toBe(false);
  });

  it("reports a missing host when the host closes before its first message", async () => {
    const { fake, connection } = setup();
    connection.start();
    fake.runtime.port.close("Failed to start native messaging host.");
    expect(connection.status.state).toBe("hostMissing");
    await vi.advanceTimersByTimeAsync(2_000);
    fake.runtime.port.close("Native host has exited.");
    expect(connection.status.state).toBe("hostMissing");
  });

  it("reports the app not running when the host exits after it spoke", async () => {
    const { fake, connection } = setup();
    connection.start();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    fake.runtime.port.close("Native host has exited.");
    expect(connection.status.state).toBe("appNotRunning");
  });

  it("connects at once on reconnectNow, and starts the back-off again", async () => {
    const { fake, connection } = setup();
    connection.start();
    for (const delay of [2_000, 4_000, 8_000, 16_000]) {
      fake.runtime.port.close("Specified native messaging host not found.");
      await vi.advanceTimersByTimeAsync(delay);
    }
    fake.runtime.port.close("Specified native messaging host not found.");
    expect(connection.nextReconnectDelay).toBe(30_000);
    expect(fake.runtime.ports).toHaveLength(5);

    connection.reconnectNow();
    expect(fake.runtime.ports).toHaveLength(6);
    expect(connection.status.state).toBe("connecting");
    connection.reconnectNow(); // a port is open: nothing more
    expect(fake.runtime.ports).toHaveLength(6);

    // The old timer is gone, and the next delay is the first again.
    fake.runtime.port.close("Specified native messaging host not found.");
    expect(connection.nextReconnectDelay).toBe(4_000);
    await vi.advanceTimersByTimeAsync(2_000);
    expect(fake.runtime.ports).toHaveLength(7);
    await vi.advanceTimersByTimeAsync(30_000);
    expect(fake.runtime.ports).toHaveLength(7);
  });

  it("numbers requests ext-<n> and matches answers by replyTo", async () => {
    const { fake, connection } = setup();
    connection.start();
    const first = connection.request("listDestinations");
    const second = connection.request("addItems", { target: { inbox: true }, items: [] });
    const port = fake.runtime.port;
    expect(port.sent.map((message) => message.id)).toEqual(["ext-1", "ext-2"]);
    expect(port.sent[1]).toEqual({ type: "addItems", id: "ext-2", target: { inbox: true }, items: [] });

    port.receive({ type: "addItems", replyTo: "ext-2", added: 0, skipped: 0 });
    port.receive({ type: "listDestinations", replyTo: "ext-1", groups: [], recent: [] });
    port.receive({ type: "listDestinations", replyTo: "ext-99" }); // unknown: dropped
    await expect(first).resolves.toMatchObject({ replyTo: "ext-1", groups: [] });
    await expect(second).resolves.toMatchObject({ replyTo: "ext-2", added: 0 });
  });

  it("fails a request with the code and message of an error answer", async () => {
    const { fake, connection } = setup();
    connection.start();
    const request = connection.request("addItems", {});
    fake.runtime.port.receive({ type: "error", replyTo: "ext-1", code: "noWorkspace", message: "No workspace is open." });
    const error = await rejection(request);
    expect(error.code).toBe("noWorkspace");
    expect(error.message).toBe("No workspace is open.");
  });

  it("fails a request with no answer after 15 seconds", async () => {
    const { connection } = setup();
    connection.start();
    let failed: RequestError | undefined;
    connection.request("listDestinations").catch((error: RequestError) => {
      failed = error;
    });
    await vi.advanceTimersByTimeAsync(14_999);
    expect(failed).toBeUndefined();
    await vi.advanceTimersByTimeAsync(1);
    expect(failed?.code).toBe("timeout");
  });

  it("gives a request its own time limit when asked", async () => {
    const { connection } = setup();
    connection.start();
    let failed: RequestError | undefined;
    connection.request("startApp", {}, 25_000).catch((error: RequestError) => {
      failed = error;
    });
    await vi.advanceTimersByTimeAsync(24_999);
    expect(failed).toBeUndefined();
    await vi.advanceTimersByTimeAsync(1);
    expect(failed?.code).toBe("timeout");
  });

  it("fails a request at once without a port", async () => {
    const { fake, connection } = setup();
    fake.runtime.connectError = "boom";
    connection.start();
    expect((await rejection(connection.request("hello"))).code).toBe("disconnected");
  });

  it("fails pending requests when the port closes, and reconnects with back-off", async () => {
    const { fake, connection } = setup();
    connection.start();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    const pending = connection.request("listDestinations");
    fake.runtime.port.close("Native host has exited.");
    expect((await rejection(pending)).code).toBe("disconnected");
    expect(connection.status.state).toBe("appNotRunning");

    const delays = [2_000, 4_000, 8_000, 16_000, 30_000, 30_000];
    for (const [attempt, delay] of delays.entries()) {
      expect(fake.runtime.ports).toHaveLength(attempt + 1);
      await vi.advanceTimersByTimeAsync(delay - 1);
      expect(fake.runtime.ports).toHaveLength(attempt + 1);
      await vi.advanceTimersByTimeAsync(1);
      expect(fake.runtime.ports).toHaveLength(attempt + 2);
      fake.runtime.port.close("Native host has exited.");
    }
  });

  it("starts the back-off again after a successful hello", async () => {
    const { fake, connection } = setup();
    connection.start();
    fake.runtime.port.close();
    await vi.advanceTimersByTimeAsync(2_000);
    fake.runtime.port.close();
    expect(connection.nextReconnectDelay).toBe(8_000);
    await vi.advanceTimersByTimeAsync(4_000);
    fake.runtime.port.helloApp();
    await settle();
    expect(connection.status.state).toBe("connected");
    expect(connection.nextReconnectDelay).toBe(2_000);
    fake.runtime.port.close();
    await vi.advanceTimersByTimeAsync(2_000);
    expect(fake.runtime.ports).toHaveLength(4);
  });

  it("fails requests to the app, but not startApp, when the app goes away", async () => {
    const { fake, connection } = setup();
    connection.start();
    fake.runtime.port.helloApp();
    await settle();
    const list = connection.request("listDestinations");
    const start = connection.request("startApp");
    fake.runtime.port.receive({ type: "appStatus", running: false });
    expect((await rejection(list)).code).toBe("appNotRunning");
    expect(connection.status.state).toBe("appNotRunning");
    fake.runtime.port.answer("startApp", { running: true });
    await expect(start).resolves.toMatchObject({ running: true });
  });

  it("says hello again when the app comes back", async () => {
    const { fake, connection, hellos } = setup();
    connection.start();
    fake.runtime.port.helloApp();
    await settle();
    fake.runtime.port.receive({ type: "appStatus", running: false });
    fake.runtime.port.helloApp();
    await settle();
    expect(fake.runtime.port.requests("hello")).toHaveLength(2);
    expect(hellos).toHaveLength(2);
    expect(connection.status.state).toBe("connected");
  });

  it("answers the app's requests, and passes on its events", async () => {
    const { fake, connection, events } = setup(async (message) => {
      if (message.type === "openTabs") return { opened: 2 };
      throw new RequestError("unknownType", "Unknown.");
    });
    connection.start();
    const port = fake.runtime.port;
    port.receive({ type: "openTabs", id: "app-1", urls: [] });
    port.receive({ type: "somethingElse", id: "app-2" });
    port.receive({ type: "workspaceChanged" });
    await settle();
    expect(port.sent).toEqual([
      { type: "openTabs", replyTo: "app-1", opened: 2 },
      { type: "error", replyTo: "app-2", code: "unknownType", message: "Unknown." },
    ]);
    expect(events).toEqual([{ type: "workspaceChanged" }]);
  });
});
