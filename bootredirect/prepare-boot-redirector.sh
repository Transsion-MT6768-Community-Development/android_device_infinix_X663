#!/bin/bash
# Build and install the X663 boot redirector into the Lineage recovery ramdisk.

set -euo pipefail

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
    echo "usage: $0 <recovery-root> [clang-bin]" >&2
    exit 2
fi

SRC_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$1" && pwd)"
if [ "$#" -eq 2 ] && [ -n "$2" ]; then
    if [ -d "$2" ]; then
        CLANG_BIN="$(cd "$2" && pwd)"
    else
        CLANG_BIN="$2"
    fi
else
    TREE_ROOT="$(cd "$SRC_DIR/../../../.." && pwd)"
    CLANG_BIN="$TREE_ROOT/prebuilts/clang/host/linux-x86/clang-r416183b1/bin"
    # Android 13 ships a newer prebuilt clang; use the newest available.
    if [ ! -x "$CLANG_BIN/clang" ]; then
        CLANG_BIN="$(find "$TREE_ROOT/prebuilts/clang/host/linux-x86" \
            -maxdepth 2 -type d -path '*/clang-r*/bin' 2>/dev/null | sort -V | tail -n 1 || true)"
    fi
    if [ -z "$CLANG_BIN" ] || [ ! -x "$CLANG_BIN/clang" ]; then
        echo "bootredirect: no usable clang under $TREE_ROOT/prebuilts/clang/host/linux-x86" >&2
        exit 1
    fi
fi
CC="$CLANG_BIN/clang"
LD="$CLANG_BIN/ld.lld"

if [ ! -x "$CC" ]; then
    echo "bootredirect: missing clang: $CC" >&2
    exit 1
fi
if [ ! -x "$LD" ]; then
    echo "bootredirect: missing ld.lld: $LD" >&2
    exit 1
fi

TMP="$ROOT/init.tmp"
rm -f "$TMP" "$ROOT/init" "$ROOT/twrp_redirect.sh"

"$CC" \
    --target=aarch64-linux-gnu \
    -march=armv8-a \
    -O2 \
    -ffreestanding \
    -fno-builtin \
    -fno-stack-protector \
    -fno-pic \
    -fno-pie \
    -nostdlib \
    -static \
    -B"$CLANG_BIN" \
    -fuse-ld=lld \
    -Wl,-e,_start \
    -Wl,--build-id=none \
    -Wl,-z,noexecstack \
    -o "$TMP" \
    "$SRC_DIR/boot_redirector.c"

# Android's build sandbox rejects the PATH `install` tool, so use cp/chmod.
cp -f "$TMP" "$ROOT/init"
chmod 0755 "$ROOT/init"
rm -f "$TMP"
cp -f "$SRC_DIR/twrp_redirect.sh" "$ROOT/twrp_redirect.sh"
chmod 0755 "$ROOT/twrp_redirect.sh"

echo "bootredirect: installed $ROOT/init and $ROOT/twrp_redirect.sh"
