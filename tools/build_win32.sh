#!/bin/sh
# Builds deusex/components/deusex_setup/deusex-setup.exe from tools/src/deusex_setup with the
# llvm-mingw release and the flags Wine-NX uses for its own war3-setup.exe (no C runtime,
# i686), and checks its byte work on this computer first (test_core.c).
#   LLVM_MINGW=/path/to/llvm-mingw sh deusex/tools/build_win32.sh
# Without LLVM_MINGW, uses components/toolchains/llvm-mingw-20260505-ucrt-macos-universal
# (here or in the parent folder) if it is there, or downloads the i686 parts of that
# release into a temp folder.
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
ROOT=$(cd "$HERE/.." && pwd)
SRC="$HERE/tools/src/deusex_setup"
top=llvm-mingw-20260505-ucrt-macos-universal
for dir in "$HERE" "$ROOT"; do
    if [ -z "$LLVM_MINGW" ] && [ -x "$dir/components/toolchains/$top/bin/i686-w64-mingw32-clang" ]; then
        LLVM_MINGW="$dir/components/toolchains/$top"
    fi
done
if [ -z "$LLVM_MINGW" ]; then
    tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
    curl -fL -o "$tmp/lm.tar.xz" https://github.com/mstorsjo/llvm-mingw/releases/download/20260505/$top.tar.xz
    tar -xJf "$tmp/lm.tar.xz" -C "$tmp" --exclude="$top/share" --exclude="$top/armv7-w64-mingw32" \
        --exclude="$top/x86_64-w64-mingw32" --exclude="$top/aarch64-w64-mingw32" --exclude="$top/arm64ec-w64-mingw32"
    LLVM_MINGW="$tmp/$top"
fi

# the byte work against the files the Python tools made, when the game is here
GAME="$HERE/game/System"
if [ -f "$GAME/Fire.dll" ] && [ -f "$HERE/sd/switch/wine/drive_c/deusex/System/Fire.dll" ]; then
    test_bin=$(mktemp)
    cc -Wall -Wextra -Werror -fsanitize=address,undefined -o "$test_bin" "$SRC/test_core.c"
    "$test_bin" fire "$GAME/Fire.dll" "$HERE/sd/switch/wine/drive_c/deusex/System/Fire.dll"
    "$test_bin" rut "$GAME/DeusEx.rut_u" "$HERE/components/dxcontroller/v1.6.1/DeusEx.u" \
        "$HERE/sd/switch/wine/drive_c/deusex/System/DeusEx.rut_u"
    rm -f "$test_bin"
fi

CC="$LLVM_MINGW/bin/i686-w64-mingw32-clang"
mkdir -p "$HERE/components/deusex_setup"
"$CC" -Os -Wall -Wextra -Werror -fno-builtin -nostdlib -Wl,--dynamicbase \
    -Wl,--entry,_start@0 -Wl,--image-base,0x10000000 \
    -o "$HERE/components/deusex_setup/deusex-setup.exe" "$SRC/deusex_setup.c" \
    -lole32 -luser32 -lkernel32 -lntdll
echo "готово: deusex/components/deusex_setup/deusex-setup.exe"
