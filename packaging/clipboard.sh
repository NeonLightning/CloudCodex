#!/usr/bin/env bash
set -euo pipefail
lib=$1
for tool in wl-copy wl-paste xclip; do
    install -Dm755 "/usr/bin/$tool" "$lib/clipboard-tools/$tool"
    install -Dm755 "$(dirname "$0")/clipboard-tool" "$lib/clipboard-bin/$tool"
done
