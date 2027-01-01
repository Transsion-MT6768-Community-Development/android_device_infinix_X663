#!/system/bin/sh
# Collect early boot and recovery evidence into /metadata/x663-debug.

MODE="$1"
[ -n "$MODE" ] || MODE=unknown

BASE=/metadata/x663-debug
BOOTS=$BASE/boots
DIR=
MOUNTED_BY_US=0
DMESG_MAX=524288
PSTORE_MAX=4194304

log() {
    echo "x663-boot-debug: $*" > /dev/kmsg 2>/dev/null
}

mount_metadata() {
    if grep -q ' /metadata ' /proc/mounts 2>/dev/null; then
        return 0
    fi
    dev=/dev/x663_metadata
    if [ ! -b "$dev" ]; then
        dev=/dev/block/by-name/md_udc
    fi
    if [ ! -b "$dev" ]; then
        dev=/dev/block/platform/bootdevice/by-name/md_udc
    fi
    if [ ! -b "$dev" ]; then
        log "metadata block device unavailable"
        return 1
    fi
    mkdir -p /metadata 2>/dev/null
    if mount -t ext4 -o rw,noatime,nosuid,nodev "$dev" /metadata 2>/dev/null; then
        MOUNTED_BY_US=1
        return 0
    fi
    log "metadata mount failed"
    return 1
}

unmount_metadata() {
    if [ "$MOUNTED_BY_US" = "1" ]; then
        sync 2>/dev/null
        umount /metadata 2>/dev/null
        MOUNTED_BY_US=0
    fi
}

copy_bounded() {
    src="$1"
    dst="$2"
    max="$3"
    [ -f "$src" ] || return 0
    head -c "$max" "$src" > "$dst" 2>/dev/null
}

dump_text() {
    src="$1"
    dst="$2"
    if [ -r "$src" ]; then
        cat "$src" > "$dst" 2>/dev/null
    else
        echo "(unavailable: $src)" > "$dst" 2>/dev/null
    fi
}

collect_stage() {
    stage="$1"
    dir="$2"
    mkdir -p "$dir/pstore" 2>/dev/null

    dump_text /proc/cmdline "$dir/cmdline.txt"
    dump_text /proc/bootconfig "$dir/bootconfig.txt"
    dump_text /proc/mounts "$dir/mounts-$stage.txt"
    dump_text /proc/partitions "$dir/partitions-$stage.txt"
    dump_text /proc/devices "$dir/devices-$stage.txt"
    dump_text /proc/filesystems "$dir/filesystems-$stage.txt"
    dump_text /proc/modules "$dir/modules-$stage.txt"
    dump_text /proc/uptime "$dir/uptime-$stage.txt"
    dump_text /proc/version "$dir/version-$stage.txt"
    dump_text /proc/last_kmsg "$dir/last_kmsg-$stage.txt"
    dump_text /proc/sys/kernel/tainted "$dir/tainted-$stage.txt"
    dump_text /proc/sys/kernel/printk "$dir/printk-$stage.txt"
    dump_text /proc/sys/kernel/panic "$dir/panic-$stage.txt"
    dump_text /proc/sys/kernel/panic_on_oops "$dir/panic_on_oops-$stage.txt"

    {
        echo "stage=$stage"
        echo "mode=$MODE"
        echo "boot_id=$(cat /proc/sys/kernel/random/boot_id 2>/dev/null)"
        echo "uptime=$(cat /proc/uptime 2>/dev/null)"
        date 2>/dev/null
        echo "pid=$$"
        id 2>/dev/null
    } > "$dir/collector-$stage.txt" 2>/dev/null

    if command -v dmesg >/dev/null 2>&1; then
        dmesg 2>/dev/null | tail -c "$DMESG_MAX" > "$dir/dmesg-$stage.txt"
    fi
    if command -v getprop >/dev/null 2>&1; then
        getprop > "$dir/getprop-$stage.txt" 2>&1
    fi
    if command -v ps >/dev/null 2>&1; then
        ps -A > "$dir/ps-$stage.txt" 2>&1 || ps > "$dir/ps-$stage.txt" 2>&1
    fi
    if command -v df >/dev/null 2>&1; then
        df -k > "$dir/df-$stage.txt" 2>&1
    fi
    if command -v blkid >/dev/null 2>&1; then
        blkid > "$dir/blkid-$stage.txt" 2>&1
    fi

    {
        echo "== /dev/block/by-name =="
        ls -l /dev/block/by-name 2>&1
        echo "== /dev/block/platform/bootdevice/by-name =="
        ls -l /dev/block/platform/bootdevice/by-name 2>&1
        echo "== /sys/class/block =="
        ls -l /sys/class/block 2>&1
    } > "$dir/block-by-name-$stage.txt" 2>/dev/null

    {
        echo "== /sys/fs/selinux/enforce =="
        cat /sys/fs/selinux/enforce 2>&1
        echo "== /sys/fs/selinux/status =="
        cat /sys/fs/selinux/status 2>&1
        echo "== getenforce =="
        getenforce 2>&1
        echo "== ls -Z /metadata =="
        ls -Z /metadata 2>&1
        echo "== ls -Z /metadata/x663-debug =="
        ls -Z /metadata/x663-debug 2>&1
    } > "$dir/selinux-$stage.txt" 2>/dev/null

    if [ -d /sys/fs/pstore ]; then
        for f in /sys/fs/pstore/*; do
            [ -f "$f" ] || continue
            copy_bounded "$f" "$dir/pstore/$(basename "$f")" "$PSTORE_MAX"
        done
    fi

    for f in /tmp/recovery.log /tmp/recovery.log.1 /tmp/last_log; do
        [ -f "$f" ] || continue
        copy_bounded "$f" "$dir/$(basename "$f")-$stage" "$DMESG_MAX"
    done

    {
        echo "stage=$stage mode=$MODE boot_id=$boot_id dir=$dir"
        cat /proc/uptime 2>/dev/null
    } >> "$dir/stages.txt" 2>/dev/null

    find "$dir" -type d -exec chmod 0755 {} \; 2>/dev/null
    find "$dir" -type f -exec chmod 0644 {} \; 2>/dev/null
    chmod 0755 "$BASE" "$BOOTS" 2>/dev/null
    sync 2>/dev/null
}

if ! mount_metadata; then
    exit 0
fi

boot_id=$(tr -d '\r\n ' < /proc/sys/kernel/random/boot_id 2>/dev/null)
case "$boot_id" in
    ''|*[!0-9a-zA-Z_-]*) boot_id=unknown ;;
esac

case "$boot_id" in
    ????????-????-????-????-????????????) ;;
    *)
        if [ "$boot_id" != "unknown" ]; then
            boot_id=unknown
        fi
        ;;
esac

if [ ${#boot_id} -gt 60 ] 2>/dev/null; then
    boot_id=unknown
fi

DIR=$BOOTS/$boot_id
if ! mkdir -p "$DIR" 2>/dev/null; then
    log "cannot create $DIR"
    unmount_metadata
    exit 0
fi

collect_stage "$MODE" "$DIR"

log "collected stage=$MODE boot_id=$boot_id dir=$DIR"
unmount_metadata
exit 0
