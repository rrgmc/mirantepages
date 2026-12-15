import { describe, expect, it } from "vitest";
import type { Place } from "../src/lib/protocol";
import { heldCount, heldText, isPlaceLists, savedNote, savedPlaces, showTarget } from "../src/lib/saved";

const review: Place = { tabGroupId: "tg-review", name: "Review MR 13500", path: ["Work", "backend", "SW-1234"] };
const logs: Place = { tabGroupId: "tg-logs", name: "Logs", path: ["Work", "backend", "SW-1234"] };
const hotels: Place = { tabGroupId: "tg-hotels", name: "Hotels", path: ["Personal", "home", "Trip"] };
const inbox: Place = { inbox: true };

const page = (n: number) => ({ url: `https://example.com/${n}`, title: `Page ${n}` });
const saved = (entries: [number, Place[]][]) => new Map(entries.map(([n, places]) => [page(n).url, places]));

describe("pages already saved", () => {
  it("reads findPages' answer only when it has one list of places per address", () => {
    expect(isPlaceLists([[review, inbox], []], 2)).toBe(true);
    expect(isPlaceLists([[review]], 2)).toBe(false);
    expect(isPlaceLists("x", 0)).toBe(false);
    expect(isPlaceLists([[{ tabGroupId: "tg", name: "N" }]], 1)).toBe(false);
    expect(isPlaceLists([[{ inbox: false }]], 1)).toBe(false);
    // The ids of a newer app, and their wrong types.
    expect(isPlaceLists([[{ ...review, itemId: "it-1" }, { inbox: true, entryId: "en-1" }]], 1)).toBe(true);
    expect(isPlaceLists([[{ ...review, itemId: 1 }]], 1)).toBe(false);
    expect(isPlaceLists([[{ inbox: true, entryId: 1 }]], 1)).toBe(false);
  });

  it("shows the first place of the first saved page, at its item or entry", () => {
    expect(showTarget([page(1)], new Map())).toBeNull();
    expect(showTarget([page(1), page(2)], saved([[2, [{ ...logs, itemId: "it-2" }, review]]]))).toEqual({
      tabGroupId: "tg-logs",
      itemId: "it-2",
    });
    // An app that names no ids: the tab group, or the Inbox, alone.
    expect(showTarget([page(1)], saved([[1, [review]]]))).toEqual({ tabGroupId: "tg-review" });
    expect(showTarget([page(1)], saved([[1, [inbox]]]))).toEqual({ inbox: true });
    expect(showTarget([page(1)], saved([[1, [{ inbox: true, entryId: "en-1" }]]]))).toEqual({
      inbox: true,
      entryId: "en-1",
    });
  });

  it("keeps only the addresses that are saved", () => {
    const urls = [page(1).url, page(2).url];
    expect(savedPlaces(urls, [[], [inbox]])).toEqual(new Map([[page(2).url, [inbox]]]));
  });

  it("says where one page is", () => {
    expect(savedNote([page(1)], new Map())).toBeNull();
    expect(savedNote([page(1)], saved([[1, [review]]]))).toBe("Already in Review MR 13500 (Work › backend › SW-1234).");
    expect(savedNote([page(1)], saved([[1, [inbox]]]))).toBe("Already in the Inbox.");
    expect(savedNote([page(1)], saved([[1, [review, inbox]]]))).toBe(
      "Already in Review MR 13500 (Work › backend › SW-1234) and 1 other place.",
    );
    expect(savedNote([page(1)], saved([[1, [review, logs, inbox]]]))).toBe(
      "Already in Review MR 13500 (Work › backend › SW-1234) and 2 other places.",
    );
  });

  it("counts several pages, each address once, and names where they are", () => {
    const items = [page(1), page(2), page(3), page(1)];
    expect(savedNote(items, saved([[2, [logs]]]))).toBe("1 of 3 pages are already saved, in Logs.");
    expect(savedNote(items, saved([[1, [logs]], [2, [logs, inbox]]]))).toBe(
      "2 of 3 pages are already saved, in Logs and the Inbox.",
    );
    expect(savedNote(items, saved([[1, [logs]], [2, [hotels]], [3, [review]]]))).toBe(
      "All 3 pages are already saved, in Logs and 2 other places.",
    );
  });

  it("marks the tab groups that hold some or all of the pages", () => {
    const items = [page(1), page(2)];
    const places = saved([[1, [logs, inbox]], [2, [logs, review]]]);
    expect(heldCount(items, places, "tg-logs")).toBe(2);
    expect(heldText(items, places, "tg-logs")).toBe("Already here");
    expect(heldText(items, places, "tg-review")).toBe("1 of 2 here");
    expect(heldText(items, places, "tg-hotels")).toBeNull();
  });
});
