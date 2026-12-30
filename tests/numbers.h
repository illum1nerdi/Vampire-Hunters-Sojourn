/* For checks that write a picture in NES color numbers to a file: one byte a dot. */
#pragma once
#include "game/picture.h"

enum { NUMBERS = VIEW_W * VIEW_H };

/* Until the next call. */
static const uint8_t *picture_numbers(const Picture *picture) {
    static uint8_t number[NUMBERS];
    for (int i = 0; i < NUMBERS; i++) number[i] = (uint8_t)picture->dot[i / VIEW_W][i % VIEW_W];
    return number;
}
