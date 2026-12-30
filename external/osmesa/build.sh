#!/bin/bash
# external/osmesa/build.sh: Mesa's OSMesa with Panfrost (the Mali) and softpipe, for apps' OpenGL ES
# (darwin/userland/opengl27.sh makes it into /hakios/lib/libOSMesa.8.dylib, with the library that uses it)
#   -> $EXT/osmesa/out/libOSMesa.8.dylib
#      $EXT/osmesa/out/exported-gl.txt, gl.xml (for userland/userland/mkeagl.py)
#
# Source: Mesa 25.0.7, https://archive.mesa3d.org/mesa-25.0.7.tar.xz (MIT; the last release with OSMesa), with
#   mesa/*.patch       upstream HakiOS's (tools/mesa of its iOS 16 tree): OSMesa's ES profile, a surface as a texture,
#                      Panfrost on Darwin and on the Mali-G77
#   mesa/hakios-drm    what stands in for libdrm: its xf86drm.h, and ours onto the kernel's HakiosMali
# Compiled for arm64-apple-ios with the kernel's compat header, linked by ld64 (theos' cctools).
# The build is not the same byte for byte from one run to the next: the patched sources are what to compare.
set -euo pipefail
# shellcheck source=../lib.sh
source "$(dirname "${BASH_SOURCE[0]}")/../lib.sh"
HERE=$EXT_DIR/osmesa
ext_need llvm sdk curl bison flex python3
[ -x "$DARWIN_LD" ] || ext_die "no ld64 at $DARWIN_LD (theos' toolchain, or DARWIN_LD=FILE)"
CCTOOLS=$(dirname "$DARWIN_LD")
VERSION=25.0.7
SHA256=592272df3cf01e85e7db300c449df5061092574d099da275d19e97ef0510f8a6
B=$EXT/osmesa
mkdir -p "$B/out" "$B/bin"
cd "$B"
ext_file https://archive.mesa3d.org/mesa-$VERSION.tar.xz $SHA256 "$EXT/mesa-$VERSION.tar.xz"
# The sources: the archive's with mesa/*.patch on top, unpacked and patched again whenever a patch changes
PATCHES=$(cat "$HERE"/mesa/*.patch | sha256sum | cut -d' ' -f1)
if [ ! -d mesa-$VERSION ] || [ "$(cat mesa-$VERSION/.hakios-patches 2>/dev/null)" != "$PATCHES" ]; then
	rm -rf mesa-$VERSION build
	tar xJf "$EXT/mesa-$VERSION.tar.xz"
	for p in "$HERE"/mesa/*.patch; do
		patch -s --no-backup-if-mismatch -d mesa-$VERSION -p1 < "$p" || { rm -rf mesa-$VERSION; ext_die "$(basename "$p") does not apply"; }
	done
	echo "$PATCHES" > mesa-$VERSION/.hakios-patches
fi
mkdir -p mesa-$VERSION/src/hakios-drm
for f in "$HERE"/mesa/hakios-drm/*.[ch]; do
	cmp -s "$f" "mesa-$VERSION/src/hakios-drm/$(basename "$f")" || cp "$f" mesa-$VERSION/src/hakios-drm/
done
cmp -s "$IOS_REPO/include/board/mali.h" mesa-$VERSION/src/hakios-drm/hakios_mali.h ||
	cp "$IOS_REPO/include/board/mali.h" mesa-$VERSION/src/hakios-drm/hakios_mali.h
ext_venv "$EXT/mesa-venv"
for drv in clang clang++; do
	extra=; [ $drv = clang++ ] && extra=-fno-use-cxa-atexit
	cat > bin/$drv <<EOW
#!/bin/bash
exec "$LLVM/$drv" -include "$XNUDEPS/hostinc/xnu_clang_compat.h" -target arm64-apple-ios16.5 --ld-path="$DARWIN_LD" -w $extra "\$@"
EOW
	chmod 755 bin/$drv
done
cat > cross.ini <<INI
[binaries]
c = ['$B/bin/clang', '-arch', 'arm64', '-isysroot', '$SDK']
cpp = ['$B/bin/clang++', '-arch', 'arm64', '-isysroot', '$SDK', '-fuse-cxa-atexit']
objc = ['$B/bin/clang', '-arch', 'arm64', '-isysroot', '$SDK']
ar = '$LLVM/llvm-ar'
ranlib = '$LLVM/llvm-ranlib'
strip = '$LLVM/llvm-strip'
pkg-config = 'false'

[host_machine]
system = 'darwin'
subsystem = 'ios'
cpu_family = 'aarch64'
cpu = 'arm64'
endian = 'little'

[properties]
needs_exe_wrapper = true
INI
[ -f build/build.ninja ] || meson setup build mesa-$VERSION --cross-file cross.ini --wrap-mode=nofallback \
	--prefix=/hakios --libdir=lib --buildtype=release -Db_ndebug=true \
	-Dplatforms= -Dgallium-drivers=softpipe,panfrost -Dvulkan-drivers= -Dglx=disabled -Degl=disabled -Dgbm=disabled \
	-Dosmesa=true -Dllvm=disabled -Dshared-glapi=enabled -Dgles1=enabled -Dgles2=enabled -Dopengl=true \
	-Dzstd=disabled -Dxmlconfig=disabled -Dexpat=disabled -Dshader-cache=enabled -Dshader-cache-default=false -Dvalgrind=disabled \
	-Dlibunwind=disabled -Dglvnd=disabled -Dvideo-codecs= -Dtools= -Dgallium-vdpau=disabled -Dgallium-va=disabled \
	-Dgallium-xa=disabled -Dlmsensors=disabled -Dbuild-tests=false > meson-setup.log 2>&1 ||
	{ tail -25 meson-setup.log; rm -rf build; ext_die "meson setup failed ($B/meson-setup.log)"; }
ninja -C build src/gallium/targets/osmesa/libOSMesa.8.dylib > ninja.log 2>&1 ||
	{ grep -A12 FAILED ninja.log | head -40; ext_die "the build failed ($B/ninja.log)"; }
# (cctools' strip: what LLVM's leaves has a layout that install_name_tool refuses)
"$CCTOOLS/strip" -x build/src/gallium/targets/osmesa/libOSMesa.8.dylib -o out/libOSMesa.8.dylib
"$CCTOOLS/install_name_tool" -id /hakios/lib/libOSMesa.8.dylib out/libOSMesa.8.dylib
"$CCTOOLS/nm" -gU out/libOSMesa.8.dylib | awk '$3 ~ /^_gl/ { print substr($3, 2) }' > out/exported-gl.txt
cp mesa-$VERSION/src/mapi/glapi/registry/gl.xml out/gl.xml
echo "  OSMesa: $B/out/libOSMesa.8.dylib, $(stat -c %s out/libOSMesa.8.dylib) bytes, $(wc -l < out/exported-gl.txt) gl* functions"
