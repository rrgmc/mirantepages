import { describe, expect, it } from "vitest";
import { buildChoices, findSendChoices, toItems } from "../src/lib/choose";
import { isSendable } from "../src/lib/protocol";
import { createFakeChrome } from "./fakeChrome";

describe("toItems", () => {
  it("keeps http and https addresses and skips the others", () => {
    const result = toItems([
      { url: "https://example.com/a", title: "A" },
      { url: "chrome://extensions", title: "Extensions" },
      { url: "http://example.com/b", title: "" },
      { url: "about:blank" },
      { url: "file:///etc/hosts" },
      { url: "chrome-extension://abc/popup.html" },
      { url: "not a url" },
      {},
    ]);
    expect(result.items).toEqual([
      { url: "https://example.com/a", title: "A" },
      { url: "http://example.com/b", title: "http://example.com/b" },
    ]);
    expect(result.skipped).toBe(6);
  });

  it("uses the pending address of a tab that is still loading", () => {
    expect(toItems([{ pendingUrl: "https://example.com/", title: "Loading" }]).items).toEqual([
      { url: "https://example.com/", title: "Loading" },
    ]);
  });

  it("isSendable accepts only http and https", () => {
    expect(isSendable("https://a.b")).toBe(true);
    expect(isSendable("HTTP://A.B/")).toBe(true);
    expect(isSendable("ftp://a.b")).toBe(false);
    expect(isSendable("javascript:alert(1)")).toBe(false);
    expect(isSendable(undefined)).toBe(false);
  });
});

describe("buildChoices", () => {
  const active = { url: "https://example.com/1", title: "One", index: 1 };

  it("offers only this tab when nothing else applies", () => {
    const result = buildChoices(active, [active]);
    expect(result.defaultKind).toBe("tab");
    expect(result.choices.map((choice) => choice.kind)).toEqual(["tab"]);
    expect(result.choices[0]?.label).toBe("This tab");
    expect(result.choices[0]?.items).toEqual([{ url: "https://example.com/1", title: "One" }]);
  });

  it("offers the selected tabs, in tab order, as the default when several are selected", () => {
    const highlighted = [
      { url: "https://example.com/3", title: "Three", index: 3 },
      active,
      { url: "chrome://newtab", title: "New Tab", index: 2 },
    ];
    const result = buildChoices(active, highlighted);
    expect(result.defaultKind).toBe("selected");
    const selected = result.choices.find((choice) => choice.kind === "selected");
    expect(selected?.label).toBe("3 selected tabs");
    expect(selected?.items.map((item) => item.title)).toEqual(["One", "Three"]);
    expect(selected?.skipped).toBe(1);
  });

  it("offers the tab group, with its name and colour, as the default when the tab is in one", () => {
    const group = {
      title: "MR review",
      color: "purple",
      tabs: [
        { url: "https://example.com/b", title: "B", index: 5 },
        { url: "https://example.com/a", title: "A", index: 4 },
      ],
    };
    const result = buildChoices(active, [active, { url: "https://x.y", index: 9 }], group);
    expect(result.defaultKind).toBe("group");
    expect(result.choices.map((choice) => choice.kind)).toEqual(["tab", "selected", "group"]);
    const choice = result.choices.find((candidate) => candidate.kind === "group");
    expect(choice?.label).toBe('Tab group "MR review" (2 tabs)');
    expect(choice?.group).toEqual({ name: "MR review", colour: "purple" });
    expect(choice?.items.map((item) => item.title)).toEqual(["A", "B"]);
  });

  it("names an unnamed group without quotes, and turns an unknown colour grey", () => {
    const result = buildChoices(active, [active], { color: "mauve", tabs: [active] });
    const choice = result.choices.find((candidate) => candidate.kind === "group");
    expect(choice?.label).toBe("Tab group (1 tab)");
    expect(choice?.group).toEqual({ name: "", colour: "grey" });
  });
});

describe("findSendChoices", () => {
  it("reads the current window's active tab, selection and group", async () => {
    const fake = createFakeChrome();
    const window = fake.browser.addWindow();
    const other = fake.browser.addWindow();
    fake.browser.currentId = window.id;
    const a = fake.browser.addTab(window.id, { url: "https://a.example/", title: "A", highlighted: true });
    const b = fake.browser.addTab(window.id, {
      url: "https://b.example/",
      title: "B",
      active: true,
      highlighted: true,
    });
    fake.browser.addTab(window.id, { url: "https://c.example/", title: "C" });
    fake.browser.addTab(other.id, { url: "https://d.example/", title: "D", active: true, highlighted: true });
    fake.browser.addGroup(window.id, "Docs", "cyan", [a, b]);

    const result = await findSendChoices(fake.chrome);
    expect(result?.defaultKind).toBe("group");
    expect(result?.choices.find((choice) => choice.kind === "tab")?.items).toEqual([
      { url: "https://b.example/", title: "B" },
    ]);
    expect(result?.choices.find((choice) => choice.kind === "selected")?.items.map((item) => item.title)).toEqual([
      "A",
      "B",
    ]);
    const group = result?.choices.find((choice) => choice.kind === "group");
    expect(group?.label).toBe('Tab group "Docs" (2 tabs)');
    expect(group?.group).toEqual({ name: "Docs", colour: "cyan" });
  });

  it("gives null without an active tab", async () => {
    const fake = createFakeChrome();
    fake.browser.addWindow();
    expect(await findSendChoices(fake.chrome)).toBeNull();
  });
});
