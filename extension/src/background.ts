// The service worker: wires the Service to Chrome's events. Listeners are
// added at the top level, so Chrome finds them when it wakes the worker.

import { isPageRequest } from "./lib/messages";
import { Service } from "./lib/service";

const service = new Service(chrome);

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
