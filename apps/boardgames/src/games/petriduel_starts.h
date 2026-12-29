/*
 * Petri Duel's ready-made starts: made by tests/ai_petriduel_test.c --search, not by hand. A line: player 0's four
 * cells (their places, petriduel.h), then the one player 1 has more than their half-turned twins. Each measured on its
 * own: the first player wins 44 to 56 in a hundred games of a shallow hard against itself. A deeper one leans more, to
 * one side or the other with its depth: each was played some thirty times at hard's full depth too, those that leaned
 * most left out, and each dish's ten together come near half.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef PETRIDUEL_STARTS_H
#define PETRIDUEL_STARTS_H

#include "games/petriduel.h"

static const uint8_t START[PETRI_DISHES][PETRI_STARTS][PETRI_SOWN + 1] = {
    {
        {73, 74, 61, 60, 119}, {58, 70, 69, 56, 124}, {33, 46, 47, 45, 124}, {56, 69, 68, 57, 123},
        {35, 36, 47, 48, 122}, {32, 45, 33, 46, 111}, {36, 35, 48, 61, 108}, {45, 44, 58, 57, 135},
        {62, 49, 48, 75, 94}, {47, 34, 46, 60, 120},
    },
    {
        {45, 57, 58, 44, 109}, {75, 74, 63, 61, 95}, {73, 74, 61, 60, 93}, {35, 23, 36, 22, 119},
        {43, 31, 32, 56, 111}, {68, 67, 55, 43, 137}, {59, 72, 71, 60, 98}, {72, 71, 73, 60, 110},
        {49, 61, 62, 60, 132}, {56, 69, 43, 44, 137},
    },
    {
        {57, 69, 45, 58, 100}, {20, 21, 32, 31, 123}, {69, 68, 67, 55, 111}, {57, 56, 45, 69, 135},
        {43, 55, 56, 69, 124}, {43, 44, 31, 32, 111}, {50, 62, 75, 74, 92}, {56, 43, 68, 55, 124},
        {75, 76, 62, 74, 105}, {31, 43, 32, 55, 148},
    },
};

#endif
