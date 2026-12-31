// SPDX-License-Identifier: MPL-2.0
// Puts a block of games (pack.js) into the published firmware, a .fwsc package. The package's layout is fm1-base's
// tools/fm1pkg_make.py: every part has a CRC-16, and the app's part is stored under JieLi's stream cipher.
const BLOCKS = 20, KEEP = 0x2F;
const T = new Uint16Array(256).map((_, i) => { let c = i << 8; for (let k = 0; k < 8; k++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; return c & 0xFFFF; });
const crc16 = (d) => { let c = 0; for (let i = 0; i < d.length; i++) c = c << 8 & 0xFFFF ^ T[c >> 8 ^ d[i]]; return c; };
function cipher(d, key = 0xFFFF) { for (let i = 0; i < d.length; i++) { d[i] ^= key & 255; key = (key << 1 ^ (key & 0x8000 ? 0x1021 : 0)) & 0xFFFF; } }
function areaCipher(d, key) { for (let i = 0; i < d.length; i += 32) cipher(d.subarray(i, i + 32), key ^ i >> 2); }
const rd16 = (d, o) => d[o] | d[o + 1] << 8, rd32 = (d, o) => (rd16(d, o) | rd16(d, o + 2) << 16) >>> 0;
const wr16 = (d, o, v) => { d[o] = v; d[o + 1] = v >> 8; };
const APP = 0x4000, CHIP_KEY = 0x980F, bad = (s) => new Error(`the firmware file is damaged (${s})`);

function split(f) {
  if (f.length < 0x5000) throw bad("too short");
  const image = new Uint8Array(f.length - BLOCKS), marks = new Uint8Array(BLOCKS);
  for (let i = 0; i < BLOCKS; i++) { image.set(f.subarray(i * 48, i * 48 + KEEP), i * KEEP); marks[i] = f[i * 48 + KEEP]; }
  image.set(f.subarray(BLOCKS * 48), BLOCKS * KEEP);
  return { image, marks };
}
function join({ image, marks }) {
  const f = new Uint8Array(image.length + BLOCKS);
  for (let i = 0; i < BLOCKS; i++) { f.set(image.subarray(i * KEEP, (i + 1) * KEEP), i * 48); f[i * 48 + KEEP] = marks[i]; }
  f.set(image.subarray(BLOCKS * KEEP), BLOCKS * 48);
  return f;
}
function parts(image) {
  const h = image.slice(0, 64); cipher(h);
  if (crc16(h.subarray(2)) !== rd16(h, 0)) throw bad("header");
  const n = rd16(h, 8), end = 64 + n * 80, list = [];
  if (crc16(image.subarray(64, end)) !== rd16(h, 2)) throw bad("list of parts");
  for (let i = 0; i < n; i++) {
    const e = image.slice(64 + i * 80, 144 + i * 80); cipher(e);
    const at = rd32(e, 8), size = rd32(e, 12);
    if (at + size > image.length || crc16(image.subarray(at, at + size)) !== rd16(e, 4)) throw bad("part " + i);
    list.push({ e, type: rd16(e, 0), at, size, i });
  }
  return { h, end, list };
}
function findBlock(area) {
  const magic = [..."FM1GAMES"].map((c) => c.charCodeAt(0)), hits = [];
  for (let i = 0x120; i < area.length - 36; i += 4) {
    if (area[i] !== magic[0] || !magic.every((c, k) => area[i + k] === c)) continue;
    const room = rd32(area, i + 12);                       // (the program also has the bare word, to compare with)
    if (room > 65536 && i + room <= area.length) hits.push(i);
  }
  if (hits.length !== 1) throw bad("no place for games");
  return { at: hits[0], room: rd32(area, hits[0] + 12), version: rd16(area, hits[0] + 8) };
}
function openArea(image) {
  const p = parts(image), flash = p.list.find((x) => x.type === 0);
  if (!flash) throw bad("no program");
  const base = flash.at + APP, head = image.slice(base, base + 32); areaCipher(head, CHIP_KEY);
  if (crc16(head.subarray(2)) !== rd16(head, 0)) throw bad("program head");
  const area = image.slice(base, base + rd32(head, 8)); areaCipher(area, CHIP_KEY);
  if (crc16(area.subarray(32)) !== rd16(area, 2)) throw bad("program");
  return { p, flash, base, area, block: findBlock(area) };
}

// room for games in this firmware, and the version of the block it reads
export function describe(fwsc) { const { block } = openArea(split(fwsc).image); return { room: block.room, version: block.version }; }

// for tools/check_clean.mjs: the program in the clear, how many games it has, and whether the rest of the block is blank
export function openBlock(fwsc) {
  const { area, block: { at, room } } = openArea(split(fwsc).image);
  return { area, games: rd16(area, at + 10), filler: area.subarray(at + 36, at + room).every((x) => x === 0xFF) };
}

export function insert(fwsc, pack) {
  const s = split(fwsc), { image } = s, { p, flash, base, area, block } = openArea(image);
  if (rd16(pack, 8) !== block.version || pack.length > block.room) throw new Error("these games do not fit this firmware");
  area.fill(0xFF, block.at, block.at + block.room); area.set(pack, block.at);
  const entry = area.subarray(32, 64), at = rd32(entry, 4), size = rd32(entry, 8);       // app.bin
  wr16(entry, 2, crc16(area.subarray(at, at + size))); wr16(entry, 0, crc16(entry.subarray(2)));
  wr16(area, 2, crc16(area.subarray(32))); wr16(area, 0, crc16(area.subarray(2, 32)));
  areaCipher(area, CHIP_KEY); image.set(area, base);
  wr16(flash.e, 4, crc16(image.subarray(flash.at, flash.at + flash.size)));
  cipher(flash.e); image.set(flash.e, 64 + flash.i * 80);
  wr16(p.h, 2, crc16(image.subarray(64, p.end))); wr16(p.h, 0, crc16(p.h.subarray(2)));
  cipher(p.h); image.set(p.h, 0);
  const out = join(s); openArea(split(out).image);                                       // read it back: every checksum
  return out;
}
