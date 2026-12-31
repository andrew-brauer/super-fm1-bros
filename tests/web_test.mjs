// SPDX-License-Identifier: MPL-2.0
// The page's own code without any real game: made-up games and patches, damaged files, and the published firmware.
//   node tests/web_test.mjs
import { readFile } from "node:fs/promises";
import { deflateRawSync } from "node:zlib";
import { open, ips, bps, crc32 } from "../docs/files.js";
import { check, describeGame, squeeze, build } from "../docs/pack.js";
import { describe, insert } from "../docs/fwsc.js";
import { collect } from "../docs/make.js";
let bad = 0, n = 0;
const is = (what, x) => { n++; if (!x) { bad++; console.log("WRONG:", what); } };
const throws = (f) => { try { f(); return false; } catch (e) { return e instanceof Error && !(e instanceof TypeError || e instanceof RangeError); } };
let seed = 7; const rnd = (k) => (seed = Math.imul(seed, 1103515245) + 12345 >>> 0, (seed >>> 8) % k);
const same = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);
const nes = (prg = 2, chr = 1, m = 0) => { const d = new Uint8Array(16 + prg * 0x4000 + chr * 0x2000); for (let i = 16; i < d.length; i++) d[i] = rnd(256); d.set([0x4E, 0x45, 0x53, 0x1A, prg, chr, m << 4, 0]); d.fill(0, 7, 16); return d; };

// patches
const src = nes(), rec = [0x50, 0x41, 0x54, 0x43, 0x48, 0, 1, 0, 0, 3, 9, 8, 7, 0, 2, 0, 0, 0, 0, 5, 0xAA, 0x45, 0x4F, 0x46];
const want = src.slice(); want.set([9, 8, 7], 256); want.fill(0xAA, 512, 517);
is("ips", same(ips(src, Uint8Array.from(rec)), want));
for (let k = 5; k < rec.length; k++) is("ips cut at " + k, throws(() => ips(src, Uint8Array.from(rec.slice(0, k)))));
const num = (v) => { const o = []; for (;;) { const b = v & 127; v >>>= 7; if (!v) { o.push(b | 128); return o; } o.push(b); v--; } };
const le = (v) => [v & 255, v >>> 8 & 255, v >>> 16 & 255, v >>> 24];
const mkbps = () => { const b = [0x42, 0x50, 0x53, 0x31, ...num(src.length), ...num(src.length), ...num(0), ...num(255 << 2), ...num(3 - 1 << 2 | 1), 9, 8, 7, ...num(253 - 1 << 2), ...num(0 << 2 | 1), 0xAA, ...num(4 - 1 << 2 | 3), ...num(512 << 1), ...num(src.length - 517 - 1 << 2), ...le(crc32(src)), ...le(crc32(want))]; return Uint8Array.from([...b, ...le(crc32(b))]); };
is("bps", same(bps(src, mkbps()), want)); is("bps on another game", throws(() => bps(nes(), mkbps())));
for (let k = 0; k < 60; k++) { const p = mkbps(); p[rnd(p.length - 4) + 4] ^= 1 + rnd(255); is("damaged bps", throws(() => bps(src, p))); }

// zip
const zip = (name, data, how) => { const nm = [...name].map((c) => c.charCodeAt(0)), z = how ? deflateRawSync(data) : data, le2 = (v) => [v & 255, v >> 8];
  const mid = [...le2(how), 0, 0, 0, 0, ...le(crc32(data)), ...le(z.length), ...le(data.length), ...le2(nm.length), 0, 0];
  const a = [0x50, 0x4B, 3, 4, 20, 0, 0, 0, ...mid, ...nm], c = [0x50, 0x4B, 1, 2, 20, 0, 20, 0, 0, 0, ...mid, ...new Array(14).fill(0), ...nm];
  const o = new Uint8Array(a.length + z.length + c.length + 22); o.set(a); o.set(z, a.length); o.set(c, a.length + z.length); o.set([0x50, 0x4B, 5, 6, 0, 0, 0, 0, 1, 0, 1, 0, ...le(c.length), ...le(a.length + z.length)], a.length + z.length + c.length); return o; };
for (const how of [0, 8]) { const f = await open("a.zip", zip("folder/game.nes", src, how)); is("zip " + how, f.length === 1 && f[0].name === "game.nes" && same(f[0].data, src)); }
for (const [name, d] of [["text.txt", Uint8Array.from([1, 2, 3])], ["empty.zip", zip("readme.txt", src, 8)], ["nothing", new Uint8Array(0)]]) is("refuses " + name, await open(name, d).then(() => false, () => true));

// games
is("mapper 1", throws(() => check(nes(2, 1, 1)))); is("cut short", throws(() => check(nes().subarray(0, 30000)))); is("too big", throws(() => check(nes(4, 1))));
is("16 KB game", check(nes(1, 1)).length === 16 + 0x6000);
const dude = nes(); dude.set([..."DiskDude!"].map((c) => c.charCodeAt(0)), 7); is("old header", check(dude)[7] === 0);
const other = describeGame(src, check(nes(1, 1)), null, "My  game_v1 (é).nes"); is("a game it does not know", other.name === "MY GAME V1 ( ).NES".replace(/[()]/g, " ").replace(/ +/g, " ").trim().slice(0, 20) && other.first.length === 12 && other.look.every((x) => !x));
is("needs the original", throws(() => build([other], 1e6)));
const got = await collect([{ name: "x.ips", data: Uint8Array.from(rec) }, { name: "y.nes", data: src }, { name: "y2.nes", data: src }, { name: "z.txt", data: new Uint8Array(9) }]);
is("sorting files", !got.base && got.extras.length === 1 && got.waiting.length === 1 && got.problems.length === 1);

// pictures: unpack as app/draw.c does
const unpack = (p, size) => { const o = []; let i = 0; while (o.length < size) { const c = p[i++]; if (c < 128) for (let l = c + 1; l--;) o.push(p[i++]); else { const back = 1 + p[i] + (p[i + 1] << 8); i += 2; for (let l = (c & 127) + 4; l--;) o.push(o[o.length - back]); } } return o; };
for (const m of [2, 5, 128]) { const d = Uint8Array.from({ length: 14336 }, (_, i) => i % 200 < 120 ? i % m : rnd(m)); is("picture " + m, same(Uint8Array.from(unpack(squeeze(d), d.length)), d)); }

// the published firmware: empty, whole, and it takes a block of games; damaged ones are refused
const fw = new Uint8Array(await readFile(new URL("../docs/firmware/super-fm1-bros.fwsc", import.meta.url))), { room, version } = describe(fw);
is("room", room === 458752 && version === 1);
const block = Uint8Array.from({ length: room }, () => rnd(256)); block.set([..."FM1GAMES"].map((c) => c.charCodeAt(0))); block.set([1, 0, 0, 0, ...le(room), ...le(36)], 8);
const full = insert(fw, block); is("same size", full.length === fw.length); is("read back", describe(full).room === room);
is("too much", throws(() => insert(fw, new Uint8Array(room + 1))));
for (let k = 0; k < 24; k++) { const d = fw.slice(); let at; do at = rnd(d.length); while (at < 960 && at % 48 === 47 || at >= 304 && at < 1044); d[at] ^= 1 + rnd(255); is("damaged firmware at " + at, throws(() => describe(d))); }
console.log(`${n} checks, ${bad} wrong`); process.exit(bad ? 1 : 0);
