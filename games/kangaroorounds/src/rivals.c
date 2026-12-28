/*
 * Kangaroo Rounds: the eight boxers of the ladder. Each has its habits, always the same, and one trick to find: DESIGN.md
 * "The ladder". The tells are long on purpose: a person needs about a quarter of a second to see one and as much to choose.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
 */
#include "game.h"

int kind_of(char c)
{
    static const char letters[K_COUNT + 1] = "PDTFCBSN";
    int k = 0;
    while (k < K_COUNT - 1 && letters[k] != c) k++;
    return k;
}

const rival rivals[RIVALS] = {
    /*            blow  punch dbl tpl fnt curl big sweep nap  gap open wait more  book */
    {"DUSTY",        1, {46,   0,  0,  0,   0,  0,  0,   0},   0, 80,  40, 16, "P"},            /* a wombat with all the time in the world */
    {"SNOOZE",       2, {42,   0,  0,  0,   0, 62,  0,  96},   0, 64,  36, 26, "PBPNPBN"},      /* a koala: boop the windmill, enjoy the nap */
    {"PADDLE",       2, {38,   0,  0,  0,   0,  0, 48,   0},   0, 50,  30, 30, "SPSPPS"},       /* a platypus: nobody hops over that tail */
    {"DUCHESS",      2, {33,   0,  0, 33,   0, 42,  0,   0},   0, 44,  22, 32, "PFPFBF"},       /* a cockatoo: the crest tells the truth */
    {"EDNA",         2, {40,  44,  0,  0,   0,  0,  0,   0},  36, 74,  30, 28, "PDPPD"},        /* an emu: when both wings go up it is two */
    {"BRISTLE",      2, {33,  35,  0,  0,  70,  0,  0,   0},  38, 44,  22, 32, "CPDCPC"},       /* an echidna: patience */
    {"FRILLO",       2, {30,   0, 32,  0,   0,  0, 38,   0},  37, 42,  18, 34, "TPSTPS"},       /* a frilled lizard: counts to three */
    {"OLD BOOMER",   2, {28, 60, 31, 30,   0, 36, 36,   0},  37, 39,  16, 36, "PDBSFTPDBSF"},  /* the champion has seen it all, and he can wait */
};
