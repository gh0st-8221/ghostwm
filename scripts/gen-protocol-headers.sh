#!/bin/sh
set -eu
output_dir=${1:?}
include_dir=${2:?}
wayland_protocols_dir=${WAYLAND_PROTOCOLS_DIR:-/usr/share/wayland-protocols}
wlr_protocols_dir=${WLR_PROTOCOLS_DIR:-/usr/share/wlr-protocols}
mkdir -p "$output_dir"
find "$include_dir/wlr" -type f -name '*.h' -print0 |
    xargs -0 grep -hE '^[[:space:]]*#include "[^"]+-protocol\.h"' |
    sed -E 's/.*#include "([^"]+)".*/\1/' |
    sort -u |
    while IFS= read -r header; do
        xml_name=${header%-protocol.h}.xml
        xml_path=$(find "$wayland_protocols_dir" "$wlr_protocols_dir" -type f -name "$xml_name" -print -quit 2>/dev/null || true)
        if [ -z "$xml_path" ]; then
            printf 'Missing Wayland protocol XML for %s\n' "$header" >&2
            exit 1
        fi
        wayland-scanner server-header "$xml_path" "$output_dir/$header"
    done
