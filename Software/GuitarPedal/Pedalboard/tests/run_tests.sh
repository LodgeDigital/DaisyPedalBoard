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

# Presets: the store and the presets page. Give a folder to get a picture of each screen in it.
g++ $FLAGS -w presets_test.cpp ../pedal_art.cpp "$OUT/slot_board.o" "$OUT/base_effect_module.o" "$OUT/audio_utilities.o" \
    -o "$OUT/presets_test"
"$OUT/presets_test" "$@"

# Tuner: made-up guitar strings.
g++ -std=gnu++20 -O2 -Wall -Wextra tuner_test.cpp ../tuner.cpp -o "$OUT/tuner_test"
"$OUT/tuner_test"

# Wah and foot pedal: how it sweeps, that it stays steady, and that an empty socket is ignored.
g++ $FLAGS -w -c ../../Effect-Modules/wah_module.cpp -o "$OUT/wah_module.obj"
g++ $FLAGS -Wall -Wextra wah_test.cpp "$OUT/wah_module.obj" "$OUT/base_effect_module.o" "$OUT/audio_utilities.o" -o "$OUT/wah_test"
"$OUT/wah_test"
