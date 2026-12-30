#!/bin/bash
# external/osmesa/test/run.sh MESA: hakios_drm_test, on a PC, with the headers of the Mesa in folder MESA (build.sh's)
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
cp "$HERE/../../../include/board/mali.h" "$W/hakios_mali.h"
"${CC:-cc}" -std=gnu11 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -pthread \
	-I"$W" -I"$HERE" -I"$1/include" -o "$W/test" "$HERE/hakios_drm_test.c"
"$W/test"
