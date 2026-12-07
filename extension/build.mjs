// Builds the extension into dist/, the folder Chrome loads unpacked: bundles
// the three entry points with esbuild, copies the pages, styles and icons,
// and writes manifest.json with the version from ../VERSION.

import { build } from "esbuild";
import { cp, mkdir, readFile, rm, writeFile } from "node:fs/promises";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const root = dirname(fileURLToPath(import.meta.url));
const dist = join(root, "dist");

await rm(dist, { recursive: true, force: true });
await mkdir(dist, { recursive: true });

await build({
  absWorkingDir: root,
  entryPoints: {
    background: "src/background.ts",
    "popup/popup": "src/popup/popup.ts",
    "import/import": "src/import/import.ts",
  },
  outdir: dist,
  bundle: true,
  format: "esm",
  target: "chrome116",
  sourcemap: "linked",
  logLevel: "warning",
});

for (const page of ["popup/popup.html", "popup/popup.css", "import/import.html", "import/import.css"]) {
  await cp(join(root, "src", page), join(dist, page));
}
await cp(join(root, "icons"), join(dist, "icons"), { recursive: true });

// Chrome takes one to four dot-separated numbers as the version; anything
// after them, such as "-dev", goes into version_name.
const fullVersion = (await readFile(join(root, "..", "VERSION"), "utf8")).trim();
const numeric = /^\d+(\.\d+){0,3}/.exec(fullVersion)?.[0];
if (!numeric) throw new Error(`../VERSION holds no version: "${fullVersion}"`);

const manifest = JSON.parse(await readFile(join(root, "manifest.json"), "utf8"));
manifest.version = numeric;
if (numeric !== fullVersion) manifest.version_name = fullVersion;
await writeFile(join(dist, "manifest.json"), `${JSON.stringify(manifest, null, 2)}\n`);

console.log(`Built the extension ${fullVersion} into ${dist}`);
