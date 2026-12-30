#!/bin/bash
# Build the SLA/iOS 12 GPU userland on a Mac with Xcode:
#   - Mesa 25.0.7 (softpipe + freedreno/msm) -> libOSMesa.8.dylib
#   - libredwood-gl.dylib (EAGLContext shim from ../gpu/eagl.c)
#   - libredwood-gputest.dylib (standalone OSmesa ES3 draw/readback self-test)
#
# usage: build-sla-gpu-macos.sh [WORKDIR]
#   default WORKDIR: <ios-topaz>/userland/mesa/build-sla   (outputs in WORKDIR/out)
#
# Self-contained: downloads Mesa and GNU bison if needed, creates a Python venv
# with meson/mako/pyyaml/packaging, applies the patches in this directory and
# ../gpu/redwood-drm over them. Runs on macOS with Xcode's iPhoneOS SDK.
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
GPU=$(cd "$HERE/../gpu" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
W=${1:-"$ROOT/userland/mesa/build-sla"}
mkdir -p "$W/out"
W=$(cd "$W" && pwd)

V=25.0.7
SHA=592272df3cf01e85e7db300c449df5061092574d099da275d19e97ef0510f8a6
SDK=$(xcrun --sdk iphoneos --show-sdk-path)
CC=$(xcrun -f clang)
CXX=$(xcrun -f clang++)
AR=$(xcrun -f ar)
RANLIB=$(xcrun -f ranlib)
STRIP=$(xcrun -f strip)
echo "build-sla-gpu-macos: Xcode SDK $SDK"
echo "build-sla-gpu-macos: work $W"

# ---- GNU bison >= 3 (macOS's /usr/bin/bison 2.3 cannot build Mesa's ir3 parser)
BISON_OK=0
if command -v bison >/dev/null 2>&1; then
	VMAJ=$(bison --version 2>/dev/null | head -1 | sed -n 's/.* \([0-9][0-9]*\)\.[0-9].*/\1/p')
	if [ -n "$VMAJ" ] && [ "$VMAJ" -ge 3 ] 2>/dev/null; then BISON_OK=1; fi
fi
if [ "$BISON_OK" = 0 ] && [ -x "$W/host/bin/bison" ]; then BISON_OK=1; fi
if [ "$BISON_OK" = 0 ]; then
	cd "$W"
	if [ ! -f bison-3.8.2.tar.xz ]; then
		curl -sL --fail -o bison-3.8.2.tar.xz https://ftp.gnu.org/gnu/bison/bison-3.8.2.tar.xz
	fi
	echo "9bba0214ccf7f1079c5d59210045227bcf619519840ebfa80cd3849cff5a5bf2  bison-3.8.2.tar.xz" | shasum -a 256 -c - >/dev/null
	rm -rf bison-3.8.2
	tar xJf bison-3.8.2.tar.xz
	echo "build-sla-gpu-macos: building GNU bison 3.8.2..."
	(cd bison-3.8.2 && ./configure -q --prefix="$W/host" && make -s -j8 && make -s install) >"$W/bison-build.log" 2>&1
fi

# ---- Python venv for meson and Mesa's generators
if ! "$W/venv/bin/python3" -c 'import mesonbuild, mako, yaml, packaging' >/dev/null 2>&1; then
	rm -rf "$W/venv"
	python3 -m venv "$W/venv"
	"$W/venv/bin/pip" -q install meson mako pyyaml packaging
fi
export PATH="$W/host/bin:$W/venv/bin:/opt/homebrew/opt/bison/bin:$PATH"
echo "build-sla-gpu-macos: meson $(meson --version), bison $(bison --version | head -1)"

# ---- Mesa source + patches
if [ ! -f "$W/mesa-$V.tar.xz" ]; then
	curl -sL --fail -o "$W/mesa-$V.tar.xz" "https://archive.mesa3d.org/mesa-$V.tar.xz"
fi
echo "$SHA  $W/mesa-$V.tar.xz" | shasum -a 256 -c - >/dev/null
PATCH_HASH=$({ cat "$HERE/freedreno-darwin.patch" "$HERE/ir3-round-default.patch" \
	"$HERE/ir3-shift-split.patch" "$HERE/osmesa-es-profile.patch" \
	"$HERE/redwood-drm/redwood_drm.c" "$HERE/redwood-drm/xf86drm.h"; } | shasum -a 256 | cut -d' ' -f1)
if [ ! -d "$W/mesa-$V" ] || [ "$(cat "$W/mesa-$V/.sla-patch-hash" 2>/dev/null || true)" != "$PATCH_HASH" ]; then
	echo "build-sla-gpu-macos: unpacking and patching Mesa $V..."
	rm -rf "$W/mesa-$V" "$W/build"
	(cd "$W" && tar xJf "mesa-$V.tar.xz")
	for p in freedreno-darwin.patch ir3-round-default.patch ir3-shift-split.patch osmesa-es-profile.patch; do
		patch -s --no-backup-if-mismatch -d "$W/mesa-$V" -p1 < "$HERE/$p"
	done
	rm -rf "$W/mesa-$V/src/redwood-drm"
	cp -R "$HERE/redwood-drm" "$W/mesa-$V/src/redwood-drm"
	echo "$PATCH_HASH" > "$W/mesa-$V/.sla-patch-hash"
fi

cat > "$W/cross.ini" <<INI
[binaries]
c = ['$CC', '-target', 'arm64-apple-ios12.0', '-isysroot', '$SDK']
cpp = ['$CXX', '-target', 'arm64-apple-ios12.0', '-isysroot', '$SDK']
objc = ['$CC', '-target', 'arm64-apple-ios12.0', '-isysroot', '$SDK']
ar = '$AR'
ranlib = '$RANLIB'
strip = '$STRIP'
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

if [ ! -f "$W/build/build.ninja" ]; then
	echo "build-sla-gpu-macos: meson setup..."
	if ! meson setup "$W/build" "$W/mesa-$V" --cross-file "$W/cross.ini" --wrap-mode=nofallback \
		--prefix=/usr --libdir=lib --buildtype=release -Db_ndebug=true \
		-Dplatforms= -Dgallium-drivers=softpipe,freedreno -Dfreedreno-kmds=msm \
		-Dvulkan-drivers= -Dglx=disabled -Degl=disabled -Dgbm=disabled \
		-Dosmesa=true -Dllvm=disabled -Dshared-glapi=enabled -Dgles1=disabled \
		-Dgles2=enabled -Dopengl=true -Dzstd=disabled -Dxmlconfig=disabled \
		-Dexpat=disabled -Dshader-cache=disabled -Dvalgrind=disabled \
		-Dlibunwind=disabled -Dglvnd=disabled -Dvideo-codecs= -Dtools= \
		-Dgallium-vdpau=disabled -Dgallium-va=disabled -Dgallium-xa=disabled \
		-Dlmsensors=disabled -Dbuild-tests=false >"$W/meson-setup.log" 2>&1; then
		cat "$W/meson-setup.log" >&2
		exit 1
	fi
fi

echo "build-sla-gpu-macos: ninja..."
if ! ninja -C "$W/build" >"$W/ninja.log" 2>&1; then
	tail -150 "$W/ninja.log" >&2
	exit 1
fi

# ---- libOSMesa.8.dylib
OSMESA_BUILD="$W/build/src/gallium/targets/osmesa/libOSMesa.8.dylib"
[ -f "$OSMESA_BUILD" ] || { echo "ERROR: $OSMESA_BUILD missing" >&2; exit 1; }
rm -f "$W/out/libOSMesa.8.dylib"
"$STRIP" -x -o "$W/out/libOSMesa.8.dylib" "$OSMESA_BUILD"
install_name_tool -id /usr/lib/libOSMesa.8.dylib "$W/out/libOSMesa.8.dylib"

# ---- eagl.c function table and libredwood-gl.dylib
nm -gU "$W/out/libOSMesa.8.dylib" | awk '$3 ~ /^_gl/ { print substr($3, 2) }' > "$W/out/exported-gl.txt"
cp "$W/mesa-$V/src/mapi/glapi/registry/gl.xml" "$W/out/gl.xml"
python3 "$GPU/mkeagl.py" "$GPU/eagl_slots.txt" "$W/out/gl.xml" "$W/out/exported-gl.txt" "$GPU/eagl.c" \
	>"$W/out/eagl_gen.h"

"$CC" -target arm64-apple-ios12.0 -isysroot "$SDK" -O2 -dynamiclib \
	-install_name /usr/lib/libredwood-gl.dylib \
	-I"$W/out" -I"$GPU" \
	-framework CoreFoundation -framework CoreGraphics -framework IOKit -framework IOSurface -lobjc \
	-o "$W/out/libredwood-gl.dylib" "$GPU/eagl.c" "$GPU/gl_osmesa.c" "$W/out/libOSMesa.8.dylib"

# ---- standalone GPU draw/readback self-test
"$CC" -target arm64-apple-ios12.0 -isysroot "$SDK" -O2 -dynamiclib \
	-install_name /usr/lib/libredwood-gputest.dylib \
	-o "$W/out/libredwood-gputest.dylib" "$GPU/gputest.c" "$W/out/libOSMesa.8.dylib"

# ---- ad-hoc sign (arm64 iOS requires a valid signature)
codesign -s - -f "$W/out/libOSMesa.8.dylib" "$W/out/libredwood-gl.dylib" "$W/out/libredwood-gputest.dylib"
codesign --verify --verbose=2 "$W/out/libOSMesa.8.dylib" "$W/out/libredwood-gl.dylib" "$W/out/libredwood-gputest.dylib"

echo "build-sla-gpu-macos: output in $W/out"
ls -l "$W/out/libOSMesa.8.dylib" "$W/out/libredwood-gl.dylib" "$W/out/libredwood-gputest.dylib"
echo "--- dependencies ---"
otool -L "$W/out/libredwood-gl.dylib"
otool -L "$W/out/libredwood-gputest.dylib"
echo "--- sha256 ---"
shasum -a 256 "$W/out/libOSMesa.8.dylib" "$W/out/libredwood-gl.dylib" "$W/out/libredwood-gputest.dylib"
