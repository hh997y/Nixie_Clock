#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .pio/tests
src=Nixie_Clock_Arduino_Code/time
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -I"$src" "$src/Clock.cpp" tests/test_clock.cpp -o .pio/tests/clock
.pio/tests/clock
.pio/tests/clock frames > .pio/tests/midnight.txt
cmp tests/midnight-v1.txt .pio/tests/midnight.txt
echo 'PASS 100 original midnight frames'
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -Itests/fake -I"$src" "$src/Clock.cpp" "$src/Display.cpp" tests/test_board.cpp -o .pio/tests/board
.pio/tests/board
