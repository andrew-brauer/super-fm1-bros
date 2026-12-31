/* SPDX-License-Identifier: MPL-2.0 */
#include "menu.h"
#include "draw.h"

struct choice choice;
#define MAGIC 0x314d534eu

static const struct games *G;
enum { HOME, GAMES, STAGES, WHO, SAVES, CHEATS, EDIT };
enum { I_RESUME, I_PLAY, I_GAME, I_STAGE, I_WHO, I_SAVES, I_GENIE, I_TIMER, ITEMS };
static uint8_t screen, resume, item = I_PLAY, row, col, scroll, held, repeat, leaving, edit_slot, letter, message;
static uint8_t cheat_row, slot, news_left;
static uint32_t spin;
static struct wheel wheel;
static const char *news;

static const char KEYS[] = "APZLGITYEOXUKSVN";
static const char *const KIND[4] = { "UNDERWATER", "OVERWORLD", "UNDERGROUND", "CASTLE" };

/* ---- sound: one square wave playing a short list of notes --------------- */
struct note { uint16_t period, len; };          /* in samples; len 0 ends */
static const struct note TICK[] = { {50, 700}, {0, 0} };
static const struct note GOOD[] = { {45, 3500}, {33, 14000}, {0, 0} };
static const struct note BACK[] = { {80, 1500}, {107, 2500}, {0, 0} };
static const struct note NOPE[] = { {300, 5000}, {0, 0} };
static const struct note LEAP[] = { {120, 700}, {110, 700}, {100, 700}, {90, 700}, {80, 700}, {72, 700}, {64, 700},
                                    {57, 700}, {51, 700}, {45, 3500}, {33, 16000}, {0, 0} };
static const struct note *tune;
static uint32_t note_left, phase;
static int level;
static const struct note POP[] = { {70, 900}, {62, 900}, {55, 900}, {49, 900}, {43, 900}, {38, 900}, {33, 9000}, {0, 0} };
static void play(const struct note *n) { tune = n; note_left = n->len; level = 3000; }
int menu_sound(void)
{
    int s;
    if (!tune) return 0;
    if (++phase >= tune->period) phase = 0;
    s = phase * 4 < tune->period ? level : -level / 3;
    if (!(note_left & 15) && level > 0 && !tune[1].len) level -= level > 900 ? 3 : 2;     /* the last note dies away */
    if (!--note_left) { tune++; note_left = tune->len; if (!note_left) tune = 0; }
    return s;
}

/* ---- the screens --------------------------------------------------------- */
static const uint8_t P_CAVE[4] = {BLACK, 0x3c, 0x1c, BLACK}, P_CASTLE[4] = {BLACK, WHITE, GREY, DARK}, P_GOOMBA[4] = {0, BROWN, PINK, BLACK};
static const uint8_t GOOMBA_T[4] = {0x70, 0x71, 0x72, 0x73};

static const struct game *game(void) { return &G->game[choice.game]; }
static int cheat_on(int c) { return choice.cheats >> c & 1 && cheat_here(game(), c); }
static int cheats_on(void)
{
    int i, n = 0;
    for (i = 0; i < NCHEATS; i++) n += cheat_on(i);
    for (i = 0; i < NCODES; i++) n += choice.code_on[i];
    return n;
}
static void best_text(const char *before, uint32_t frames, char out[24])
{
    int n = 0;
    while (*before) out[n++] = *before++;
    run_text(frames, out + n);
}

static void status(void)                        /* the line at the top, as in the game */
{
    static const uint8_t p[4] = {0, WHITE, WHITE, WHITE};
    shadowed(looks[choice.who].hud, 24, 8, WHITE); shadowed("FM-1", 24, 16, WHITE);
    coin(88, 16); tile(0x129, 96, 16, p, 0, 0); if (cheats_on() < 10) shadowed("0", 104, 16, WHITE);
    number(cheats_on(), 104, 16, WHITE);
    shadowed("WORLD", 144, 8, WHITE); stage_name(choice.stage[game()->keep], 153, 17, BLACK); stage_name(choice.stage[game()->keep], 152, 16, WHITE);
    shadowed("GAME", 200, 8, WHITE); number(choice.game + 1, 209, 17, BLACK); number(choice.game + 1, 208, 16, WHITE);
}

static void draw_home(void)
{
    static const char *const NAME[ITEMS] = { "RESUME GAME", "PLAY", "CHOOSE GAME", "CHOOSE STAGE", "CHARACTER", "SAVE STATES", "GAME GENIE", "TIMER ON" };
    uint32_t t = leaving ? spin : draw_clock;
    int i, pass, x = (int)(t / 2 % 304) - 24, jump = 0, g = 255 - (int)(draw_clock / 3 % 320), lo = resume ? I_RESUME : I_PLAY, n = ITEMS - lo;
    sky();
    cloud(280 - (int)((draw_clock / 8 + 60) % 340), 30, 1); cloud(280 - (int)((draw_clock / 6 + 230) % 340), 66, 2);     /* behind the sign */
    status();
    /* the sign */
    box(42, 30, 176, 72, BLACK); box(40, 28, 176, 72, PINK); box(42, 30, 174, 70, BLACK); box(42, 30, 172, 68, BROWN);
    for (i = 0; i < 4; i++) { int bx = i & 1 ? 207 : 45, by = i & 2 ? 91 : 33; box(bx + 1, by + 1, 3, 3, BLACK); box(bx, by, 3, 3, PINK); }
    for (i = 0; i < 2; i++) { big("SUPER", 54 + i, 39, BLACK, 2, 3); big("FM-1 BROS.", 50 + i, 69, BLACK, 2, 3); }
    for (i = 0; i < 2; i++) { big("SUPER", 52 + i, 36, PINK, 2, 3); big("FM-1 BROS.", 48 + i, 66, PINK, 2, 3); }
    shadowed(game()->name, 128 - length(game()->name) * 4, 108, WHITE);
    /* scenery */
    block(0x07, 40, 176, P_GREEN, 0); block(0x05, 24, 192, P_GREEN, 0); block(0x06, 40, 192, P_GREEN, 0); block(0x08, 56, 192, P_GREEN, 0);
    block(0x02, 176, 192, P_GREEN, 0); block(0x03, 192, 192, P_GREEN, 0); block(0x03, 208, 192, P_GREEN, 0); block(0x04, 224, 192, P_GREEN, 0);
    ground();
    /* the wheel of choices: the one in the middle last, on top */
    for (pass = 0; pass < 2; pass++) for (i = 0; i < n; i++) {
        int d = wheel_away(&wheel, i, n), a = d < 0 ? -d : d, y, size;
        const char *s = NAME[lo + i];
        if (a > 560 || (a < 128) != pass) continue;
        y = a < 256 ? a * 20 >> 8 : 20 + ((a - 256) * 12 >> 8);
        size = a < 256 ? 512 - a : 256;
        if (lo + i == I_TIMER && choice.no_timer) s = "TIMER OFF";
        zoomed(s, 128, 157 + (d < 0 ? -y : y), size, a < 128 ? WHITE : a < 384 ? PINK : 0x31);
    }
    if (leaving) { jump = (30 - leaving) * leaving / 6; if (jump < 0) jump = 0; }
    if (leaving == 0xff) {                      /* a hidden block */
        static const uint8_t p[4] = {0, GOLD, BROWN, BLACK};
        jump = 22; block(0xc4, x - 8, 152, p, 1); coin(x - 4, 140);
    }
    if (!leaving && ((g > x - 32 && g < x + 26))) { int d = g - x + 8; jump = d < -20 || d > 30 ? 6 : 26 - (d - 5) * (d - 5) / 32; if (jump < 0) jump = 0; }
    sprite(GOOMBA_T, g, 192, P_GOOMBA, draw_clock >> 3 & 1, 0);
    figure(choice.who, 0, jump ? 1 : (int)(draw_clock / 8 & 1), x, 208 - jump, 256);
}

static void draw_games(void)                    /* a wheel of pictures */
{
    int i, pass, n = 0;
    const struct game *g = &G->game[row];
    char b[40];
    const char *s;
    sky();
    for (pass = 0; pass < 2; pass++) for (i = 0; i < G->n; i++) {
        int d = wheel_away(&wheel, i, G->n), a = d < 0 ? -d : d, y, w, h;
        if (a > 400 || (a < 128) != pass) continue;
        if (a > 256) a = 256;
        w = 144 - (72 * a >> 8); h = 126 - (63 * a >> 8);
        y = 84 + (d < 0 ? d * 92 / 256 : d * 142 / 256);
        box(128 - w / 2 - 3, y - h / 2 - 3, w + 8, h + 8, BLACK);
        box(128 - w / 2 - 3, y - h / 2 - 3, w + 6, h + 6, a < 128 ? shine() == GOLD ? WHITE : GOLD : DARK);
        picture(i, 128, y, w, h, a > 128);
    }
    box(0, 154, NES_W, 47, BLACK); box(0, 155, NES_W, 1, GOLD); box(0, 199, NES_W, 1, GOLD);
    centre(g->name, 159, WHITE);
    if (row == choice.game) coin(128 + length(g->name) * 4 + 6, 159);
    centre(g->about[0], 170, 0x3c); centre(g->about[1], 179, 0x3c);
    if (choice.best[g->keep].game && draw_clock >> 7 & 1) { char t[24]; best_text("BEST RUN ", choice.best[g->keep].game, t); centre(t, 190, GREEN); return; }
    for (s = g->by[0] ? "BY " : ""; *s; s++) b[n++] = *s;
    for (s = g->by; *s && n < 38; s++) b[n++] = *s;
    b[n] = 0; centre(b, 190, GOLD);
}

static void draw_who(void)
{
    int i, pass;
    sky();
    cloud(40, 40, 1); cloud(184, 52, 1);
    ground();
    zoomed("CHARACTER", 128, 24, 384, WHITE);
    for (pass = 0; pass < 2; pass++) for (i = 0; i < NLOOKS; i++) {
        int d = wheel_away(&wheel, i, NLOOKS), a = d < 0 ? -d : d, x, size;
        if (a > 640 || (a < 128) != pass) continue;
        x = a < 256 ? a * 68 >> 8 : 68 + ((a - 256) * 42 >> 8);
        size = a < 256 ? 896 - (a * 512 >> 8) : 384 - ((a - 256) >> 1);
        figure(i, 1, a < 128 ? (int)(draw_clock >> 3 & 1) : 0, 128 + (d < 0 ? -x : x), 208, size);
    }
    zoomed(looks[row].name, 128, 72, 384, row == choice.who ? GOLD : WHITE);
    box(44, 216, 168, 12, BLACK); text("A = PLAY AS THIS ONE", 48, 218, WHITE);
}

static void cave(const char *title)
{
    int x;
    box(0, 0, NES_W, NES_H, BLACK);
    for (x = 0; x < 256; x += 16) { block(0x52, x, 0, P_CAVE, 1); block(0x54, x, 224, P_CAVE, 1); }
    centre(title, 24, WHITE);
}

static void draw_saves(void)
{
    int i;
    cave("SAVE STATES");
    for (i = 0; i < NSAVES; i++) {
        const struct save *s = saves_info(i);
        int y = 44 + i * 44;
        uint8_t c = i == slot ? WHITE : GREY;
        box(24, y, 208, 38, i == slot ? 0x3c : 0x1c); box(25, y + 1, 206, 36, BLACK);
        big((const char[2]){(char)('1' + i), 0}, 32, y + 7, i == slot ? GOLD : BROWN, 2, 3);
        if (!s->used) { text("EMPTY", 60, y + 15, c); continue; }
        text(G->game[s->setup.game].name, 60, y + 7, c);
        text("WORLD", 60, y + 21, c); stage_name(s->at, 108, y + 21, c);
        { char t[24]; run_text(s->run.frames, t); text(t, 146, y + 21, c); }
        figure(s->setup.who, 0, 0, 218, y + 36, 256);
    }
    if (news_left) centre(news, 182, GREEN);
    else centre(saves_info(slot)->used ? "A = LOAD AND PLAY" : "NOTHING SAVED HERE", 182, GOLD);
    if (resume) centre("SAVE = KEEP PAUSED GAME HERE", 194, GREY);
    centre("WHILE PLAYING:", 206, 0x1c); centre("SAVE = SAVE  REC = LOAD", 215, 0x1c);
}

static void draw_stages(void)
{
    static const uint8_t shade[4][2] = { {0x21, 0x12}, {GOLD, BROWN}, {0x3c, 0x1c}, {GREY, DARK} };
    const struct game *g = game();
    int w, l, s = col * 4 + row;
    sky();
    cloud(176, 12, 1); cloud(24, 14, 1);
    ground();
    { const char *t = "CHOOSE STAGE"; shadowed(t, 128 - length(t) * 4, 24, WHITE); }
    shadowed("WORLD", 108, 44, WHITE);
    for (w = 0; w < 8; w++) {
        shadowed((const char[2]){(char)('1' + w), 0}, 44 + w * 24, 56, w == col ? GOLD : WHITE);
        for (l = 0; l < 4; l++) {
            int k = w * 4 + l, x = 40 + w * 24, y = 82 + l * 29;
            uint8_t p[4] = {BLACK, 0, 0, BLACK};
            if (!w) shadowed((const char[2]){(char)('1' + l), 0}, 24, y + 4, l == row ? GOLD : WHITE);
            if (g->area[k] == NO_STAGE) continue;
            p[1] = shade[g->kind[k]][0]; p[2] = shade[g->kind[k]][1];
            if (k == s) { p[1] = shine() == GOLD ? WHITE : p[1]; y -= draw_clock / 8 % 4 == 1 ? 2 : 0; }
            block(0xc0, x, y, p, 1);
            if (k == s) figure(choice.who, 0, 0, x + 8, y, 256);
        }
    }
    shadowed("WORLD", 40, 192, WHITE); { char b[4]; b[0] = (char)('1' + col); b[1] = '-'; b[2] = (char)('1' + row); b[3] = 0; shadowed(b, 88, 192, WHITE); }
    shadowed(KIND[g->kind[s]], 128, 192, WHITE);
    if (choice.best[game()->keep].stage[s]) { char b[24]; best_text("BEST TIME ", choice.best[game()->keep].stage[s], b); shadowed(b, 128 - length(b) * 4, 200, GOLD); }
}

#define ROWS (NCHEATS + NCODES)
#define SHOWN 10
static void draw_cheats(void)
{
    int i, x;
    box(0, 0, NES_W, NES_H, BLACK);
    for (x = 0; x < 256; x += 16) { block(0x62, x, 0, P_CASTLE, 1); block(0x62, x, 224, P_CASTLE, 1); }
    centre("GAME GENIE", 24, GOLD);
    for (i = scroll; i < ROWS && i < scroll + SHOWN; i++) {
        int y = 42 + (i - scroll) * 14, on, there = 1;
        uint8_t c = i == cheat_row ? WHITE : GREY;
        if (i < NCHEATS) { on = cheat_on(i); there = cheat_here(game(), i); text(G->cheat[i].name, 40, y, there ? c : DARK); }
        else {
            const char *s = choice.code[i - NCHEATS];
            text("CODE", 40, y, c); text((const char[2]){(char)('1' + i - NCHEATS), 0}, 80, y, c); text(*s ? s : "--------", 96, y, c);
            on = choice.code_on[i - NCHEATS];
        }
        if (i == cheat_row) cursor(24, y);
        if (on) { coin(192, y); text("ON", 208, y, GREEN); }
        else text(there ? "OFF" : "N/A", 200, y, DARK);
    }
    if (scroll) text("<", 232, 42, GOLD);
    if (scroll + SHOWN < ROWS) text(">", 232, 42 + 14 * (SHOWN - 1), GOLD);
    box(16, 184, 224, 1, GREY);
    if (cheat_row >= NCHEATS) {
        centre("YOUR OWN CODE", 192, WHITE); centre(choice.code[cheat_row - NCHEATS][0] ? "A = ON/OFF  SELECT = EDIT" : "A = TYPE A CODE", 208, GREY);
    } else {
        x = text("CODE ", 72, 192, GREY); text(G->cheat[cheat_row].code, x, 192, GOLD);
        centre(cheat_here(game(), cheat_row) ? "A = ON/OFF     B = BACK" : "NOT IN THIS GAME", 208, GREY);
    }
}

static void draw_edit(void)
{
    const char *s = choice.code[edit_slot];
    int i, n = length(s);
    uint16_t a; uint8_t v; int was;
    draw_cheats();
    box(16, 40, 224, 176, BLACK);
    centre("TYPE A GAME GENIE CODE", 44, WHITE);
    for (i = 0; i < CODE_LEN; i++) {
        int x = 40 + i * 22;
        box(x, 84, 18, 2, i < n ? GOLD : i == n && draw_clock & 16 ? WHITE : DARK);
        if (i < n) big((const char[2]){s[i], 0}, x + 1, 64, WHITE, 2, 2);
    }
    for (i = 0; i < 16; i++) {
        int x = 40 + (i & 7) * 22, y = 106 + (i >> 3) * 24;
        if (i == letter) box(x - 1, y - 2, 19, 20, 0x16);
        big((const char[2]){KEYS[i], 0}, x + 1, y, i == letter ? WHITE : GREY, 2, 2);
    }
    if (message) centre("CODES HAVE 6 OR 8 LETTERS", 166, 0x16);
    else if (gg_decode(s, &a, &v, &was)) centre("GOOD CODE - PRESS START", 166, GREEN);
    centre("A = TYPE  B = ERASE", 184, GREY); centre("START = DONE", 198, GREY);
}

void menu_draw(uint8_t *to)
{
    draw_fb = to;
    switch (screen) {
    case GAMES: draw_games(); break;
    case STAGES: draw_stages(); break;
    case WHO: draw_who(); break;
    case SAVES: draw_saves(); break;
    case CHEATS: draw_cheats(); break;
    case EDIT: draw_edit(); break;
    default: draw_home();
    }
}

/* ---- control ------------------------------------------------------------ */
static void fix_stage(void)
{
    uint8_t *s = &choice.stage[game()->keep];
    if (*s >= NSTAGES || game()->area[*s] == NO_STAGE) *s = 0;
}

void menu_init(const struct games *g)
{
    int i, j;
    G = g;
    if (choice.magic != MAGIC || choice.game >= g->n) {
        uint8_t *p = (uint8_t *)&choice;
        for (i = 0; i < (int)sizeof choice; i++) p[i] = 0;
        choice.magic = MAGIC;
    }
    if (choice.cheats >> 11 & 1) choice.who = LUIGI;       /* a cheat in the version before */
    if (choice.who >= NLOOKS) choice.who = MARIO;
    choice.no_timer &= 1;
    choice.whole &= 1; choice.cheats &= (1u << NCHEATS) - 1;
    for (i = 0; i < NCODES; i++) {
        uint16_t a; uint8_t v; int was;
        choice.code[i][CODE_LEN] = 0;
        if (!gg_decode(choice.code[i], &a, &v, &was)) { for (j = 0; j <= CODE_LEN; j++) choice.code[i][j] = 0; choice.code_on[i] = 0; }
        choice.code_on[i] = choice.code_on[i] != 0;
    }
    fix_stage();
    menu_open(0);
}

const struct games *menu_games(void) { return G; }

void menu_open(int can_resume)
{
    screen = HOME; resume = (uint8_t)can_resume; item = can_resume ? I_RESUME : I_PLAY; news_left = 0;
    wheel.at = 0;
    leaving = 0; held = 0xff;                   /* keys already down do nothing until let go */
}

static int wrap(int v, int d, int n) { return ((v + d) % n + n) % n; }

static void move_stage(int dx, int dy)          /* to the next stage this game has, in that direction */
{
    int c = col, r = row, i;
    for (i = 0; i < 32; i++) {
        c = wrap(c, dx, 8); r = wrap(r, dy, 4);
        if (game()->area[c * 4 + r] != NO_STAGE) { col = (uint8_t)c; row = (uint8_t)r; play(TICK); return; }
        if (dx && c == col) r = wrap(r, 1, 4);
        if (dy && r == row) c = wrap(c, 1, 8);
    }
}

static void home_at(int i, const struct note *n)       /* back to the first screen */
{
    screen = HOME; item = (uint8_t)i; wheel.at = (i - (resume ? I_RESUME : I_PLAY)) * 256; play(n);
}

int menu_slot(void) { return slot; }
void menu_news(const char *s, int good) { news = s; news_left = 150; play(good ? GOOD : NOPE); }

int menu_step(uint8_t pad, int turn, int save, int hidden)
{
    uint8_t hit;
    int dx, dy;
    draw_clock++;
    if (message) message--;
    if (news_left) news_left--;
    if (screen == HOME) wheel_turn(&wheel, item - (resume ? I_RESUME : I_PLAY), ITEMS - (resume ? I_RESUME : I_PLAY));
    else if (screen == GAMES) wheel_turn(&wheel, row, G->n);
    else if (screen == WHO) wheel_turn(&wheel, row, NLOOKS);
    if (leaving == 0xff) { if (!tune) { leaving = 0; return MENU_PIANO; } return MENU_STAY; }
    if (leaving) { spin++; if (!--leaving) return resume && item == I_RESUME ? MENU_RESUME : MENU_PLAY; return MENU_STAY; }
    if (held == 0xff) { if (!pad) held = 0; return MENU_STAY; }
    hit = pad & (uint8_t)~held;
    if (pad != held) repeat = 24;
    else if (pad & 0xf0 && !--repeat) { hit = pad & 0xf0; repeat = 6; }
    held = pad;
    dx = !!(hit & NES_RIGHT) - !!(hit & NES_LEFT); dy = !!(hit & NES_DOWN) - !!(hit & NES_UP);

    switch (screen) {
    case HOME:
        dy += turn;
        if (hit & NES_SELECT) dy++;
        if (dy) {
            int lo = resume ? I_RESUME : I_PLAY;
            item = (uint8_t)(lo + wrap(item - lo, dy, ITEMS - lo)); play(TICK);
        }
        if (hidden) { play(POP); leaving = 0xff; break; }
        if (!(hit & (NES_A | NES_START))) break;
        if (item == I_PLAY || item == I_RESUME) { play(LEAP); spin = draw_clock; leaving = 30; break; }
        play(GOOD);
        if (item == I_GAME) { screen = GAMES; row = choice.game; wheel.at = row * 256; }
        else if (item == I_STAGE) { screen = STAGES; col = choice.stage[game()->keep] / 4; row = choice.stage[game()->keep] % 4; }
        else if (item == I_WHO) { screen = WHO; row = choice.who; wheel.at = row * 256; }
        else if (item == I_SAVES) screen = SAVES;
        else if (item == I_TIMER) choice.no_timer ^= 1;
        else screen = CHEATS;
        break;
    case GAMES:
        dy += turn;
        if (dy) { row = (uint8_t)wrap(row, dy, G->n); play(TICK); }
        if (hit & NES_B) home_at(I_GAME, BACK);
        else if (hit & (NES_A | NES_START)) { choice.game = row; fix_stage(); home_at(I_PLAY, GOOD); }
        break;
    case STAGES:
        dx += turn;
        if (dx) move_stage(dx > 0 ? 1 : -1, 0);
        if (dy) move_stage(0, dy);
        if (hit & NES_B) home_at(I_STAGE, BACK);
        else if (hit & (NES_A | NES_START)) { choice.stage[game()->keep] = (uint8_t)(col * 4 + row); home_at(I_PLAY, GOOD); }
        break;
    case WHO:
        dx += turn + dy;
        if (dx) { row = (uint8_t)wrap(row, dx, NLOOKS); play(TICK); }
        if (hit & NES_B) home_at(I_WHO, BACK);
        else if (hit & (NES_A | NES_START)) { choice.who = row; home_at(I_PLAY, GOOD); }
        break;
    case SAVES:
        dy += turn;
        if (dy) { slot = (uint8_t)wrap(slot, dy, NSAVES); news_left = 0; play(TICK); }
        if (hit & NES_B) { home_at(I_SAVES, BACK); break; }
        if ((save || hit & NES_SELECT) && resume) return MENU_SAVE;
        if (hit & (NES_A | NES_START)) { if (saves_info(slot)->used) return MENU_LOAD; play(NOPE); }
        break;
    case CHEATS:
        dy += turn;
        if (dy) {
            cheat_row = (uint8_t)wrap(cheat_row, dy, ROWS); play(TICK);
            if (cheat_row < scroll) scroll = cheat_row;
            if (cheat_row >= scroll + SHOWN) scroll = (uint8_t)(cheat_row - SHOWN + 1);
        }
        if (hit & (NES_B | NES_START)) { home_at(I_GENIE, BACK); break; }
        if (cheat_row < NCHEATS) {
            if (hit & NES_A) {
                if (!cheat_here(game(), cheat_row)) play(NOPE);
                else { choice.cheats ^= (uint16_t)(1u << cheat_row); play(cheat_on(cheat_row) ? GOOD : BACK); }
            }
        } else {
            int c = cheat_row - NCHEATS;
            if (hit & NES_SELECT || (hit & NES_A && !choice.code[c][0])) { edit_slot = (uint8_t)c; screen = EDIT; message = 0; play(GOOD); }
            else if (hit & NES_A) { choice.code_on[c] ^= 1; play(choice.code_on[c] ? GOOD : BACK); }
        }
        break;
    case EDIT: {
        char *s = choice.code[edit_slot];
        int n = length(s);
        uint16_t a; uint8_t v; int was;
        dx += turn;
        if (dx) { letter = (uint8_t)wrap(letter, dx, 16); play(TICK); }
        if (dy) { letter ^= 8; play(TICK); }
        if (hit & NES_A) { if (n < CODE_LEN) { s[n] = KEYS[letter]; s[n + 1] = 0; play(TICK); } else play(NOPE); }
        if (hit & NES_B && n) { s[n - 1] = 0; play(BACK); }
        else if (hit & (NES_B | NES_START)) {
            if (!n || gg_decode(s, &a, &v, &was)) { choice.code_on[edit_slot] = n > 0; screen = CHEATS; play(n ? GOOD : BACK); }
            else { message = 120; play(NOPE); }
        }
        break; }
    }
    return MENU_STAY;
}
