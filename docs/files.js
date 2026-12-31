// SPDX-License-Identifier: MPL-2.0
// Reading what people have: .nes files, .ips and .bps patches, and .zip files with any of them inside.
const u32 = (d, i) => (d[i] | d[i + 1] << 8 | d[i + 2] << 16 | d[i + 3] << 24) >>> 0;
const TABLE = new Uint32Array(256).map((_, i) => { for (let k = 0; k < 8; k++) i = i & 1 ? i >>> 1 ^ 0xEDB88320 : i >>> 1; return i >>> 0; });
export function crc32(d) { let c = ~0; for (const b of d) c = TABLE[(c ^ b) & 255] ^ c >>> 8; return ~c >>> 0; }
export const hex8 = (n) => n.toString(16).toUpperCase().padStart(8, "0");
const starts = (d, s) => [...s].every((c, i) => d[i] === c.charCodeAt(0));
export const kindOf = (d) => starts(d, "NES\x1a") ? "nes" : starts(d, "PATCH") ? "ips" : starts(d, "BPS1") ? "bps" : starts(d, "PK\x03\x04") ? "zip" : "";
const LIMIT = 8 << 20;

export function ips(src, p) {
  let out = src.slice(), i = 5;
  const need = (n) => { if (i + n > p.length) throw new Error("the patch is damaged"); };
  for (;;) {
    need(3);
    const at = p[i] << 16 | p[i + 1] << 8 | p[i + 2]; i += 3;
    if (at === 0x454F46 && p.length - i <= 3) break;           // "EOF"
    need(2); let n = p[i] << 8 | p[i + 1], d; i += 2;
    if (n) { need(n); d = p.subarray(i, i + n); i += n; }
    else { need(3); n = p[i] << 8 | p[i + 1]; d = new Uint8Array(n).fill(p[i + 2]); i += 3; }
    if (at + n > LIMIT) throw new Error("the patch is too big for this game");
    if (at + n > out.length) { const o = new Uint8Array(at + n); o.set(out); out = o; }
    out.set(d, at);
  }
  return out;
}

export function bps(src, p) {
  let i = 4, o = 0, sr = 0, or = 0;
  if (p.length < 19 || crc32(p.subarray(0, p.length - 4)) !== u32(p, p.length - 4)) throw new Error("the patch is damaged");
  const num = () => { let v = 0, s = 1; for (;;) { if (i >= p.length) throw new Error("the patch is damaged"); const b = p[i++]; v += (b & 127) * s; if (b & 128) return v; s *= 128; v += s; } };
  const from = num(), size = num(), note = num(); i += note;
  if (size > LIMIT) throw new Error("the patch is too big for this game");
  if (from !== src.length || crc32(src) !== u32(p, p.length - 12)) throw new Error("this patch is for a different version of the game");
  const out = new Uint8Array(size), off = () => { const v = num(); return (v & 1 ? -1 : 1) * Math.floor(v / 2); };
  while (i < p.length - 12) {
    const c = num(), n = Math.floor(c / 4) + 1, how = c % 4;
    if (o + n > size) throw new Error("the patch is damaged");
    if (how === 0) for (let k = 0; k < n; k++, o++) out[o] = src[o];
    else if (how === 1) for (let k = 0; k < n; k++) out[o++] = p[i++];
    else if (how === 2) { sr += off(); for (let k = 0; k < n; k++) out[o++] = src[sr++]; }
    else { or += off(); for (let k = 0; k < n; k++) out[o++] = out[or++]; }
  }
  if (crc32(out) !== u32(p, p.length - 8)) throw new Error("the patch did not work on this game");
  return out;
}

async function unzip(d) {
  let e = d.length - 22;
  while (e >= 0 && u32(d, e) !== 0x06054B50) e--;
  if (e < 0) throw new Error("the .zip file is damaged");
  const files = []; let i = u32(d, e + 16), left = d[e + 10] | d[e + 11] << 8;
  for (; left-- && u32(d, i) === 0x02014B50;) {
    const w = (k) => d[i + k] | d[i + k + 1] << 8, how = w(10), packed = u32(d, i + 20), size = u32(d, i + 24), at = u32(d, i + 42);
    const name = new TextDecoder().decode(d.subarray(i + 46, i + 46 + w(28)));
    i += 46 + w(28) + w(30) + w(32);
    if (!/\.(nes|ips|bps)$/i.test(name) || /(^|\/)(__MACOSX|\._)/.test(name) || size > LIMIT) continue;
    const start = at + 30 + (d[at + 26] | d[at + 27] << 8) + (d[at + 28] | d[at + 29] << 8), raw = d.subarray(start, start + packed);
    if (how === 0) files.push({ name, data: raw.slice() });
    else if (how === 8) {
      const r = new Blob([raw]).stream().pipeThrough(new DecompressionStream("deflate-raw")).getReader(), parts = []; let n = 0;
      for (let x; !(x = await r.read()).done;) { n += x.value.length; if (n > LIMIT) throw new Error("the .zip file is too big"); parts.push(x.value); }
      const data = new Uint8Array(n); n = 0; for (const x of parts) { data.set(x, n); n += x.length; }
      files.push({ name, data });
    }
  }
  return files;
}

// a file as the visitor gave it -> [{name, kind, data}]
export async function open(name, data) {
  const kind = kindOf(data);
  if (kind === "zip") {
    const all = (await unzip(data)).map((f) => ({ name: f.name.split("/").pop(), kind: kindOf(f.data), data: f.data })).filter((f) => f.kind && f.kind !== "zip");
    if (!all.length) throw new Error("no .nes, .ips or .bps file inside");
    return all;
  }
  if (!kind) throw new Error("not a .nes, .ips, .bps or .zip file");
  return [{ name, kind, data }];
}
