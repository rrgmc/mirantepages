// The destination tree from the app: listing, searching and finding its tab
// groups and tasks.

import type { DestGroup, Destinations, DestTask } from "./protocol";

export const PATH_SEPARATOR = " › ";

/** A tab group with the names of its group, project and task. */
export interface TabGroupEntry {
  id: string;
  name: string;
  colour: string;
  taskId: string;
  /** Group, project and task names. */
  path: string[];
}

/** An active task with the names of its group and project. */
export interface TaskEntry {
  id: string;
  name: string;
  /** Group, project and task names. */
  path: string[];
}

/** "Work › backend › SW-1234". */
export function pathText(path: string[]): string {
  return path.join(PATH_SEPARATOR);
}

function eachTask(groups: DestGroup[], visit: (task: DestTask, path: string[]) => void): void {
  for (const group of groups ?? []) {
    for (const project of group.projects ?? []) {
      for (const task of project.tasks ?? []) {
        visit(task, [group.name, project.name, task.name]);
      }
    }
  }
}

/** Every tab group, in tree order. */
export function allTabGroups(destinations: Destinations): TabGroupEntry[] {
  const entries: TabGroupEntry[] = [];
  eachTask(destinations.groups, (task, path) => {
    for (const tabGroup of task.tabGroups ?? []) {
      entries.push({ id: tabGroup.id, name: tabGroup.name, colour: tabGroup.colour, taskId: task.id, path });
    }
  });
  return entries;
}

/** Every task, in tree order; the app sends active tasks only. */
export function allTasks(destinations: Destinations): TaskEntry[] {
  const entries: TaskEntry[] = [];
  eachTask(destinations.groups, (task, path) => entries.push({ id: task.id, name: task.name, path }));
  return entries;
}

/** The recent tab groups, most recent first, without ids the tree lacks. */
export function recentTabGroups(destinations: Destinations): TabGroupEntry[] {
  const byId = new Map(allTabGroups(destinations).map((entry) => [entry.id, entry]));
  const entries: TabGroupEntry[] = [];
  for (const id of destinations.recent ?? []) {
    const entry = byId.get(id);
    if (entry) entries.push(entry);
  }
  return entries;
}

/** The query's words, lower case. */
export function queryWords(query: string): string[] {
  return query.toLowerCase().split(/\s+/).filter((word) => word.length > 0);
}

/**
 * The tab groups that match every word of the query in their name or path,
 * ignoring case. An empty query matches all.
 */
export function searchTabGroups(destinations: Destinations, query: string): TabGroupEntry[] {
  const words = queryWords(query);
  return allTabGroups(destinations).filter((entry) => {
    const text = [...entry.path, entry.name].join(" ").toLowerCase();
    return words.every((word) => text.includes(word));
  });
}

export function findTabGroup(destinations: Destinations, id: string): TabGroupEntry | undefined {
  return allTabGroups(destinations).find((entry) => entry.id === id);
}

/** The first tab group with this name, ignoring case and surrounding spaces. */
export function findTabGroupByName(destinations: Destinations, name: string): TabGroupEntry | undefined {
  const wanted = name.trim().toLowerCase();
  if (!wanted) return undefined;
  return allTabGroups(destinations).find((entry) => entry.name.trim().toLowerCase() === wanted);
}

/** Says whether a value looks like a listDestinations answer. */
export function isDestinations(value: unknown): value is Destinations {
  if (typeof value !== "object" || value === null) return false;
  const candidate = value as { groups?: unknown; recent?: unknown };
  return Array.isArray(candidate.groups) && (candidate.recent === undefined || Array.isArray(candidate.recent));
}
