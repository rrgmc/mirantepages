// The hand-check plugin of docs/plans/m8-checks.md: fetch and secrets
// against the public GitHub API. Every value is written as text, never as
// HTML, and the token itself is never shown.
"use strict";

const status = document.getElementById("status");
const fetchResult = document.getElementById("fetch-result");
const secretResult = document.getElementById("secret-result");
const tokenState = document.getElementById("token-state");
const avatarImage = document.getElementById("avatar-image");

const API = "https://api.github.com";

function describeError(error) {
  return `Error: ${error.code || "(no code)"}: ${error.message}`;
}

function show(target, text) {
  target.textContent = text;
}

async function main() {
  let app;
  try {
    app = await mirante.connect();
  } catch (error) {
    show(status, `Connecting failed: ${describeError(error)}`);
    return;
  }

  async function token() {
    try {
      return await app.secrets.get("token");
    } catch (error) {
      show(secretResult, describeError(error));
      return null;
    }
  }

  async function showTokenState() {
    const value = await token();
    show(tokenState, value === null ? "not set" : `set (${value.length} characters)`);
  }

  // Runs one fetch and shows its status and body, or its error's code.
  async function run(label, url, options) {
    show(fetchResult, `${label}: waiting…`);
    try {
      const res = await app.fetch(url, options);
      let body = res.body;
      if (body instanceof ArrayBuffer)
        body = `${body.byteLength} bytes`;
      else if (typeof body !== "string")
        body = JSON.stringify(body, null, 2);
      show(fetchResult, `${label}: status ${res.status}\nurl ${res.url}\n\n${body}`);
      return res;
    } catch (error) {
      show(fetchResult, `${label}: ${describeError(error)}`);
      return null;
    }
  }

  const on = (id, handler) => document.getElementById(id).addEventListener("click", handler);

  on("zen", () => run("Zen", `${API}/zen`));

  on("rate-limit", async () => {
    const value = await token();
    const headers = value ? { Authorization: `Bearer ${value}` } : {};
    show(fetchResult, "Rate limit: waiting…");
    try {
      const res = await app.fetch(`${API}/rate_limit`, { headers, responseType: "json" });
      const limit = res.body && res.body.rate ? res.body.rate.limit : "(none)";
      show(fetchResult, `Rate limit: status ${res.status}, limit ${limit}`);
    } catch (error) {
      show(fetchResult, `Rate limit: ${describeError(error)}`);
    }
  });

  on("avatar", async () => {
    const res = await run("Avatar", "https://avatars.githubusercontent.com/u/9919", { responseType: "arrayBuffer" });
    if (!res || !(res.body instanceof ArrayBuffer))
      return;
    const type = res.headers["content-type"] || "image/png";
    avatarImage.src = URL.createObjectURL(new Blob([res.body], { type }));
    avatarImage.hidden = false;
  });

  on("markdown", () =>
    run("Markdown", `${API}/markdown`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ text: "**bold**" }),
    }));

  on("not-found", () => run("Not found", `${API}/this-does-not-exist`));
  on("not-listed", () => run("Not listed", "https://example.com/"));
  on("redirect-elsewhere", () => run("Redirect elsewhere", `${API}/repos/octocat/Hello-World/tarball`));
  on("plain-http", () => run("Plain HTTP", "http://api.github.com/zen"));
  on("forbidden-header", () => run("Forbidden header", `${API}/zen`, { headers: { Cookie: "a=b" } }));
  on("timeout", () => run("Timeout", `${API}/zen`, { timeoutMs: 1 }));

  on("six", async () => {
    show(fetchResult, "Six at once: waiting…");
    const results = await Promise.all(Array.from({ length: 6 }, (_, i) =>
      app.fetch(`${API}/zen`).then((res) => `${i + 1}: status ${res.status}`,
                                   (error) => `${i + 1}: ${describeError(error)}`)));
    show(fetchResult, `Six at once:\n${results.join("\n")}`);
  });

  on("save-token", async () => {
    const input = document.getElementById("token");
    try {
      await app.secrets.set("token", input.value);
      input.value = "";
      show(secretResult, "Saved.");
    } catch (error) {
      show(secretResult, describeError(error));
    }
    await showTokenState();
  });

  on("remove-token", async () => {
    try {
      await app.secrets.remove("token");
      show(secretResult, "Removed.");
    } catch (error) {
      show(secretResult, describeError(error));
    }
    await showTokenState();
  });

  on("large-secret", async () => {
    const lines = [];
    try {
      await app.secrets.set("large", "x".repeat(16384));
      const back = await app.secrets.get("large");
      lines.push(`16384 characters: stored, read back ${back === null ? "nothing" : back.length}`);
    } catch (error) {
      lines.push(`16384 characters: ${describeError(error)}`);
    }
    try {
      await app.secrets.set("large", "x".repeat(16385));
      lines.push("16385 characters: stored, which it should not be");
    } catch (error) {
      lines.push(`16385 characters: ${describeError(error)}`);
    }
    try {
      await app.secrets.remove("large");
    } catch (error) {
      lines.push(`Removing it: ${describeError(error)}`);
    }
    show(secretResult, lines.join("\n"));
  });

  await showTokenState();
}

main();
