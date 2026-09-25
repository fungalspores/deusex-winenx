#!/bin/sh
# What the pack is built from, unpacked into components/:
#   components/wine-nx/            Wine-NX Test Build 4 (github.com/danfromtico/autorun):
#                                  DXVK's d3d9.dll, the runtime NRO and sphaira's 32-bit
#                                  forwarder, which nsp/build_nsp.py cuts its forwarder from
#   components/dxcontroller/v1.6.1 DXController 1.6.1 (github.com/dsgls/DXController, GPLv3)
# Not downloaded: the Visual C++ 2015-2022 x86 runtime the mod's launcher needs. Put
# msvcp140.dll and vcruntime140.dll (32-bit, 14.x; C:\Windows\SysWOW64 on a 64-bit
# Windows, or Microsoft's vc_redist.x86.exe) into components/vc2022/.
set -e
HERE=$(cd "$(dirname "$0")/.." && pwd)
WINENX=https://github.com/danfromtico/autorun/releases/download/test-build-4
MOD=https://github.com/dsgls/DXController/releases/download/v1.6.1/DXController-v1.6.1.zip

tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
curl -fL -o "$tmp/wine.zip" "$WINENX/autorun-test-build-4.zip"
curl -fL -o "$tmp/sphaira-32bit-forwaders.nro" "$WINENX/sphaira-32bit-forwaders.nro"
curl -fL -o "$tmp/DXController-v1.6.1.zip" "$MOD"
shasum -a 256 -c - <<EOF
183ebb2f5d4d17903e9f2e3d4d566d0921bfd568eee0567d21ead1e0f1241ad2  $tmp/wine.zip
ad34de3b9b71b12fd769939133db9f36e6e433f97d4093e387829acf6359a963  $tmp/sphaira-32bit-forwaders.nro
14f52be13b670da0e483e2c14cc2f324ae81fd1c0b17da5a05fd7fe123d53e0c  $tmp/DXController-v1.6.1.zip
EOF
rm -rf "$HERE/components/wine-nx" && mkdir -p "$HERE/components/wine-nx/switch"
unzip -q "$tmp/wine.zip" -d "$HERE/components/wine-nx"
cp "$tmp/sphaira-32bit-forwaders.nro" "$HERE/components/wine-nx/switch/"
rm -rf "$HERE/components/dxcontroller/v1.6.1" && mkdir -p "$HERE/components/dxcontroller/v1.6.1"
unzip -q "$tmp/DXController-v1.6.1.zip" -d "$HERE/components/dxcontroller/v1.6.1"
for f in DeusEx.exe SDL3.dll DeusEx.u DXController.u; do
    [ -f "$HERE/components/dxcontroller/v1.6.1/$f" ] || { echo "нет $f в архиве мода"; exit 1; }
done
[ -f "$HERE/components/vc2022/msvcp140.dll" ] && [ -f "$HERE/components/vc2022/vcruntime140.dll" ] ||
    echo "положите msvcp140.dll и vcruntime140.dll (x86) в components/vc2022/"
echo "готово: components/wine-nx, components/dxcontroller/v1.6.1"
