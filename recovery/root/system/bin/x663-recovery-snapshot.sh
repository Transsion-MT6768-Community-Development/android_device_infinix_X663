#!/system/bin/sh
# Snapshot this recovery boot's evidence for adb pull.

# adbd (shell uid) can read only shell_data_file; tmpfs has no xattr here.
PULL_DIR=/tmp/x663-logs
STORE_DIR=/metadata/x663-logs/current

collect() {
    dir="$1"
    mkdir -p "$dir/pstore" 2>/dev/null

    for f in /tmp/recovery.log /tmp/recovery.log.1; do
        [ -f "$f" ] && cp -f "$f" "$dir/$(basename "$f")" 2>/dev/null
    done
    dmesg > "$dir/dmesg.txt" 2>/dev/null
    getprop > "$dir/getprop.txt" 2>/dev/null
    cat /proc/cmdline > "$dir/cmdline.txt" 2>/dev/null
    cat /proc/mounts > "$dir/mounts.txt" 2>/dev/null
    cat /proc/last_kmsg > "$dir/last_kmsg.txt" 2>/dev/null
    df -k > "$dir/df.txt" 2>/dev/null

    for f in /sys/fs/pstore/*; do
        [ -f "$f" ] && cp -f "$f" "$dir/pstore/$(basename "$f")" 2>/dev/null
    done

    chmod 0755 "$dir" "$dir/pstore" 2>/dev/null
    chmod 0644 "$dir"/*.txt "$dir"/recovery.log* "$dir"/pstore/* 2>/dev/null
}

mkdir -p "$PULL_DIR" 2>/dev/null
if ! grep -q " $PULL_DIR " /proc/mounts; then
    mount -t tmpfs -o context=u:object_r:shell_data_file:s0,size=32m,mode=0755 \
        tmpfs "$PULL_DIR" 2>/dev/null
    if grep -q " $PULL_DIR " /proc/mounts; then
        echo "<6>x663: snapshot tmpfs mounted as shell_data_file" > /dev/kmsg 2>/dev/null
    else
        echo "<6>x663: snapshot tmpfs mount failed" > /dev/kmsg 2>/dev/null
    fi
fi

export_debug() {
    dst="$1"
    [ -d /metadata/x663-debug ] || return 0
    mkdir -p "$dst/boot-debug" 2>/dev/null
    for f in /metadata/x663-debug/history.txt /metadata/x663-debug/last_boot_id; do
        [ -f "$f" ] && cp -f "$f" "$dst/boot-debug/$(basename "$f")" 2>/dev/null
    done
    boot_id=$(cat /proc/sys/kernel/random/boot_id 2>/dev/null | tr -d ' \r\n')
    case "$boot_id" in
        ''|*[!0-9a-zA-Z_-]*) boot_id=unknown ;;
    esac
    if [ -d "/metadata/x663-debug/boots/$boot_id" ]; then
        mkdir -p "$dst/boot-debug/boots/$boot_id" 2>/dev/null
        for f in /metadata/x663-debug/boots/"$boot_id"/*; do
            [ -f "$f" ] && cp -f "$f" "$dst/boot-debug/boots/$boot_id/" 2>/dev/null
        done
        if [ -d /metadata/x663-debug/boots/"$boot_id"/pstore ]; then
            mkdir -p "$dst/boot-debug/boots/$boot_id/pstore" 2>/dev/null
            for f in /metadata/x663-debug/boots/"$boot_id"/pstore/*; do
                [ -f "$f" ] && cp -f "$f" "$dst/boot-debug/boots/$boot_id/pstore/" 2>/dev/null
            done
        fi
    fi
    prev_id=$(cat /metadata/x663-debug/last_boot_id 2>/dev/null | tr -d ' \r\n')
    if [ -n "$prev_id" ] && [ "$prev_id" != "$boot_id" ]; then
        case "$prev_id" in
            *[!0-9a-zA-Z_-]*) prev_id= ;;
        esac
        if [ -n "$prev_id" ] && [ -d "/metadata/x663-debug/boots/$prev_id/pstore" ]; then
            mkdir -p "$dst/boot-debug/boots/$prev_id/pstore" 2>/dev/null
            for f in /metadata/x663-debug/boots/"$prev_id"/pstore/*; do
                [ -f "$f" ] && cp -f "$f" "$dst/boot-debug/boots/$prev_id/pstore/" 2>/dev/null
            done
        fi
    fi
    find "$dst/boot-debug" -type d -exec chmod 0755 {} \; 2>/dev/null
    find "$dst/boot-debug" -type f -exec chmod 0644 {} \; 2>/dev/null
}

i=0
while [ "$i" -lt 20 ]; do
    boot_id=$(cat /proc/sys/kernel/random/boot_id 2>/dev/null | tr -d ' \r\n')
    [ -f "/metadata/x663-debug/boots/$boot_id/collector-lineage.txt" ] && break
    i=$((i + 1))
    sleep 0.1 2>/dev/null || sleep 1 2>/dev/null
done

collect "$PULL_DIR/current"
export_debug "$PULL_DIR/current"

if [ -d /metadata ] && [ -w /metadata ]; then
    collect "$STORE_DIR"
    export_debug "$STORE_DIR"
fi

exit 0
