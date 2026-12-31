/* SPDX-License-Identifier: MPL-2.0 */
#include "pack.h"

const struct games *pack_open(const uint8_t *pack)
{
    static struct game game[PACK_GAMES];
    static struct cheat cheat[NCHEATS];
    static struct games all;
    const uint8_t *volatile where = pack;            /* the block is filled in after compiling: read it, assume nothing */
    const uint8_t *p = where;
    const struct pack_head *h = (const struct pack_head *)p;
    const struct pack_cheat *c;
    int i, k;
    for (i = 0; i < 8; i++) if (h->magic[i] != PACK_MAGIC[i]) return 0;
    if (h->version != PACK_VERSION || !h->n || h->n > PACK_GAMES || h->used > PACK_ROOM) return 0;
    c = (const struct pack_cheat *)(p + h->cheats);
    for (i = 0; i < NCHEATS; i++) { cheat[i].name = c[i].name; cheat[i].code = c[i].code; }
    for (i = 0; i < h->n; i++) {
        const struct pack_game *s = (const struct pack_game *)(p + h->games) + i;
        struct game *g = &game[i];
        g->name = s->name; g->by = s->by; g->about[0] = s->about[0]; g->about[1] = s->about[1];
        g->rom = p + s->rom; g->size = s->size;
        g->patch = (const struct patch *)(p + s->patch);
        g->pic = s->pic ? p + s->pic : 0;
        g->keep = s->keep & 15;
        for (k = 0; k < NSTAGES; k++) { g->area[k] = s->area[k]; g->kind[k] = s->kind[k]; }
        for (k = 0; k <= NCHEATS; k++) g->first[k] = s->first[k];
        for (k = 0; k < 5; k++) { g->ram[k] = s->ram[k]; g->look[k] = s->look[k]; }
    }
    all.game = game; all.cheat = cheat; all.n = h->n;
    all.pic_rgb = (const uint16_t *)(p + h->rgb); all.pic_dim = p + h->dim;
    return &all;
}
