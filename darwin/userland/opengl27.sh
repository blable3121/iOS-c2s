#!/bin/bash
# darwin/userland/opengl27.sh: OpenGL ES for apps on iOS 27: EAGLContext's gl* table -> Mesa's OSMesa -> the Mali. iOS 27's
# OpenGLES dispatches as 16.5's (TSD slot 30, table at +0x20, the offsets of userland/userland/src/eagl_slots.txt).
# Into $OBJ/opengl/out (not $OBJ: inj26.sh takes the PAC out of every $OBJ/*.dylib); root26-darwin.sh copies them to
# /hakios/lib. arm64, as installed apps are:
#   libhakios-openglcore.dylib  components/opengl, and the table generated for this Mesa. The Metal plug-in opens it
#                               when an app makes its first OpenGL context (graphics/mali/plugin/MaliMetal.mm; gl_apps=0: not)
#   libOSMesa.8.dylib           external/osmesa/build.sh's
# Needs first: external/osmesa/build.sh.
set -euo pipefail
# shellcheck source=../../external/lib.sh
source "$(dirname "${BASH_SOURCE[0]}")/../../external/lib.sh"
ext_need sdk ldid
C=$IOS_REPO/components/opengl
M=$EXT/osmesa/out
[ -f "$M/libOSMesa.8.dylib" ] || ext_die "no $M/libOSMesa.8.dylib: external/osmesa/build.sh first"
G=$OBJ/opengl; A=$G/out
rm -rf "$G"; mkdir -p "$A"
cp "$C"/*.[ch] "$G/"
(cd "$US" && python3 ./mkeagl.py src/eagl_slots.txt "$M/gl.xml" "$M/exported-gl.txt" "$G/opengl_core.c" > "$G/eagl_gen.h")
cp "$M/libOSMesa.8.dylib" "$A/"
xnu-clang -arch arm64 -isysroot "$SDK" -O1 -mios-version-min=16.0 --ld-path="$DARWIN_LD" \
	-dynamiclib -install_name /hakios/lib/libhakios-openglcore.dylib -I"$G" \
	-Wno-unused-function -Wno-unused-variable -Wno-unused-parameter -Wno-deprecated-declarations \
	-o "$A/libhakios-openglcore.dylib" "$G/opengl_core.c" "$G/gl_osmesa.c" \
	-L"$A" -lOSMesa.8 -framework CoreFoundation -framework CoreGraphics -framework IOSurface -lobjc
for f in libOSMesa.8.dylib libhakios-openglcore.dylib; do
	"$LDID" -Cadhoc -S "$A/$f"
done
