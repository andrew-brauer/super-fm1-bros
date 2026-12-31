#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// The web page's work from the command line:
//   node tools/make.mjs [--firmware FILE.fwsc] [--out FILE.fwsc] [--pack FILE] smb.nes [hack.ips | hack.zip | game.nes ...]
// --pack writes only the block of games, for FM1_PACK (tools/pack_data.py, the tests).
import { readFile, writeFile } from "node:fs/promises";
import { basename } from "node:path";
import { collect, make } from "../docs/make.js";
import { loadPlayer } from "../docs/player.js";
const docs = new URL("../docs/", import.meta.url), opt = {}, names = [], a = process.argv.slice(2);
while (a.length) { const x = a.shift(); if (/^--(firmware|out|pack)$/.test(x)) opt[x.slice(2)] = a.shift(); else names.push(x); }
if (!names.length || !(opt.out || opt.pack)) { console.error("make.mjs [--firmware FILE] [--out FILE.fwsc] [--pack FILE] smb.nes [hacks ...]"); process.exit(1); }
const files = await Promise.all(names.map(async (n) => ({ name: basename(n), data: new Uint8Array(await readFile(n)) })));
const got = await collect(files);
for (const p of got.problems) console.error(`${p.name}: ${p.why}`);
if (!got.base) { console.error("The original game is missing."); process.exit(1); }
const player = await loadPlayer(await readFile(new URL("player.wasm", docs)));
const fw = new Uint8Array(await readFile(opt.firmware || new URL("firmware/super-fm1-bros.fwsc", docs)));
const made = await make(fw, got, player);
for (const g of made.games) console.log(`${g.name}, CRC ${g.crc}, ${g.area.filter((x) => x !== 255).length} stages, not here: ${g.missing.join(", ") || "-"}`);
if (opt.pack) await writeFile(opt.pack, made.pack);
if (opt.out) await writeFile(opt.out, made.fwsc);
process.exit(got.problems.length ? 2 : 0);
