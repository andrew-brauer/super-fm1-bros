// SPDX-License-Identifier: MPL-2.0
import { HACKS, BASE } from "./games.js";
import { MAX_GAMES, crcOf } from "./pack.js";
import { collect, make } from "./make.js";
import { loadPlayer } from "./player.js";
const $ = (id) => document.getElementById(id);
const el = (tag, text, cls) => { const e = document.createElement(tag); if (text) e.textContent = text; if (cls) e.className = cls; return e; };
let base = null, extras = [], waiting = [], made = null, queue = Promise.resolve();

const load = async (path) => { const r = await fetch(path); if (!r.ok) throw new Error(`could not load ${path}`); return new Uint8Array(await r.arrayBuffer()); };
let parts = null;
const ready = () => parts ||= Promise.all([load("firmware/super-fm1-bros.fwsc"), load("player.wasm").then(loadPlayer)]).catch((e) => { parts = null; throw e; });

const cards = HACKS.map((h) => {
  const li = el("li"), state = el("small", "", "file"), link = el("a", h.where || "Get it from the author");
  li.append(el("i", "", "block"), el("b", h.title), el("small", "by " + h.author), el("p", h.what));
  link.href = h.url; link.target = "_blank"; link.rel = "noopener"; li.append(link, state); $("hacks").append(li);
  return { h, li, state };
});

function show() {
  const have = new Set(extras.map((g) => g.info));
  for (const { h, li, state } of cards) { li.classList.toggle("on", have.has(h)); state.textContent = have.has(h) ? "✓ Added" : "Look for: " + h.file; state.classList.toggle("good", have.has(h)); }
  $("games").replaceChildren(...(made ? made.games : []).map((g, i) => {
    const f = el("figure"), c = el("canvas"); c.width = 240; c.height = 210;
    if (g.pic) c.getContext("2d").putImageData(new ImageData(new Uint8ClampedArray(g.pic), 256, 240), -8, -16);
    f.append(c, el("figcaption", g.name + (g.pic ? "" : " (did not start here, may not work)")));
    if (i) { const b = el("button", "Remove"); b.setAttribute("aria-label", "Remove " + g.name); b.onclick = () => run(() => { extras = extras.filter((x) => crcOf(x.rom) !== g.crc); }); f.append(b); }
    return f;
  }));
  $("room").hidden = !made; $("make").disabled = !made;
  if (made) { $("bar").value = 100 * made.used / made.room; $("left").textContent = `${made.games.length} of ${MAX_GAMES} games`; }
  document.body.classList.toggle("ready", !!made); document.body.classList.toggle("found", !!base);
  $("hud-games").textContent = String(made ? made.games.length : 0).padStart(2, "0");
  $("hud-room").textContent = made ? Math.max(0, Math.floor(100 - 100 * made.used / made.room)) + "%" : "100%";
  $("state").textContent = made ? "Ready." : base ? "" : "Add the original game first.";
}

// one thing at a time: change the list of games, then make the firmware from it
function run(change) {
  queue = queue.then(async () => {
    $("state").textContent = "Working…"; $("make").disabled = true;
    try {
      await change();
      const got = { base, extras }; made = null;
      if (base) { const [fw, player] = await ready(); await new Promise((r) => setTimeout(r)); made = await make(fw, got, player); }
      show();
    } catch (e) { show(); say("Something went wrong: " + e.message + ".", "bad"); $("state").textContent = ""; }
  });
  return queue;
}
const say = (s, cls) => { $("said").append(el("p", s, cls)); if (cls === "good") pop(); };
// a coin jumps out of the block for every file that is added
let pops = 0;
function pop() { const c = el("i", "", "coin pop"); setTimeout(() => { $("block").append(c); setTimeout(() => { c.remove(); pops--; }, 700); }, 180 * pops++); }

function add(list) {
  const files = [...list]; if (!files.length) return;
  run(async () => {
    $("said").replaceChildren();
    const read = await Promise.all(files.map(async (f) => ({ name: f.name, data: f.size > 16 << 20 ? new Uint8Array(0) : new Uint8Array(await f.arrayBuffer()) })));
    const first = !base, got = await collect([...waiting, ...read], base, extras);
    base = got.base; waiting = got.waiting;
    if (first && base) say("✓ Found the original Super Mario Bros.", "good");
    const room = MAX_GAMES - 1 - extras.length;
    for (const g of got.extras.slice(0, room)) { extras.push(g); say("✓ Added " + (g.info ? g.info.title : g.name) + (base ? "" : ". Waiting for the original game"), "good"); }
    for (const g of got.extras.slice(room)) say(`${g.name}: no room. At most ${MAX_GAMES} games fit.`, "bad");
    for (const p of got.problems) say(`${p.name}: ${p.why}.`, "bad");
    for (const w of waiting) say(`${w.name}: waiting. Patches need the original game, so add that too.`);
    if (!base && got.extras.length && !waiting.length) say("Now add the original Super Mario Bros. The menus are drawn from it, so other versions of the game don't work.", "bad");
    if (!first && !got.extras.length && !got.problems.length && !waiting.length) say("Already added.");
  });
}

const seen = new IntersectionObserver((list) => { for (const e of list) if (e.isIntersecting) $("hud-world").textContent = e.target.dataset.world; }, { rootMargin: "-45% 0px -54% 0px" });
document.querySelectorAll("[data-world]").forEach((s) => seen.observe(s));

$("pick").onchange = (e) => { add(e.target.files); e.target.value = ""; };
let depth = 0; const over = (n) => { depth = Math.max(0, n); document.body.classList.toggle("over", depth > 0); };
addEventListener("dragenter", (e) => { e.preventDefault(); over(depth + 1); });
addEventListener("dragleave", () => over(depth - 1));
addEventListener("dragover", (e) => e.preventDefault());
addEventListener("drop", (e) => { e.preventDefault(); over(0); add(e.dataTransfer.files); });
$("make").onclick = () => {
  if (!made) return;
  const a = el("a"); a.href = URL.createObjectURL(new Blob([made.fwsc], { type: "application/octet-stream" })); a.download = "super-fm1-bros-my-games.fwsc";
  a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 60000);
  $("state").textContent = "Downloaded. Next, World 1-4: put it on the FM-1.";
};
show();
