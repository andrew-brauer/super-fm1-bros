// SPDX-License-Identifier: MPL-2.0
// Plays each game for a moment in the firmware's own emulator (player.wasm, made from tools/player.c) for its picture.
export async function loadPlayer(bytes) {
  const { instance: { exports: x } } = await WebAssembly.instantiate(bytes, {}), mem = () => new Uint8Array(x.memory.buffer);
  return {
    // pack: a block of games (pack.js) without pictures. Returns 256x240 RGBA, or null if the game does not run.
    picture(pack, game, preview) {
      const [stage, frames] = preview || [0, -60];
      mem().set(pack, x.room());
      if (x.play(game, stage, frames)) return null;
      return mem().slice(x.picture(), x.picture() + 256 * 240 * 4);
    },
  };
}
