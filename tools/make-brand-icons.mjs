// Builds resources/brands/simple-icons.json, the brand logos of BrandIcons,
// from a copy of the Simple Icons npm package (https://simpleicons.org, CC0).
// Run it after updating the package, and commit what it writes; the build does
// not run Node. It reads the package's files as data and runs none of its code.
//
//   npm pack simple-icons@<version>      (in an empty folder)
//   tar xzf simple-icons-<version>.tgz
//   node tools/make-brand-icons.mjs <that folder>/package
//
// or `task brand-icons SIMPLE_ICONS_DIR=<that folder>/package`.
//
// It reads the package's package.json for the version, data/simple-icons.json
// for each logo's title, colour and slug, and icons/<slug>.svg for its path. It
// writes compact JSON, sorted by slug:
//
//   {"version":"16.40.0","icons":[[slug,title,hex,path],...]}

import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const packageDir = process.argv[2];
if (!packageDir) {
  console.error("usage: node tools/make-brand-icons.mjs <simple-icons package folder>");
  process.exit(2);
}

const version = JSON.parse(readFileSync(join(packageDir, "package.json"), "utf8")).version;
const dataFile = [join(packageDir, "data", "simple-icons.json"), join(packageDir, "_data", "simple-icons.json")]
  .find((file) => existsSync(file));
if (!dataFile) {
  throw new Error(`no data/simple-icons.json in ${packageDir}`);
}
const data = JSON.parse(readFileSync(dataFile, "utf8"));
// Older packages wrap the list as {"icons": [...]}.
const entries = Array.isArray(data) ? data : data.icons;

// Simple Icons' own rule for a slug that the data leaves out: its titleToSlug.
const REPLACEMENTS = {
  "+": "plus", ".": "dot", "&": "and", "đ": "d", "ħ": "h", "ı": "i", "ĸ": "k",
  "ŀ": "l", "ł": "l", "ß": "ss", "ŧ": "t", "ø": "o",
};
function titleToSlug(title) {
  return [...title.toLowerCase()]
    .map((char) => REPLACEMENTS[char] ?? char)
    .join("")
    .normalize("NFD")
    .replace(/[^a-z\d]/g, "");
}

const SLUG = /^[a-z\d_]+$/;
const HEX = /^[0-9A-Fa-f]{6}$/;
const PATH = /^m[-mzlhvcsqtae\d,. ]+$/i;

const icons = [];
for (const entry of entries) {
  const slug = entry.slug || titleToSlug(entry.title);
  if (!SLUG.test(slug)) throw new Error(`bad slug ${JSON.stringify(slug)}`);
  if (!HEX.test(entry.hex)) throw new Error(`${slug}: bad colour ${JSON.stringify(entry.hex)}`);
  const svg = readFileSync(join(packageDir, "icons", `${slug}.svg`), "utf8");
  const paths = [...svg.matchAll(/<path\b[^>]*\bd="([^"]*)"/g)];
  if (paths.length !== 1) throw new Error(`${slug}: ${paths.length} paths, expected one`);
  const path = paths[0][1];
  if (!PATH.test(path)) throw new Error(`${slug}: path has unexpected characters`);
  icons.push([slug, entry.title, entry.hex.toUpperCase(), path]);
}
icons.sort((a, b) => (a[0] < b[0] ? -1 : a[0] > b[0] ? 1 : 0));

const out = join(root, "resources", "brands", "simple-icons.json");
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, JSON.stringify({ version, icons }) + "\n");
console.log(`wrote ${relative(root, out)}: ${icons.length} logos of Simple Icons ${version}`);
