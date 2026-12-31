/* SPDX-License-Identifier: MPL-2.0 */
/* fm1-base's own storage code with app.h's layout, on a simulated flash: the choices the version before saved are still
   there, and a power cut at any moment leaves both things readable, as they were or as saved.
   clang -Ifm1-base/include -Ifm1-base tests/store_test.c -o store_test && ./store_test
   (with -DBEFORE: the version before; it writes FILE, which the test then starts from: ./store_test FILE) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t nor[0x100000]; static int fail_after = -1;
static int cut(void) { if (!fail_after) return 1; if (fail_after > 0) fail_after--; return 0; }
static int st_read(uint32_t o, void *d, uint32_t n) { memcpy(d, nor + o, n); return 0; }
static int st_erase(uint32_t o) { if (o < 0xDC000 || o > 0xFE000 || (o > 0xDD000 && o < 0xFC000)) { printf("erase at %x\n", o); exit(1); } if (cut()) return -9; memset(nor + o, 0xff, 4096); return 0; }
static int st_prog(uint32_t o, const void *s, uint32_t n) { uint32_t i; if (cut()) return -9; for (i = 0; i < n; i++) nor[o + i] &= ((const uint8_t *)s)[i]; return 0; }
#include "plat.h"
#ifdef BEFORE
enum { OBJ_PANEL, OBJ_CHOICE, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u, 0xFC000u}
#include "device/storage.c"
int main(int c, char **v)
{
    static uint8_t p[56]; int i; FILE *f;
    memset(nor, 0xff, sizeof nor);
    for (i = 1; i <= 3; i++) { memset(p, i, sizeof p); if (st_save(OBJ_CHOICE, p, sizeof p)) return 1; }
    f = fopen(v[c - 1], "wb"); fwrite(nor, 1, sizeof nor, f); return fclose(f);
}
#else
enum { OBJ_PANEL, OBJ_CHOICE, OBJ_SAVES, OBJ_NOBJ };
#define APP_STORE_MAP {0xDC000u, 0xFC000u, 0xFC000u}
#define APP_STORE_POOL
#define APP_STORE_POOL_BASE 0xFC000u
#define APP_STORE_POOL_N 3u
#define APP_STORE_POOL_OLD 3u
#define APP_STORE_POOL_OBJ0 OBJ_CHOICE
#define APP_STORE_POOL_OBJN 2u
#include "device/storage.c"
static uint8_t a[3840], b[3840];
static int all(const uint8_t *p, uint32_t n, int x) { while (n--) if (p[n] != x) return 0; return 1; }
int main(int c, char **v)
{
    int i, k, bad = 0, now[3] = {0, 3, -1}, cuts = 0; uint32_t size[3] = {0, 1148, 3840}; FILE *f = fopen(v[c - 1], "rb");
    if (!f || fread(nor, 1, sizeof nor, f) != sizeof nor) return 1;
    if (st_pool_boot()) { puts("boot: not all in the pool"); bad++; }
    if (st_load(OBJ_CHOICE, b, sizeof b) != 56 || !all(b, 56, 3)) { puts("the old choices are lost"); bad++; }
    if (st_load(OBJ_SAVES, b, sizeof b) >= 0) { puts("saves out of nowhere"); bad++; }
    srand(5);
    for (i = 0; i < 4000; i++) {
        int obj = 1 + (rand() & 1), x = rand() & 127, r;
        memset(a, x, size[obj]);
        fail_after = i % 3 ? -1 : rand() % 20;
        r = st_save((uint32_t)obj, a, size[obj]);
        if (fail_after == 0) cuts++;
        fail_after = -1; st_pool_scan = APP_STORE_POOL_OLD; st_pool_boot();                      /* power on again */
        for (k = 1; k < 3; k++) {
            int n = st_load((uint32_t)k, b, sizeof b), was = now[k];
            if (k == obj && n > 0 && (uint32_t)n == size[k] && all(b, size[k], x)) { now[k] = x; continue; }
            if (k == obj && !r) { printf("save %d: said saved, is not\n", i); bad++; }
            if (was < 0 ? n >= 0 : n <= 0 || !all(b, (uint32_t)n, was)) { printf("save %d: object %d lost\n", i, k); bad++; }
        }
        if (bad > 5) break;
    }
    printf("%d saves, %d of them cut off, %d wrong\n", i, cuts, bad); return bad != 0;
}
#endif
