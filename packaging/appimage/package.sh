#!/usr/bin/env bash
set -euo pipefail
cmake -S /src -B obj -DCMAKE_BUILD_TYPE=Release -DNEURALDECK_APPIMAGE=ON
cmake --build obj --target neuraldeck -j3
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
app="$stage/AppDir"
lib="$app/usr/lib"
share="$app/usr/share"
mkdir -p "$lib/gio/modules" "$share/glib-2.0/schemas" "$share/applications" "$share/icons/hicolor/scalable/apps"
install -Dm755 -s obj/neuraldeck "$app/usr/bin/neuraldeck"
install -m755 /src/packaging/appimage/AppRun "$app/"
cp /src/packaging/appimage/neuraldeck.{desktop,svg} "$app/"
desktop-file-validate "$app/neuraldeck.desktop"
cp "$app/neuraldeck.desktop" "$share/applications/"
cp "$app/neuraldeck.svg" "$share/icons/hicolor/scalable/apps/"
ln -s neuraldeck.svg "$app/.DirIcon"
cp -r /src/themes "$app/usr/bin/"
cp /usr/share/glib-2.0/schemas/gschemas.compiled "$share/glib-2.0/schemas/"
cp /usr/lib/x86_64-linux-gnu/gio/modules/libgiognutls.so "$lib/gio/modules/"
gio-querymodules "$lib/gio/modules"
# Use bundled MIME and font metadata even on minimal desktop images.
mkdir -p "$share/mime" "$app/etc/fonts"
cp /usr/share/mime/mime.cache "$share/mime/"
cp -rL /etc/fonts/{fonts.conf,conf.d} "$app/etc/fonts/"
pixbuf=/usr/lib/x86_64-linux-gnu/gdk-pixbuf-2.0
cp "$pixbuf/2.10.0/loaders/libpixbufloader_svg.so" "$lib/"
# Resolve the loader through AppRun's library path, independent of the mount point.
"$pixbuf/gdk-pixbuf-query-loaders" "$lib/libpixbufloader_svg.so" |
    sed 's@^".*/libpixbufloader_svg.so"@"libpixbufloader_svg.so"@' > "$lib/loaders.cache"
bash /src/packaging/clipboard.sh "$lib"
ldd obj/neuraldeck "$lib"/clipboard-tools/* "$lib/libpixbufloader_svg.so" "$lib/gio/modules/libgiognutls.so" | awk '$2=="=>" && $3 ~ /^\// {print $3}' | sort -u |
while read -r file; do
    case "${file##*/}" in
        libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|libresolv.so.*|libutil.so.*|librt.so.*|ld-linux*) continue ;;
    esac
    cp -L "$file" "$lib/"
done
mkdir "$lib/fallback"
mv "$lib/libfontconfig.so.1" "$lib/fallback/"
# Keep Debian copyright and license notices for the bundled libraries.
mkdir -p "$share/doc"
cp -r /usr/share/common-licenses "$share/"
for notice in /usr/share/doc/*/copyright; do
    pkg=$(basename "$(dirname "$notice")")
    install -Dm644 "$notice" "$share/doc/$pkg/copyright"
done
test -f "$lib/libvte-2.91.so.0"
test -f "$lib/libgtk-3.so.0"
mksquashfs "$app" "$stage/root.squashfs" -noappend -all-root -no-xattrs -no-progress -processors 3 -comp zstd -Xcompression-level 15 -b 1M
cat runtime-x86_64 "$stage/root.squashfs" >NeuralDeck-x86_64.AppImage
