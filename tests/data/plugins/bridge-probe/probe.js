// Runs the API calls that tests/kinds/tst_plugin_view.cpp asks for with
// runJavaScript, and keeps their outcomes in window.probe, which the test
// reads. Every outcome is a JSON text, so the test compares plain values.
"use strict";

window.probe = {
  ready: false,   // mirante.connect() resolved
  error: "",      // why it did not
  info: "",       // app.info as JSON
  events: [],     // the data of each data.onChanged call, as JSON
  tabEvents: [],  // the list of each tabs.onChanged call, as JSON
  accountEvents: [],   // the list of each accounts.onChanged call, as JSON
  results: {},    // by key: {"ok": true, "value": …} or {"ok": false, "code": …, "isError": …}
};

let app = null;

mirante.connect().then(
  (connected) => {
    app = connected;
    probe.info = JSON.stringify(app.info);
    app.data.onChanged((data) => probe.events.push(JSON.stringify(data)));
    app.tabs.onChanged((list) => probe.tabEvents.push(JSON.stringify(list)));
    app.accounts.onChanged((list) => probe.accountEvents.push(JSON.stringify(list)));
    probe.ready = true;
  },
  (error) => {
    probe.error = `${error.code}: ${error.message}`;
  });

// The function of app at a dotted path, such as "data.set".
function callable(path) {
  const parts = path.split(".");
  let owner = app;
  for (const part of parts.slice(0, -1))
    owner = owner[part];
  const fn = owner[parts[parts.length - 1]];
  return typeof fn === "function" ? fn : () => Promise.reject(new Error(`No function ${path}`));
}

// Runs app.<method>(...args) and keeps its outcome under key.
window.run = function (key, method, ...args) {
  delete probe.results[key];
  callable(method)(...args).then(
    (value) => {
      probe.results[key] = JSON.stringify({ ok: true, value: value === undefined ? null : value });
    },
    (error) => {
      probe.results[key] = JSON.stringify({ ok: false, code: error.code, isError: error instanceof Error });
    });
  return true;
};

// Runs app.fetch(url, options) and keeps its outcome under key, as run()
// does, with bytes as arrays of numbers so the test can compare them: an
// options.bodyBytes array is sent as an ArrayBuffer body, and an
// ArrayBuffer answer is kept as bodyBytes. The secrets calls need nothing
// more than run().
window.fetchProbe = function (key, url, options) {
  delete probe.results[key];
  const o = Object.assign({}, options);
  if (Array.isArray(o.bodyBytes)) {
    o.body = new Uint8Array(o.bodyBytes).buffer;
    delete o.bodyBytes;
  }
  app.fetch(url, o).then(
    (res) => {
      const value = Object.assign({}, res);
      if (res.body instanceof ArrayBuffer) {
        value.bodyBytes = Array.from(new Uint8Array(res.body));
        delete value.body;
      }
      probe.results[key] = JSON.stringify({ ok: true, value });
    },
    (error) => {
      probe.results[key] = JSON.stringify({ ok: false, code: error.code, isError: error instanceof Error });
    });
  return true;
};

// Makes count data.get calls at once, and keeps under key how many
// succeeded and how many were refused with rateLimited, once all settled.
window.burst = function (key, count) {
  delete probe.results[key];
  const calls = [];
  for (let i = 0; i < count; ++i)
    calls.push(app.data.get().then(() => "ok", (error) => error.code));
  Promise.all(calls).then((codes) => {
    probe.results[key] = JSON.stringify({
      ok: codes.filter((code) => code === "ok").length,
      rateLimited: codes.filter((code) => code === "rateLimited").length,
    });
  });
  return true;
};
