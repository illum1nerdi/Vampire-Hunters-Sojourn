#include "zip.h"

#include <string.h>

enum { END_SIZE = 22, ENTRY_SIZE = 46, LOCAL_SIZE = 30, LONGEST_COMMENT = 0xFFFF, STORED = 0, DEFLATED = 8 };

static unsigned get16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t get32(const uint8_t *p) { return get16(p) | (uint32_t)get16(p + 2) << 16; }

bool zip_open(Zip *zip, const uint8_t *data, size_t size) {
    for (size_t back = END_SIZE; back <= size && back <= END_SIZE + LONGEST_COMMENT; back++) {
        const uint8_t *end = data + size - back;
        if (memcmp(end, "PK\5\6", 4) != 0) continue;
        const uint64_t list_size = get32(end + 12), list = get32(end + 16);
        const size_t end_at = size - back;
        if (list + list_size > end_at) continue;
        const size_t before = end_at - (size_t)(list + list_size);
        *zip = (Zip){ .data = data, .size = size, .at = before + (size_t)list, .before = before, .left = get16(end + 10) };
        return true;
    }
    return false;
}

bool zip_next(Zip *zip, ZipFile *file) {
    if (!zip->left || zip->size - zip->at < ENTRY_SIZE) return false;
    const uint8_t *entry = zip->data + zip->at;
    const size_t name = get16(entry + 28), whole = ENTRY_SIZE + name + get16(entry + 30) + get16(entry + 32);
    if (memcmp(entry, "PK\1\2", 4) != 0 || zip->size - zip->at < whole) return false;
    *file = (ZipFile){
        .name = (const char *)entry + ENTRY_SIZE, .name_length = name, .size = get32(entry + 24), .packed_size = get32(entry + 20),
        .crc = get32(entry + 16), .place = get32(entry + 42), .method = (uint16_t)get16(entry + 10), .locked = entry[8] & 1,
    };
    zip->at += whole;
    zip->left--;
    return true;
}

/* ---- inflate ---- */

typedef struct {
    const uint8_t *in;
    size_t in_left;
    uint32_t bits;
    int bit_count;
    uint8_t *out;
    size_t out_size, done;
    bool bad; /* it asked for more than there is */
} Inflate;

static unsigned take(Inflate *s, int count) {
    while (s->bit_count < count) {
        if (!s->in_left) {
            s->bad = true;
            return 0;
        }
        s->bits |= (uint32_t)*s->in++ << s->bit_count;
        s->in_left--;
        s->bit_count += 8;
    }
    const unsigned value = s->bits & ((1u << count) - 1);
    s->bits >>= count;
    s->bit_count -= count;
    return value;
}

enum { LONGEST_CODE = 15, LITERALS = 288, DISTANCES = 32, LENGTH_CODES = 19 };

/* How many codes there are of each length, and what they mean in order. */
typedef struct {
    uint16_t count[LONGEST_CODE + 1], meaning[LITERALS];
} Codes;

/* False if there are more codes than fit. */
static bool make_codes(Codes *c, const uint8_t *length, int n) {
    uint16_t start[LONGEST_CODE + 2] = { 0 };
    memset(c, 0, sizeof *c);
    for (int i = 0; i < n; i++) c->count[length[i]]++;
    c->count[0] = 0;
    int room = 1;
    for (int l = 1; l <= LONGEST_CODE; l++) {
        room = room * 2 - c->count[l];
        if (room < 0) return false;
        start[l + 1] = (uint16_t)(start[l] + c->count[l]);
    }
    for (int i = 0; i < n; i++)
        if (length[i]) c->meaning[start[length[i]]++] = (uint16_t)i;
    return true;
}

static int decode(Inflate *s, const Codes *c) {
    int code = 0, first = 0, index = 0;
    for (int l = 1; l <= LONGEST_CODE; l++) {
        code |= (int)take(s, 1);
        if (s->bad) return -1;
        if (code - first < c->count[l]) return c->meaning[index + code - first];
        index += c->count[l];
        first = (first + c->count[l]) << 1;
        code <<= 1;
    }
    return -1;
}

static bool copy_stored(Inflate *s) {
    s->bits = 0; /* the rest of this byte is not used */
    s->bit_count = 0;
    if (s->in_left < 4) return false;
    const size_t length = get16(s->in);
    if (length != (get16(s->in + 2) ^ 0xFFFF) || s->in_left - 4 < length || s->out_size - s->done < length) return false;
    memcpy(s->out + s->done, s->in + 4, length);
    s->in += 4 + length;
    s->in_left -= 4 + length;
    s->done += length;
    return true;
}

static bool read_codes(Inflate *s, Codes *literals, Codes *distances) {
    static const uint8_t order[LENGTH_CODES] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    uint8_t length[LITERALS + DISTANCES] = { 0 };
    const int n = (int)take(s, 5) + 257, d = (int)take(s, 5) + 1, lengths = (int)take(s, 4) + 4;
    if (n > 286 || d > 30) return false;
    for (int i = 0; i < lengths; i++) length[order[i]] = (uint8_t)take(s, 3);
    Codes code;
    if (s->bad || !make_codes(&code, length, LENGTH_CODES)) return false;
    memset(length, 0, LENGTH_CODES);
    for (int i = 0; i < n + d;) {
        const int symbol = decode(s, &code);
        if (symbol < 0) return false;
        if (symbol < 16) {
            length[i++] = (uint8_t)symbol;
            continue;
        }
        if (symbol == 16 && i == 0) return false;
        const uint8_t value = symbol == 16 ? length[i - 1] : 0;
        const int times = symbol == 16 ? 3 + (int)take(s, 2) : symbol == 17 ? 3 + (int)take(s, 3) : 11 + (int)take(s, 7);
        if (s->bad || times > n + d - i) return false;
        memset(length + i, value, (size_t)times);
        i += times;
    }
    return make_codes(literals, length, n) && make_codes(distances, length + n, d);
}

static void usual_codes(Codes *literals, Codes *distances) {
    uint8_t length[LITERALS];
    memset(length, 8, 144);
    memset(length + 144, 9, 112);
    memset(length + 256, 7, 24);
    memset(length + 280, 8, 8);
    make_codes(literals, length, LITERALS);
    memset(length, 5, DISTANCES);
    make_codes(distances, length, DISTANCES);
}

static bool copy_coded(Inflate *s, const Codes *literals, const Codes *distances) {
    static const uint16_t length_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const uint8_t length_more[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const uint16_t back_base[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    for (;;) {
        const int symbol = decode(s, literals);
        if (symbol < 0) return false;
        if (symbol == 256) return true;
        if (symbol < 256) {
            if (s->done == s->out_size) return false;
            s->out[s->done++] = (uint8_t)symbol;
            continue;
        }
        if (symbol > 285) return false;
        const size_t length = length_base[symbol - 257] + take(s, length_more[symbol - 257]);
        const int far = decode(s, distances);
        if (far < 0 || far > 29) return false;
        const size_t back = back_base[far] + take(s, far < 2 ? 0 : far / 2 - 1);
        if (s->bad || back > s->done || length > s->out_size - s->done) return false;
        for (size_t i = 0; i < length; i++, s->done++) s->out[s->done] = s->out[s->done - back]; /* may overlap */
    }
}

static bool inflate(const uint8_t *in, size_t in_size, uint8_t *out, size_t out_size) {
    Inflate s = { .in = in, .in_left = in_size, .out = out, .out_size = out_size };
    for (bool last = false; !last;) {
        last = take(&s, 1);
        const unsigned kind = take(&s, 2);
        if (s.bad || kind == 3) return false;
        if (kind == 0) {
            if (!copy_stored(&s)) return false;
            continue;
        }
        Codes literals, distances;
        if (kind == 1) usual_codes(&literals, &distances);
        else if (!read_codes(&s, &literals, &distances)) return false;
        if (!copy_coded(&s, &literals, &distances)) return false;
    }
    return s.done == out_size;
}

static uint32_t crc32(const uint8_t *data, size_t size) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}

ZipResult zip_unpack(const Zip *zip, const ZipFile *file, uint8_t *out) {
    if (file->locked) return ZIP_LOCKED;
    if (file->method != STORED && file->method != DEFLATED) return ZIP_UNKNOWN_METHOD;
    const uint64_t place = (uint64_t)zip->before + file->place;
    if (place + LOCAL_SIZE > zip->size) return ZIP_DAMAGED;
    const uint8_t *local = zip->data + place;
    const uint64_t start = place + LOCAL_SIZE + get16(local + 26) + get16(local + 28);
    if (memcmp(local, "PK\3\4", 4) != 0 || start + file->packed_size > zip->size) return ZIP_DAMAGED;
    const uint8_t *packed = zip->data + start;
    if (file->method == DEFLATED) {
        if (!inflate(packed, file->packed_size, out, file->size)) return ZIP_DAMAGED;
    } else {
        if (file->packed_size != file->size) return ZIP_DAMAGED;
        memcpy(out, packed, file->size);
    }
    return crc32(out, file->size) == file->crc ? ZIP_OK : ZIP_DAMAGED;
}
