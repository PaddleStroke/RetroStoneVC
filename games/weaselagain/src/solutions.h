/* Written by tests/test_rooms.c --write (the solver): each room's best, one line of steps a weasel. */
#ifndef SOLUTIONS_H
#define SOLUTIONS_H
#include "game.h"
static const char *const solutions[ROOMS][SELVES] = {
    {"UUUURR", "..RRRRRRRRRR", "", "", "", ""},
    {"UUUUUURRRRRRUUUURRRR", "UUUUUUUUUU", "....UUUUUURRRRRRRRRDDDRDDD", "", "", ""},
    {"RRRRDDR...RRR", ".RRDDDRRDDDDDRRRR", "", "", "", ""},
    {"UUUULLLL", "UUUURRRR", "...UUUUUUUU", "", "", ""},
    {"URRRUUUULLUULLL", ".....DDD..UUURRRRRRRUUURUUUU", "..........RRRRRRRDDDLLLL", "", "", ""},

    {"ULUUUULLLLUURRRRUULLLL", "URUUUURRRRUULLLLUURRRR", "", "", "", ""},
    {"LLLLLUUUUUUUUUURRRRDDLL", "RRRRRUUUUUUUUUULLLLDDRR", "................RUUUULL", "", "", ""},
    {"RRRRDDDRRRRLLLLUUUUUURRR", "..RDDDD......UUUUURRRUUULLULL", "", "", "", ""},
    {"RRRR..........UUU...UUUR", "UULLUUUUDDDDDDLLRRRRDDDD", "", "", "", ""},
    {"UULLLUUULL.......UUUUU", "UULLLUUUUURRRDD..UUUUU", ".UULLLUUUUURRRRRRUUURR", "", "", ""},

    {"RRRRRRDDDDDDLLLLLLL", "....UUL", "", "", "", ""},
    {"UUUUUUUURRRRRRRRRDDDDDDDL", "..UUUUUUUUUU.....RL", "", "", "", ""},
    {"UUUULRDDDDDDDDDRRRRRRRR", "....URRRRRRD......RRRDD", "", "", "", ""},
    {"RDDDDDDDDD....UD", "......RRDDRRRDDDDDDD", "............RRDDRRRRRRRDDD", "", "", ""},
    {"DDLLLLUUUUUUUUUL", "....UURRRURUUUUR", "....UUU.UUU", "", "", ""},

    {"RRDDDD", "RRDDDDLLDDDD", "", "", "", ""},
    {"DDLLLLDD", "DDLLLLDDRRDDRDRRRR", "", "", "", ""},
    {"DDDLLLL...RRRRRRRR", "RDDDDDDLLDDDLL", "RDDDDDD.LLD.DDRRRR", "", "", ""},
    {"DDDD", "DDDDLLLLDDDDDLUUURUULLUUUU", "..DDDDLLLLDDDDR........RRR", "", "", ""},
    {"RRDDDD", "RRDDDDLDDLLRRUULLLUULLLDDDDDDDR", "..RRRRRDDDDDDDLLD.............D", "", "", ""},

    {"RRRDDDDDDDLLLDD", "...DLLLDDDDDL", "", "", "", ""},
    {"DDLDDDRDDD.URRRRRR", "........RRRRRR", "", "", "", ""},
    {"DDDDDDDDRRRDDRRRRRR", "DDDDRRRRRRRDD", "", "", "", ""},
    {"DLLLDDDDRRDDDDR..RRRRR", "..RDDD", "...RDD..DRRDDDLLLLDLLL", "", "", ""},
    {"UURRRRRRRDDDDDDD", ".UUUULRRRRRRRRRR", "", "", "", ""},

    {"DDDDD....U", "...RRRRRRDDDDDD", "", "", "", ""},
    {"RRRRRRRDDDDDD", "..RDDDDDD", "", "", "", ""},
    {"DDLDDDRD......U...........RRDDRRRRD", "...RRRRRRRRLLLLLLDDLLLDDDRDDDD", "", "", "", ""},
    {"DLLLLDD", "DLLLLDDRRRDDLLLRRRRRRR", "......URRRUUULLLLULLLL", "", "", ""},
    {"UUUU", ".UUUULLLLUUU", ".UUUURRRRUUU", "D", ".UUUU......UUUUU", ""},

};
#endif
