#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
format=${1:-7z}
case "$format" in
  zip|7z) ;;
  *) echo "Usage: $0 [7z|zip] [both|x64]" >&2; exit 2 ;;
esac
lib="$PWD/third_party/libvterm-0.3.3"
build_target() {
 local arch="$1" prefix="$2-w64-mingw32" dir="$PWD/build/$2" name="CloudCodex-windows-$1"
 mkdir -p "$dir" dist
 (
 cd "$dir"
 "$prefix-gcc" -Os -Wno-attributes -I"$lib/include" -c "$lib"/src/*.c
 "$prefix-windres" ../../src/windows/app.rc -I../../src/windows -o resource.o
 "$prefix-g++" -O1 -s -std=c++20 -DUNICODE -D_UNICODE -I../../third_party -I"$lib/include" ../../src/windows/main.cpp *.o -static -municode -mwindows -o cloudcodex.exe -lwinhttp -lcrypt32 -lgdiplus -lgdi32 -lcomdlg32 -lshell32 -lole32
 )
 local stage
 stage=$(mktemp -d)
 mkdir -p "$stage/CloudCodex"
 cp "$dir/cloudcodex.exe" "$stage/CloudCodex/"
 cp -r themes "$stage/CloudCodex/"
 cp "$lib/LICENSE" "$stage/CloudCodex/themes/libvterm-LICENSE.txt"
 cp third_party/nlohmann/LICENSE.MIT "$stage/CloudCodex/themes/nlohmann-LICENSE.txt"
 echo '{"project":"","theme":"terminal 80"}' >"$stage/CloudCodex/config.json"
 (
   cd "$stage"
   if [[ "$format" == zip ]]; then
     zip -9qr release.zip CloudCodex
   else
     7z a -mx=9 -ms=on -mmt=2 release.7z CloudCodex
   fi
 )
 mv "$stage/release.$format" "dist/$name.$format"
 mkdir -p "dist/$name"
 cp -r "$stage/CloudCodex/"{themes,cloudcodex.exe} "dist/$name/"
 if [[ ! -f dist/$name/config.json ]];then cp "$stage/CloudCodex/config.json" "dist/$name/";fi
 rm -rf "$stage"
}
build_target x64 x86_64
if [[ "${2:-both}" != x64 ]]; then build_target x86 i686; fi
