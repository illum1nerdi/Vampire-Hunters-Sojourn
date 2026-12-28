/* What the 6502's instructions do, for the translated code and the interpreter. */
#pragma once
#include "nes.h"

/* Before each instruction: gives way when the hardware wants attention. */
#define STEP(address) if (c->cycles >= c->event) { c->pc = (address); return; }

static inline uint8_t rd(Nes *n, uint16_t address, unsigned after) {
    return address < 0x2000 ? n->ram[address & 0x7FF] : address >= 0x8000 ? n->prg[address >> 14 & 1][address & 0x3FFF] : nes_read(n, address, n->cpu.cycles + after);
}

static inline void wr(Nes *n, uint16_t address, uint8_t value, unsigned after) {
    if (address < 0x2000) n->ram[address & 0x7FF] = value;
    else nes_write(n, address, value, n->cpu.cycles + after);
}

static inline uint16_t zero_word(const Nes *n, uint8_t at) { return (uint16_t)(n->ram[at] | n->ram[(uint8_t)(at + 1)] << 8); }

static inline void push(Nes *n, uint8_t value) { n->ram[0x100 | n->cpu.s--] = value; }
static inline uint8_t pull(Nes *n) { return n->ram[0x100 | ++n->cpu.s]; }
static inline uint16_t pull_word(Nes *n) {
    const uint8_t low = pull(n);
    return (uint16_t)(low | pull(n) << 8);
}

static inline uint8_t set_nz(Cpu *c, uint8_t value) { return c->n = c->z = value; }
static inline uint8_t get_p(const Cpu *c) { return (uint8_t)((c->n & 0x80) | c->v << 6 | c->d << 3 | c->i << 2 | (c->z ? 0 : 2) | c->c); }
static inline void set_p(Cpu *c, uint8_t p) {
    c->n = p;
    c->z = !(p & 2);
    c->v = p >> 6 & 1;
    c->d = p >> 3 & 1;
    c->i = p >> 2 & 1;
    c->c = p & 1;
}

static inline void op_lda(Cpu *c, uint8_t m) { c->a = set_nz(c, m); }
static inline void op_ldx(Cpu *c, uint8_t m) { c->x = set_nz(c, m); }
static inline void op_ldy(Cpu *c, uint8_t m) { c->y = set_nz(c, m); }
static inline void op_and(Cpu *c, uint8_t m) { c->a = set_nz(c, c->a & m); }
static inline void op_ora(Cpu *c, uint8_t m) { c->a = set_nz(c, c->a | m); }
static inline void op_eor(Cpu *c, uint8_t m) { c->a = set_nz(c, c->a ^ m); }
/* The NES's processor has no decimal mode. */
static inline void op_adc(Cpu *c, uint8_t m) {
    const unsigned sum = (unsigned)c->a + m + c->c;
    c->v = (~(c->a ^ m) & (c->a ^ sum)) >> 7 & 1;
    c->c = sum > 0xFF;
    c->a = set_nz(c, (uint8_t)sum);
}
static inline void op_sbc(Cpu *c, uint8_t m) { op_adc(c, (uint8_t)~m); }
static inline void compare(Cpu *c, uint8_t reg, uint8_t m) {
    c->c = reg >= m;
    set_nz(c, (uint8_t)(reg - m));
}
static inline void op_cmp(Cpu *c, uint8_t m) { compare(c, c->a, m); }
static inline void op_cpx(Cpu *c, uint8_t m) { compare(c, c->x, m); }
static inline void op_cpy(Cpu *c, uint8_t m) { compare(c, c->y, m); }
static inline void op_bit(Cpu *c, uint8_t m) {
    c->n = m;
    c->v = m >> 6 & 1;
    c->z = c->a & m;
}
static inline uint8_t op_asl(Cpu *c, uint8_t m) {
    c->c = m >> 7;
    return set_nz(c, (uint8_t)(m << 1));
}
static inline uint8_t op_lsr(Cpu *c, uint8_t m) {
    c->c = m & 1;
    return set_nz(c, m >> 1);
}
static inline uint8_t op_rol(Cpu *c, uint8_t m) {
    const uint8_t in = c->c;
    c->c = m >> 7;
    return set_nz(c, (uint8_t)(m << 1 | in));
}
static inline uint8_t op_ror(Cpu *c, uint8_t m) {
    const uint8_t in = c->c;
    c->c = m & 1;
    return set_nz(c, (uint8_t)(m >> 1 | in << 7));
}
static inline uint8_t op_inc(Cpu *c, uint8_t m) { return set_nz(c, (uint8_t)(m + 1)); }
static inline uint8_t op_dec(Cpu *c, uint8_t m) { return set_nz(c, (uint8_t)(m - 1)); }
