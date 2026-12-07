import { describe, expect, it } from "vitest";
import { openTabs, parseOpenTabs } from "../src/lib/openTabs";
import { RequestError } from "../src/lib/protocol";
import { createFakeChrome } from "./fakeChrome";

describe("openTabs", () => {
  it("opens the pages in order in the last focused normal window, first one active, without a group", async () => {
    const fake = createFakeChrome();
    const first = fake.browser.addWindow();
    const second = fake.browser.addWindow();
    fake.browser.addWindow("popup"); // not a normal window: never last focused
    fake.browser.addTab(second.id, { url: "https://old.example/", active: true });
    fake.browser.lastFocusedId = second.id;

    const opened = await openTabs(fake.chrome, { urls: ["https://a.example/", "https://b.example/"] });
    expect(opened).toBe(2);
    const tabs = fake.browser.tabs.filter((tab) => tab.windowId === second.id);
    expect(tabs.map((tab) => tab.url)).toEqual(["https://old.example/", "https://a.example/", "https://b.example/"]);
    expect(tabs.map((tab) => tab.active)).toEqual([false, true, false]);
    expect(tabs.every((tab) => tab.groupId === -1)).toBe(true);
    expect(fake.browser.groups).toEqual([]);
    expect(fake.browser.windows.find((window) => window.id === second.id)?.focused).toBe(true);
    expect(fake.browser.tabs.filter((tab) => tab.windowId === first.id)).toEqual([]);
  });

  it("groups the new tabs with the group's name and colour", async () => {
    const fake = createFakeChrome();
    const window = fake.browser.addWindow();
    fake.browser.addTab(window.id, { url: "https://old.example/" });

    const opened = await openTabs(fake.chrome, {
      urls: ["https://a.example/", "chrome://settings", "https://b.example/"],
      group: { name: "Review MR 13500", colour: "purple" },
    });
    expect(opened).toBe(2);
    expect(fake.browser.groups).toHaveLength(1);
    const group = fake.browser.groups[0]!;
    expect(group).toMatchObject({ windowId: window.id, title: "Review MR 13500", color: "purple" });
    const grouped = fake.browser.tabs.filter((tab) => tab.groupId === group.id);
    expect(grouped.map((tab) => tab.url)).toEqual(["https://a.example/", "https://b.example/"]);
  });

  it("opens a new window when there is no normal window", async () => {
    const fake = createFakeChrome();
    const opened = await openTabs(fake.chrome, {
      urls: ["https://a.example/", "https://b.example/"],
      group: { name: "G", colour: "mauve" },
    });
    expect(opened).toBe(2);
    expect(fake.browser.windows).toHaveLength(1);
    expect(fake.browser.windows[0]?.focused).toBe(true);
    expect(fake.browser.tabs.map((tab) => [tab.url, tab.active])).toEqual([
      ["https://a.example/", true],
      ["https://b.example/", false],
    ]);
    expect(fake.browser.groups[0]).toMatchObject({ title: "G", color: "grey" });
  });

  it("opens nothing for no sendable address", async () => {
    const fake = createFakeChrome();
    fake.browser.addWindow();
    expect(await openTabs(fake.chrome, { urls: ["javascript:alert(1)"] })).toBe(0);
    expect(fake.browser.tabs).toEqual([]);
  });

  it("reads the request's fields", () => {
    expect(parseOpenTabs({ type: "openTabs", id: "app-1", urls: ["https://a/"] })).toEqual({ urls: ["https://a/"] });
    expect(
      parseOpenTabs({ type: "openTabs", id: "app-1", urls: [], group: { name: "N", colour: "red" } }),
    ).toEqual({ urls: [], group: { name: "N", colour: "red" } });
    expect(() => parseOpenTabs({ type: "openTabs", id: "app-1", urls: "x" })).toThrow(RequestError);
    expect(() => parseOpenTabs({ type: "openTabs", id: "app-1", urls: [1] })).toThrow(RequestError);
  });
});
