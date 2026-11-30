#!/bin/sh
set -eu
version=0.18.2
prefix=${PREFIX:-/usr/local}
source_dir=${TMPDIR:-/tmp}/wlroots-$version
build_dir=$source_dir/build
pkg_path=$prefix/lib/pkgconfig:$prefix/lib/$(uname -m)-linux-gnu/pkgconfig
if PKG_CONFIG_PATH=$pkg_path:${PKG_CONFIG_PATH:-} pkg-config --exists wlroots-0.18; then
    exit 0
fi
rm -rf "$source_dir"
git clone --depth 1 --branch "$version" https://gitlab.freedesktop.org/wlroots/wlroots.git "$source_dir"
meson setup "$build_dir" "$source_dir" --prefix "$prefix" -Dexamples=false
ninja -C "$build_dir"
if [ "$(id -u)" -eq 0 ]; then
    ninja -C "$build_dir" install
else
    sudo ninja -C "$build_dir" install
fi
if command -v ldconfig >/dev/null 2>&1; then
    if [ "$(id -u)" -eq 0 ]; then
        ldconfig
    else
        sudo ldconfig
    fi
fi
