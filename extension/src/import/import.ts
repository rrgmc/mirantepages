// The import page: copies Chrome's open tab groups into the app. See
// docs/browser-extension.md, "Importing Chrome's tab groups". The logic is in
// ../lib/importRows.ts; this file draws and wires the page.

import { pages } from "../lib/choose";
import { byId, el, prefersDark } from "../lib/dom";
import { TREE_CACHE_KEY, ask, isStatusChanged, type StatusInfo } from "../lib/messages";
import { chromeColourHex, type Destinations } from "../lib/protocol";
import {
  loadImportRows,
  runImport,
  type ImportDestination,
  type ImportOutcome,
  type ImportRow,
} from "../lib/importRows";
import { statusProblem } from "../lib/statusText";
import { allTasks, isDestinations, pathText } from "../lib/tree";

const INBOX = "inbox";

const state = {
  rows: [] as ImportRow[],
  destinations: null as Destinations | null,
  status: null as StatusInfo | null,
  checked: new Set<number>(),
  /** INBOX or a task id, by Chrome tab group id. */
  destination: new Map<number, string>(),
  outcome: new Map<number, ImportOutcome>(),
  busy: false,
};

function outcomeText(outcome: ImportOutcome | undefined): { text: string; className: string } {
  if (!outcome) return { text: "", className: "" };
  switch (outcome.state) {
    case "done": {
      const skipped = outcome.skipped > 0 ? `, ${outcome.skipped} skipped` : "";
      return { text: `Imported ${pages(outcome.added)}${skipped}`, className: "state-done" };
    }
    case "queued":
      return {
        text:
          outcome.reason === "noWorkspace"
            ? "Waits for a workspace to be open in Mirante Pages"
            : outcome.reason === "readOnly"
              ? "Waits until the workspace in Mirante Pages can be changed"
              : "Waits for Mirante Pages",
        className: "state-done",
      };
    case "failed":
      return { text: outcome.message, className: "state-failed" };
  }
}

function destinationSelect(row: ImportRow): HTMLSelectElement {
  const tasks = state.destinations ? allTasks(state.destinations) : [];
  const current = state.destination.get(row.groupId) ?? INBOX;
  const select = el(
    "select",
    {
      "aria-label": `Destination of ${row.name || "the unnamed tab group"}`,
      disabled: state.busy,
      onchange: (event: Event) => {
        state.destination.set(row.groupId, (event.target as HTMLSelectElement).value);
      },
    },
    [
      el("option", { value: INBOX, text: "Inbox", selected: current === INBOX }),
      ...tasks.map((task) =>
        el("option", { value: task.id, text: `New tab group in ${pathText(task.path)}`, selected: current === task.id }),
      ),
    ],
  );
  // A task that left the tree falls back to the Inbox.
  if (select.value !== current) state.destination.set(row.groupId, select.value);
  return select;
}

function drawRows(): void {
  const list = byId("row-list");
  list.replaceChildren();
  byId("empty").hidden = state.rows.length > 0;
  byId("rows").hidden = state.rows.length === 0;
  const dark = prefersDark();

  for (const row of state.rows) {
    const outcome = outcomeText(state.outcome.get(row.groupId));
    const check = el("input", {
      type: "checkbox",
      "aria-label": `Import ${row.name || "the unnamed tab group"}`,
      checked: state.checked.has(row.groupId),
      disabled: state.busy || row.items.length === 0,
      onchange: (event: Event) => {
        if ((event.target as HTMLInputElement).checked) state.checked.add(row.groupId);
        else state.checked.delete(row.groupId);
        drawButtons();
      },
    });
    const nameCell = el("td", {}, [
      el("div", { class: "name" }, [
        el("span", { class: "dot", style: `background:${chromeColourHex(row.colour, dark)}` }),
        row.name ? el("span", { text: row.name }) : el("span", { class: "unnamed", text: "Unnamed" }),
      ]),
      row.match
        ? el("div", { class: "match", text: `A tab group named ${row.match.name} is already in the app, in ${pathText(row.match.path)}.` })
        : null,
      row.skipped > 0
        ? el("div", { class: "match", text: `${row.skipped} ${row.skipped === 1 ? "tab is" : "tabs are"} not a web page and will be skipped.` })
        : null,
    ]);
    list.append(
      el("tr", {}, [
        el("td", {}, [check]),
        nameCell,
        el("td", { text: String(row.tabCount) }),
        el("td", { text: String(row.windowNumber) }),
        el("td", {}, [destinationSelect(row)]),
        el("td", { class: outcome.className, text: outcome.text }),
      ]),
    );
  }
  drawButtons();
}

function drawButtons(): void {
  const selectable = state.rows.filter((row) => row.items.length > 0);
  const all = byId<HTMLInputElement>("check-all");
  all.checked = selectable.length > 0 && selectable.every((row) => state.checked.has(row.groupId));
  all.disabled = state.busy || selectable.length === 0;
  byId<HTMLButtonElement>("import").disabled = state.busy || state.checked.size === 0;
  byId<HTMLButtonElement>("refresh").disabled = state.busy;
}

function drawStatus(): void {
  const problem = state.status ? statusProblem(state.status) : null;
  byId("problem").hidden = !problem;
  if (problem) {
    byId("problem-text").textContent = state.destinations
      ? problem.text
      : `${problem.text} Only the Inbox can be chosen until it runs; imports to the Inbox wait for it.`;
    byId("start-app").hidden = !problem.canStart;
  }
}

async function fetchTree(): Promise<void> {
  const response = await ask(chrome.runtime, { kind: "listDestinations" });
  if (response.ok) {
    state.destinations = response.destinations;
    await loadRows();
  }
}

async function loadRows(): Promise<void> {
  const rows = await loadImportRows(chrome, state.destinations ?? undefined);
  const ids = new Set(rows.map((row) => row.groupId));
  for (const id of [...state.checked]) if (!ids.has(id)) state.checked.delete(id);
  state.rows = rows;
  drawRows();
  drawStatus();
}

async function setStatus(status: StatusInfo): Promise<void> {
  const before = state.status?.state;
  state.status = status;
  drawStatus();
  if (status.state === "connected" && before !== "connected") await fetchTree();
}

async function importChosen(): Promise<void> {
  const chosen = state.rows
    .filter((row) => state.checked.has(row.groupId))
    .map((row) => {
      const value = state.destination.get(row.groupId) ?? INBOX;
      const destination: ImportDestination = value === INBOX ? { inbox: true } : { taskId: value };
      return { row, destination };
    });
  if (chosen.length === 0) return;
  state.busy = true;
  for (const { row } of chosen) state.outcome.delete(row.groupId);
  drawRows();
  let failed = 0;
  await runImport(
    chosen,
    (request) => ask(chrome.runtime, { kind: "addItems", ...request }),
    (row, outcome) => {
      state.outcome.set(row.groupId, outcome);
      if (outcome.state === "failed") failed++;
      else state.checked.delete(row.groupId);
      drawRows();
    },
  );
  state.busy = false;
  drawRows();
  byId("summary").textContent =
    failed === 0 ? `Imported ${chosen.length} of ${chosen.length}.` : `${failed} of ${chosen.length} could not be imported.`;
}

byId("check-all").addEventListener("change", (event) => {
  const on = (event.target as HTMLInputElement).checked;
  for (const row of state.rows) {
    if (on && row.items.length > 0) state.checked.add(row.groupId);
    else state.checked.delete(row.groupId);
  }
  drawRows();
});

byId("import").addEventListener("click", () => void importChosen());
byId("refresh").addEventListener("click", () => {
  byId("summary").textContent = "";
  void loadRows();
});
byId("start-app").addEventListener("click", async () => {
  const button = byId<HTMLButtonElement>("start-app");
  button.disabled = true;
  const response = await ask(chrome.runtime, { kind: "startApp" });
  button.disabled = false;
  if (!response.ok || !response.running) byId("problem-text").textContent = "Mirante Pages did not start.";
});

chrome.runtime.onMessage.addListener((message: unknown) => {
  if (isStatusChanged(message)) void setStatus(message.status);
});

async function init(): Promise<void> {
  const stored = await chrome.storage.session.get(TREE_CACHE_KEY);
  if (isDestinations(stored[TREE_CACHE_KEY])) state.destinations = stored[TREE_CACHE_KEY];
  await loadRows();
  const response = await ask(chrome.runtime, { kind: "status" });
  if (response.ok) await setStatus(response.status);
}

void init();
