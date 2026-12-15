// Pages that are already saved: the places findPages names for each address,
// and what the popup says about them. See docs/browser-extension.md,
// "Pages already saved".

import type { Item, OpenTarget, Place } from "./protocol";
import { pathText } from "./tree";

/** The places that hold each address; an address not in the map is not saved. */
export type SavedPlaces = Map<string, Place[]>;

function isPlace(value: unknown): value is Place {
  if (typeof value !== "object" || value === null) return false;
  const place = value as Record<string, unknown>;
  if (place.inbox === true) return place.entryId === undefined || typeof place.entryId === "string";
  return (
    typeof place.tabGroupId === "string" &&
    typeof place.name === "string" &&
    Array.isArray(place.path) &&
    place.path.every((name) => typeof name === "string") &&
    (place.itemId === undefined || typeof place.itemId === "string")
  );
}

/** Says whether findPages' "found" holds one list of places per address asked about. */
export function isPlaceLists(value: unknown, length: number): value is Place[][] {
  return (
    Array.isArray(value) &&
    value.length === length &&
    value.every((places) => Array.isArray(places) && places.every(isPlace))
  );
}

/** The addresses with their places, leaving out those not saved. */
export function savedPlaces(urls: string[], found: Place[][]): SavedPlaces {
  const saved: SavedPlaces = new Map();
  urls.forEach((url, index) => {
    const places = found[index];
    if (places && places.length > 0) saved.set(url, places);
  });
  return saved;
}

/** Each address once, in order. */
export function uniqueUrls(items: Item[]): string[] {
  return [...new Set(items.map((item) => item.url))];
}

function placeName(place: Place): string {
  return "inbox" in place ? "the Inbox" : place.name;
}

function placeText(place: Place): string {
  return "inbox" in place ? "the Inbox" : `${place.name} (${pathText(place.path)})`;
}

function key(place: Place): string {
  return "inbox" in place ? "inbox" : `tg:${place.tabGroupId}`;
}

function others(count: number): string {
  return count === 1 ? "1 other place" : `${count} other places`;
}

/**
 * What the popup says when pages to send are saved already, or null.
 * One page: where it is. Several: how many are saved, and where.
 */
export function savedNote(items: Item[], saved: SavedPlaces): string | null {
  const urls = uniqueUrls(items);
  const savedUrls = urls.filter((url) => saved.has(url));
  if (savedUrls.length === 0) return null;

  const places = new Map<string, Place>();
  for (const url of savedUrls) for (const place of saved.get(url)!) places.set(key(place), place);
  const [first, second] = [...places.values()];
  const rest = places.size - 1;

  if (urls.length === 1) {
    return rest === 0 ? `Already in ${placeText(first!)}.` : `Already in ${placeText(first!)} and ${others(rest)}.`;
  }
  const count =
    savedUrls.length === urls.length
      ? `All ${urls.length} pages are already saved`
      : `${savedUrls.length} of ${urls.length} pages are already saved`;
  if (places.size === 1) return `${count}, in ${placeName(first!)}.`;
  if (places.size === 2) return `${count}, in ${placeName(first!)} and ${placeName(second!)}.`;
  return `${count}, in ${placeName(first!)} and ${others(rest)}.`;
}

/**
 * What Show in App opens: the first place of the first saved page, the one
 * the note names first, at its item or entry. Null when nothing is saved.
 */
export function showTarget(items: Item[], saved: SavedPlaces): OpenTarget | null {
  const url = uniqueUrls(items).find((candidate) => saved.has(candidate));
  const place = url ? saved.get(url)![0] : undefined;
  if (!place) return null;
  if ("inbox" in place) return place.entryId ? { inbox: true, entryId: place.entryId } : { inbox: true };
  return place.itemId ? { tabGroupId: place.tabGroupId, itemId: place.itemId } : { tabGroupId: place.tabGroupId };
}

/** How many of the pages to send the tab group holds already. */
export function heldCount(items: Item[], saved: SavedPlaces, tabGroupId: string): number {
  return uniqueUrls(items).filter((url) =>
    saved.get(url)?.some((place) => "tabGroupId" in place && place.tabGroupId === tabGroupId),
  ).length;
}

/** The text on a tab group's row that holds some of the pages, or null. */
export function heldText(items: Item[], saved: SavedPlaces, tabGroupId: string): string | null {
  const held = heldCount(items, saved, tabGroupId);
  if (held === 0) return null;
  const total = uniqueUrls(items).length;
  return held === total ? "Already here" : `${held} of ${total} here`;
}
