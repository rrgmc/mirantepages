// The service worker: wires the Service to Chrome's events. Listeners are
// added at the top level, so Chrome finds them when it wakes the worker.

import type { PageRequest } from "./lib/messages";
import { Service } from "./lib/service";

const service = new Service(chrome);

const PAGE_KINDS = new Set(["status", "listDestinations", "addItems", "startApp", "openInApp"]);

function isPageRequest(message: unknown): message is PageRequest {
  return typeof message === "object" && message !== null && PAGE_KINDS.has((message as { kind?: string }).kind ?? "");
}

chrome.runtime.onInstalled.addListener(() => service.installMenus());

chrome.contextMenus.onClicked.addListener((info, tab) => {
  void service.menuClicked(info, tab);
});

chrome.commands.onCommand.addListener((command, tab) => {
  void service.command(command, tab);
});

chrome.runtime.onMessage.addListener((message: unknown, sender, sendResponse) => {
  if (sender.id !== chrome.runtime.id || !isPageRequest(message)) return false;
  service.handle(message).then(sendResponse, (error: unknown) =>
    sendResponse({ ok: false, code: "failed", message: String(error) }),
  );
  return true;
});

service.start();
