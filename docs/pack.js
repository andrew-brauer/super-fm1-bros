// SPDX-License-Identifier: MPL-2.0
// Makes the block of games the firmware reads (app/pack.h) from game files: finds each game's stages, the places the
// cheats and characters change, and packs the preview pictures.
import { BASE, HACKS, CHEATS } from "./games.js";
import { crc32, hex8 } from "./files.js";
export const VERSION = 1, MAX_GAMES = 10, PIC_W = 128, PIC_H = 112;
const LETTERS = "APZLGITYEOXUKSVN", NSTAGES = 32, NONE = 255, HEAD = 36, GAME = 232, CHEAT = 32;

/* ---- finding things in a game's program ---- */
function opLen(o) {
  const n = o & 15;
  if (n === 0) return o === 0x20 ? 3 : [0, 0x40, 0x60].includes(o) ? 1 : 2;
  if ([1, 4, 5, 6].includes(n)) return 2;
  if (n === 2) return o === 0xA2 ? 2 : 0;
  if (n === 8 || n === 10) return 1;
  if (n === 9) return o & 16 ? 3 : 2;
  return [3, 7, 11, 15].includes(n) ? 0 : 3;
}
export function ggDecode(c) {
  if (c.includes("=")) return c.split("=").map((x) => parseInt(x, 16));
  const n = [...c].map((x) => LETTERS.indexOf(x));
  return [0x8000 | (n[3] & 7) << 12 | (n[5] & 7) << 8 | (n[4] & 8) << 8 | (n[2] & 7) << 4 | (n[1] & 8) << 4 | n[4] & 7 | n[3] & 8,
    (n[1] & 7) << 4 | (n[0] & 8) << 4 | n[0] & 7 | n[n.length - 1] & 8];
}
function ggEncode(a, v, was) {
  return [v & 7 | v >> 4 & 8, v >> 4 & 7 | a >> 4 & 8, a >> 4 & 7 | 8, a >> 12 & 7 | a & 8, a & 7 | a >> 8 & 8, a >> 8 & 7 | was & 8,
    was & 7 | was >> 4 & 8, was >> 4 & 7 | v & 8].map((x) => LETTERS[x]).join("");
}
function matches(prg, m) {
  const out = [];
  next: for (let i = 0; i < prg.length - m.length; i++) {
    for (let k = 0; k < m.length; k++) if (m[k] !== null && prg[i + k] !== m[k]) continue next;
    out.push(0x8000 + i);
  }
  return out;
}
function signature(prg, at, n) {            // n instructions from at; code addresses and branch distances match anything
  const m = []; let a = at - 0x8000;
  for (; n--;) {
    const size = opLen(prg[a]); if (!size) break;
    const ops = [...prg.subarray(a + 1, a + size)]; m.push(prg[a]);
    if (size === 3 && ops[1] >= 0x80) m.push(null, null); else if ((prg[a] & 0x1F) === 0x10) m.push(null); else m.push(...ops);
    a += size;
  }
  return m;
}
function locate(base, prg, at) {
  if (at === 0xB424) { const h = matches(prg, [...base.subarray(at - 0x8000, at - 0x8000 + 14)]); return h.length === 1 ? h[0] : null; }
  for (let n = 9; n > 1; n--) {
    const m = signature(base, at, n);
    if (m.length < 5 || matches(base, m).length !== 1) break;
    const h = matches(prg, m);
    if (h.length === 1) return h[0];
    if (h.length > 1) return null;
  }
  return null;
}
function stages(prg) {                      // the area number and kind each world-level starts at, from the game's own tables
  const N = null, code = matches(prg, [0xAC, 0x5F, 0x07, 0xB9, N, N, 0x18, 0x6D, 0x60, 0x07, 0xA8, 0xB9, N, N]);
  let wt, at;
  if (code.length === 1) { const c = code[0] - 0x8000; wt = prg[c + 4] | prg[c + 5] << 8; at = prg[c + 12] | prg[c + 13] << 8; }
  else { const t = matches(prg, [0, 5, 10, 14, 19, 23, 27, 32]); if (t.length !== 1) return null; wt = t[0]; at = wt + 8; }
  if (wt < 0x8000 || at < 0x8000 || at > 0xFFC0) return null;
  const world = [...prg.subarray(wt - 0x8000, wt - 0x7FF8), 36], area = Array(32).fill(NONE), kind = Array(32).fill(0);
  for (let w = 0; w < 8; w++) {
    const lo = world[w]; let hi = world[w + 1], i = lo;
    if (hi <= lo) hi = lo + 5;
    for (let level = 0; i < hi && level < 4; i++, level++) {
      const start = i; let p = prg[at - 0x8000 + i];
      if ((p & 0x7F) === 0x29 && i + 1 < hi) p = prg[at - 0x8000 + ++i];      // the walk into the pipe, then the level
      area[w * 4 + level] = start - lo; kind[w * 4 + level] = p >> 5 & 3;
    }
  }
  return { area, kind };
}
function look(prg) {                        // what the characters change (app/looks.c); all zero if the game is too different
  const N = null, one = (...tries) => { for (const m of tries) { const h = matches(prg, m); if (h.length === 1) return h[0]; if (h.length) return 0; } return 0; };
  const poses = one([...Array(16).keys()]);
  const mirror = one([0xA5, N, 0xC9, 0x0B, 0xF0, N, 0xAD, N, N, 0xC9, 0x50], [0xA5, N, 0xC9, 0x0B, 0xF0, N, 0xA5, N, 0xC9, 0x50]);
  let step = 4, colours = matches(prg, [0x22, N, N, N, 0x22, N, N, N, 0x22, 0x37, 0x27, 0x16]).map((x) => x + 1)[0];
  if (!colours) { step = 3; colours = one([0x16, 0x27, 0x18, 0x30, 0x27, 0x19, 0x37, 0x27, 0x16]); }
  const hud = matches(prg, [0x20, 0x43, 0x05, 0x16, 0x0A, 0x1B, 0x12, 0x18])[0];
  if (!poses || !mirror || !colours || prg[poses - 0x7F30] !== 0x31 || prg[poses - 0x7F2F] !== 0x46) return [0, 0, 0, 0, 0];
  return [poses, mirror, colours, step, hud ? hud + 3 : 0];
}

/* ---- games ---- */
// an .nes file cut to what the console reads, or an Error in words for the visitor
export function check(d) {
  if (d.length < 16 || d[0] !== 0x4E || d[1] !== 0x45 || d[2] !== 0x53 || d[3] !== 0x1A) throw new Error("not an NES game file");
  const nes2 = (d[7] & 0x0C) === 8, h = d.slice(0, 16);
  if (!nes2 && h.subarray(12).some((x) => x)) h.fill(0, 7);    // old tools wrote their name into the header
  const mapper = h[6] >> 4 | h[7] & 0xF0 | (nes2 ? (h[8] & 15) << 8 : 0);
  if (mapper || (nes2 && (h[8] || h[9])) || h[6] & 0x0C || h[4] < 1 || h[4] > 2 || h[5] > 1) throw new Error("this game needs a kind of cartridge the player does not support (only mapper 0, up to 40 KB)");
  const size = 16 + h[4] * 0x4000 + h[5] * 0x2000;
  if (d.length < size) throw new Error("the game file is cut short");
  const out = d.slice(0, size); out.set(h); return out;
}
export const crcOf = (rom) => hex8(crc32(rom.subarray(16)));
export const known = (rom) => { const c = crcOf(rom); return c === BASE.crc ? BASE : HACKS.find((x) => x.crc === c) || null; };
const clean = (s, n) => s.toUpperCase().replace(/[^A-Z0-9 .,:!+=\/-]/g, " ").replace(/ +/g, " ").trim().slice(0, n).trim();

// {rom, info, ...}: rom checked, info from known() or null; name: for games the page does not know
export function describeGame(baseRom, rom, info, name) {
  const base = baseRom.subarray(16, 0x8010), full = rom[4] === 2, prg = rom.subarray(16, 0x8010), at = full ? stages(prg) : null;
  const g = { rom, crc: crcOf(rom), patches: [], first: [0], missing: [], preview: info?.preview, pic: null, area: Array(32).fill(NONE), kind: Array(32).fill(0) };
  g.name = info ? info.name : clean(name, 20) || "MY GAME"; g.by = info ? info.by : ""; g.about = info ? info.about : [at ? "A SUPER MARIO BROS HACK" : "AN NES GAME", "ADDED BY YOU"];
  g.keep = info ? info.keep : -1;
  if (at) {
    g.area = at.area; g.kind = at.kind;
    if (info?.stages) g.area = g.area.map((a, i) => info.stages.includes(i) ? a : NONE);
  }
  g.area[0] = at && g.area[0] !== NONE ? g.area[0] : 0;
  g.ram = info?.ram || (at ? [0x75F, 0x760, 0x75C, 0x770, 0x772] : [0, 0, 0, 0, 0]);
  g.look = at ? look(prg) : [0, 0, 0, 0, 0];
  for (const ch of CHEATS) {
    let mine = [];
    const own = info?.cheats?.[ch.name];
    if (own) mine = own.map(ggDecode).map(([a, v]) => [a, prg[a - 0x8000], v]);
    else if (!at) mine = null;
    else for (let i = 0; i < ch.codes.length; i++) {
      const [a, v] = ggDecode(ch.codes[i]), site = ch.at[i], f = locate(base, prg, site);
      if (f === null) { mine = null; break; }
      const a2 = f + a - site, was = prg[a2 - 0x8000];
      if (was !== base[a - 0x8000] && opLen(base[site - 0x8000]) !== 2) { mine = null; break; }
      mine.push([a2, was, v]);
    }
    if (!mine) { g.missing.push(ch.name); mine = []; }
    g.patches.push(...mine); g.first.push(g.patches.length);
  }
  return g;
}

/* ---- pictures ---- */
export function squeeze(d) {                // for draw.c's unpack: literals, and copies of what came before
  const out = [], seen = new Map(); let lit = 0, i = 0;
  const key = (k) => d[k] | d[k + 1] << 8 | d[k + 2] << 16 | d[k + 3] << 24;
  const flush = (to) => { while (lit < to) { const n = Math.min(128, to - lit); out.push(n - 1, ...d.subarray(lit, lit + n)); lit += n; } };
  while (i < d.length) {
    let best = 0, at = 0, step = 1;
    const l = i + 4 <= d.length && seen.get(key(i)) || [];
    for (let j = l.length - 1; j >= 0 && j >= l.length - 300; j--) {
      const p = l[j]; let n = 4;
      while (n < 131 && i + n < d.length && d[p + n] === d[i + n]) n++;
      if (n > best) { best = n; at = p; }
    }
    if (best >= 4) { flush(i); out.push(0x80 | best - 4, i - at - 1 & 255, i - at - 1 >> 8); step = best; lit = i + best; }
    for (let k = i; k < i + step && k + 4 <= d.length; k++) { const q = key(k); if (seen.has(q)) seen.get(q).push(k); else seen.set(q, [k]); }
    i += step;
  }
  flush(d.length); return Uint8Array.from(out);
}
function shrink(rgba) {                     // the middle of a 256x240 picture, to PIC_W x PIC_H: each new pixel the average of what it covers
  const out = new Float64Array(PIC_W * PIC_H * 3), X = 8, Y = 16, W = 240, H = 210, sx = W / PIC_W, sy = H / PIC_H;
  for (let y = 0; y < PIC_H; y++) for (let x = 0; x < PIC_W; x++) {
    let r = 0, g = 0, b = 0;
    for (let j = Math.floor(y * sy); j < (y + 1) * sy; j++) for (let i = Math.floor(x * sx); i < (x + 1) * sx; i++) {
      const w = (Math.min(j + 1, (y + 1) * sy) - Math.max(j, y * sy)) * (Math.min(i + 1, (x + 1) * sx) - Math.max(i, x * sx)), p = ((Y + j) * 256 + X + i) * 4;
      r += rgba[p] * w; g += rgba[p + 1] * w; b += rgba[p + 2] * w;
    }
    out.set([r, g, b].map((v) => v / (sx * sy)), (y * PIC_W + x) * 3);
  }
  return out;
}
function palette(pics) {                    // 128 colours for all pictures together: split the widest box at its middle
  const count = new Map();
  for (const p of pics) for (let i = 0; i < p.length; i += 3) { const k = (p[i] >> 3) << 11 | (p[i + 1] >> 2) << 5 | p[i + 2] >> 3; count.set(k, (count.get(k) || 0) + 1); }
  const all = [...count].map(([k, n]) => ({ c: [(k >> 11) * 255 / 31, (k >> 5 & 63) * 255 / 63, (k & 31) * 255 / 31], n }));
  const box = (l) => { const w = [0, 1, 2].map((a) => { const v = l.map((x) => x.c[a]); return v.reduce((p, x) => Math.max(p, x), 0) - v.reduce((p, x) => Math.min(p, x), 255); }); const a = w.indexOf(Math.max(...w)); return { l, a, w: w[a], n: l.reduce((s, x) => s + x.n, 0) }; };
  const boxes = [box(all)];
  while (boxes.length < 128) {
    let k = -1, top = 0;
    boxes.forEach((b, i) => { const v = b.l.length > 1 ? b.w * Math.sqrt(b.n) : 0; if (v > top) { top = v; k = i; } });
    if (k < 0) break;
    const { l, a, n } = boxes[k]; l.sort((p, q) => p.c[a] - q.c[a]);
    let s = 0, m = 0; while (m < l.length - 1 && (s += l[m].n) < n / 2) m++;
    m = Math.min(Math.max(m, 1), l.length - 1);
    boxes.splice(k, 1, box(l.slice(0, m)), box(l.slice(m)));
  }
  const rgb = boxes.map((b) => [0, 1, 2].map((a) => b.l.reduce((s, x) => s + x.c[a] * x.n, 0) / b.n));
  while (rgb.length < 128) rgb.push([0, 0, 0]);
  return rgb;
}
function nearest(rgb) {
  const memo = new Map();
  return (r, g, b) => {
    const k = (r & 255) << 16 | (g & 255) << 8 | b & 255;
    if (!memo.has(k)) { let best = 0, d = 1e9; rgb.forEach((c, i) => { const e = (c[0] - r) ** 2 + (c[1] - g) ** 2 + (c[2] - b) ** 2; if (e < d) { d = e; best = i; } }); memo.set(k, best); }
    return memo.get(k);
  };
}

/* ---- the block ---- */
// games: from describeGame, the original first. A game's picture, if it has one: 256x240 RGBA in game.pic.
export function build(games, room) {
  if (!games.length || games[0].crc !== BASE.crc) throw new Error("the original game has to come first");
  if (games.length > MAX_GAMES) throw new Error(`at most ${MAX_GAMES} games fit`);
  const taken = new Set(games.map((g) => g.keep)); let free = 8;
  const keeps = games.map((g) => { if (g.keep >= 0) return g.keep; while (taken.has(free)) free++; return free++; });
  const small = games.map((g) => g.pic && shrink(g.pic)), rgb = palette(small.filter(Boolean)), near = nearest(rgb);
  const pics = small.map((p) => p && squeeze(Uint8Array.from({ length: PIC_W * PIC_H }, (_, i) => near(p[i * 3], p[i * 3 + 1], p[i * 3 + 2]))));
  const chunks = []; let used = HEAD;
  const put = (d) => { used = used + 3 & ~3; const at = used; chunks.push([at, d]); used += d.length; return at; };
  const bytes = (n) => { const d = new Uint8Array(n); return { d, v: new DataView(d.buffer), text(at, s, n) { for (let i = 0; i < Math.min(s.length, n - 1); i++) d[at + i] = s.charCodeAt(i); } }; };
  const cheats = bytes(CHEATS.length * CHEAT), base = games[0].rom;
  CHEATS.forEach((c, i) => {
    const [a, v] = ggDecode(c.codes[0]);
    cheats.text(i * CHEAT, c.name, 20); cheats.text(i * CHEAT + 20, c.codes[0].includes("=") ? ggEncode(a, v, base[16 + a - 0x8000]) : c.codes[0], 12);
  });
  const colours = bytes(256), dim = new Uint8Array(128);
  rgb.forEach((c, i) => {
    colours.v.setUint16(i * 2, (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3, false);          // the LCD wants the high byte first
    dim[i] = near(...c.map((v) => Math.floor(v * 0.45)));
  });
  const cheatsAt = put(cheats.d), rgbAt = put(colours.d), dimAt = put(dim), table = bytes(games.length * GAME), gamesAt = put(table.d);
  games.forEach((g, i) => {
    const o = i * GAME, { d, v } = table, p = bytes(g.patches.length * 4);
    g.patches.forEach(([a, was, val], k) => { p.v.setUint16(k * 4, a, true); p.d[k * 4 + 2] = was; p.d[k * 4 + 3] = val; });
    table.text(o, g.name, 24); table.text(o + 24, g.by, 28); table.text(o + 52, g.about[0], 32); table.text(o + 84, g.about[1] || "", 32);
    [put(g.rom), g.rom.length, put(p.d), pics[i] ? put(pics[i]) : 0].forEach((x, k) => v.setUint32(o + 116 + k * 4, x, true));
    d.set(g.area, o + 132); d.set(g.kind, o + 164); d.set(g.first, o + 196); d[o + 208] = keeps[i];
    g.ram.forEach((x, k) => v.setUint16(o + 210 + k * 2, x, true)); g.look.forEach((x, k) => v.setUint16(o + 220 + k * 2, x, true));
  });
  if (used > room) throw new Error(`too much for the FM-1: ${Math.ceil((used - room) / 1024)} KB over. Take a game out.`);
  const head = bytes(HEAD), out = new Uint8Array(used);
  head.text(0, "FM1GAMES", 9); head.v.setUint16(8, VERSION, true); head.v.setUint16(10, games.length, true);
  [room, used, rgbAt, dimAt, cheatsAt, gamesAt].forEach((x, k) => head.v.setUint32(12 + k * 4, x, true));
  out.set(head.d); for (const [at, d] of chunks) out.set(d, at);
  return out;
}
