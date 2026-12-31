// SPDX-License-Identifier: MPL-2.0
// From the visitor's files to a finished firmware. Used by the page (app.js) and by tools/make.mjs.
import { open, ips, bps } from "./files.js";
import { check, known, describeGame, crcOf, build } from "./pack.js";
import { BASE } from "./games.js";
import { describe, insert } from "./fwsc.js";

// files: [{name, data}]. Returns {base, extras: [{name, rom, info}], waiting, problems: [{name, why}]}.
// Patches need the original; without it they come back in waiting. Files already added are left out quietly.
export async function collect(files, base = null, had = []) {
  const all = [], problems = [], extras = [], waiting = [];
  for (const f of files) try { all.push(...(await open(f.name, f.data)).map((x) => ({ ...x, from: f }))); } catch (e) { problems.push({ name: f.name, why: e.message }); }
  const seen = new Set(had.map((g) => crcOf(g.rom)));
  const add = (f, d) => {
    const rom = check(d), crc = crcOf(rom), info = known(rom);
    if (info === BASE) { base ||= rom; return; }
    if (seen.has(crc)) return;
    seen.add(crc); extras.push({ name: f.name.replace(/\.(nes|ips|bps)$/i, "").replace(/\.nes$/i, ""), rom, info });
  };
  for (const pass of ["nes", "patch"]) for (const f of all) {
    if ((f.kind === "nes") !== (pass === "nes")) continue;
    if (f.kind !== "nes" && !base) { if (!waiting.includes(f.from)) waiting.push(f.from); continue; }
    try { add(f, f.kind === "nes" ? f.data : f.kind === "ips" ? ips(base, f.data) : bps(base, f.data)); } catch (e) { problems.push({ name: f.name, why: e.message }); }
  }
  return { base, extras, waiting, problems };
}

// got: from collect. Returns {fwsc, pack, games, used, room}.
export async function make(firmware, got, player) {
  const { room } = describe(firmware), order = (g) => g.info ? g.info.keep : 99;
  const games = [describeGame(got.base, got.base, BASE), ...[...got.extras].sort((a, b) => order(a) - order(b)).map((g) => describeGame(got.base, g.rom, g.info, g.name))];
  const plain = build(games, room);
  games.forEach((g, i) => { g.pic = player.picture(plain, i, g.preview); });
  const pack = build(games, room);
  return { fwsc: insert(firmware, pack), pack, games, used: pack.length, room };
}
