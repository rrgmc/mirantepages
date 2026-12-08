// Draws the icons of the extension and of the app: a blue rounded square with
// a white bookmark. Uses only Node's own modules. Run it from anywhere, and
// commit what it writes; the build does not run Node.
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
// does: the rounded square fills 824 of 1024 pixels, 100 pixels in from each
// edge, so it is the size of other apps' icons. Windows and Linux use the
// extension's margin.

import { mkdirSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";
import { deflateSync } from "node:zlib";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const SAMPLES = 8; // per side of a pixel, for smooth edges

const TOP = [0x5b, 0x84, 0xe8];
const BOTTOM = [0x35, 0x59, 0xc7];
const WHITE = [0xff, 0xff, 0xff];

// The rounded square, in a 0..1 canvas: its margin on each side and its corner
// radius. The bookmark is drawn relative to the square.
const EXTENSION = { margin: 0.0625, radius: 0.2 };
const MACOS = { margin: 100 / 1024, radius: 0.225 * (824 / 1024) };

function inRoundedSquare(x, y, { margin, radius }) {
  const lo = margin;
  const hi = 1 - margin;
  if (x < lo || x > hi || y < lo || y > hi) return false;
  const cx = Math.min(Math.max(x, lo + radius), hi - radius);
  const cy = Math.min(Math.max(y, lo + radius), hi - radius);
  return (x - cx) ** 2 + (y - cy) ** 2 <= radius ** 2;
}

// The bookmark, in the canvas of the extension's square.
function inBookmark(x, y) {
  const left = 0.35;
  const right = 0.65;
  const top = 0.24;
  const bottom = 0.78;
  const notch = 0.15;
  if (x < left || x > right || y < top) return false;
  const half = (right - left) / 2;
  const centre = left + half;
  return y <= bottom - notch * (1 - Math.abs(x - centre) / half);
}

// Moves a point of a canvas whose square has the given margin to the same
// point of the extension's canvas. The extension's own points stay as they
// are, so its icons do not change.
function toExtension(v, margin) {
  if (margin === EXTENSION.margin) return v;
  return EXTENSION.margin + ((v - margin) * (1 - 2 * EXTENSION.margin)) / (1 - 2 * margin);
}

// Draws the icon at size pixels, with the square of shape.
function draw(size, shape) {
  const { margin } = shape;
  const pixels = Buffer.alloc(size * size * 4);
  for (let py = 0; py < size; py++) {
    for (let px = 0; px < size; px++) {
      let r = 0;
      let g = 0;
      let b = 0;
      let a = 0;
      for (let sy = 0; sy < SAMPLES; sy++) {
        for (let sx = 0; sx < SAMPLES; sx++) {
          const x = (px + (sx + 0.5) / SAMPLES) / size;
          const y = (py + (sy + 0.5) / SAMPLES) / size;
          if (!inRoundedSquare(x, y, shape)) continue;
          const t = (y - margin) / (1 - 2 * margin);
          const colour = inBookmark(toExtension(x, margin), toExtension(y, margin))
            ? WHITE
            : TOP.map((c, i) => c + (BOTTOM[i] - c) * t);
          r += colour[0];
          g += colour[1];
          b += colour[2];
          a += 1;
        }
      }
      const offset = (py * size + px) * 4;
      if (a > 0) {
        pixels[offset] = Math.round(r / a);
        pixels[offset + 1] = Math.round(g / a);
        pixels[offset + 2] = Math.round(b / a);
        pixels[offset + 3] = Math.round((255 * a) / (SAMPLES * SAMPLES));
      }
    }
  }
  return pixels;
}

const CRC_TABLE = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});

function crc32(buffer) {
  let c = 0xffffffff;
  for (const byte of buffer) c = CRC_TABLE[(c ^ byte) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function chunk(type, data) {
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length);
  const body = Buffer.concat([Buffer.from(type, "ascii"), data]);
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(body));
  return Buffer.concat([length, body, crc]);
}

function png(size, pixels) {
  const header = Buffer.alloc(13);
  header.writeUInt32BE(size, 0);
  header.writeUInt32BE(size, 4);
  header[8] = 8; // bits per channel
  header[9] = 6; // RGBA
  const rows = Buffer.alloc(size * (size * 4 + 1));
  for (let y = 0; y < size; y++) {
    rows[y * (size * 4 + 1)] = 0; // no filter
    pixels.copy(rows, y * (size * 4 + 1) + 1, y * size * 4, (y + 1) * size * 4);
  }
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", header),
    chunk("IDAT", deflateSync(rows, { level: 9 })),
    chunk("IEND", Buffer.alloc(0)),
  ]);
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
  const key = `${shape === MACOS ? "macos" : "extension"}-${size}`;
  if (!drawn.has(key)) drawn.set(key, png(size, draw(size, shape)));
  return drawn.get(key);
}

function write(path, data) {
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, data);
  console.log(`Wrote ${relative(root, path)}`);
}

for (const size of [16, 32, 48, 128]) {
  write(join(root, "extension", "icons", `icon-${size}.png`), pngOf(size, EXTENSION));
}

const app = join(root, "resources", "app");
for (const size of [16, 24, 32, 48, 64, 128, 256, 512]) {
  write(join(app, "icons", `mirantepages-${size}.png`), pngOf(size, EXTENSION));
}

write(
  join(app, "mirantepages.ico"),
  ico([16, 20, 24, 32, 40, 48, 64, 256].map((size) => ({ size, data: pngOf(size, EXTENSION) }))),
);

// The entries of the .icns file, with their pixel sizes.
const ICNS_TYPES = [
  ["icp4", 16],
  ["icp5", 32],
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
  icns(ICNS_TYPES.map(([type, size]) => ({ type, data: pngOf(size, MACOS) }))),
);
