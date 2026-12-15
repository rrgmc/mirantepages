import { describe, expect, it } from "vitest";
import { isPageRequest } from "../src/lib/messages";

describe("page requests", () => {
  it("answers every kind of request the pages send, and nothing else", () => {
    for (const kind of ["status", "listDestinations", "addItems", "findPages", "startApp", "openInApp"]) {
      expect(isPageRequest({ kind })).toBe(true);
    }
    expect(isPageRequest({ kind: "statusChanged" })).toBe(false);
    expect(isPageRequest({ kind: "toString" })).toBe(false);
    expect(isPageRequest({})).toBe(false);
    expect(isPageRequest(null)).toBe(false);
    expect(isPageRequest("findPages")).toBe(false);
  });
});
