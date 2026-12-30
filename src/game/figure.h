/* A figure while it is shaded: which of the original's colors each dot has, and how light falls on its shape. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* 0 where there is nothing, with one more dot of nothing on every side. */
enum { MOST_W = 64, MOST_H = 96, WIDE = MOST_W + 2, SIZE = WIDE * (MOST_H + 2) };
typedef struct { int w, h; uint8_t dot[SIZE]; } Figure;

/* The ways to the dots beside one, then those to its corners. */
enum { SIDES = 4, AROUND = 8 };
extern const int NEXT[AROUND];

#define EACH_DOT(f, i) for (int y_ = 1; y_ <= (f)->h; y_++) for (int i = y_ * WIDE + 1, end_ = i + (f)->w; i < end_; i++)

/* How many of the first dots beside this one are in it. */
int count_beside(const bool *in, int at, int ways);

/* Marks the dots that touch this one, also at a corner, and returns how many there are. */
int gather(const bool *in, bool *seen, int from, int *list);

/* The shape puffed up like a cushion and lit from the upper left: 0 is dark, 1 is bright. */
void light_shape(const Figure *f, const bool *in, double *out);
