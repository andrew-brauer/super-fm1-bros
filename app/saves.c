/* SPDX-License-Identifier: MPL-2.0 */
#include "saves.h"
#include "squeeze.h"
#include "hal.h"
#include "nes.h"
#define MAGIC 0x3153414du                       /* change it when nes_state or struct save changes */
#define ROOM 3840u                              /* the most the FM-1's store takes */
static NES_BIG struct {
    uint32_t magic;
    uint32_t rom[NSAVES];                       /* which program: a save only fits the game it came from */
    uint16_t size[NSAVES];
    struct save info[NSAVES];
    uint8_t data[ROOM - 4 - NSAVES * (6 + sizeof(struct save)) - 8];       /* the packed states, one after another */
} box __attribute__((aligned(4)));
_Static_assert(sizeof box <= ROOM, "too big to store");
static NES_BIG uint8_t state[NES_STATE_MAX], held[NES_STATE_MAX], packed[sizeof box.data];
static uint32_t size;
static struct run held_run;
static const struct games *all;
extern const struct games *menu_games(void);

static void clear(void) { uint8_t *p = (uint8_t *)&box; uint32_t i; for (i = 0; i < sizeof box; i++) p[i] = 0; box.magic = MAGIC; }

static uint32_t rom_id(int game)
{
    const struct game *g = &all->game[game];
    uint32_t i, h = 0x811c9dc5u;
    for (i = 0; i < g->size; i++) h = (h ^ g->rom[i]) * 0x01000193u;
    return h;
}

void saves_init(void)
{
    uint32_t i, sum = 0;
    all = menu_games();
    size = nes_state(0, -1);
    if (hal_load(HAL_SAVES, &box, sizeof box) < 4 || box.magic != MAGIC) clear();
    for (i = 0; i < NSAVES; i++) {
        struct save *s = &box.info[i];
        sum += box.size[i];
        if (!s->used) continue;
        if (s->setup.game >= all->n || rom_id(s->setup.game) != box.rom[i]) {
            int g;                              /* the list of games may have changed order */
            for (g = 0; g < all->n && rom_id(g) != box.rom[i]; g++) {}
            if (g < all->n) s->setup.game = (uint8_t)g; else s->used = 0;
        }
    }
    if (sum > sizeof box.data) clear();
}

const struct save *saves_info(int slot) { return &box.info[slot]; }

static uint32_t start(int slot) { uint32_t n = 0; int i; for (i = 0; i < slot; i++) n += box.size[i]; return n; }

int saves_put(int slot, const struct setup *s)
{
    const struct game *g = &all->game[s->game];
    uint32_t i, at = start(slot), end = at + box.size[slot], total = start(NSAVES), n;
    nes_state(state, 0);
    n = squeeze(state, size, packed, sizeof box.data - (total - box.size[slot]));
    if (!n) return -1;
    if (at + n > end) for (i = total; i-- > end;) box.data[i + at + n - end] = box.data[i];       /* make room, or close up */
    else for (i = end; i < total; i++) box.data[i + at + n - end] = box.data[i];
    for (i = 0; i < n; i++) box.data[at + i] = packed[i];
    box.size[slot] = (uint16_t)n; box.rom[slot] = rom_id(s->game);
    box.info[slot].setup = *s; box.info[slot].run = run; box.info[slot].used = 1;
    box.info[slot].at = (uint8_t)(g->ram[0] ? nes_peek(g->ram[0]) * 4 + nes_peek(g->ram[2]) : 0);
    return hal_save(HAL_SAVES, &box, (uint32_t)(box.data - (uint8_t *)&box) + start(NSAVES)) ? 1 : 0;
}

int saves_get(int slot, struct setup *s)
{
    const struct save *b = &box.info[slot];
    if (!b->used || launch_load(&b->setup)) return -1;
    unsqueeze(box.data + start(slot), box.size[slot], state, size);
    nes_state(state, 1);
    *s = b->setup; run = b->run; run.helped |= 4;
    return 0;
}

void saves_hold(void) { nes_state(held, 0); held_run = run; }
int  saves_release(const struct setup *s)
{
    if (launch_load(s)) return -1;
    nes_state(held, 1); run = held_run;
    return 0;
}
