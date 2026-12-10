// The hand-check plugin of docs/plans/m7-checks.md. It uses the API of
// docs/research/plugin-system.md#the-api, and writes every value as text,
// never as HTML: data is synced, so it is untrusted.
"use strict";

const status = document.getElementById("status");

function showError(what, error) {
  status.textContent = `${what} failed: ${error.code || ""} ${error.message}`;
}

// data may hold anything another computer wrote: check its shape.
function asObject(data) {
  return data && typeof data === "object" && !Array.isArray(data) ? data : {};
}

function countOf(data) {
  const count = asObject(data).count;
  return Number.isSafeInteger(count) ? count : 0;
}

async function main() {
  let app;
  try {
    app = await mirante.connect();
  } catch (error) {
    showError("Connecting", error);
    return;
  }

  document.getElementById("info").textContent = JSON.stringify(app.info, null, 2);

  const countLabel = document.getElementById("count");
  let data = asObject(await app.data.get());
  const render = () => {
    countLabel.textContent = String(countOf(data));
  };
  render();

  // Changed on another computer, or by another tab of this item.
  app.data.onChanged((changed) => {
    data = asObject(changed);
    render();
  });

  const save = async (count) => {
    data = { ...data, count };
    render();
    try {
      await app.data.set(data);
    } catch (error) {
      showError("Saving", error);
    }
  };
  document.getElementById("add").addEventListener("click", () => save(countOf(data) + 1));
  document.getElementById("reset").addEventListener("click", () => save(0));

  const titleField = document.getElementById("title");
  const setTitle = async () => {
    try {
      await app.setTitle(titleField.value);
    } catch (error) {
      showError("Setting the title", error);
    }
  };
  document.getElementById("set-title").addEventListener("click", setTitle);
  titleField.addEventListener("keydown", (event) => {
    if (event.key === "Enter")
      setTitle();
  });

  document.getElementById("open-in-browser").addEventListener("click", async (event) => {
    event.preventDefault();
    try {
      await app.openInBrowser("https://example.com/");
    } catch (error) {
      showError("Opening in the browser", error);
    }
  });
  document.getElementById("open-here").addEventListener("click", async (event) => {
    event.preventDefault();
    try {
      await app.openHere("https://example.com/");
    } catch (error) {
      showError("Opening here", error);
    }
  });
}

main();
