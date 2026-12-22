// The API of Mirante Pages plugins, served to plugin pages as
// /_mirante/api.js. Include it with <script src="/_mirante/api.js"></script>,
// then call mirante.connect(). Every call returns a promise; a refused or
// failed call rejects with an Error whose code is one of: badRequest,
// unknownMethod, notPermitted, hostNotAllowed, tooLarge, rateLimited,
// network, timeout, unavailable, noAccount. See docs/plugins.md.
"use strict";

(function () {
  if (window.mirante)
    return;

  const pending = new Map();      // call id -> {resolve, reject}
  const dataListeners = new Set();
  const tabsListeners = new Set();
  const accountsListeners = new Set();
  let nextId = 1;
  let connecting = null;
  let themeLoads = 0;

  // Loads the style kit's theme-1.css again, which the app makes from its
  // palette at each request, after the app's appearance changed.
  function reloadTheme() {
    const theme = new URL("/_mirante/theme-1.css", location.href).href;
    themeLoads += 1;
    for (const link of document.querySelectorAll('link[rel~="stylesheet"]')) {
      if (link.href.split("?")[0] === theme)
        link.href = theme + "?load=" + themeLoads;
    }
  }

  function tell(listeners, value) {
    for (const listener of Array.from(listeners)) {
      try {
        listener(value);
      } catch (error) {
        console.error(error);
      }
    }
  }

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
       * An HTTPS request made by the app, not the page, so CORS does not
       * apply. Needs the fetch permission, else notPermitted.
       *
       * - https only (else badRequest), to a host the manifest lists,
       *   compared exactly, on the default port (else hostNotAllowed).
       *   Redirects are followed as the browser does, at most 5, each to a
       *   listed host over https, else hostNotAllowed; Authorization is
       *   dropped when a redirect leads to another host.
       * - method: GET, HEAD, POST, PUT, PATCH or DELETE; default GET.
       * - headers: an object or a Headers; at most 64, each value at
       *   most 8,192 bytes, with no control character but a tab. No cookies
       *   and no cache. Accept-Encoding, Connection, Content-Length,
       *   Cookie, Expect, Host, Keep-Alive, Origin, Referer, TE, Trailer,
       *   Transfer-Encoding, Upgrade, Proxy-* and Sec-* cannot be set:
       *   badRequest.
       * - body: a string, an ArrayBuffer, a typed array or a DataView of
       *   at most 10 MB, else
       *   tooLarge; none with GET or HEAD.
       * - account: the owner, such as an organization, whose account the
       *   app adds to the request, or true for the host's default account.
       *   Needs the accounts permission. noAccount when none fits;
       *   badRequest when headers has the account's header too.
       * - responseType: "text" (default), "json" or "arrayBuffer". With
       *   "json" the body is parsed here: an empty body gives null, and
       *   one that is not JSON rejects with network.
       * - timeoutMs: 1 to 30000, default 30000, from when the request
       *   starts to its last byte, else timeout.
       * - An answer over 10 MB rejects with tooLarge. An HTTP error status
       *   resolves; a failed connection rejects with network.
       * - At most 4 requests run at a time per plugin; more wait in order,
       *   and the 101st waiting rejects with rateLimited.
       * @param {string} url
       * @param {{method?: string, headers?: (object|Headers), body?: (string|ArrayBuffer|ArrayBufferView),
       *          account?: (string|boolean), responseType?: ("json"|"text"|"arrayBuffer"), timeoutMs?: number}} [options]
       * @returns {Promise<{status: number, headers: object, url: string, body: *}>}
       *   headers: names in lower case, a header given twice joined with
       *   ", ". url: the address after redirects.
       */
      fetch: (url, options) => {
        const o = options || {};
        const responseType = o.responseType === undefined ? "text" : o.responseType;
        // Only what is given, so the app's defaults and checks apply.
        const args = { url: String(url), responseType };
        if (o.method !== undefined)
          args.method = o.method;
        // A Headers object would cross the channel as {}: its entries are
        // not own properties.
        if (o.headers !== null && typeof o.headers === "object" && typeof o.headers.entries === "function")
          args.headers = Object.fromEntries(o.headers.entries());
        else if (o.headers !== undefined)
          args.headers = o.headers;
        if (o.timeoutMs !== undefined)
          args.timeoutMs = o.timeoutMs;
        if (o.account !== undefined)
          args.account = o.account;
        if (o.body instanceof ArrayBuffer)
          args.bodyBase64 = toBase64(o.body);
        else if (ArrayBuffer.isView(o.body))
          args.bodyBase64 = toBase64(new Uint8Array(o.body.buffer, o.body.byteOffset, o.body.byteLength));
        else if (o.body !== undefined)
          args.body = o.body;
        return call("fetch", args).then((res) => {
          if (typeof res.bodyBase64 === "string") {
            res.body = fromBase64(res.bodyBase64);
            delete res.bodyBase64;
          } else if (responseType === "json") {
            // The app sends text: JSON.parse also reads a top-level number,
            // string or null, which QJsonDocument cannot hold.
            if (res.body === "") {
              res.body = null;
            } else {
              try {
                res.body = JSON.parse(res.body);
              } catch (error) {
                throw apiError("network", "The answer is not valid JSON.");
              }
            }
          }
          return res;
        });
      },

      /**
       * Values kept in the system's key store on this computer, for this
       * plugin and the workspace the page was opened in; never synced.
       * Needs the secrets permission, else notPermitted. Names have 1 to 64
       * letters, digits, "_", "." or "-", else badRequest. A value is a
       * string of at most 16,384 bytes in UTF-8, and a plugin keeps at most
       * 32 names per workspace, else tooLarge. Without a key store, or with
       * no workspace open: unavailable.
       */
      secrets: Object.freeze({
        /** @param {string} name @returns {Promise<(string|null)>} the value, or null when none */
        get: (name) => call("secrets.get", { name }),
        /** @param {string} name @param {string} value @returns {Promise<void>} */
        set: (name, value) => call("secrets.set", { name, value }).then(() => undefined),
        /** Removing a name that is not kept is not an error. @param {string} name @returns {Promise<void>} */
        remove: (name) => call("secrets.remove", { name }).then(() => undefined),
      }),

      /**
       * The tabs of the tab group, or focus tab group, that shows this
       * page. Needs the tabs permission, else notPermitted. Synced: check
       * the values, and never insert them as HTML.
       */
      tabs: Object.freeze({
        /**
         * The saved tabs in tab order, this page's own included; temporary
         * tabs are left out. url is the saved address, or null when the
         * item has none, as a note. unavailable where no tab group shows
         * the page.
         * @returns {Promise<{group: {name: string, focus: boolean}, tabs: Array<{itemId: string, kind: string,
         *   titlePrefix: string, title: string, url: (string|null)}>}>}
         */
        list: () => call("tabs.list"),
        /**
         * Calls listener with what list() would give, when it changes.
         * Never called without the tabs permission.
         * @param {function({group: object, tabs: Array<object>}): void} listener
         * @returns {function(): void} a function that stops the calls
         */
        onChanged: (listener) => {
          tabsListeners.add(listener);
          return () => tabsListeners.delete(listener);
        },
      }),

      /**
       * The accounts that the user keeps in the app, for this plugin's
       * hosts: tokens that fetch can use and no page can read. Needs the
       * accounts permission, else notPermitted.
       */
      accounts: Object.freeze({
        /**
         * An account without owners is its host's default.
         * @returns {Promise<Array<{host: string, name: string, owners: Array<string>}>>}
         */
        list: () => call("accounts.list"),
        /**
         * Asks the user for an account, in a dialog of the app. Call it for
         * a click. hostNotAllowed for a host the manifest does not list;
         * unavailable while the page is hidden or another dialog asks.
         * @param {string} host
         * @param {{owner?: string, name?: string, header?: string, help?: string}} [options] owner: whom the
         *   account is for, else the default. name and header: suggestions; without header the token is sent as
         *   "Authorization: Bearer". help: what token to make, at most 500 characters.
         * @returns {Promise<boolean>} whether an account was saved
         */
        request: (host, options) => {
          const o = options || {};
          const args = { host: String(host) };
          for (const key of ["owner", "name", "header", "help"]) {
            if (o[key] !== undefined)
              args[key] = o[key];
          }
          return call("accounts.request", args);
        },
        /**
         * Calls listener with what list() would give, when an account of
         * this plugin's hosts is added, changed or removed, or its token
         * replaced.
         * @param {function(Array<object>): void} listener
         * @returns {function(): void} a function that stops the calls
         */
        onChanged: (listener) => {
          accountsListeners.add(listener);
          return () => accountsListeners.delete(listener);
        },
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
      if (name === "themeChanged")
        reloadTheme();
      else if (name === "dataChanged")
        tell(dataListeners, payload ? payload.data : {});
      else if (name === "tabsChanged")
        tell(tabsListeners, payload);
      else if (name === "accountsChanged")
        tell(accountsListeners, payload.accounts);
    });
    return makeApp(bridge);
  }

  window.mirante = Object.freeze({
    /**
     * Connects to the app, once per page.
     * @returns {Promise<object>} the app: info, data, setTitle,
     *   openInBrowser, openHere, fetch, secrets, tabs, accounts and addItems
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
