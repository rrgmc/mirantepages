import { describe, expect, it } from "vitest";
import {
  allTabGroups,
  allTasks,
  findTabGroupByName,
  isDestinations,
  pathText,
  recentTabGroups,
  searchTabGroups,
} from "../src/lib/tree";
import { sampleDestinations } from "./fixtures";

describe("the destination tree", () => {
  const tree = sampleDestinations();

  it("lists the tab groups with their paths, in tree order", () => {
    expect(allTabGroups(tree).map((entry) => [entry.name, pathText(entry.path)])).toEqual([
      ["Review MR 13500", "Work › backend › SW-1234"],
      ["Logs", "Work › backend › SW-1234"],
      ["Hotels", "Personal › home › Trip"],
    ]);
  });

  it("lists every task, also those without tab groups", () => {
    expect(allTasks(tree).map((task) => task.id)).toEqual(["t-sw1234", "t-empty", "t-trip"]);
  });

  it("gives the recent tab groups in order, without unknown ids", () => {
    expect(recentTabGroups(tree).map((entry) => entry.id)).toEqual(["tg-logs", "tg-hotels"]);
  });

  it("searches every word in the name and path, ignoring case", () => {
    const ids = (query: string) => searchTabGroups(tree, query).map((entry) => entry.id);
    expect(ids("")).toEqual(["tg-review", "tg-logs", "tg-hotels"]);
    expect(ids("logs")).toEqual(["tg-logs"]);
    expect(ids("WORK mr")).toEqual(["tg-review"]);
    expect(ids("backend")).toEqual(["tg-review", "tg-logs"]);
    expect(ids("  trip   hot ")).toEqual(["tg-hotels"]);
    expect(ids("work hotels")).toEqual([]);
    expect(ids("sw-1234 13500")).toEqual(["tg-review"]);
  });

  it("finds a tab group by name, ignoring case", () => {
    expect(findTabGroupByName(tree, " logs ")?.id).toBe("tg-logs");
    expect(findTabGroupByName(tree, "review mr 13500")?.id).toBe("tg-review");
    expect(findTabGroupByName(tree, "Review")).toBeUndefined();
    expect(findTabGroupByName(tree, "")).toBeUndefined();
  });

  it("recognises a tree", () => {
    expect(isDestinations(tree)).toBe(true);
    expect(isDestinations({ groups: [] })).toBe(true);
    expect(isDestinations({ groups: "x" })).toBe(false);
    expect(isDestinations(null)).toBe(false);
  });
});
