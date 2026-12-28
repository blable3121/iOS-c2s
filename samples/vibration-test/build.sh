#!/bin/bash
# build.sh OUT.ipa: the application, unsigned (the phone's installer signs it). Needs darwin/userland/env.sh's THEOS, IOS, OBJ, BOARD.
set -e
here=$(cd "$(dirname "$0")" && pwd); out=$(realpath -m "$1"); . "$here/../../darwin/userland/env.sh"
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT; app=$work/Payload/VibrationTest.app; mkdir -p "$app"
$DYN -fobjc-arc -framework Foundation -framework UIKit -framework CoreHaptics -framework CoreMotion -framework AudioToolbox -framework CoreGraphics -o "$app/VibrationTest" "$here/main.m"
pac_strip "$app/VibrationTest"
cp "$here/Info.plist" "$app/"; printf 'APPL????' > "$app/PkgInfo"
python3 - "$app" "$out" <<'PY'
import math, os, struct, sys, zipfile, zlib
app, out = sys.argv[1:]
# the icon: a phone between two waves on each side
def inside(x, y):
    if abs(x) < .17 and abs(y) < .30:
        return not (abs(x) < .125 and abs(y) < .235)
    r = math.hypot(x, y * .62)
    return abs(x) > .2 and abs(y) < .22 and (abs(r - .275) < .02 or abs(r - .365) < .02)
for size, scale in ((120, 2), (180, 3)):
    rows = bytearray()
    for j in range(size):
        rows.append(0)
        for i in range(size):
            cover = sum(inside((i + (a + .5) / 4) / size - .5, (j + (b + .5) / 4) / size - .5) for a in range(4) for b in range(4)) / 16
            top, low = (255, 122, 61), (226, 54, 88)
            back = [t + (l - t) * j / size for t, l in zip(top, low)]
            rows += bytes(round(c + (255 - c) * cover) for c in back)
    chunk = lambda kind, body: struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    open(f'{app}/AppIcon60x60@{scale}x.png', 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(rows), 9)) + chunk(b'IEND', b''))
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for name in sorted(os.listdir(app)):
        info = zipfile.ZipInfo(f'Payload/VibrationTest.app/{name}'); info.external_attr = (0o755 if name == 'VibrationTest' else 0o644) << 16
        info.compress_type = zipfile.ZIP_DEFLATED; z.writestr(info, open(f'{app}/{name}', 'rb').read())
PY
ls -l "$out"
