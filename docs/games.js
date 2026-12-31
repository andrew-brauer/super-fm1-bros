// SPDX-License-Identifier: MPL-2.0
// The hacks and cheats the page knows. Nothing here is game data: every game comes from the visitor's own files.
//   crc: CRC-32 of the finished game without its 16-byte header; this is how a file is recognised.
//   keep: where the FM-1 keeps its records (0-7: these games, always the same; 8-15: anything else).
//   name: 20 characters at most, by: 24, about: two lines of 28.
//   preview: stage (world * 4 + level) and frames to play for the picture on the game wheel; without it, the title screen.
//   ram: where the game keeps world, area, level, mode and task, when not in the usual places.

export const BASE = { keep: 0, crc: "D445F698", name: "SUPER MARIO BROS", by: "NINTENDO 1985", about: ["THE ORIGINAL GAME", ""] };

export const HACKS = [
  { keep: 1, crc: "C7ADBBB1", name: "SMB FLOW PLUS", by: "UNKNOWNJOE796", about: ["NO LEVEL BREAKS. HOLD A FOR", "HIGH BOUNCES. DOWN = FALL"],
    title: "SMB Flow Plus", author: "UnknownJoe796", what: "One long run with no level breaks. Hold A for high bounces.",
    url: "https://github.com/UnknownJoe796/SuperMarioBrosFlow", file: "SMBFlowPlus.nes.ips", preview: [8, 560] },
  { keep: 2, crc: "BCDDEE88", name: "BACKTRACKING", by: "HANCHSTAR", about: ["TURN AROUND AND SCROLL LEFT", "IN EVERY LEVEL"],
    title: "SMB Backtracking", author: "Hanchstar", what: "Turn around and scroll left in every level.",
    url: "https://github.com/Hanchstar/smb-backtracking", file: "SMB-Backtracking-v1.0.2.ips", preview: [0, 420],
    ram: [0x39, 0x3A, 0x36, 0x40, 0x41],            // this hack moved variables, and rewrote code: address=value
    cheats: { "INFINITE LIVES": ["90ED=A5"], "INVINCIBLE": ["D6A2=FF"], "KEEP POWER-UPS": ["B221=A9", "B222=00", "D6AA=A5"],
      "ALWAYS SWIM": ["906B=00"], "WALK THRU WALLS": ["DC80=60"], "NO TIME UP": ["B6EF=27"] } },
  { keep: 3, crc: "9CC7824C", name: "VS HAMMER BROS", by: "NOVIXX", about: ["NEW LEVELS, NEW MUSIC AND", "A NEW POWER-UP"],
    title: "Mario Vs. Hammer Bros", author: "Novixx", what: "New levels, new music and a new power-up.",
    url: "https://novixx.itch.io/hammermario", file: "Mario Vs. Hammer Bros V1.1.ips", preview: [0, 700] },
  { keep: 4, crc: "364B1956", name: "GOES UNDERGROUND", by: "ANNA ANTHROPY 2008", about: ["A SHORT CAVE ADVENTURE WITH", "CHECKPOINTS, NO TIME LIMIT"],
    title: "Mario Goes Underground", author: "Anna Anthropy", what: "A short cave adventure with checkpoints and no time limit.",
    url: "https://w.itch.io/mario-goes-underground", file: "MarioGoesUnderground.zip", preview: [14, 420],
    stages: [0, 2, 3, 4, 6, 7, 8, 9, 10, 14, 18, 19, 22],      // its own caves; the rest are unused leftovers
    cheats: { "NO TIME UP": [] } },                            // it has no time limit
  { keep: 5, crc: "77A85790", name: "SUPER MARIO BROS 85", by: "CALAMITYTHEDINGUS", about: ["ALL SPRITES REDRAWN AND", "NEW COLORS"],
    title: "Super Mario Bros. '85", author: "Calamitythedingus", what: "All sprites redrawn, with new colors.",
    url: "https://github.com/Calamitythedingus/SMB_85_patch", file: "Super Mario Bros. '85.zip" },
  { keep: 6, crc: "B3EB97CD", name: "HITBOXMARIO", by: "KOPPER0625", about: ["EVERYTHING IS AS SMALL AS", "ITS REAL HITBOX"],
    title: "HitboxMario", author: "kopper0625", what: "Every enemy is as small as its real hitbox.",
    url: "https://x.com/MarioBrothBlog/status/1767739932448117056", file: "HitboxMario v1.1", where: "Announcement, with a link to the author", preview: [0, 700] },
  { keep: 7, crc: "37CD3D2D", name: "NO FRAMERULES", by: "THREECREEPIO", about: ["SPEEDRUN PRACTICE: LEVELS", "CHANGE WITHOUT WAITING"],
    title: "SMB No Framerules", author: "threecreepio", what: "Speedrun practice: levels change without waiting.",
    url: "https://github.com/threecreepio/smb-noframerules", file: "smb1-noframerules.zip", preview: [3, 600] },
];

// Found in every game by the code around them. at: the start of an instruction (or a table) in the original.
export const CHEATS = [
  { name: "INFINITE LIVES", codes: ["SXIOPO"], at: [0x91D9] },
  { name: "INVINCIBLE", codes: ["D92D=FF"], at: [0xD92C] },
  { name: "SUPER JUMP", codes: ["APZLGK", "TPZLTG", "GPZUAG"], at: [0xB424, 0xB424, 0xB424] },
  { name: "MOON GRAVITY", codes: ["YAZULG", "YAZUIG", "YAZUYG"], at: [0xB424, 0xB424, 0xB424] },
  { name: "KEEP POWER-UPS", codes: ["OZTLLX", "AATLGZ", "SZLIVO"], at: [0xB263, 0xB263, 0xD936] },
  { name: "ALWAYS SWIM", codes: ["AAIPPP"], at: [0x914D] },
  { name: "NO TIME UP", codes: ["YZNLLYTX"], at: [0xB772] },
  { name: "WALK THRU WALLS", codes: ["DF4B=60"], at: [0xDF4B] },
  { name: "NO PITS", codes: ["AEPOXL"], at: [0x9B99] },
  { name: "FREEZE ENEMIES", codes: ["AAATIO"], at: [0xE104] },
  { name: "CLOUD FLOORS", codes: ["9484=D0"], at: [0x9484] },
];
