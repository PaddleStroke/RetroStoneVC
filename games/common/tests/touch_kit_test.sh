#!/bin/sh
# The kit's stick and button (games/common/src/house_touch.h): builds and runs games/common/tests/test_touch.c.
#   touch_kit_test.sh [out dir]        from the repository's root, like the games' tests
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): LICENSE-MIT.
O=${1:-build}
mkdir -p "$O"
${CC:-cc} -std=c11 -O1 -Wall -Wextra -Isdk/include -Igames/common/src games/common/tests/test_touch.c -o "$O/test_touch" && "$O/test_touch"
