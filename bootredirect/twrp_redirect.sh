#!/system/bin/sh
# X663 TWRP redirect script

log() {
    echo "x663-redirector: $*" > /dev/kmsg 2>/dev/null
}

fallback() {
    cd / 2>/dev/null
    /system/bin/umount -l /sys 2>/dev/null
    /system/bin/umount -l /proc 2>/dev/null
    exec /system/bin/init
}

log "TWRP redirect script started"

if [ -f /system/bin/x663-boot-debug.sh ]; then
    /system/bin/sh /system/bin/x663-boot-debug.sh twrp-pre >/dev/null 2>&1
fi

count_twrp_attempt() {
    meta_dev=/dev/x663_metadata
    meta_dir=/metadata
    attempt_file=$meta_dir/x663-twrp-attempts

    if [ ! -b "$meta_dev" ]; then
        log "metadata block node missing; boot attempt counter disabled"
        return 0
    fi

    mkdir -p "$meta_dir" 2>/dev/null
    if ! /system/bin/mount -t ext4 -o rw,noatime "$meta_dev" "$meta_dir" 2>/dev/null; then
        log "metadata mount failed; boot attempt counter disabled"
        return 0
    fi

    previous=0
    if [ -f "$attempt_file" ]; then
        read -r previous < "$attempt_file" 2>/dev/null || previous=0
    fi
    case "$previous" in
        ''|*[!0-9]*) previous=0 ;;
    esac

    attempt=$((previous + 1))
    if [ "$attempt" -ge 3 ]; then
        log "three failed TWRP boots; resetting counter and using Lineage init"
        rm -f "$attempt_file" 2>/dev/null
        /system/bin/umount "$meta_dir" 2>/dev/null
        fallback
    fi

    if echo "$attempt" > "$attempt_file" 2>/dev/null; then
        log "TWRP boot attempt $attempt of 3"
    else
        log "failed to write TWRP boot attempt counter"
    fi
    /system/bin/umount "$meta_dir" 2>/dev/null
    return 0
}

count_twrp_attempt

if echo on > /proc/sys/kernel/printk_devkmsg 2>/dev/null; then
    log "devkmsg ratelimit disabled"
else
    log "devkmsg ratelimit disable failed"
fi

cd /twrp_root || {
    log "cd /twrp_root failed"
    fallback
}

/system/bin/gzip -dc /tmp/vendor_ramdisk.cpio.gz > /tmp/vendor_ramdisk.cpio || {
    log "gzip extraction failed"
    fallback
}

/system/bin/cpio -idu < /tmp/vendor_ramdisk.cpio || {
    log "cpio extraction failed"
    fallback
}

rm -f /tmp/vendor_ramdisk.cpio.gz /tmp/vendor_ramdisk.cpio

mkdir -p /twrp_root/dev 2>/dev/null
/system/bin/mknod /twrp_root/dev/null c 1 3 2>/dev/null
/system/bin/mknod /twrp_root/dev/zero c 1 5 2>/dev/null
/system/bin/mknod /twrp_root/dev/random c 1 8 2>/dev/null
/system/bin/mknod /twrp_root/dev/urandom c 1 9 2>/dev/null

if [ ! -x /twrp_root/system/bin/init ]; then
    log "TWRP init missing"
    fallback
fi

/system/bin/mount -o bind /twrp_root /twrp_root || {
    log "bind mount /twrp_root failed"
    fallback
}
log "bind-mounted /twrp_root"

log "starting TWRP init"
exec /system/bin/chroot /twrp_root /init
log "chroot /twrp_root /init failed"
fallback
