#include "nes_cpu.h"

void ww_cpu_init(ww_cpu_t *c, ww_axrom_t *m, ww_ppu_t *p) {
    c->mapper = m;
    c->ppu = p;
    c->pad1_state = 0;
    c->pad1_shift = 0;
    c->pad_strobe = false;
    c->cycles = 0;
    c->vert_ext = NULL;
    ww_apu_reset(&c->apu);
    ww_cpu_reset(c);
}

static inline uint16_t rd16(ww_cpu_t *c, uint16_t addr) {
    return (uint16_t)(ww_cpu_mem_read(c, addr) | ((uint16_t)ww_cpu_mem_read(c, (uint16_t)(addr + 1u)) << 8));
}

static inline uint16_t rd16_bug(ww_cpu_t *c, uint16_t addr) {
    uint8_t lo = ww_cpu_mem_read(c, addr);
    uint16_t hi_addr = (uint16_t)((addr & 0xFF00u) | ((addr + 1u) & 0x00FFu));
    uint8_t hi = ww_cpu_mem_read(c, hi_addr);
    return (uint16_t)(lo | ((uint16_t)hi << 8));
}

uint8_t ww_cpu_mem_read(ww_cpu_t *c, uint16_t addr) {
    if (addr < 0x2000u) return c->mapper->wram[addr & 0x07FFu];
    if (addr < 0x4000u) return ww_ppu_read_reg(c->ppu, c->mapper, addr);
    if (addr == 0x4015u) return ww_apu_read_status(&c->apu);
    if (addr == 0x4016u) {
        uint8_t bit = c->pad_strobe ? (c->pad1_state & 1u) : (c->pad1_shift & 1u);
        if (!c->pad_strobe) c->pad1_shift = (uint8_t)((c->pad1_shift >> 1) | 0x80u);
        return (uint8_t)(0x40u | bit);
    }
    if (c->vert_ext && addr >= 0x4100u && addr <= 0x413Fu) return nes_vert_ext_read(c->vert_ext, addr);
    if (addr >= 0x8000u) return ww_axrom_read_prg(c->mapper, addr);
    if (addr >= 0x6000u && c->mapper->mapper == WW_MAPPER_MMC1) return c->mapper->cart_ram[addr - 0x6000u];
    return 0;
}

void ww_cpu_mem_write(ww_cpu_t *c, uint16_t addr, uint8_t val) {
    if (addr < 0x2000u) {
        c->mapper->wram[addr & 0x07FFu] = val;
        return;
    }
    if (addr < 0x4000u) {
        ww_ppu_write_reg(c->ppu, c->mapper, addr, val);
        return;
    }
    if (addr >= 0x4000u && addr <= 0x4017u && addr != 0x4014u && addr != 0x4016u) {
        ww_apu_write_reg(&c->apu, addr, val);
        return;
    }
    if (addr == 0x4014u) {
        uint16_t base = (uint16_t)val << 8;
        for (unsigned i = 0; i < 256u; i++) {
            c->mapper->oam[(c->ppu->oam_addr + i) & 0xFFu] = ww_cpu_mem_read(c, (uint16_t)(base + i));
        }
        c->cycles += 513u;
        return;
    }
    if (addr == 0x4016u) {
        bool new_strobe = (val & 1u) != 0;
        if (new_strobe) c->pad1_shift = c->pad1_state;
        c->pad_strobe = new_strobe;
        return;
    }
    if (c->vert_ext && addr >= 0x4100u && addr <= 0x413Fu) {
        nes_vert_ext_write(c->vert_ext, addr, val);
        return;
    }
    if (addr >= 0x8000u) {
        if (c->mapper->mapper == WW_MAPPER_MMC1) ww_mmc1_write(c->mapper, addr, val);
        else ww_axrom_write_latch(c->mapper, val);
    } else if (addr >= 0x6000u && c->mapper->mapper == WW_MAPPER_MMC1) {
        c->mapper->cart_ram[addr - 0x6000u] = val;
    }
}

static inline void push(ww_cpu_t *c, uint8_t v) {
    c->mapper->wram[0x0100u + c->sp--] = v;
}
static inline uint8_t pop(ww_cpu_t *c) {
    return c->mapper->wram[0x0100u + (++c->sp)];
}
static inline void set_zn(ww_cpu_t *c, uint8_t v) {
    c->p = (uint8_t)((c->p & ~(WW_FLAG_Z | WW_FLAG_N)) | (v == 0 ? WW_FLAG_Z : 0) | (v & WW_FLAG_N));
}

void ww_cpu_reset(ww_cpu_t *c) {
    c->a = 0; c->x = 0; c->y = 0;
    c->sp = 0xFDu;
    c->p = WW_FLAG_I | WW_FLAG_U;
    c->pc = rd16(c, 0xFFFCu);
}

void ww_cpu_nmi(ww_cpu_t *c) {
    push(c, (uint8_t)(c->pc >> 8));
    push(c, (uint8_t)(c->pc & 0xFFu));
    push(c, (uint8_t)((c->p & ~WW_FLAG_B) | WW_FLAG_U));
    c->p |= WW_FLAG_I;
    c->pc = rd16(c, 0xFFFAu);
    c->cycles += 7;
}

void ww_cpu_irq(ww_cpu_t *c) {
    if (c->p & WW_FLAG_I) return;
    push(c, (uint8_t)(c->pc >> 8));
    push(c, (uint8_t)(c->pc & 0xFFu));
    push(c, (uint8_t)((c->p & ~WW_FLAG_B) | WW_FLAG_U));
    c->p |= WW_FLAG_I;
    c->pc = rd16(c, 0xFFFEu);
    c->cycles += 7;
}

static inline void do_adc(ww_cpu_t *c, uint8_t v) {
    unsigned sum = (unsigned)c->a + (unsigned)v + ((c->p & WW_FLAG_C) ? 1u : 0u);
    uint8_t r = (uint8_t)(sum & 0xFFu);
    c->p &= (uint8_t)~(WW_FLAG_C | WW_FLAG_V);
    if (sum > 0xFFu) c->p |= WW_FLAG_C;
    if ((~(c->a ^ v) & (c->a ^ r)) & 0x80u) c->p |= WW_FLAG_V;
    c->a = r;
    set_zn(c, r);
}
static inline void do_sbc(ww_cpu_t *c, uint8_t v) { do_adc(c, (uint8_t)(v ^ 0xFFu)); }
static inline void do_cmp(ww_cpu_t *c, uint8_t r, uint8_t v) {
    c->p = (uint8_t)((c->p & ~WW_FLAG_C) | (r >= v ? WW_FLAG_C : 0));
    set_zn(c, (uint8_t)(r - v));
}
static inline uint8_t fetch(ww_cpu_t *c) { return ww_cpu_mem_read(c, c->pc++); }
static inline uint16_t addr_zp(ww_cpu_t *c)  { return fetch(c); }
static inline uint16_t addr_zpx(ww_cpu_t *c) { return (uint8_t)(fetch(c) + c->x); }
static inline uint16_t addr_zpy(ww_cpu_t *c) { return (uint8_t)(fetch(c) + c->y); }
static inline uint16_t addr_abs(ww_cpu_t *c) { uint8_t l=fetch(c), h=fetch(c); return (uint16_t)(l|((uint16_t)h<<8)); }
static inline uint16_t addr_abx(ww_cpu_t *c) { return (uint16_t)(addr_abs(c) + c->x); }
static inline uint16_t addr_aby(ww_cpu_t *c) { return (uint16_t)(addr_abs(c) + c->y); }
static inline uint16_t addr_izx(ww_cpu_t *c) { uint8_t t=(uint8_t)(fetch(c)+c->x); return rd16_bug(c, t); }
static inline uint16_t addr_izy(ww_cpu_t *c) { uint8_t t=fetch(c); return (uint16_t)(rd16_bug(c, t) + c->y); }
static inline void branch(ww_cpu_t *c, bool cond) {
    int8_t off = (int8_t)fetch(c);
    if (cond) { c->pc = (uint16_t)((int32_t)c->pc + off); c->cycles += 1; }
}

unsigned ww_cpu_step(ww_cpu_t *c) {
    uint64_t start = c->cycles;
    uint8_t op = fetch(c);
    uint16_t a; uint8_t v;
    c->cycles += 2;

    switch (op) {
        /* Loads */
        case 0xA9: c->a = fetch(c); set_zn(c, c->a); break;
        case 0xA5: c->a = ww_cpu_mem_read(c, addr_zp(c)); set_zn(c, c->a); c->cycles+=1; break;
        case 0xB5: c->a = ww_cpu_mem_read(c, addr_zpx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0xAD: c->a = ww_cpu_mem_read(c, addr_abs(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0xBD: c->a = ww_cpu_mem_read(c, addr_abx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0xB9: c->a = ww_cpu_mem_read(c, addr_aby(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0xA1: c->a = ww_cpu_mem_read(c, addr_izx(c)); set_zn(c, c->a); c->cycles+=4; break;
        case 0xB1: c->a = ww_cpu_mem_read(c, addr_izy(c)); set_zn(c, c->a); c->cycles+=3; break;

        case 0xA2: c->x = fetch(c); set_zn(c, c->x); break;
        case 0xA6: c->x = ww_cpu_mem_read(c, addr_zp(c)); set_zn(c, c->x); c->cycles+=1; break;
        case 0xB6: c->x = ww_cpu_mem_read(c, addr_zpy(c)); set_zn(c, c->x); c->cycles+=2; break;
        case 0xAE: c->x = ww_cpu_mem_read(c, addr_abs(c)); set_zn(c, c->x); c->cycles+=2; break;
        case 0xBE: c->x = ww_cpu_mem_read(c, addr_aby(c)); set_zn(c, c->x); c->cycles+=2; break;

        case 0xA0: c->y = fetch(c); set_zn(c, c->y); break;
        case 0xA4: c->y = ww_cpu_mem_read(c, addr_zp(c)); set_zn(c, c->y); c->cycles+=1; break;
        case 0xB4: c->y = ww_cpu_mem_read(c, addr_zpx(c)); set_zn(c, c->y); c->cycles+=2; break;
        case 0xAC: c->y = ww_cpu_mem_read(c, addr_abs(c)); set_zn(c, c->y); c->cycles+=2; break;
        case 0xBC: c->y = ww_cpu_mem_read(c, addr_abx(c)); set_zn(c, c->y); c->cycles+=2; break;

        /* Stores */
        case 0x85: ww_cpu_mem_write(c, addr_zp(c), c->a); c->cycles+=1; break;
        case 0x95: ww_cpu_mem_write(c, addr_zpx(c), c->a); c->cycles+=2; break;
        case 0x8D: ww_cpu_mem_write(c, addr_abs(c), c->a); c->cycles+=2; break;
        case 0x9D: ww_cpu_mem_write(c, addr_abx(c), c->a); c->cycles+=3; break;
        case 0x99: ww_cpu_mem_write(c, addr_aby(c), c->a); c->cycles+=3; break;
        case 0x81: ww_cpu_mem_write(c, addr_izx(c), c->a); c->cycles+=4; break;
        case 0x91: ww_cpu_mem_write(c, addr_izy(c), c->a); c->cycles+=4; break;

        case 0x86: ww_cpu_mem_write(c, addr_zp(c), c->x); c->cycles+=1; break;
        case 0x96: ww_cpu_mem_write(c, addr_zpy(c), c->x); c->cycles+=2; break;
        case 0x8E: ww_cpu_mem_write(c, addr_abs(c), c->x); c->cycles+=2; break;

        case 0x84: ww_cpu_mem_write(c, addr_zp(c), c->y); c->cycles+=1; break;
        case 0x94: ww_cpu_mem_write(c, addr_zpx(c), c->y); c->cycles+=2; break;
        case 0x8C: ww_cpu_mem_write(c, addr_abs(c), c->y); c->cycles+=2; break;

        /* Transfers */
        case 0xAA: c->x = c->a; set_zn(c, c->x); break;
        case 0xA8: c->y = c->a; set_zn(c, c->y); break;
        case 0x8A: c->a = c->x; set_zn(c, c->a); break;
        case 0x98: c->a = c->y; set_zn(c, c->a); break;
        case 0xBA: c->x = c->sp; set_zn(c, c->x); break;
        case 0x9A: c->sp = c->x; break;

        /* Stack */
        case 0x48: push(c, c->a); c->cycles+=1; break;
        case 0x08: push(c, (uint8_t)(c->p | WW_FLAG_B | WW_FLAG_U)); c->cycles+=1; break;
        case 0x68: c->a = pop(c); set_zn(c, c->a); c->cycles+=2; break;
        case 0x28: c->p = (uint8_t)((pop(c) & ~WW_FLAG_B) | WW_FLAG_U); c->cycles+=2; break;

        /* Logic */
        case 0x29: c->a &= fetch(c); set_zn(c, c->a); break;
        case 0x25: c->a &= ww_cpu_mem_read(c, addr_zp(c)); set_zn(c, c->a); c->cycles+=1; break;
        case 0x35: c->a &= ww_cpu_mem_read(c, addr_zpx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x2D: c->a &= ww_cpu_mem_read(c, addr_abs(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x3D: c->a &= ww_cpu_mem_read(c, addr_abx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x39: c->a &= ww_cpu_mem_read(c, addr_aby(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x21: c->a &= ww_cpu_mem_read(c, addr_izx(c)); set_zn(c, c->a); c->cycles+=4; break;
        case 0x31: c->a &= ww_cpu_mem_read(c, addr_izy(c)); set_zn(c, c->a); c->cycles+=3; break;

        case 0x09: c->a |= fetch(c); set_zn(c, c->a); break;
        case 0x05: c->a |= ww_cpu_mem_read(c, addr_zp(c)); set_zn(c, c->a); c->cycles+=1; break;
        case 0x15: c->a |= ww_cpu_mem_read(c, addr_zpx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x0D: c->a |= ww_cpu_mem_read(c, addr_abs(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x1D: c->a |= ww_cpu_mem_read(c, addr_abx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x19: c->a |= ww_cpu_mem_read(c, addr_aby(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x01: c->a |= ww_cpu_mem_read(c, addr_izx(c)); set_zn(c, c->a); c->cycles+=4; break;
        case 0x11: c->a |= ww_cpu_mem_read(c, addr_izy(c)); set_zn(c, c->a); c->cycles+=3; break;

        case 0x49: c->a ^= fetch(c); set_zn(c, c->a); break;
        case 0x45: c->a ^= ww_cpu_mem_read(c, addr_zp(c)); set_zn(c, c->a); c->cycles+=1; break;
        case 0x55: c->a ^= ww_cpu_mem_read(c, addr_zpx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x4D: c->a ^= ww_cpu_mem_read(c, addr_abs(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x5D: c->a ^= ww_cpu_mem_read(c, addr_abx(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x59: c->a ^= ww_cpu_mem_read(c, addr_aby(c)); set_zn(c, c->a); c->cycles+=2; break;
        case 0x41: c->a ^= ww_cpu_mem_read(c, addr_izx(c)); set_zn(c, c->a); c->cycles+=4; break;
        case 0x51: c->a ^= ww_cpu_mem_read(c, addr_izy(c)); set_zn(c, c->a); c->cycles+=3; break;

        case 0x24: v=ww_cpu_mem_read(c,addr_zp(c)); c->p=(uint8_t)((c->p&~(WW_FLAG_Z|WW_FLAG_V|WW_FLAG_N))|((c->a&v)==0?WW_FLAG_Z:0)|(v&(WW_FLAG_V|WW_FLAG_N))); c->cycles+=1; break;
        case 0x2C: v=ww_cpu_mem_read(c,addr_abs(c)); c->p=(uint8_t)((c->p&~(WW_FLAG_Z|WW_FLAG_V|WW_FLAG_N))|((c->a&v)==0?WW_FLAG_Z:0)|(v&(WW_FLAG_V|WW_FLAG_N))); c->cycles+=2; break;

        /* Arithmetic */
        case 0x69: do_adc(c, fetch(c)); break;
        case 0x65: do_adc(c, ww_cpu_mem_read(c, addr_zp(c))); c->cycles+=1; break;
        case 0x75: do_adc(c, ww_cpu_mem_read(c, addr_zpx(c))); c->cycles+=2; break;
        case 0x6D: do_adc(c, ww_cpu_mem_read(c, addr_abs(c))); c->cycles+=2; break;
        case 0x7D: do_adc(c, ww_cpu_mem_read(c, addr_abx(c))); c->cycles+=2; break;
        case 0x79: do_adc(c, ww_cpu_mem_read(c, addr_aby(c))); c->cycles+=2; break;
        case 0x61: do_adc(c, ww_cpu_mem_read(c, addr_izx(c))); c->cycles+=4; break;
        case 0x71: do_adc(c, ww_cpu_mem_read(c, addr_izy(c))); c->cycles+=3; break;

        case 0xE9: do_sbc(c, fetch(c)); break;
        case 0xE5: do_sbc(c, ww_cpu_mem_read(c, addr_zp(c))); c->cycles+=1; break;
        case 0xF5: do_sbc(c, ww_cpu_mem_read(c, addr_zpx(c))); c->cycles+=2; break;
        case 0xED: do_sbc(c, ww_cpu_mem_read(c, addr_abs(c))); c->cycles+=2; break;
        case 0xFD: do_sbc(c, ww_cpu_mem_read(c, addr_abx(c))); c->cycles+=2; break;
        case 0xF9: do_sbc(c, ww_cpu_mem_read(c, addr_aby(c))); c->cycles+=2; break;
        case 0xE1: do_sbc(c, ww_cpu_mem_read(c, addr_izx(c))); c->cycles+=4; break;
        case 0xF1: do_sbc(c, ww_cpu_mem_read(c, addr_izy(c))); c->cycles+=3; break;

        /* Compares */
        case 0xC9: do_cmp(c, c->a, fetch(c)); break;
        case 0xC5: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_zp(c))); c->cycles+=1; break;
        case 0xD5: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_zpx(c))); c->cycles+=2; break;
        case 0xCD: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_abs(c))); c->cycles+=2; break;
        case 0xDD: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_abx(c))); c->cycles+=2; break;
        case 0xD9: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_aby(c))); c->cycles+=2; break;
        case 0xC1: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_izx(c))); c->cycles+=4; break;
        case 0xD1: do_cmp(c, c->a, ww_cpu_mem_read(c, addr_izy(c))); c->cycles+=3; break;

        case 0xE0: do_cmp(c, c->x, fetch(c)); break;
        case 0xE4: do_cmp(c, c->x, ww_cpu_mem_read(c, addr_zp(c))); c->cycles+=1; break;
        case 0xEC: do_cmp(c, c->x, ww_cpu_mem_read(c, addr_abs(c))); c->cycles+=2; break;

        case 0xC0: do_cmp(c, c->y, fetch(c)); break;
        case 0xC4: do_cmp(c, c->y, ww_cpu_mem_read(c, addr_zp(c))); c->cycles+=1; break;
        case 0xCC: do_cmp(c, c->y, ww_cpu_mem_read(c, addr_abs(c))); c->cycles+=2; break;

        /* Inc / Dec */
        case 0xE8: c->x++; set_zn(c, c->x); break;
        case 0xC8: c->y++; set_zn(c, c->y); break;
        case 0xCA: c->x--; set_zn(c, c->x); break;
        case 0x88: c->y--; set_zn(c, c->y); break;
        case 0xE6: a=addr_zp(c);  v=(uint8_t)(ww_cpu_mem_read(c,a)+1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=3; break;
        case 0xF6: a=addr_zpx(c); v=(uint8_t)(ww_cpu_mem_read(c,a)+1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=4; break;
        case 0xEE: a=addr_abs(c); v=(uint8_t)(ww_cpu_mem_read(c,a)+1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=4; break;
        case 0xFE: a=addr_abx(c); v=(uint8_t)(ww_cpu_mem_read(c,a)+1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=5; break;
        case 0xC6: a=addr_zp(c);  v=(uint8_t)(ww_cpu_mem_read(c,a)-1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=3; break;
        case 0xD6: a=addr_zpx(c); v=(uint8_t)(ww_cpu_mem_read(c,a)-1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=4; break;
        case 0xCE: a=addr_abs(c); v=(uint8_t)(ww_cpu_mem_read(c,a)-1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=4; break;
        case 0xDE: a=addr_abx(c); v=(uint8_t)(ww_cpu_mem_read(c,a)-1); ww_cpu_mem_write(c,a,v); set_zn(c,v); c->cycles+=5; break;

        /* Shifts & Rotates */
        #define DO_ASL(val) do { uint8_t _t=(val); c->p=(uint8_t)((c->p&~WW_FLAG_C)|((_t>>7)&1u)); (val)=(uint8_t)(_t<<1); set_zn(c,(val)); } while(0)
        #define DO_LSR(val) do { uint8_t _t=(val); c->p=(uint8_t)((c->p&~WW_FLAG_C)|(_t&1u)); (val)=(uint8_t)(_t>>1); set_zn(c,(val)); } while(0)
        #define DO_ROL(val) do { uint8_t _t=(val),_c=(c->p&WW_FLAG_C)?1u:0u; c->p=(uint8_t)((c->p&~WW_FLAG_C)|((_t>>7)&1u)); (val)=(uint8_t)((_t<<1)|_c); set_zn(c,(val)); } while(0)
        #define DO_ROR(val) do { uint8_t _t=(val),_c=(c->p&WW_FLAG_C)?0x80u:0u; c->p=(uint8_t)((c->p&~WW_FLAG_C)|(_t&1u)); (val)=(uint8_t)((_t>>1)|_c); set_zn(c,(val)); } while(0)

        case 0x0A: DO_ASL(c->a); break;
        case 0x06: a=addr_zp(c);  v=ww_cpu_mem_read(c,a); DO_ASL(v); ww_cpu_mem_write(c,a,v); c->cycles+=3; break;
        case 0x16: a=addr_zpx(c); v=ww_cpu_mem_read(c,a); DO_ASL(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x0E: a=addr_abs(c); v=ww_cpu_mem_read(c,a); DO_ASL(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x1E: a=addr_abx(c); v=ww_cpu_mem_read(c,a); DO_ASL(v); ww_cpu_mem_write(c,a,v); c->cycles+=5; break;

        case 0x4A: DO_LSR(c->a); break;
        case 0x46: a=addr_zp(c);  v=ww_cpu_mem_read(c,a); DO_LSR(v); ww_cpu_mem_write(c,a,v); c->cycles+=3; break;
        case 0x56: a=addr_zpx(c); v=ww_cpu_mem_read(c,a); DO_LSR(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x4E: a=addr_abs(c); v=ww_cpu_mem_read(c,a); DO_LSR(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x5E: a=addr_abx(c); v=ww_cpu_mem_read(c,a); DO_LSR(v); ww_cpu_mem_write(c,a,v); c->cycles+=5; break;

        case 0x2A: DO_ROL(c->a); break;
        case 0x26: a=addr_zp(c);  v=ww_cpu_mem_read(c,a); DO_ROL(v); ww_cpu_mem_write(c,a,v); c->cycles+=3; break;
        case 0x36: a=addr_zpx(c); v=ww_cpu_mem_read(c,a); DO_ROL(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x2E: a=addr_abs(c); v=ww_cpu_mem_read(c,a); DO_ROL(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x3E: a=addr_abx(c); v=ww_cpu_mem_read(c,a); DO_ROL(v); ww_cpu_mem_write(c,a,v); c->cycles+=5; break;

        case 0x6A: DO_ROR(c->a); break;
        case 0x66: a=addr_zp(c);  v=ww_cpu_mem_read(c,a); DO_ROR(v); ww_cpu_mem_write(c,a,v); c->cycles+=3; break;
        case 0x76: a=addr_zpx(c); v=ww_cpu_mem_read(c,a); DO_ROR(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x6E: a=addr_abs(c); v=ww_cpu_mem_read(c,a); DO_ROR(v); ww_cpu_mem_write(c,a,v); c->cycles+=4; break;
        case 0x7E: a=addr_abx(c); v=ww_cpu_mem_read(c,a); DO_ROR(v); ww_cpu_mem_write(c,a,v); c->cycles+=5; break;

        /* Branches */
        case 0x10: branch(c, !(c->p & WW_FLAG_N)); break;
        case 0x30: branch(c,  (c->p & WW_FLAG_N)); break;
        case 0x50: branch(c, !(c->p & WW_FLAG_V)); break;
        case 0x70: branch(c,  (c->p & WW_FLAG_V)); break;
        case 0x90: branch(c, !(c->p & WW_FLAG_C)); break;
        case 0xB0: branch(c,  (c->p & WW_FLAG_C)); break;
        case 0xD0: branch(c, !(c->p & WW_FLAG_Z)); break;
        case 0xF0: branch(c,  (c->p & WW_FLAG_Z)); break;

        /* Jumps & Calls */
        case 0x4C: c->pc = addr_abs(c); c->cycles+=1; break;
        case 0x6C: a = addr_abs(c); c->pc = rd16_bug(c, a); c->cycles+=3; break;
        case 0x20: {
            uint16_t tgt = addr_abs(c);
            uint16_t ret = (uint16_t)(c->pc - 1u);
            push(c, (uint8_t)(ret >> 8));
            push(c, (uint8_t)(ret & 0xFFu));
            c->pc = tgt; c->cycles+=4;
        } break;
        case 0x60: {
            uint8_t l = pop(c), h = pop(c);
            c->pc = (uint16_t)(((uint16_t)l | ((uint16_t)h << 8)) + 1u);
            c->cycles+=4;
        } break;
        case 0x40: {
            c->p = (uint8_t)((pop(c) & ~WW_FLAG_B) | WW_FLAG_U);
            uint8_t l = pop(c), h = pop(c);
            c->pc = (uint16_t)(l | ((uint16_t)h << 8));
            c->cycles+=4;
        } break;
        case 0x00: {
            c->pc++;
            push(c, (uint8_t)(c->pc >> 8));
            push(c, (uint8_t)(c->pc & 0xFFu));
            push(c, (uint8_t)(c->p | WW_FLAG_B | WW_FLAG_U));
            c->p |= WW_FLAG_I;
            c->pc = rd16(c, 0xFFFEu);
            c->cycles+=5;
        } break;

        /* Flags & NOP */
        case 0x18: c->p &= (uint8_t)~WW_FLAG_C; break;
        case 0x38: c->p |= WW_FLAG_C; break;
        case 0x58: c->p &= (uint8_t)~WW_FLAG_I; break;
        case 0x78: c->p |= WW_FLAG_I; break;
        case 0xB8: c->p &= (uint8_t)~WW_FLAG_V; break;
        case 0xD8: c->p &= (uint8_t)~WW_FLAG_D; break;
        case 0xF8: c->p |= WW_FLAG_D; break;
        case 0xEA: default: break;
    }
    return (unsigned)(c->cycles - start);
}

void ww_cpu_run_cycles(ww_cpu_t *c, unsigned target_cycles) {
    uint64_t end = c->cycles + target_cycles;
    while (c->cycles < end) {
        if (c->pc_hook) c->pc_hook(c, c->pc_hook_ctx);
        uint64_t before = c->cycles;
        ww_cpu_step(c);
        /* $410E = 2: the instruction took no time. The limit only stops a game that never switches it off. */
        if (c->vert_ext && c->vert_ext->turbo == 2u && c->free_cycles < WW_MAX_FREE_CYCLES) {
            c->free_cycles += (uint32_t)(c->cycles - before);
            c->cycles = before;
        }
    }
}
