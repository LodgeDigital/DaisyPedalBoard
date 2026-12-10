#!/bin/sh
# Builds the SlotBoard tests with the host compiler (no Daisy hardware or ARM toolchain needed).
# Our own files are built with full warnings; upstream files are built quietly.
set -e
cd "$(dirname "$0")"
OUT=/tmp/slot_board_test_build
mkdir -p "$OUT"
FLAGS="-std=gnu++20 -O1 -I stubs"
g++ $FLAGS -Wall -Wextra -c slot_board_test.cpp -o "$OUT/test.o"
g++ $FLAGS -Wall -Wextra -c ../slot_board.cpp -o "$OUT/slot_board.o"
g++ $FLAGS -w -c ../../Effect-Modules/base_effect_module.cpp -o "$OUT/base_effect_module.o"
g++ $FLAGS -w -c ../../Util/audio_utilities.cpp -o "$OUT/audio_utilities.o"
g++ "$OUT"/*.o -o "$OUT/slot_board_test"
"$OUT/slot_board_test"
