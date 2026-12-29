#include "nes.h"

#include <string.h>

#include "ops.h"
#include "recompiled.h"

enum { RESET = 0xFFFC, NMI = 0xFFFA, IRQ = 0xFFFE };

void (*nes_missed)(int bank, uint16_t address);

/* The picture chip makes 3 dots in a cycle, or 3.2 in Europe. */
static uint64_t dots_at(const Nes *n, uint64_t cycles) { return n->ppu.pal ? cycles * 16 / 5 : cycles * 3; }
static uint64_t cycles_at(const Nes *n, uint64_t dots) { return n->ppu.pal ? (dots * 5 + 15) / 16 : (dots + 2) / 3; }

double nes_rate(const Nes *n) { return n->ppu.pal ? 1662607.0 * 3.2 / (341 * 312) : 1789772.727 * 3 / (341 * 262 - 0.5); }

/* ---- the cartridge ---- */

static void set_banks(Nes *n) {
    if (n->disk) return;
    const Mapper *m = &n->mapper;
    const int prg = m->prg & 7, mode = m->control >> 2 & 3;
    const int low = mode < 2 ? prg & 6 : mode == 2 ? 0 : prg, high = mode < 2 ? prg | 1 : mode == 2 ? prg : 7;
    if (low != n->bank[0] || high != n->bank[1]) n->cpu.event = 0; /* the translated code may be another now */
    n->bank[0] = low;
    n->bank[1] = high;
    n->prg[0] = n->rom->prg + low * 0x4000;
    n->prg[1] = n->rom->prg + high * 0x4000;
    n->ppu.mirroring = m->control & 3;
    const bool apart = m->control & 0x10;
    const int first = apart ? m->chr[0] & 31 : m->chr[0] & 30, second = apart ? m->chr[1] & 31 : first | 1;
    n->ppu.chr[0] = n->rom->chr + first * 0x1000;
    n->ppu.chr[1] = n->rom->chr + second * 0x1000;
}

/* Values arrive a bit at a time. */
static void mapper_write(Nes *n, uint16_t address, uint8_t value, uint64_t when) {
    Mapper *m = &n->mapper;
    const bool in_a_row = when == m->written + 1;
    m->written = when;
    if (in_a_row) return;
    if (value & 0x80) {
        m->shift = m->count = 0;
        m->control |= 0x0C;
        set_banks(n);
        return;
    }
    m->shift |= (uint8_t)((value & 1) << m->count);
    if (++m->count < 5) return;
    switch (address >> 13 & 3) {
    case 0: m->control = m->shift; break;
    case 1: m->chr[0] = m->shift; break;
    case 2: m->chr[1] = m->shift; break;
    default: m->prg = m->shift; break;
    }
    m->shift = m->count = 0;
    set_banks(n);
}

/* ---- the rest of the console ---- */

static void copy_sprites(Nes *n, uint8_t page, uint64_t when) {
    for (unsigned i = 0; i < 256; i++) {
        const uint8_t value = rd(n, (uint16_t)(page << 8 | i), 0);
        ppu_write(&n->ppu, 4, value);
    }
    n->cpu.cycles += 513 + (when & 1);
}

uint8_t nes_read(Nes *n, uint16_t address, uint64_t when) {
    if (address < 0x4000) {
        ppu_run(&n->ppu, dots_at(n, when));
        n->bus = ppu_read(&n->ppu, address & 7);
    } else if (address == 0x4015) {
        apu_run(&n->apu, when, n->prg[1]);
        return apu_read_status(&n->apu);
    } else if (address == 0x4016 || address == 0x4017) {
        uint8_t bit = 0;
        if (address == 0x4016) {
            if (n->pad_strobe) n->pad_shift = n->buttons;
            bit = n->pad_shift >> 7;
            n->pad_shift = (uint8_t)(n->pad_shift << 1 | 1);
        }
        n->bus = 0x40 | bit;
    } else if (n->disk && address >= 0x4020) {
        disk_run(n->disk, when);
        if (address < 0x6000) apu_run(&n->apu, when, n->prg[1]);
        n->bus = disk_read(n->disk, address, n->bus);
    } else {
        n->bus = (uint8_t)(address >> 8);
    }
    return n->bus;
}

void nes_write(Nes *n, uint16_t address, uint8_t value, uint64_t when) {
    n->bus = value;
    if (n->disk && address >= 0x4020) {
        if (address < 0x6000) {
            ppu_run(&n->ppu, dots_at(n, when));
            apu_run(&n->apu, when, n->prg[1]);
            disk_run(n->disk, when);
            n->cpu.event = 0;
        }
        disk_write(n->disk, address, value);
        if (address == 0x4025) n->ppu.mirroring = value & 8 ? 3 : 2;
    } else if (address >= 0x8000) {
        ppu_run(&n->ppu, dots_at(n, when)); /* its patterns may change */
        mapper_write(n, address, value, when);
    } else if (address < 0x4000) {
        ppu_run(&n->ppu, dots_at(n, when));
        ppu_write(&n->ppu, address & 7, value);
        if (n->ppu.nmi) n->cpu.event = 0;
    } else if (address == 0x4014) {
        ppu_run(&n->ppu, dots_at(n, when));
        copy_sprites(n, value, when);
    } else if (address == 0x4016) {
        if (n->pad_strobe && !(value & 1)) n->pad_shift = n->buttons;
        n->pad_strobe = value & 1;
    } else if (address < 0x4018) {
        apu_run(&n->apu, when, n->prg[1]);
        apu_write(&n->apu, address & 31, value);
        n->cpu.event = 0;
    }
}

static void interrupt(Nes *n, uint16_t vector) {
    Cpu *c = &n->cpu;
    push(n, c->pc >> 8);
    push(n, c->pc & 0xFF);
    push(n, get_p(c) | 0x20);
    c->i = 1;
    c->pc = (uint16_t)(rd(n, vector, 0) | rd(n, (uint16_t)(vector + 1), 0) << 8);
    c->cycles += 7;
}

/* Brings the chips up to now, lets them interrupt, and finds when they want to again. */
static void attend(Nes *n) {
    Cpu *c = &n->cpu;
    ppu_run(&n->ppu, dots_at(n, c->cycles));
    apu_run(&n->apu, c->cycles, n->prg[1]);
    c->cycles += n->apu.stall;
    n->apu.stall = 0;
    if (n->disk) disk_run(n->disk, c->cycles);
    if (n->ppu.nmi) {
        n->ppu.nmi = false;
        interrupt(n, NMI);
    } else if ((n->apu.irq || n->apu.sample.irq || (n->disk && (n->disk->clock_irq || n->disk->irq))) && !c->i) {
        interrupt(n, IRQ);
    }
    const uint64_t picture = cycles_at(n, ppu_next_picture(&n->ppu)), sound = apu_next_event(&n->apu);
    c->event = picture < sound ? picture : sound;
    if (n->disk) {
        const uint64_t disk = disk_next_event(n->disk);
        if (disk < c->event) c->event = disk;
    }
    if (c->event <= c->cycles) c->event = c->cycles + 1;
}

void nes_frame(Nes *n, uint8_t buttons) {
    n->buttons = buttons;
    const uint64_t picture = n->ppu.pictures;
    Cpu *c = &n->cpu;
    for (;;) {
        if (c->cycles >= c->event) {
            attend(n);
            if (n->ppu.pictures != picture) return;
        }
        const uint64_t before = c->cycles;
        const int half = c->pc >> 14 & 1;
        /* Translated code is for the place its bank usually has: the last one above, the others below. */
        if (n->code && c->pc >= 0x8000 && (n->bank[half] == 7) == (half == 1)) n->code[n->bank[half]](n);
        if (c->cycles != before || c->event == 0) continue;
        if (n->code && nes_missed && c->pc >= 0x8000) nes_missed(n->bank[half], c->pc);
        n->interpreted++;
        interpret(n);
    }
}

void nes_reset(Nes *n) {
    if (n->disk) disk_reset(n->disk);
    n->mapper.control |= 0x0C;
    set_banks(n);
    n->cpu.s -= 3;
    n->cpu.i = 1;
    n->cpu.pc = (uint16_t)(rd(n, RESET, 0) | rd(n, RESET + 1, 0) << 8);
    n->cpu.event = 0;
    n->jammed = false;
    ppu_write(&n->ppu, 0, 0);
    ppu_write(&n->ppu, 1, 0);
    apu_write(&n->apu, 0x15, 0);
}

static void turn_on(Nes *n, bool pal) {
    ppu_start(&n->ppu, pal);
    apu_start(&n->apu, pal);
    n->cpu.cycles = 7;
    n->cpu.z = 1;
    n->mapper.written = UINT64_MAX - 1;
    if (n->disk) nes_use_disk(n, n->disk);
    nes_reset(n);
}

void nes_start(Nes *n, const Rom *rom) {
    memset(n, 0, sizeof *n);
    n->rom = rom;
    for (const Recompiled *r = recompiled_games; r->release; r++)
        if (strcmp(r->release, rom->release) == 0) n->code = r->bank;
    turn_on(n, rom->pal);
}

void nes_use_disk(Nes *n, Disk *disk) {
    n->disk = n->apu.disk = disk;
    n->prg[0] = disk->memory + 0x8000;
    n->prg[1] = disk->memory + 0xC000;
    n->ppu.chr[0] = n->ppu.patterns = disk->patterns;
    n->ppu.chr[1] = disk->patterns + 0x1000;
}

void nes_start_disk(Nes *n, Disk *disk) {
    memset(n, 0, sizeof *n);
    n->disk = disk;
    disk->cycles = 0;
    turn_on(n, false);
}
