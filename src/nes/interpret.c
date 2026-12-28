#include "ops.h"

/* Every official instruction. The original uses no others, so anything else means it went astray. */

static uint8_t fetch(Nes *n) { return rd(n, n->cpu.pc++, 0); }
static uint16_t fetch_word(Nes *n) {
    const uint8_t low = fetch(n);
    return (uint16_t)(low | fetch(n) << 8);
}

static unsigned crossed; /* 1 if the address below went over a page border */

static uint16_t indexed(uint16_t base, uint8_t by) {
    const uint16_t at = (uint16_t)(base + by);
    crossed = (at ^ base) > 0xFF;
    return at;
}

static uint16_t zp(Nes *n) { return fetch(n); }
static uint16_t zpx(Nes *n) { return (uint8_t)(fetch(n) + n->cpu.x); }
static uint16_t zpy(Nes *n) { return (uint8_t)(fetch(n) + n->cpu.y); }
static uint16_t abx(Nes *n) { return indexed(fetch_word(n), n->cpu.x); }
static uint16_t aby(Nes *n) { return indexed(fetch_word(n), n->cpu.y); }
static uint16_t izx(Nes *n) { return zero_word(n, (uint8_t)(fetch(n) + n->cpu.x)); }
static uint16_t izy(Nes *n) { return indexed(zero_word(n, fetch(n)), n->cpu.y); }

static void branch(Nes *n, bool taken) {
    Cpu *const c = &n->cpu;
    const int8_t by = (int8_t)fetch(n);
    c->cycles += 2;
    if (!taken) return;
    const uint16_t to = (uint16_t)(c->pc + by);
    c->cycles += 1 + ((to ^ c->pc) > 0xFF);
    c->pc = to;
}

#define READ(op, where, count) { const uint16_t at = where; op(c, rd(n, at, (count) - 1)); c->cycles += (count); break; }
#define READ_X(op, where, count) { crossed = 0; const uint16_t at = where; const unsigned took = (count) + crossed; op(c, rd(n, at, took - 1)); c->cycles += took; break; }
#define WRITE(value, where, count) { const uint16_t at = where; wr(n, at, value, (count) - 1); c->cycles += (count); break; }
#define CHANGE(op, where, count) { const uint16_t at = where; const uint8_t old = rd(n, at, (count) - 3); wr(n, at, old, (count) - 2); wr(n, at, op(c, old), (count) - 1); c->cycles += (count); break; }
#define DO(what, count) { what; c->cycles += (count); break; }

/* The eight ways most arithmetic finds its operand. */
#define GROUP(base, op) \
    case base + 0x01: READ(op, izx(n), 6) \
    case base + 0x05: READ(op, zp(n), 3) \
    case base + 0x09: DO(op(c, fetch(n)), 2) \
    case base + 0x0D: READ(op, fetch_word(n), 4) \
    case base + 0x11: READ_X(op, izy(n), 5) \
    case base + 0x15: READ(op, zpx(n), 4) \
    case base + 0x19: READ_X(op, aby(n), 4) \
    case base + 0x1D: READ_X(op, abx(n), 4)
#define SHIFTS(base, op) \
    case base + 0x06: CHANGE(op, zp(n), 5) \
    case base + 0x0E: CHANGE(op, fetch_word(n), 6) \
    case base + 0x16: CHANGE(op, zpx(n), 6) \
    case base + 0x1E: CHANGE(op, abx(n), 7)

void interpret(Nes *n) {
    Cpu *const c = &n->cpu;
    switch (fetch(n)) {
    GROUP(0x00, op_ora)
    GROUP(0x20, op_and)
    GROUP(0x40, op_eor)
    GROUP(0x60, op_adc)
    GROUP(0xA0, op_lda)
    GROUP(0xC0, op_cmp)
    GROUP(0xE0, op_sbc)
    SHIFTS(0x00, op_asl)
    SHIFTS(0x20, op_rol)
    SHIFTS(0x40, op_lsr)
    SHIFTS(0x60, op_ror)
    SHIFTS(0xC0, op_dec)
    SHIFTS(0xE0, op_inc)
    case 0x0A: DO(c->a = op_asl(c, c->a), 2)
    case 0x2A: DO(c->a = op_rol(c, c->a), 2)
    case 0x4A: DO(c->a = op_lsr(c, c->a), 2)
    case 0x6A: DO(c->a = op_ror(c, c->a), 2)

    case 0x81: WRITE(c->a, izx(n), 6)
    case 0x85: WRITE(c->a, zp(n), 3)
    case 0x8D: WRITE(c->a, fetch_word(n), 4)
    case 0x91: WRITE(c->a, izy(n), 6)
    case 0x95: WRITE(c->a, zpx(n), 4)
    case 0x99: WRITE(c->a, aby(n), 5)
    case 0x9D: WRITE(c->a, abx(n), 5)
    case 0x86: WRITE(c->x, zp(n), 3)
    case 0x8E: WRITE(c->x, fetch_word(n), 4)
    case 0x96: WRITE(c->x, zpy(n), 4)
    case 0x84: WRITE(c->y, zp(n), 3)
    case 0x8C: WRITE(c->y, fetch_word(n), 4)
    case 0x94: WRITE(c->y, zpx(n), 4)

    case 0xA2: DO(op_ldx(c, fetch(n)), 2)
    case 0xA6: READ(op_ldx, zp(n), 3)
    case 0xAE: READ(op_ldx, fetch_word(n), 4)
    case 0xB6: READ(op_ldx, zpy(n), 4)
    case 0xBE: READ_X(op_ldx, aby(n), 4)
    case 0xA0: DO(op_ldy(c, fetch(n)), 2)
    case 0xA4: READ(op_ldy, zp(n), 3)
    case 0xAC: READ(op_ldy, fetch_word(n), 4)
    case 0xB4: READ(op_ldy, zpx(n), 4)
    case 0xBC: READ_X(op_ldy, abx(n), 4)
    case 0xE0: DO(op_cpx(c, fetch(n)), 2)
    case 0xE4: READ(op_cpx, zp(n), 3)
    case 0xEC: READ(op_cpx, fetch_word(n), 4)
    case 0xC0: DO(op_cpy(c, fetch(n)), 2)
    case 0xC4: READ(op_cpy, zp(n), 3)
    case 0xCC: READ(op_cpy, fetch_word(n), 4)
    case 0x24: READ(op_bit, zp(n), 3)
    case 0x2C: READ(op_bit, fetch_word(n), 4)

    case 0x10: branch(n, !(c->n & 0x80)); break;
    case 0x30: branch(n, c->n & 0x80); break;
    case 0x50: branch(n, !c->v); break;
    case 0x70: branch(n, c->v); break;
    case 0x90: branch(n, !c->c); break;
    case 0xB0: branch(n, c->c); break;
    case 0xD0: branch(n, c->z); break;
    case 0xF0: branch(n, !c->z); break;

    case 0x4C: DO(c->pc = fetch_word(n), 3)
    case 0x6C: {
        const uint16_t at = fetch_word(n);
        const uint8_t low = rd(n, at, 3);
        c->pc = (uint16_t)(low | rd(n, (uint16_t)((at & 0xFF00) | (uint8_t)(at + 1)), 4) << 8);
        c->cycles += 5;
        break;
    }
    case 0x20: {
        const uint16_t to = fetch_word(n), back = (uint16_t)(c->pc - 1);
        push(n, back >> 8);
        push(n, back & 0xFF);
        c->pc = to;
        c->cycles += 6;
        break;
    }
    case 0x60: DO(c->pc = (uint16_t)(pull_word(n) + 1), 6)
    case 0x40: DO(set_p(c, pull(n)); c->pc = pull_word(n); c->event = 0, 6)
    case 0x00: {
        c->pc++;
        push(n, c->pc >> 8);
        push(n, c->pc & 0xFF);
        push(n, get_p(c) | 0x30);
        c->i = 1;
        c->pc = (uint16_t)(rd(n, 0xFFFE, 5) | rd(n, 0xFFFF, 6) << 8);
        c->cycles += 7;
        break;
    }

    case 0xAA: DO(c->x = set_nz(c, c->a), 2)
    case 0xA8: DO(c->y = set_nz(c, c->a), 2)
    case 0x8A: DO(c->a = set_nz(c, c->x), 2)
    case 0x98: DO(c->a = set_nz(c, c->y), 2)
    case 0xBA: DO(c->x = set_nz(c, c->s), 2)
    case 0x9A: DO(c->s = c->x, 2)
    case 0xE8: DO(c->x = set_nz(c, (uint8_t)(c->x + 1)), 2)
    case 0xC8: DO(c->y = set_nz(c, (uint8_t)(c->y + 1)), 2)
    case 0xCA: DO(c->x = set_nz(c, (uint8_t)(c->x - 1)), 2)
    case 0x88: DO(c->y = set_nz(c, (uint8_t)(c->y - 1)), 2)
    case 0x18: DO(c->c = 0, 2)
    case 0x38: DO(c->c = 1, 2)
    case 0xB8: DO(c->v = 0, 2)
    case 0xD8: DO(c->d = 0, 2)
    case 0xF8: DO(c->d = 1, 2)
    case 0x78: DO(c->i = 1, 2)
    case 0x58: DO(c->i = 0; c->event = 0, 2)
    case 0x48: DO(push(n, c->a), 3)
    case 0x68: DO(c->a = set_nz(c, pull(n)), 4)
    case 0x08: DO(push(n, get_p(c) | 0x30), 3)
    case 0x28: DO(set_p(c, pull(n)); c->event = 0, 4)
    case 0xEA: DO((void)0, 2)

    default: /* time goes on, so the window still answers */
        c->pc--;
        c->cycles += 2;
        n->jammed = true;
        break;
    }
}
