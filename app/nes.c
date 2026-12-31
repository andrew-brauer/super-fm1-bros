/* SPDX-License-Identifier: MPL-2.0 */
/* NES core: 2A03 CPU + APU, 2C02 PPU (scanline renderer), mapper 0.
 *
 * Time is counted in PPU dots (3 per CPU cycle), rebased every frame, so only
 * 32-bit integers are used. That matters on the FM-1: the chip has a known
 * erratum around inlined 32x32->64 multiplies, and doubles are software. */
#include "nes.h"

typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
typedef uint32_t u32; typedef int32_t s32;

/* ---- state -------------------------------------------------------------- */
static NES_BIG u8 prg[0x8000];
static NES_BIG u8 chr[0x2000];
static NES_BIG u8 chr_px[512][64];      /* CHR decoded to one byte per pixel */
static u8  ram[0x800], vram[0x800], oam[256], pal[32];
static u16 prg_mask;
static u8  chr_ram, vertical;

static s32 dot;                   /* dots since the start of this frame */
static u8  nmi, irq_frame, irq_dmc, odd;
static int bad_op = -1;

static struct { u16 pc; u8 a, x, y, s, n, z, c, v, i, d; } R;

static u16 pv, pt;                /* loopy v and t */
static u8  px, pw, ctrl, mask, status, rdbuf, oamaddr, bus;
static s32 s0_dot;                /* dot at which sprite 0 hits, or NO_HIT */
#define NO_HIT 0x7fffffff

static u8 pad_now, pad_shift, pad_strobe;

static void apu_sync(void);
static u8   apu_read(void);
static void apu_write(u16 a, u8 d);

/* ---- PPU ---------------------------------------------------------------- */
static void decode_row(u32 a)
{
    u32 lo = chr[a & ~8u], hi = chr[a | 8u], i;
    u8 *o = &chr_px[a >> 4][(a & 7) * 8];
    for (i = 0; i < 8; i++)
        o[i] = (u8)(((lo >> (7 - i)) & 1) | (((hi >> (7 - i)) & 1) << 1));
}

static u32 nt_addr(u32 a)
{
    return vertical ? (a & 0x7ff) : ((a & 0x3ff) | ((a >> 1) & 0x400));
}

static u32 pal_addr(u32 a)
{
    a &= 31;
    return (a & 0x13) == 0x10 ? a & 0x0f : a;
}

static u8 ppu_mem_read(u32 a)
{
    a &= 0x3fff;
    if (a < 0x2000) return chr[a];
    return vram[nt_addr(a)];
}

static void ppu_mem_write(u32 a, u8 d)
{
    a &= 0x3fff;
    if (a < 0x2000) {
        if (chr_ram) { chr[a] = d; decode_row(a); }
    } else if (a < 0x3f00) {
        vram[nt_addr(a)] = d;
    } else {
        pal[pal_addr(a)] = d & 0x3f;
    }
}

static u8 ppu_read(u32 r)
{
    switch (r & 7) {
    case 2: {
        u8 s = (u8)((status & 0xc0) | (bus & 0x1f) | (status & 0x20));
        if (dot >= s0_dot) s |= 0x40;
        status &= 0x7f;
        pw = 0;
        return bus = s;
    }
    case 4: return bus = oam[oamaddr];
    case 7: {
        u32 a = pv & 0x3fff;
        u8 d;
        if (a >= 0x3f00) { d = pal[pal_addr(a)]; rdbuf = vram[nt_addr(a)]; }
        else             { d = rdbuf; rdbuf = ppu_mem_read(a); }
        pv = (u16)((pv + ((ctrl & 4) ? 32 : 1)) & 0x7fff);
        return bus = d;
    }
    }
    return bus;
}

static void ppu_write(u32 r, u8 d)
{
    bus = d;
    switch (r & 7) {
    case 0:
        if (!(ctrl & 0x80) && (d & 0x80) && (status & 0x80)) nmi = 1;
        ctrl = d;
        pt = (u16)((pt & ~0x0c00) | ((d & 3) << 10));
        break;
    case 1: mask = d; break;
    case 3: oamaddr = d; break;
    case 4: oam[oamaddr++] = d; break;
    case 5:
        if (!pw) { pt = (u16)((pt & ~0x001f) | (d >> 3)); px = d & 7; }
        else pt = (u16)((pt & ~0x73e0) | ((d & 7) << 12) | ((d & 0xf8) << 2));
        pw ^= 1;
        break;
    case 6:
        if (!pw) pt = (u16)((pt & 0x00ff) | ((d & 0x3f) << 8));
        else { pt = (u16)((pt & 0x7f00) | d); pv = pt; }
        pw ^= 1;
        break;
    case 7:
        ppu_mem_write(pv, d);
        pv = (u16)((pv + ((ctrl & 4) ? 32 : 1)) & 0x7fff);
        break;
    }
}

static void inc_vert(void)
{
    if ((pv & 0x7000) != 0x7000) { pv += 0x1000; return; }
    pv &= 0x0fff;
    {
        u32 y = (pv >> 5) & 31;
        if (y == 29) { y = 0; pv ^= 0x0800; }
        else if (y == 31) y = 0;
        else y++;
        pv = (u16)((pv & ~0x03e0) | (y << 5));
    }
}

static void draw_line(s32 line, u8 *out)
{
    static u8 bgbuf[256 + 24];
    static u8 sp[256];            /* colour | 0x20 behind | 0x40 sprite 0 */
    u8 *bg = bgbuf + 8;
    u8 lut[32];
    s32 h = (ctrl & 0x20) ? 16 : 8;
    u32 i, k, count = 0, have = 0;
    u8 grey = (mask & 1) ? 0x30 : 0x3f;

    /* Skipped frames only need pixels where sprite 0 could still hit. */
    if (!out) {
        s32 r = line - 1 - oam[0];
        if (s0_dot != NO_HIT || (mask & 0x18) != 0x18 || r < 0 || r >= h) return;
    }

    /* background */
    if (mask & 0x08) {
        u32 v = pv, fy = (v >> 12) & 7, base = (ctrl & 0x10) ? 256 : 0;
        u8 *o = bg - px;
        for (i = 0; i < 33; i++, o += 8) {
            u32 t = vram[nt_addr(0x2000 | (v & 0xfff))];
            u32 at = vram[nt_addr(0x23c0 | (v & 0xc00) | ((v >> 4) & 0x38) | ((v >> 2) & 7))];
            u8 p = (u8)(((at >> (((v >> 4) & 4) | (v & 2))) & 3) << 2);
            const u8 *s = &chr_px[base + t][fy * 8];
            for (k = 0; k < 8; k++) o[k] = s[k] ? (u8)(s[k] | p) : 0;
            if ((v & 31) == 31) v = (v & ~31u) ^ 0x400; else v++;
        }
        if (!(mask & 0x02)) for (i = 0; i < 8; i++) bg[i] = 0;
    } else {
        for (i = 0; i < 256; i++) bg[i] = 0;
    }

    /* sprites: the lowest OAM index wins, even when it is behind background */
    if (mask & 0x10) {
        for (i = 0; i < 64; i++) {
            const u8 *e = &oam[i * 4];
            s32 r = line - 1 - e[0];
            u32 t, x, flip;
            const u8 *s;
            u8 tag;
            if (r < 0 || r >= h) continue;
            if (count++ == 8) { status |= 0x20; break; }
            if (!have) { have = 1; for (k = 0; k < 256; k++) sp[k] = 0; }
            if (e[2] & 0x80) r = h - 1 - r;
            if (h == 16) t = ((e[1] & 1) ? 256u : 0u) + (e[1] & 0xfeu) + (u32)(r >> 3);
            else         t = ((ctrl & 8) ? 256u : 0u) + e[1];
            s = &chr_px[t][(r & 7) * 8];
            flip = (e[2] & 0x40) ? 7 : 0;
            tag = (u8)(0x10 | ((e[2] & 3) << 2) | (e[2] & 0x20) << 0 | (i == 0 ? 0x40 : 0));
            for (k = 0, x = e[3]; k < 8 && x < 256; k++, x++) {
                u8 c = s[k ^ flip];
                if (c && !sp[x]) sp[x] = tag | c;
            }
        }
        if (have) {
            if (!(mask & 0x04)) for (i = 0; i < 8; i++) sp[i] = 0;
            for (i = 0; i < 256; i++) {
                u8 c = sp[i];
                if (!c) continue;
                if ((c & 0x40) && bg[i] && i != 255 && s0_dot == NO_HIT)
                    s0_dot = line * 341 + (s32)i + 2;
                if (!(c & 0x20) || !bg[i]) bg[i] = c & 0x1f;
            }
        }
    }

    if (!out) return;
    for (i = 0; i < 32; i++) lut[i] = pal[(i & 3) ? i : 0] & grey;
    for (i = 0; i < 256; i++) out[i] = lut[bg[i]];
}

/* ---- CPU bus ------------------------------------------------------------ */
static u8 rd(u16 a)
{
    if (a >= 0x8000) return prg[a & prg_mask];
    if (a < 0x2000)  return ram[a & 0x7ff];
    if (a < 0x4000)  return ppu_read(a);
    if (a == 0x4015) return apu_read();
    if (a == 0x4016) {
        u8 b;
        if (pad_strobe) pad_shift = pad_now;
        b = pad_shift & 1;
        if (!pad_strobe) pad_shift = (u8)((pad_shift >> 1) | 0x80);
        return 0x40 | b;
    }
    if (a == 0x4017) return 0x40;
    return (u8)(a >> 8);          /* open bus */
}

static void wr(u16 a, u8 d)
{
    if (a < 0x2000) { ram[a & 0x7ff] = d; return; }
    if (a < 0x4000) { ppu_write(a, d); return; }
    if (a == 0x4014) {
        u32 i, p = (u32)d << 8;
        for (i = 0; i < 256; i++) oam[(u8)(oamaddr + i)] = rd((u16)(p + i));
        dot += 513 * 3;
        return;
    }
    if (a == 0x4016) {
        if (d & 1) pad_shift = pad_now;
        else if (pad_strobe) pad_shift = pad_now;
        pad_strobe = d & 1;
        return;
    }
    if (a < 0x4018) apu_write(a, d);
}

uint8_t nes_peek(uint16_t a)
{
    return a < 0x2000 ? ram[a & 0x7ff] : a >= 0x8000 ? prg[a & prg_mask] : 0;
}

/* ---- CPU ---------------------------------------------------------------- */
static const u8 cycles[256] = {
    7,6,2,8,3,3,5,5,3,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,4,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,3,2,2,2,3,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    6,6,2,8,3,3,5,5,4,2,2,2,5,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,6,2,6,4,4,4,4,2,5,2,5,5,5,5,5,
    2,6,2,6,3,3,3,3,2,2,2,2,4,4,4,4, 2,5,2,5,4,4,4,4,2,4,2,4,4,4,4,4,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7,
    2,6,2,8,3,3,5,5,2,2,2,2,4,4,6,6, 2,5,2,8,4,4,6,6,2,4,2,7,4,4,7,7 };

#define PUSH(b) (ram[0x100 | s--] = (u8)(b))
#define POP()   (ram[0x100 | ++s])
#define SETNZ(b) (n = z = (u8)(b))
#define FLAGS(b) ((n & 0x80) | (v ? 0x40 : 0) | 0x20 | (b) | (R.d ? 8 : 0) | \
                  (R.i ? 4 : 0) | (z ? 0 : 2) | (c ? 1 : 0))
#define CROSS(base, idx) do { if (((base) ^ (u16)((base) + (idx))) & 0xff00) dot += 3; } while (0)

/* effective addresses; the R variants pay for a page crossing */
#define IMM()  (pc++)
#define ZP()   (rd(pc++))
#define ZPX()  ((u8)(rd(pc++) + x))
#define ZPY()  ((u8)(rd(pc++) + y))
#define ABS()  (pc += 2, (u16)(rd((u16)(pc - 2)) | rd((u16)(pc - 1)) << 8))
#define EA(e)  (ea = (u16)(e))
#define ABSI(i)  (EA(ABS()), ea = (u16)(ea + (i)))
#define ABSIR(i) do { EA(ABS()); CROSS(ea, i); ea = (u16)(ea + (i)); } while (0)
#define INDX() do { t = (u8)(rd(pc++) + x); ea = (u16)(ram[t] | ram[(u8)(t + 1)] << 8); } while (0)
#define INDY() do { t = rd(pc++); ea = (u16)(ram[t] | ram[(u8)(t + 1)] << 8); ea = (u16)(ea + y); } while (0)
#define INDYR() do { t = rd(pc++); ea = (u16)(ram[t] | ram[(u8)(t + 1)] << 8); CROSS(ea, y); ea = (u16)(ea + y); } while (0)

#define DO_ADC(m) do { u32 m_ = (m), r_ = a + m_ + c; v = (u8)((~(a ^ m_) & (a ^ r_)) & 0x80); \
                       c = (u8)(r_ >> 8); a = (u8)r_; SETNZ(a); } while (0)
#define DO_CMP(r, m) do { u32 r_ = (u32)(r) - (m); c = (u8)(((r_ >> 8) & 1) ^ 1); SETNZ(r_); } while (0)
#define BRANCH(cond) do { s8 o_ = (s8)rd(pc++); if (cond) { u16 to_ = (u16)(pc + o_); \
                       dot += ((to_ ^ pc) & 0xff00) ? 6 : 3; pc = to_; } } while (0)

/* the eight ALU operand modes share one shape */
#define ALU(op, OP) \
    case op + 0x01: INDX();   OP(rd(ea)); break; \
    case op + 0x05: EA(ZP());  OP(rd(ea)); break; \
    case op + 0x09: EA(IMM()); OP(rd(ea)); break; \
    case op + 0x0d: EA(ABS()); OP(rd(ea)); break; \
    case op + 0x11: INDYR();  OP(rd(ea)); break; \
    case op + 0x15: EA(ZPX()); OP(rd(ea)); break; \
    case op + 0x19: ABSIR(y); OP(rd(ea)); break; \
    case op + 0x1d: ABSIR(x); OP(rd(ea)); break;
#define ORA_(m) (a |= (m), SETNZ(a))
#define AND_(m) (a &= (m), SETNZ(a))
#define EOR_(m) (a ^= (m), SETNZ(a))
#define LDA_(m) (a = (m), SETNZ(a))
#define ADC_(m) DO_ADC(m)
#define SBC_(m) DO_ADC((u8)~(m))
#define CMP_(m) DO_CMP(a, m)

#define RMW(op, OP) \
    case op + 0x06: EA(ZP());  t = rd(ea); OP; wr(ea, t); break; \
    case op + 0x0e: EA(ABS()); t = rd(ea); OP; wr(ea, t); break; \
    case op + 0x16: EA(ZPX()); t = rd(ea); OP; wr(ea, t); break; \
    case op + 0x1e: ABSI(x);  t = rd(ea); OP; wr(ea, t); break;
#define ASL_ (c = t >> 7, t = (u8)(t << 1), SETNZ(t))
#define LSR_ (c = t & 1, t >>= 1, SETNZ(t))
#define ROL_ do { u8 o_ = c; c = t >> 7; t = (u8)((t << 1) | o_); SETNZ(t); } while (0)
#define ROR_ do { u8 o_ = c; c = t & 1; t = (u8)((t >> 1) | (o_ << 7)); SETNZ(t); } while (0)

static void cpu_run(s32 until)
{
    u16 pc = R.pc, ea;
    u8 a = R.a, x = R.x, y = R.y, s = R.s, n = R.n, z = R.z, c = R.c, v = R.v, t;

    while (dot < until) {
        u8 op;
        if (nmi || ((irq_frame | irq_dmc) && !R.i)) {
            u16 vec = nmi ? 0xfffa : 0xfffe;
            nmi = 0;
            PUSH(pc >> 8); PUSH(pc); PUSH(FLAGS(0));
            R.i = 1;
            pc = (u16)(rd(vec) | rd((u16)(vec + 1)) << 8);
            dot += 21;
        }
        op = rd(pc++);
        dot += cycles[op] * 3;
        switch (op) {
        ALU(0x00, ORA_) ALU(0x20, AND_) ALU(0x40, EOR_) ALU(0x60, ADC_)
        ALU(0xa0, LDA_) ALU(0xc0, CMP_) ALU(0xe0, SBC_)
        RMW(0x00, ASL_) RMW(0x20, ROL_) RMW(0x40, LSR_) RMW(0x60, ROR_)
        RMW(0xc0, (t--, SETNZ(t))) RMW(0xe0, (t++, SETNZ(t)))
        case 0x0a: t = a; ASL_; a = t; break;
        case 0x2a: t = a; ROL_; a = t; break;
        case 0x4a: t = a; LSR_; a = t; break;
        case 0x6a: t = a; ROR_; a = t; break;

        case 0x81: INDX();    wr(ea, a); break;
        case 0x85: EA(ZP());  wr(ea, a); break;
        case 0x8d: EA(ABS()); wr(ea, a); break;
        case 0x91: INDY();    wr(ea, a); break;
        case 0x95: EA(ZPX()); wr(ea, a); break;
        case 0x99: ABSI(y);   wr(ea, a); break;
        case 0x9d: ABSI(x);   wr(ea, a); break;
        case 0x86: EA(ZP());  wr(ea, x); break;
        case 0x8e: EA(ABS()); wr(ea, x); break;
        case 0x96: EA(ZPY()); wr(ea, x); break;
        case 0x84: EA(ZP());  wr(ea, y); break;
        case 0x8c: EA(ABS()); wr(ea, y); break;
        case 0x94: EA(ZPX()); wr(ea, y); break;

        case 0xa2: EA(IMM()); x = rd(ea); SETNZ(x); break;
        case 0xa6: EA(ZP());  x = rd(ea); SETNZ(x); break;
        case 0xae: EA(ABS()); x = rd(ea); SETNZ(x); break;
        case 0xb6: EA(ZPY()); x = rd(ea); SETNZ(x); break;
        case 0xbe: ABSIR(y);  x = rd(ea); SETNZ(x); break;
        case 0xa0: EA(IMM()); y = rd(ea); SETNZ(y); break;
        case 0xa4: EA(ZP());  y = rd(ea); SETNZ(y); break;
        case 0xac: EA(ABS()); y = rd(ea); SETNZ(y); break;
        case 0xb4: EA(ZPX()); y = rd(ea); SETNZ(y); break;
        case 0xbc: ABSIR(x);  y = rd(ea); SETNZ(y); break;

        case 0xe0: EA(IMM()); DO_CMP(x, rd(ea)); break;
        case 0xe4: EA(ZP());  DO_CMP(x, rd(ea)); break;
        case 0xec: EA(ABS()); DO_CMP(x, rd(ea)); break;
        case 0xc0: EA(IMM()); DO_CMP(y, rd(ea)); break;
        case 0xc4: EA(ZP());  DO_CMP(y, rd(ea)); break;
        case 0xcc: EA(ABS()); DO_CMP(y, rd(ea)); break;
        case 0x24: EA(ZP());  t = rd(ea); n = t; v = t & 0x40; z = a & t; break;
        case 0x2c: EA(ABS()); t = rd(ea); n = t; v = t & 0x40; z = a & t; break;

        case 0xaa: x = a; SETNZ(x); break;
        case 0xa8: y = a; SETNZ(y); break;
        case 0x8a: a = x; SETNZ(a); break;
        case 0x98: a = y; SETNZ(a); break;
        case 0xba: x = s; SETNZ(x); break;
        case 0x9a: s = x; break;
        case 0xe8: x++; SETNZ(x); break;
        case 0xca: x--; SETNZ(x); break;
        case 0xc8: y++; SETNZ(y); break;
        case 0x88: y--; SETNZ(y); break;

        case 0x18: c = 0; break;
        case 0x38: c = 1; break;
        case 0x58: R.i = 0; break;
        case 0x78: R.i = 1; break;
        case 0xb8: v = 0; break;
        case 0xd8: R.d = 0; break;
        case 0xf8: R.d = 1; break;

        case 0x10: BRANCH(!(n & 0x80)); break;
        case 0x30: BRANCH(n & 0x80); break;
        case 0x50: BRANCH(!v); break;
        case 0x70: BRANCH(v); break;
        case 0x90: BRANCH(!c); break;
        case 0xb0: BRANCH(c); break;
        case 0xd0: BRANCH(z); break;
        case 0xf0: BRANCH(!z); break;

        case 0x48: PUSH(a); break;
        case 0x68: a = POP(); SETNZ(a); break;
        case 0x08: PUSH(FLAGS(0x10)); break;
        case 0x40:
        case 0x28:
            t = POP();
            n = t; v = t & 0x40; R.d = t & 8; R.i = t & 4; z = !(t & 2); c = t & 1;
            if (op == 0x40) { pc = POP(); pc = (u16)(pc | POP() << 8); }
            break;
        case 0x4c: pc = ABS(); break;
        case 0x6c: EA(ABS()); pc = (u16)(rd(ea) | rd((u16)((ea & 0xff00) | (u8)(ea + 1))) << 8); break;
        case 0x20: EA(ABS()); pc--; PUSH(pc >> 8); PUSH(pc); pc = ea; break;
        case 0x60: pc = POP(); pc = (u16)(pc | POP() << 8); pc++; break;
        case 0x00:
            pc++;
            PUSH(pc >> 8); PUSH(pc); PUSH(FLAGS(0x10));
            R.i = 1;
            pc = (u16)(rd(0xfffe) | rd(0xffff) << 8);
            break;
        case 0xea: break;
        default:                  /* undocumented: not used by licensed games */
            if (bad_op < 0) bad_op = op;
            break;
        }
    }
    R.pc = pc; R.a = a; R.x = x; R.y = y; R.s = s; R.n = n; R.z = z; R.c = c; R.v = v;
}

/* ---- APU ---------------------------------------------------------------- */
/* Every channel adds level*cycles to an accumulator; dividing by the length of
 * the output sample box-filters it, which keeps high notes from aliasing. */
typedef struct {
    u8 r0, enabled, len, env_start, env_div, env_vol;   /* shared with noise */
    u8 r1, sweep_div, sweep_reload, step;
    u16 period; s32 timer;
} chan;

static chan sq[2], nz;
static struct { u8 r0, enabled, len, linear, reload, step; u16 period; s32 timer; } tri;
static u16 lfsr;
static struct { u8 r0, level, addr, length, shift, bits, silence, buf, full; u16 cur, left; s32 timer; } dmc;
static u8  seq5, seq_inhibit, seq_step;
static s32 seq_left, apu_dot, smp_left, smp_len, dc;
static u32 smp_frac;
static s32 acc_sq, acc_tri, acc_nz, acc_dmc;

/* 1789772.73 / (24 MHz / 544) CPU cycles per output sample, 16.16 */
#define SMP_STEP 2658676u

static const u8 len_tab[32] = { 10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,
                                12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30 };
static const u8 duty_tab[4] = { 0x02, 0x06, 0x1e, 0xf9 };
static const u16 nz_tab[16] = { 4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068 };
static const u16 dmc_tab[16] = { 428,380,340,320,286,254,226,214,190,160,142,128,106,84,72,54 };

static u32 sweep_target(int i)
{
    u32 p = sq[i].period, d = p >> (sq[i].r1 & 7);
    if (sq[i].r1 & 8) return p - d - (i == 0 ? 1u : 0u);   /* may wrap: caller checks */
    return p + d;
}

static int sq_level(int i)
{
    chan *q = &sq[i];
    if (!q->len || q->period < 8) return 0;
    if (!(q->r1 & 8) && sweep_target(i) > 0x7ff) return 0;
    return (q->r0 & 0x10) ? q->r0 & 15 : q->env_vol;
}

static void clock_env(chan *q)
{
    if (q->env_start) { q->env_start = 0; q->env_vol = 15; q->env_div = q->r0 & 15; }
    else if (q->env_div) q->env_div--;
    else {
        q->env_div = q->r0 & 15;
        if (q->env_vol) q->env_vol--;
        else if (q->r0 & 0x20) q->env_vol = 15;
    }
}

static void clock_quarter(void)
{
    clock_env(&sq[0]); clock_env(&sq[1]); clock_env(&nz);
    if (tri.reload) tri.linear = tri.r0 & 0x7f;
    else if (tri.linear) tri.linear--;
    if (!(tri.r0 & 0x80)) tri.reload = 0;
}

static void clock_half(void)
{
    int i;
    for (i = 0; i < 2; i++) {
        chan *q = &sq[i];
        if (q->len && !(q->r0 & 0x20)) q->len--;
        if (!q->sweep_div && (q->r1 & 0x80) && (q->r1 & 7) && q->period >= 8) {
            u32 t = sweep_target(i);
            if (t <= 0x7ff) q->period = (u16)t;
        }
        if (!q->sweep_div || q->sweep_reload) { q->sweep_div = (q->r1 >> 4) & 7; q->sweep_reload = 0; }
        else q->sweep_div--;
    }
    if (nz.len && !(nz.r0 & 0x20)) nz.len--;
    if (tri.len && !(tri.r0 & 0x80)) tri.len--;
}

static void seq_clock(void)
{
    static const u16 gap[5] = { 7457, 7456, 7458, 7458, 7452 };
    if (seq5) {
        if (seq_step != 3) clock_quarter();
        if (seq_step == 1 || seq_step == 4) clock_half();
        seq_step = (u8)(seq_step == 4 ? 0 : seq_step + 1);
        seq_left = gap[seq_step];
    } else {
        clock_quarter();
        if (seq_step & 1) clock_half();
        if (seq_step == 3 && !seq_inhibit) irq_frame = 1;
        seq_step = (seq_step + 1) & 3;
        seq_left = gap[seq_step] + (seq_step == 3);
    }
}

static void dmc_fetch(void)
{
    if (dmc.full || !dmc.left) return;
    dmc.buf = rd(dmc.cur);
    dmc.full = 1;
    dmc.cur = (u16)(dmc.cur == 0xffff ? 0x8000 : dmc.cur + 1);
    if (--dmc.left == 0) {
        if (dmc.r0 & 0x40) { dmc.cur = (u16)(0xc000 | dmc.addr << 6); dmc.left = (u16)(dmc.length * 16 + 1); }
        else if (dmc.r0 & 0x80) irq_dmc = 1;
    }
}

static void run_channels(s32 len)
{
    int i;
    s32 left, n;
    for (i = 0; i < 2; i++) {
        chan *q = &sq[i];
        s32 lv = sq_level(i), per = (q->period + 1) * 2;
        u8 duty = duty_tab[q->r0 >> 6];
        for (left = len; left; left -= n) {
            n = q->timer < left ? q->timer : left;
            if ((duty >> q->step) & 1) acc_sq += lv * n;
            if (!(q->timer -= n)) { q->timer = per; q->step = (q->step + 1) & 7; }
        }
    }
    {
        /* ultrasonic periods are held instead of stepped, to avoid a pop */
        int run = tri.len && tri.linear && tri.period >= 2;
        for (left = len; left; left -= n) {
            n = tri.timer < left ? tri.timer : left;
            acc_tri += (tri.step < 16 ? 15 - tri.step : tri.step - 16) * n;
            if (!(tri.timer -= n)) { tri.timer = tri.period + 1; if (run) tri.step = (tri.step + 1) & 31; }
        }
    }
    {
        s32 lv = !nz.len ? 0 : (nz.r0 & 0x10) ? nz.r0 & 15 : nz.env_vol;
        for (left = len; left; left -= n) {
            n = nz.timer < left ? nz.timer : left;
            if (!(lfsr & 1)) acc_nz += lv * n;
            if (!(nz.timer -= n)) {
                u32 f = (lfsr ^ (lfsr >> ((nz.r1 & 0x80) ? 6 : 1))) & 1;
                nz.timer = nz.period;
                lfsr = (u16)((lfsr >> 1) | (f << 14));
            }
        }
    }
    for (left = len; left; left -= n) {
        n = dmc.timer < left ? dmc.timer : left;
        acc_dmc += dmc.level * n;
        if (!(dmc.timer -= n)) {
            dmc.timer = dmc_tab[dmc.r0 & 15];
            if (!dmc.silence) {
                if (dmc.shift & 1) { if (dmc.level <= 125) dmc.level += 2; }
                else if (dmc.level >= 2) dmc.level -= 2;
            }
            dmc.shift >>= 1;
            if (--dmc.bits == 0) {
                dmc.bits = 8;
                dmc.silence = !dmc.full;
                if (dmc.full) { dmc.shift = dmc.buf; dmc.full = 0; dmc_fetch(); }
            }
        }
    }
}

static u8 hear = NES_ALL;
void nes_channels(uint8_t mask) { hear = mask; }

static void apu_run(s32 cyc)
{
    while (cyc > 0) {
        s32 n = cyc;
        if (n > smp_left) n = smp_left;
        if (n > seq_left) n = seq_left;
        run_channels(n);
        cyc -= n;
        if (!(seq_left -= n)) seq_clock();
        if (!(smp_left -= n)) {
            /* linear approximation of the NES mixer */
            s32 m = ((hear & NES_SQUARES ? acc_sq * 246 : 0) + (hear & NES_TRIANGLE ? acc_tri * 279 : 0) +
                     (hear & NES_NOISE ? acc_nz * 162 + acc_dmc * 110 : 0)) / smp_len;
            dc += ((m << 8) - dc) >> 9;               /* ~14 Hz high-pass */
            m -= dc >> 8;
            if (m > 32767) m = 32767; else if (m < -32768) m = -32768;
            nes_audio_sample((int16_t)m);
            acc_sq = acc_tri = acc_nz = acc_dmc = 0;
            smp_frac += SMP_STEP;
            smp_len = smp_left = (s32)(smp_frac >> 16);
            smp_frac &= 0xffff;
        }
    }
}

static void apu_sync(void)
{
    s32 n = (dot - apu_dot) / 3;
    if (n > 0) { apu_dot += n * 3; apu_run(n); }
}

static u8 apu_read(void)
{
    u8 r;
    apu_sync();
    r = (u8)((sq[0].len ? 1 : 0) | (sq[1].len ? 2 : 0) | (tri.len ? 4 : 0) | (nz.len ? 8 : 0) |
             (dmc.left ? 16 : 0) | (irq_frame ? 64 : 0) | (irq_dmc ? 128 : 0));
    irq_frame = 0;
    return r;
}

static void apu_write(u16 a, u8 d)
{
    apu_sync();
    if (a < 0x4008) {
        chan *q = &sq[(a >> 2) & 1];
        switch (a & 3) {
        case 0: q->r0 = d; break;
        case 1: q->r1 = d; q->sweep_reload = 1; break;
        case 2: q->period = (u16)((q->period & 0x700) | d); break;
        case 3:
            q->period = (u16)((q->period & 0xff) | (d & 7) << 8);
            if (q->enabled) q->len = len_tab[d >> 3];
            q->step = 0; q->env_start = 1;
            break;
        }
        return;
    }
    switch (a) {
    case 0x4008: tri.r0 = d; break;
    case 0x400a: tri.period = (u16)((tri.period & 0x700) | d); break;
    case 0x400b:
        tri.period = (u16)((tri.period & 0xff) | (d & 7) << 8);
        if (tri.enabled) tri.len = len_tab[d >> 3];
        tri.reload = 1;
        break;
    case 0x400c: nz.r0 = d; break;
    case 0x400e: nz.r1 = d; nz.period = nz_tab[d & 15]; break;
    case 0x400f: if (nz.enabled) nz.len = len_tab[d >> 3]; nz.env_start = 1; break;
    case 0x4010: dmc.r0 = d; if (!(d & 0x80)) irq_dmc = 0; break;
    case 0x4011: dmc.level = d & 0x7f; break;
    case 0x4012: dmc.addr = d; break;
    case 0x4013: dmc.length = d; break;
    case 0x4015:
        if (!(sq[0].enabled = d & 1)) sq[0].len = 0;
        if (!(sq[1].enabled = d & 2)) sq[1].len = 0;
        if (!(tri.enabled = d & 4)) tri.len = 0;
        if (!(nz.enabled = d & 8)) nz.len = 0;
        irq_dmc = 0;
        if (!(d & 16)) dmc.left = 0;
        else if (!dmc.left) {
            dmc.cur = (u16)(0xc000 | dmc.addr << 6);
            dmc.left = (u16)(dmc.length * 16 + 1);
            dmc_fetch();
        }
        break;
    case 0x4017:
        seq5 = d & 0x80; seq_inhibit = d & 0x40; seq_step = 0; seq_left = 7457;
        if (seq_inhibit) irq_frame = 0;
        if (seq5) { clock_quarter(); clock_half(); }
        break;
    }
}

/* ---- frame loop --------------------------------------------------------- */
void nes_frame(uint8_t *fb, uint8_t pad)
{
    s32 line, base = 0;

    /* opposite directions are impossible on a real pad and upset many games */
    if ((pad & (NES_LEFT | NES_RIGHT)) == (NES_LEFT | NES_RIGHT)) pad &= (u8)~(NES_LEFT | NES_RIGHT);
    if ((pad & (NES_UP | NES_DOWN)) == (NES_UP | NES_DOWN)) pad &= (u8)~(NES_UP | NES_DOWN);
    pad_now = pad;

    for (line = 0; line < 262; line++, base += 341) {
        if (line < 240) {
            u8 *out = fb ? fb + line * NES_W : 0;
            if (mask & 0x18) draw_line(line, out);
            else if (out) { u32 i; u8 b = pal[0]; for (i = 0; i < NES_W; i++) out[i] = b; }
            cpu_run(base + 257);
            if (mask & 0x18) { inc_vert(); pv = (u16)((pv & ~0x041f) | (pt & 0x041f)); }
        } else if (line == 241) {
            cpu_run(base + 1);
            status |= 0x80;
            if (ctrl & 0x80) nmi = 1;
        } else if (line == 261) {
            cpu_run(base + 1);
            status = 0;
            s0_dot = NO_HIT;
            cpu_run(base + 280);
            if (mask & 0x18) pv = pt;
        }
        cpu_run(base + 341);
        apu_sync();
        nes_line_hook();
    }
    odd ^= 1;
    if (odd && (mask & 0x18)) base--;
    dot -= base;
    apu_dot -= base;
}

/* ---- set-up ------------------------------------------------------------- */
int nes_load(const uint8_t *rom, uint32_t size)
{
    u32 i, np, nc, off = 16;
    if (size < 16 || rom[0] != 'N' || rom[1] != 'E' || rom[2] != 'S' || rom[3] != 0x1a) return NES_ERR_HEADER;
    if ((rom[6] >> 4) || (rom[7] & 0xf0)) return NES_ERR_MAPPER;
    if ((rom[7] & 0x0c) == 0x08 && (rom[8] || rom[9])) return NES_ERR_MAPPER;
    if (rom[6] & 0x0c) return NES_ERR_HEADER;         /* trainer, four-screen */
    np = rom[4] * 0x4000u; nc = rom[5] * 0x2000u;
    if ((np != 0x4000 && np != 0x8000) || nc > 0x2000 || size < off + np + nc) return NES_ERR_SIZE;
    for (i = 0; i < np; i++) prg[i] = rom[off + i];
    prg_mask = (u16)(np - 1);
    chr_ram = !nc;
    for (i = 0; i < 0x2000; i++) chr[i] = nc ? rom[off + np + i] : 0;
    for (i = 0; i < 0x2000; i++) if (!(i & 8)) decode_row(i);
    vertical = rom[6] & 1;
    return NES_OK;
}

static void zero(void *p, u32 n) { u8 *b = p; while (n--) *b++ = 0; }

void nes_reset(void)
{
    zero(ram, sizeof ram); zero(vram, sizeof vram); zero(oam, sizeof oam); zero(pal, sizeof pal);
    zero(sq, sizeof sq); zero(&nz, sizeof nz); zero(&tri, sizeof tri); zero(&dmc, sizeof dmc);
    zero(&R, sizeof R);
    pv = pt = 0; px = pw = ctrl = mask = status = rdbuf = oamaddr = bus = 0;
    s0_dot = NO_HIT;
    nmi = irq_frame = irq_dmc = odd = 0;
    pad_now = pad_shift = pad_strobe = 0;
    dot = apu_dot = 0; bad_op = -1;
    sq[0].timer = sq[1].timer = tri.timer = 1;
    nz.timer = nz.period = 4; lfsr = 1;
    dmc.timer = 428; dmc.bits = 8; dmc.silence = 1;
    seq5 = seq_inhibit = seq_step = 0; seq_left = 7457;
    smp_frac = 0; smp_left = smp_len = 40; dc = 0;
    acc_sq = acc_tri = acc_nz = acc_dmc = 0;
    R.s = 0xfd; R.i = 1; R.z = 1;
    R.pc = (u16)(rd(0xfffc) | rd(0xfffd) << 8);
}

int nes_bad_opcode(void) { return bad_op; }

void nes_tile(uint16_t t, const uint8_t *d)
{
    u32 i;
    for (i = 0; i < 16; i++) chr[(t & 511) * 16 + i] = d[i];
    for (i = 0; i < 8; i++) decode_row((t & 511) * 16u + i);
}

/* Everything a running game consists of, apart from the program and its pictures. */
uint32_t nes_state(uint8_t *buf, int load)
{
#define P(v) { &v, sizeof v }
    static const struct { void *p; u32 n; } part[] = {
        P(ram), P(vram), P(oam), P(pal), P(dot), P(nmi), P(irq_frame), P(irq_dmc), P(odd), P(R), P(pv), P(pt), P(px), P(pw),
        P(ctrl), P(mask), P(status), P(rdbuf), P(oamaddr), P(bus), P(s0_dot), P(pad_shift), P(pad_strobe), P(sq), P(tri), P(nz),
        P(dmc), P(lfsr), P(seq5), P(seq_inhibit), P(seq_step), P(seq_left), P(smp_left), P(smp_len), P(apu_dot), P(dc), P(smp_frac),
        P(acc_sq), P(acc_tri), P(acc_nz), P(acc_dmc) };
#undef P
    u32 i, k, n = 0;
    for (i = 0; i < sizeof part / sizeof part[0]; i++) {
        u8 *q = part[i].p;
        if (load < 0) { n += part[i].n; continue; }
        for (k = 0; k < part[i].n; k++, n++) { if (load) q[k] = buf[n]; else buf[n] = q[k]; }
    }
    return n;
}

void nes_poke(uint16_t a, uint8_t v) { if (a < 0x2000) ram[a & 0x7ff] = v; }

int nes_patch(uint16_t a, int was, uint8_t v)
{
    if (a < 0x8000 || (was >= 0 && prg[a & prg_mask] != was)) return 0;
    prg[a & prg_mask] = v;
    return 1;
}
