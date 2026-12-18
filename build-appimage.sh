#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $(uname -m) == x86_64 ]] || { echo "Build on an x86-64 host" >&2; exit 1; }
mkdir -p build/appimage dist
runtime=build/appimage/runtime-x86_64
if [[ ! -f $runtime ]]; then
    curl -fL --retry 3 https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 -o "$runtime.tmp"
    mv "$runtime.tmp" "$runtime"
fi
echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  $runtime" | sha256sum -c -
engine=${CONTAINER_ENGINE:-docker}
"$engine" build -t cloudcodex-appimage:trixie packaging/appimage
args=()
if [[ $engine == podman ]]; then args+=(--userns=keep-id); fi
"$engine" run --rm --network=none "${args[@]}" --user "$(id -u):$(id -g)" \
    -v "$PWD:/src:ro" -v "$PWD/build/appimage:/work" -w /work \
    cloudcodex-appimage:trixie bash /src/packaging/appimage/package.sh
install -m755 build/appimage/CloudCodex-x86_64.AppImage dist/.cloudcodex-image-$$
mv -f dist/.cloudcodex-image-$$ dist/CloudCodex-x86_64.AppImage
