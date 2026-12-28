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
