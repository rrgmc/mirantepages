// The popup: what to send, where to send it, Send to Inbox. See
// docs/browser-extension.md, "The popup". The logic is in ../lib; this file
// draws and wires the page.

import { findSendChoices, type ChoiceKind, type SendChoices } from "../lib/choose";
import { byId, el, prefersDark } from "../lib/dom";
import { TREE_CACHE_KEY, ask, isStatusChanged, type StatusInfo } from "../lib/messages";
import { chromeColourHex, type Destinations, type Target } from "../lib/protocol";
import { heldText, savedNote, savedPlaces, showTarget, uniqueUrls, type SavedPlaces } from "../lib/saved";
import { moveIndex, sentMessage, statusProblem, versionNote } from "../lib/statusText";
import { isDestinations, pathText, recentTabGroups, searchTabGroups, type TabGroupEntry } from "../lib/tree";

const CLOSE_AFTER_MS = 2_000;

const state = {
  choices: null as SendChoices | null,
  kind: "tab" as ChoiceKind,
  destinations: null as Destinations | null,
  status: null as StatusInfo | null,
  fetchedTree: false,
  /** Where the pages of every choice are saved already; empty until the app answers. */
  saved: new Map() as SavedPlaces,
  fetchedSaved: false,
  collapsed: new Set<string>(),
  busy: false,
};

const search = byId<HTMLInputElement>("search");
const destinationsBox = byId("destinations");

function currentChoice() {
  return state.choices?.choices.find((choice) => choice.kind === state.kind) ?? null;
}

// ---- What to send

function drawChoices(): void {
  const box = byId("choices");
  box.replaceChildren();
  const choices = state.choices;
  if (!choices) {
    box.append(el("p", { class: "note", text: "There is no tab to send." }));
    return;
  }
  for (const choice of choices.choices) {
    const input = el("input", {
      type: "radio",
      name: "what",
      value: choice.kind,
      checked: choice.kind === state.kind,
      onchange: () => {
        state.kind = choice.kind;
        drawSkipped();
        drawSaved();
        drawDestinations();
      },
    });
    box.append(el("label", { class: "choice" }, [input, choice.label]));
  }
  drawSkipped();
}

function drawSkipped(): void {
  const note = byId("skipped");
  const choice = currentChoice();
  if (!choice || choice.skipped === 0) {
    note.hidden = true;
  } else if (choice.items.length === 0) {
    note.textContent = "Only web pages can be sent; Chrome's own pages, such as chrome://, cannot.";
    note.hidden = false;
  } else {
    note.textContent = `${choice.skipped} ${choice.skipped === 1 ? "tab is" : "tabs are"} not a web page and will be skipped.`;
    note.hidden = false;
  }
}

// ---- Pages already saved

/** Asks the app once where the pages of every choice are saved. Without an answer, nothing is said. */
async function fetchSaved(): Promise<void> {
  if (state.fetchedSaved || !state.choices) return;
  state.fetchedSaved = true;
  const urls = uniqueUrls(state.choices.choices.flatMap((choice) => choice.items));
  if (urls.length === 0) return;
  const response = await ask(chrome.runtime, { kind: "findPages", urls });
  if (!response.ok) {
    // An app before findPages answers unknownType; a dropped connection asks again on reconnect.
    if (response.code !== "unknownType") state.fetchedSaved = false;
    return;
  }
  state.saved = savedPlaces(urls, response.found);
  drawSaved();
  drawDestinations();
}

/** The notice at the top: where the pages to send are saved, with Show in App. */
function drawSaved(): void {
  const choice = currentChoice();
  const text = choice ? savedNote(choice.items, state.saved) : null;
  byId("saved").hidden = !text;
  byId("saved-text").textContent = text ?? "";
}

/** Shows the first place that holds the pages in the app, and closes the popup. */
async function showSaved(): Promise<void> {
  const choice = currentChoice();
  const target = choice ? showTarget(choice.items, state.saved) : null;
  if (!target) return;
  const response = await ask(chrome.runtime, { kind: "openInApp", target });
  if (response.ok) window.close();
  else showError(response.message);
}

// ---- The connection

function drawStatus(): void {
  const status = state.status;
  const problemBox = byId("problem");
  const startButton = byId<HTMLButtonElement>("start-app");
  const problem = status ? statusProblem(status) : null;
  problemBox.hidden = !problem;
  if (problem) {
    byId("problem-text").textContent = problem.text;
    startButton.hidden = !problem.canStart;
  }
  const note = status ? versionNote(status) : null;
  const noteBox = byId("version-note");
  noteBox.hidden = !note;
  noteBox.textContent = note ?? "";

  // The tree needs the app; while connecting the cached copy is shown.
  const usable = !status || status.state === "connected" || status.state === "connecting";
  byId("picker").hidden = !usable;
}

async function refreshStatus(): Promise<void> {
  const response = await ask(chrome.runtime, { kind: "status" });
  if (response.ok) setStatus(response.status);
}

function setStatus(status: StatusInfo): void {
  const before = state.status?.state;
  state.status = status;
  drawStatus();
  if (status.state === "connected" && (before !== "connected" || !state.fetchedTree)) void fetchTree();
  if (status.state === "connected") void fetchSaved();
}

async function startApp(): Promise<void> {
  const button = byId<HTMLButtonElement>("start-app");
  button.disabled = true;
  button.textContent = "Starting…";
  const response = await ask(chrome.runtime, { kind: "startApp" });
  button.disabled = false;
  button.textContent = "Start Mirante Pages";
  if (!response.ok) {
    showError(response.message);
  } else if (!response.running) {
    showError("Mirante Pages did not start.");
  } else {
    await refreshStatus();
  }
}

// ---- Where to send it

async function loadCachedTree(): Promise<void> {
  const stored = await chrome.storage.session.get(TREE_CACHE_KEY);
  const cached = stored[TREE_CACHE_KEY];
  if (!state.destinations && isDestinations(cached)) {
    state.destinations = cached;
    drawDestinations();
  }
}

async function fetchTree(): Promise<void> {
  state.fetchedTree = true;
  const response = await ask(chrome.runtime, { kind: "listDestinations" });
  if (response.ok) {
    state.destinations = response.destinations;
    drawDestinations();
  } else if (!state.destinations) {
    destinationsBox.replaceChildren(el("p", { class: "empty", text: response.message }));
  }
}

function dot(colour: string): HTMLElement {
  const hex = colour.startsWith("#") ? colour : chromeColourHex(colour, prefersDark());
  return el("span", { class: "dot", style: `background:${hex}` });
}

function tabGroupRow(entry: TabGroupEntry, showPath: boolean, depth = 0): HTMLElement {
  const choice = currentChoice();
  const held = choice ? heldText(choice.items, state.saved, entry.id) : null;
  const title = `${pathText(entry.path)} › ${entry.name}`;
  return el(
    "button",
    {
      type: "button",
      class: "row",
      style: depth ? `padding-left:${6 + depth * 14}px` : undefined,
      title: held ? `${title} (${held})` : title,
      onclick: () => void send({ tabGroupId: entry.id }, entry.name),
    },
    [
      dot(entry.colour),
      el("span", { class: "name", text: entry.name }),
      showPath ? el("span", { class: "path", text: pathText(entry.path) }) : null,
      held ? el("span", { class: "held", text: held }) : null,
    ],
  );
}

function branchRow(key: string, name: string, depth: number, colour?: string): HTMLElement {
  const open = !state.collapsed.has(key);
  return el(
    "button",
    {
      type: "button",
      class: "row branch",
      "aria-expanded": String(open),
      style: `padding-left:${6 + depth * 14}px`,
      onclick: () => {
        if (open) state.collapsed.add(key);
        else state.collapsed.delete(key);
        drawDestinations(key);
      },
    },
    [el("span", { class: "twisty", text: open ? "▾" : "▸" }), colour ? dot(colour) : null, el("span", { class: "name", text: name })],
  );
}

function drawDestinations(focusKey?: string): void {
  destinationsBox.replaceChildren();
  const destinations = state.destinations;
  if (!destinations) return;
  const query = search.value.trim();

  if (query) {
    const found = searchTabGroups(destinations, query);
    if (found.length === 0) destinationsBox.append(el("p", { class: "empty", text: "No tab group matches." }));
    for (const entry of found) destinationsBox.append(tabGroupRow(entry, true));
    return;
  }

  const recent = recentTabGroups(destinations);
  if (recent.length > 0) {
    destinationsBox.append(el("div", { class: "heading", text: "Recent" }));
    for (const entry of recent) destinationsBox.append(tabGroupRow(entry, true));
  }

  destinationsBox.append(el("div", { class: "heading", text: "All" }));
  if (destinations.groups.length === 0) {
    destinationsBox.append(el("p", { class: "empty", text: "The workspace has no groups yet." }));
  }
  for (const group of destinations.groups) {
    const groupKey = `g:${group.id}`;
    destinationsBox.append(branchRow(groupKey, group.name, 0, group.colour));
    if (state.collapsed.has(groupKey)) continue;
    for (const project of group.projects) {
      const projectKey = `p:${project.id}`;
      destinationsBox.append(branchRow(projectKey, project.name, 1));
      if (state.collapsed.has(projectKey)) continue;
      for (const task of project.tasks) {
        const taskKey = `t:${task.id}`;
        destinationsBox.append(branchRow(taskKey, task.name, 2));
        if (state.collapsed.has(taskKey)) continue;
        const path = [group.name, project.name, task.name];
        for (const tabGroup of task.tabGroups) {
          destinationsBox.append(tabGroupRow({ ...tabGroup, taskId: task.id, path }, false, 3));
        }
      }
    }
  }

  if (focusKey) {
    const rows = [...destinationsBox.querySelectorAll<HTMLButtonElement>("button.branch")];
    const index = branchKeys().indexOf(focusKey);
    rows[index]?.focus();
  }
}

/** The keys of the branch rows, in the order drawDestinations draws them. */
function branchKeys(): string[] {
  const keys: string[] = [];
  for (const group of state.destinations?.groups ?? []) {
    keys.push(`g:${group.id}`);
    if (state.collapsed.has(`g:${group.id}`)) continue;
    for (const project of group.projects) {
      keys.push(`p:${project.id}`);
      if (state.collapsed.has(`p:${project.id}`)) continue;
      for (const task of project.tasks) keys.push(`t:${task.id}`);
    }
  }
  return keys;
}

// ---- Sending

function showError(text: string): void {
  const box = byId("error");
  box.textContent = text;
  box.hidden = false;
}

function setBusy(busy: boolean): void {
  state.busy = busy;
  for (const button of document.querySelectorAll<HTMLButtonElement>("main button")) button.disabled = busy;
}

async function send(target: Target, destination: string): Promise<void> {
  const choice = currentChoice();
  if (state.busy || !choice) return;
  if (choice.items.length === 0) {
    showError("There is no web page to send.");
    return;
  }
  byId("error").hidden = true;
  setBusy(true);
  const response = await ask(chrome.runtime, { kind: "addItems", target, items: choice.items });
  setBusy(false);
  if (!response.ok) {
    showError(response.message);
    return;
  }
  byId("main").hidden = true;
  byId("sent").hidden = false;
  byId("sent-text").textContent = sentMessage(response, destination, choice.items.length, choice.skipped);
  const tabGroupId = response.answer?.tabGroupId;
  const itemId = response.answer?.itemId;
  const openButton = byId<HTMLButtonElement>("open-in-app");
  let timer = window.setTimeout(() => window.close(), CLOSE_AFTER_MS);
  if (tabGroupId && !response.answer?.inbox) {
    openButton.hidden = false;
    openButton.focus();
    // Keep the popup open while the pointer is on the button.
    openButton.addEventListener("pointerenter", () => window.clearTimeout(timer));
    openButton.addEventListener("pointerleave", () => {
      timer = window.setTimeout(() => window.close(), CLOSE_AFTER_MS);
    });
    openButton.addEventListener("click", () => {
      // At the first page sent, whose row the app selects in its sidebar.
      const target = itemId ? { tabGroupId, itemId } : { tabGroupId };
      void ask(chrome.runtime, { kind: "openInApp", target }).then(() => window.close());
    });
  }
}

// ---- Keys

function focusables(): HTMLElement[] {
  const rows = [...destinationsBox.querySelectorAll<HTMLElement>("button, input, select")];
  return byId("picker").hidden ? [] : [search, ...rows];
}

document.addEventListener("keydown", (event) => {
  if (event.key !== "ArrowDown" && event.key !== "ArrowUp") return;
  if (document.activeElement instanceof HTMLSelectElement) return;
  const list = focusables();
  if (list.length === 0) return;
  event.preventDefault();
  const index = list.indexOf(document.activeElement as HTMLElement);
  list[moveIndex(index, event.key === "ArrowDown" ? 1 : -1, list.length)]?.focus();
});

search.addEventListener("input", () => drawDestinations());
search.addEventListener("keydown", (event) => {
  if (event.key !== "Enter" || !state.destinations || !search.value.trim()) return;
  event.preventDefault();
  const [first] = searchTabGroups(state.destinations, search.value);
  if (first) void send({ tabGroupId: first.id }, first.name);
});

byId("send-inbox").addEventListener("click", () => {
  const choice = currentChoice();
  const suggestedName = choice?.kind === "group" ? choice.group?.name || undefined : undefined;
  void send(suggestedName ? { inbox: true, suggestedName } : { inbox: true }, "the Inbox");
});

byId("start-app").addEventListener("click", () => void startApp());
byId("show-saved").addEventListener("click", () => void showSaved());

byId("import").addEventListener("click", () => {
  void chrome.tabs.create({ url: chrome.runtime.getURL("import/import.html") }).then(() => window.close());
});

chrome.runtime.onMessage.addListener((message: unknown) => {
  if (isStatusChanged(message)) setStatus(message.status);
});

// ---- Start

async function init(): Promise<void> {
  const [choices] = await Promise.all([findSendChoices(chrome).catch(() => null), loadCachedTree()]);
  state.choices = choices;
  if (choices) state.kind = choices.defaultKind;
  drawChoices();
  drawSaved();
  search.focus();
  await refreshStatus();
  if (!state.fetchedTree) void fetchTree();
}

void init();
