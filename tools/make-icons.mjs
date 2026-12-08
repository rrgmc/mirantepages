// Draws the icons of the extension and of the app from resources/app/mirantepages.svg.
// Run it from anywhere after changing the SVG, and commit what it writes; the
// build does not run Node. It needs rsvg-convert (brew install librsvg, or the
// librsvg2-bin package on Linux).
//
//   node tools/make-icons.mjs
//
// It writes:
// - extension/icons/icon-{16,32,48,128}.png, the extension's icons;
// - resources/app/icons/mirantepages-<n>.png, the window icon and Linux's;
// - resources/app/mirantepages.ico, the Windows executable's icon;
// - resources/app/mirantepages.icns, the macOS bundle's icon.
//
// macOS follows the macOS icon grid, as mirante-core tools/make-macos-icon.sh
// does: the SVG's rounded square, 240 of its 256 units from 8 to 248, fills 824
// of 1024 pixels, 100 pixels in from each edge, so it is the size of other
// apps' icons. Windows, Linux and the extension use the SVG as it is.
//
// The macOS menu bar icon, resources/app/icons/mirantepages-tray.svg, is drawn
// by hand to match.

import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const source = readFileSync(join(root, "resources", "app", "mirantepages.svg"), "utf8");

// The SVG's drawing, without its outer <svg> element, placed on the macOS grid.
const inner = source.replace(/^\s*<svg[^>]*>/, "").replace(/<\/svg>\s*$/, "");
const macosSource = [
  '<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">',
  '<g transform="translate(72.5333 72.5333) scale(3.43333)">',
  inner,
  "</g>",
  "</svg>",
].join("\n");

const SHAPES = { plain: source, macos: macosSource };

function render(svg, size) {
  try {
    return execFileSync("rsvg-convert", ["--width", String(size), "--height", String(size), "--format", "png"], {
      input: svg,
      maxBuffer: 64 * 1024 * 1024,
    });
  } catch (error) {
    if (error.code === "ENOENT") {
      console.error("rsvg-convert is required. Install it with: brew install librsvg");
      process.exit(1);
    }
    throw error;
  }
}

// A Windows .ico file whose entries are PNG files.
function ico(entries) {
  const header = Buffer.alloc(6);
  header.writeUInt16LE(0, 0);
  header.writeUInt16LE(1, 2); // an icon
  header.writeUInt16LE(entries.length, 4);
  const directory = Buffer.alloc(16 * entries.length);
  let offset = header.length + directory.length;
  entries.forEach(({ size, data }, i) => {
    const at = i * 16;
    directory[at] = size >= 256 ? 0 : size; // 0 means 256
    directory[at + 1] = size >= 256 ? 0 : size;
    directory[at + 2] = 0; // no palette
    directory[at + 3] = 0;
    directory.writeUInt16LE(1, at + 4); // colour planes
    directory.writeUInt16LE(32, at + 6); // bits per pixel
    directory.writeUInt32LE(data.length, at + 8);
    directory.writeUInt32LE(offset, at + 12);
    offset += data.length;
  });
  return Buffer.concat([header, directory, ...entries.map((e) => e.data)]);
}

// A macOS .icns file whose entries are PNG files.
function icns(entries) {
  const parts = entries.map(({ type, data }) => {
    const head = Buffer.alloc(8);
    head.write(type, 0, "ascii");
    head.writeUInt32BE(data.length + 8, 4);
    return Buffer.concat([head, data]);
  });
  const head = Buffer.alloc(8);
  head.write("icns", 0, "ascii");
  head.writeUInt32BE(8 + parts.reduce((n, p) => n + p.length, 0), 4);
  return Buffer.concat([head, ...parts]);
}

// Each size of each shape is drawn once.
const drawn = new Map();
function pngOf(size, shape) {
  const key = `${shape}-${size}`;
  if (!drawn.has(key)) drawn.set(key, render(SHAPES[shape], size));
  return drawn.get(key);
}

function write(path, data) {
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, data);
  console.log(`Wrote ${relative(root, path)}`);
}

for (const size of [16, 32, 48, 128]) {
  write(join(root, "extension", "icons", `icon-${size}.png`), pngOf(size, "plain"));
}

const app = join(root, "resources", "app");
for (const size of [16, 24, 32, 48, 64, 128, 256, 512]) {
  write(join(app, "icons", `mirantepages-${size}.png`), pngOf(size, "plain"));
}

write(
  join(app, "mirantepages.ico"),
  ico([16, 20, 24, 32, 40, 48, 64, 256].map((size) => ({ size, data: pngOf(size, "plain") }))),
);

// The entries of the .icns file, with their pixel sizes. There are no 16 and 32
// pixel entries at 1x: macOS decodes PNG data in their types, icp4 and icp5, as
// noise, and its own ic04 and ic05 need ARGB data instead of PNG. Without them
// macOS scales the larger entries down.
const ICNS_TYPES = [
  ["ic07", 128],
  ["ic08", 256],
  ["ic09", 512],
  ["ic10", 1024], // 512@2x
  ["ic11", 32], // 16@2x
  ["ic12", 64], // 32@2x
  ["ic13", 256], // 128@2x
  ["ic14", 512], // 256@2x
];
write(
  join(app, "mirantepages.icns"),
  icns(ICNS_TYPES.map(([type, size]) => ({ type, data: pngOf(size, "macos") }))),
);
