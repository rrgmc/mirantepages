// The API of Mirante Pages plugins, served to plugin pages as
// /_mirante/api.js. Include it with <script src="/_mirante/api.js"></script>,
// then call mirante.connect(). Every call returns a promise; a refused or
// failed call rejects with an Error whose code is one of: badRequest,
// unknownMethod, notPermitted, hostNotAllowed, tooLarge, rateLimited,
// network, timeout, unavailable. See docs/plugins.md.
"use strict";

(function () {
  if (window.mirante)
    return;

  const pending = new Map();      // call id -> {resolve, reject}
  const dataListeners = new Set();
  let nextId = 1;
  let connecting = null;

  function apiError(code, message) {
    const error = new Error(message || code);
    error.code = code;
    return error;
  }

  function loadScript(src) {
    return new Promise((resolve, reject) => {
      const script = document.createElement("script");
      script.src = src;
      script.onload = resolve;
      script.onerror = () => reject(apiError("unavailable", "Could not load " + src));
      (document.head || document.documentElement).appendChild(script);
    });
  }

  function toBase64(buffer) {
    const bytes = new Uint8Array(buffer);
    let text = "";
    for (let i = 0; i < bytes.length; i += 0x8000)
      text += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
    return btoa(text);
  }

  function fromBase64(text) {
    const binary = atob(text);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; ++i)
      bytes[i] = binary.charCodeAt(i);
    return bytes.buffer;
  }

  function makeApp(bridge) {
    function call(method, args) {
      return new Promise((resolve, reject) => {
        const id = nextId++;
        pending.set(id, { resolve, reject });
        bridge.call(id, method, args || {});
      });
    }

    const info = Object.freeze(Object.assign({}, bridge.info));

    /** The object mirante.connect() resolves to. */
    return Object.freeze({
      /**
       * About this page: {pluginId, pluginVersion, savedByVersion, itemId,
       * appVersion, apiVersion}. savedByVersion is the plugin version that
       * last saved this item's data, or null.
       * @type {object}
       */
      info,

      data: Object.freeze({
        /** The item's data, {} when none. Synced: check its shape, never insert it as HTML. @returns {Promise<object>} */
        get: () => call("data.get"),
        /**
         * Replaces the item's data. At most 256 KB as JSON, else tooLarge;
         * unavailable when the item cannot be changed now.
         * @param {object} data
         * @returns {Promise<void>}
         */
        set: (data) => call("data.set", { data }).then(() => undefined),
        /**
         * Calls listener(data) when the data changes from outside this
         * page: on another computer, or in another tab of this item. Not
         * for this page's own set().
         * @param {function(object): void} listener
         * @returns {function(): void} a function that stops the calls
         */
        onChanged: (listener) => {
          dataListeners.add(listener);
          return () => dataListeners.delete(listener);
        },
      }),

      /** Sets the tab's title, at most 200 characters, until the user renames the item. @param {string} title */
      setTitle: (title) => call("setTitle", { title }).then(() => undefined),

      /** Opens an http or https address in the browser. @param {string} url @returns {Promise<void>} */
      openInBrowser: (url) => call("openInBrowser", { url: String(url) }).then(() => undefined),

      /** Opens an http or https address in a temporary tab next to this one. @param {string} url */
      openHere: (url) => call("openHere", { url: String(url) }).then(() => undefined),

      /**
       * An HTTPS request to a host the manifest lists, made by the app.
       * Needs the fetch permission. Not in this version: unknownMethod.
       * @param {string} url
       * @param {{method?: string, headers?: object, body?: (string|ArrayBuffer),
       *          responseType?: ("json"|"text"|"arrayBuffer"), timeoutMs?: number}} [options]
       * @returns {Promise<{status: number, headers: object, body: *}>}
       */
      fetch: (url, options) => {
        const o = options || {};
        const args = { url: String(url), method: o.method || "GET", headers: o.headers || {},
                       responseType: o.responseType || "text", timeoutMs: o.timeoutMs || 30000 };
        if (o.body instanceof ArrayBuffer)
          args.bodyBase64 = toBase64(o.body);
        else if (o.body !== undefined)
          args.body = o.body;
        return call("fetch", args).then((res) => {
          if (res && typeof res.bodyBase64 === "string") {
            res.body = fromBase64(res.bodyBase64);
            delete res.bodyBase64;
          }
          return res;
        });
      },

      /**
       * Values kept on this computer for this plugin and workspace, never
       * synced. Needs the secrets permission. Not in this version:
       * unknownMethod.
       */
      secrets: Object.freeze({
        /** @param {string} name @returns {Promise<(string|null)>} */
        get: (name) => call("secrets.get", { name }),
        /** @param {string} name @param {string} value @returns {Promise<void>} */
        set: (name, value) => call("secrets.set", { name, value }).then(() => undefined),
        /** @param {string} name @returns {Promise<void>} */
        remove: (name) => call("secrets.remove", { name }).then(() => undefined),
      }),

      /** Adds web page items. Not in this version: unknownMethod. @returns {Promise<void>} */
      addItems: (target, items) => call("addItems", { target, items }).then(() => undefined),
    });
  }

  async function start() {
    if (typeof QWebChannel === "undefined")
      await loadScript("/_mirante/qwebchannel.js");
    if (typeof qt === "undefined" || !qt.webChannelTransport)
      throw apiError("unavailable", "This page is not shown by Mirante Pages.");
    const bridge = await new Promise((resolve) => {
      new QWebChannel(qt.webChannelTransport, (channel) => resolve(channel.objects.mirante));
    });
    if (!bridge)
      throw apiError("unavailable", "The app published no API to this page.");
    bridge.reply.connect((id, result) => {
      const settle = pending.get(id);
      if (!settle)
        return;
      pending.delete(id);
      if (result && result.ok)
        settle.resolve(result.value === undefined ? null : result.value);
      else
        settle.reject(apiError((result && result.code) || "unavailable", result && result.message));
    });
    bridge.pageEvent.connect((name, payload) => {
      if (name !== "dataChanged")
        return;
      for (const listener of Array.from(dataListeners)) {
        try {
          listener(payload ? payload.data : {});
        } catch (error) {
          console.error(error);
        }
      }
    });
    return makeApp(bridge);
  }

  window.mirante = Object.freeze({
    /**
     * Connects to the app, once per page.
     * @returns {Promise<object>} the app: info, data, setTitle,
     *   openInBrowser, openHere, fetch, secrets and addItems
     */
    connect() {
      if (!connecting)
        connecting = start().catch((error) => {
          connecting = null;
          throw error;
        });
      return connecting;
    },
  });
})();
