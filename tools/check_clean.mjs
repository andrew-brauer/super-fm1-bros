#!/usr/bin/env node
// SPDX-License-Identifier: MPL-2.0
// Refuses to publish game data: every file git would commit is searched for NES games and patches, and the published
// firmware has to be without games. With a game file as argument: also that no 32 bytes of it are in any file.
import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { openBlock } from "../docs/fwsc.js";
const files = execFileSync("git", ["ls-files", "-z", "--cached", "--others", "--exclude-standard"]).toString().split("\0").filter(Boolean);
const FW = "docs/firmware/super-fm1-bros.fwsc", bad = [], own = new Set();
const key = (d, i) => Buffer.from(d.buffer, d.byteOffset + i, 32).toString("latin1");
if (process.argv[2]) { const g = readFileSync(process.argv[2]); for (let i = 16; i + 32 <= g.length; i += 32) if (new Set(g.subarray(i, i + 32)).size > 8) own.add(key(g, i)); }
const search = (f, d) => {
  if (d.includes("NES\x1a", 0, "latin1")) bad.push(f + ": an NES game");
  if (own.size) for (let i = 0; i + 32 <= d.length; i++) if (own.has(key(d, i))) { bad.push(f + ": part of the game, at " + i); break; }
};
for (const f of files) {
  const d = readFileSync(f), head = d.subarray(0, 5).toString("latin1");
  if (/\.(nes|ips|bps|zip)$/i.test(f) || head === "PATCH" || head.startsWith("BPS1") || head.startsWith("PK\x03\x04")) bad.push(f + ": a game or a patch");
  if (/\.fwsc$/i.test(f) && f !== FW) bad.push(f + ": only the firmware without games belongs here");
  search(f, d);
}
if (files.includes(FW)) {
  const { area, games, filler } = openBlock(new Uint8Array(readFileSync(FW)));
  if (games || !filler) bad.push(FW + ": it has games in it");
  search(FW + " (opened)", Buffer.from(area));
} else bad.push(FW + ": missing");
for (const b of bad) console.log("NO:", b);
console.log(`${files.length} files, ${bad.length} problems`); process.exit(bad.length ? 1 : 0);
