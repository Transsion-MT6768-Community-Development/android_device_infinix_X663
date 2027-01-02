/* X663 boot redirector. */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef long s64;

#define AT_FDCWD (-100)
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 0100
#define O_TRUNC 01000
#define O_APPEND 02000
#define O_DIRECTORY 040000
#define S_IFCHR 0020000
#define S_IFBLK 0060000
#define MNT_DETACH 2
#define AT_REMOVEDIR 0x200
#define MS_NOSUID 2
#define MS_NODEV 4
#define MS_NOEXEC 8
#define MS_NOATIME 1024
#define SEEK_SET 0

#define SYS_mkdirat 34
#define SYS_unlinkat 35
#define SYS_mknodat 33
#define SYS_mount 40
#define SYS_umount2 39
#define SYS_openat 56
#define SYS_close 57
#define SYS_getdents64 61
#define SYS_lseek 62
#define SYS_read 63
#define SYS_write 64
#define SYS_pread64 67
#define SYS_pwrite64 68
#define SYS_nanosleep 101
#define SYS_fsync 82
#define SYS_exit_group 94
#define SYS_execve 221

#define PAGE_BUDGET 67108864ULL
#define X663_CMDLINE_MAX (64 * 1024)

struct linux_dirent64 {
    u64 d_ino;
    s64 d_off;
    u16 d_reclen;
    u8 d_type;
    char d_name[];
} __attribute__((packed));

struct timespec {
    long tv_sec;
    long tv_nsec;
};

static int log_fd = -1;
static int console_fd = -1;
static int g_last_read_truncated;
static u32 g_vendor_major;
static u32 g_vendor_minor;
static long g_vendor_mknod_rc;
static int g_meta_node_ready;
static int g_debug_boot_id_valid;
static char g_debug_boot_id[64];
static u8 g_copy_buf[65536];
#define DEBUG_MAX_BOOTS 6
static char g_prune_hist[8192];
static char g_prune_lines[DEBUG_MAX_BOOTS][256];
static char g_prune_ids[DEBUG_MAX_BOOTS][64];

static inline long syscall0(long n)
{
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = 0;
    __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8) : "memory");
    return x0;
}

static inline long syscall1(long n, long a0)
{
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8) : "memory");
    return x0;
}

static inline long syscall2(long n, long a0, long a1)
{
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1) : "memory");
    return x0;
}

static inline long syscall3(long n, long a0, long a1, long a2)
{
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory");
    return x0;
}

static inline long syscall4(long n, long a0, long a1, long a2, long a3)
{
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3) : "memory");
    return x0;
}

static inline long syscall5(long n, long a0, long a1, long a2, long a3, long a4)
{
    register long x8 __asm__("x8") = n;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    register long x4 __asm__("x4") = a4;
    __asm__ volatile("svc 0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4) : "memory");
    return x0;
}

static u64 c_strlen(const char *s)
{
    u64 n = 0;
    while (s[n])
        n++;
    return n;
}

static int c_strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(u8)*a - (int)(u8)*b;
}

static int c_memcmp(const void *a, const void *b, u64 n)
{
    const u8 *pa = a;
    const u8 *pb = b;
    for (u64 i = 0; i < n; i++) {
        if (pa[i] != pb[i])
            return (int)pa[i] - (int)pb[i];
    }
    return 0;
}

static void *c_memcpy(void *dst, const void *src, u64 n)
{
    u8 *d = dst;
    const u8 *s = src;
    for (u64 i = 0; i < n; i++)
        d[i] = s[i];
    return dst;
}

static void *c_memset(void *dst, int value, u64 n)
{
    u8 *d = dst;
    for (u64 i = 0; i < n; i++)
        d[i] = (u8)value;
    return dst;
}

static int write_all(int fd, const void *buf, u64 len)
{
    const u8 *p = buf;
    while (len) {
        long n = syscall3(SYS_write, fd, (long)p, (long)len);
        if (n <= 0)
            return 0;
        p += n;
        len -= (u64)n;
    }
    return 1;
}

static void log_write_line(const char *line, u64 n)
{
    if (log_fd >= 0)
        write_all(log_fd, line, n);
    if (console_fd >= 0 && console_fd != log_fd)
        write_all(console_fd, line, n);
}

static void log_msg(const char *msg)
{
    static const char prefix[] = "x663-redirector: ";
    char line[256];
    u64 n = 0;

    for (u64 i = 0; i < sizeof(prefix) - 1 && n < sizeof(line) - 2; i++)
        line[n++] = prefix[i];
    for (u64 i = 0; msg[i] && n < sizeof(line) - 2; i++)
        line[n++] = msg[i];
    line[n++] = '\n';
    log_write_line(line, n);
}

static u64 log_append_str(char *line, u64 n, u64 cap, const char *s)
{
    for (u64 i = 0; s[i] && n < cap - 2; i++)
        line[n++] = s[i];
    return n;
}

static u64 log_append_u64(char *line, u64 n, u64 cap, u64 value)
{
    char tmp[24];
    int t = 0;
    do {
        tmp[t++] = (char)('0' + (value % 10));
        value /= 10;
    } while (value);
    while (t > 0 && n < cap - 2)
        line[n++] = tmp[--t];
    return n;
}

static void log_num(const char *msg, s64 value)
{
    char line[256];
    u64 n = 0;
    n = log_append_str(line, n, sizeof(line), "x663-redirector: ");
    n = log_append_str(line, n, sizeof(line), msg);
    if (value < 0) {
        if (n < sizeof(line) - 2)
            line[n++] = '-';
        value = -value;
    }
    n = log_append_u64(line, n, sizeof(line), (u64)value);
    line[n++] = '\n';
    log_write_line(line, n);
}

static void log_bytes(const char *msg, const u8 *bytes, int count)
{
    static const char hex[] = "0123456789abcdef";
    char line[256];
    u64 n = 0;
    n = log_append_str(line, n, sizeof(line), "x663-redirector: ");
    n = log_append_str(line, n, sizeof(line), msg);
    for (int i = 0; i < count && n < sizeof(line) - 3; i++) {
        line[n++] = hex[(bytes[i] >> 4) & 0xf];
        line[n++] = hex[bytes[i] & 0xf];
    }
    line[n++] = '\n';
    log_write_line(line, n);
}

static u64 make_dev(u32 major, u32 minor)
{
    return (u64)((minor & 0xffU) | (major << 8) | ((minor & ~0xffU) << 12));
}

static int ensure_dir(const char *path, int mode)
{
    long r = syscall3(SYS_mkdirat, AT_FDCWD, (long)path, mode);
    return r == 0 || r == -17;
}

static int dir_exists(const char *path)
{
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path, O_RDONLY | O_DIRECTORY, 0);
    if (fd < 0)
        return 0;
    syscall1(SYS_close, fd);
    return 1;
}

static int read_file(const char *path, char *buf, int cap)
{
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path, O_RDONLY, 0);
    int total = 0;
    g_last_read_truncated = 0;
    if (fd < 0)
        return 0;
    while (total < cap - 1) {
        long n = syscall3(SYS_read, fd, (long)(buf + total), cap - 1 - total);
        if (n < 0) {
            syscall1(SYS_close, fd);
            return 0;
        }
        if (n == 0)
            break;
        total += (int)n;
    }
    if (total == cap - 1) {
        char extra;
        if (syscall3(SYS_read, fd, (long)&extra, 1) > 0)
            g_last_read_truncated = 1;
    }
    buf[total] = 0;
    syscall1(SYS_close, fd);
    return 1;
}

static int read_exact(int fd, void *buf, int len)
{
    char *p = buf;
    int total = 0;
    while (total < len) {
        long n = syscall3(SYS_read, fd, (long)(p + total), len - total);
        if (n < 0) {
            log_num("header read error=", (s64)n);
            return 0;
        }
        if (n == 0) {
            log_num("header read short bytes=", (s64)total);
            return 0;
        }
        total += (int)n;
    }
    return 1;
}

static int get_cmdline_value(const char *buf, const char *key, char *out, int outsz)
{
    const char *p = buf;
    u64 klen = c_strlen(key);

    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
            p++;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
            p++;
        const char *end = p;
        if ((u64)(end - start) > klen && start[klen] == '=' &&
            c_memcmp(start, key, klen) == 0) {
            u64 n = (u64)(end - start) - klen - 1;
            if (n >= (u64)outsz)
                n = (u64)outsz - 1;
            c_memcpy(out, start + klen + 1, n);
            out[n] = 0;
            return 1;
        }
    }
    return 0;
}

static int get_bootconfig_value(const char *buf, const char *key, char *out, int outsz)
{
    const char *p = buf;
    u64 klen = c_strlen(key);

    while (*p) {
        while (*p == ' ' || *p == '\t')
            p++;
        const char *line = p;
        while (*p && *p != '\n')
            p++;
        const char *end = p;

        if ((u64)(end - line) > klen && c_memcmp(line, key, klen) == 0) {
            const char *q = line + klen;
            while (q < end && (*q == ' ' || *q == '\t'))
                q++;
            if (q < end && *q == '=') {
                q++;
                while (q < end && (*q == ' ' || *q == '\t'))
                    q++;
                if (q < end && *q == '"')
                    q++;
                int n = 0;
                while (q < end && *q != '"' && *q != ' ' && *q != '\t' &&
                       n < outsz - 1)
                    out[n++] = *q++;
                out[n] = 0;
                return 1;
            }
        }
        if (*p == '\n')
            p++;
    }
    return 0;
}

static int parse_u32_adv(const char **pp, u32 *out)
{
    const char *p = *pp;
    u32 value = 0;
    int any = 0;
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (u32)(*p - '0');
        p++;
        any = 1;
    }
    if (!any)
        return 0;
    *out = value;
    *pp = p;
    return 1;
}

static int parse_u64_adv(const char **pp, u64 *out)
{
    const char *p = *pp;
    u64 value = 0;
    int any = 0;
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (u64)(*p - '0');
        p++;
        any = 1;
    }
    if (!any)
        return 0;
    *out = value;
    *pp = p;
    return 1;
}

static int parse_dev(const char *s, u32 *major, u32 *minor)
{
    while (*s == ' ' || *s == '\t')
        s++;
    if (!parse_u32_adv(&s, major))
        return 0;
    if (*s != ':')
        return 0;
    s++;
    if (!parse_u32_adv(&s, minor))
        return 0;
    return 1;
}

static int get_slot(const char *cmdline, const char *bootconfig, char *slot)
{
    char value[64];

    if (cmdline && get_cmdline_value(cmdline, "androidboot.slot_suffix", value, sizeof(value))) {
        if (value[0] == '_' && (value[1] == 'a' || value[1] == 'b') && value[2] == 0) {
            slot[0] = '_';
            slot[1] = value[1];
            slot[2] = 0;
            return 1;
        }
    }
    if (bootconfig && get_bootconfig_value(bootconfig, "androidboot.slot_suffix", value, sizeof(value))) {
        if (value[0] == '_' && (value[1] == 'a' || value[1] == 'b') && value[2] == 0) {
            slot[0] = '_';
            slot[1] = value[1];
            slot[2] = 0;
            return 1;
        }
    }
    if (cmdline && get_cmdline_value(cmdline, "androidboot.slot", value, sizeof(value))) {
        if ((value[0] == 'a' || value[0] == 'b') && value[1] == 0) {
            slot[0] = '_';
            slot[1] = value[0];
            slot[2] = 0;
            return 1;
        }
    }
    if (bootconfig && get_bootconfig_value(bootconfig, "androidboot.slot", value, sizeof(value))) {
        if ((value[0] == 'a' || value[0] == 'b') && value[1] == 0) {
            slot[0] = '_';
            slot[1] = value[0];
            slot[2] = 0;
            return 1;
        }
    }
    return 0;
}

static void build_path(char *dst, int cap, const char *a, const char *b, const char *c)
{
    int n = 0;
    const char *parts[3] = { a, b, c };
    for (int i = 0; i < 3; i++) {
        const char *p = parts[i];
        while (*p && n < cap - 1)
            dst[n++] = *p++;
    }
    dst[n] = 0;
}

static int find_vendor_boot(const char *slot, char *devpath, int devcap, u64 *part_size)
{
    char expected[32];
    build_path(expected, sizeof(expected), "vendor_boot", slot, "");

    long dfd = syscall4(SYS_openat, AT_FDCWD, (long)"/sys/class/block", O_RDONLY | O_DIRECTORY, 0);
    if (dfd < 0)
        return 0;

    char buf[4096];
    for (;;) {
        long n = syscall3(SYS_getdents64, dfd, (long)buf, sizeof(buf));
        if (n <= 0)
            break;
        long off = 0;
        while (off < n) {
            struct linux_dirent64 *d = (struct linux_dirent64 *)(buf + off);
            if (d->d_reclen == 0 || off + d->d_reclen > n)
                break;
            const char *name = d->d_name;
            if (c_strcmp(name, ".") != 0 && c_strcmp(name, "..") != 0) {
                char uevent_path[256];
                char uevent[512];
                char partname[64];
                build_path(uevent_path, sizeof(uevent_path), "/sys/class/block/", name, "/uevent");
                if (read_file(uevent_path, uevent, sizeof(uevent)) &&
                    get_cmdline_value(uevent, "PARTNAME", partname, sizeof(partname)) &&
                    c_strcmp(partname, expected) == 0) {
                    char dev_path[256];
                    char size_path[256];
                    char devbuf[64];
                    char sizebuf[64];
                    u32 major = 0;
                    u32 minor = 0;
                    u64 size = 0;

                    build_path(dev_path, sizeof(dev_path), "/sys/class/block/", name, "/dev");
                    build_path(size_path, sizeof(size_path), "/sys/class/block/", name, "/size");
                    if (read_file(dev_path, devbuf, sizeof(devbuf)) &&
                        parse_dev(devbuf, &major, &minor)) {
                        if (read_file(size_path, sizebuf, sizeof(sizebuf))) {
                            const char *sp = sizebuf;
                            u64 sectors = 0;
                            if (parse_u64_adv(&sp, &sectors))
                                size = sectors * 512ULL;
                        }
                        build_path(devpath, devcap, "/dev/x663_vendor_boot", "", "");
                        g_vendor_major = major;
                        g_vendor_minor = minor;
                        g_vendor_mknod_rc = syscall4(
                            SYS_mknodat, AT_FDCWD, (long)devpath,
                            S_IFBLK | 0600, (long)make_dev(major, minor));
                        log_msg("vendor_boot sysfs entry matched");
                        log_num("sysfs dev major=", (s64)major);
                        log_num("sysfs dev minor=", (s64)minor);
                        log_num("sysfs partition bytes=", (s64)size);
                        log_num("mknodat rc=", (s64)g_vendor_mknod_rc);
                        *part_size = size;
                        syscall1(SYS_close, dfd);
                        return 1;
                    }
                }
            }
            off += d->d_reclen;
        }
    }
    syscall1(SYS_close, dfd);
    return 0;
}

static int create_block_node(const char *partname, const char *node_path)
{
    long dfd = syscall4(SYS_openat, AT_FDCWD, (long)"/sys/class/block", O_RDONLY | O_DIRECTORY, 0);
    if (dfd < 0)
        return 0;

    char buf[4096];
    for (;;) {
        long n = syscall3(SYS_getdents64, dfd, (long)buf, sizeof(buf));
        if (n <= 0)
            break;
        long off = 0;
        while (off < n) {
            struct linux_dirent64 *d = (struct linux_dirent64 *)(buf + off);
            if (d->d_reclen == 0 || off + d->d_reclen > n)
                break;
            const char *name = d->d_name;
            if (c_strcmp(name, ".") != 0 && c_strcmp(name, "..") != 0) {
                char uevent_path[256];
                char uevent[512];
                char found[64];
                build_path(uevent_path, sizeof(uevent_path), "/sys/class/block/", name, "/uevent");
                if (read_file(uevent_path, uevent, sizeof(uevent)) &&
                    get_cmdline_value(uevent, "PARTNAME", found, sizeof(found)) &&
                    c_strcmp(found, partname) == 0) {
                    char dev_path[256];
                    char devbuf[64];
                    u32 major = 0;
                    u32 minor = 0;
                    build_path(dev_path, sizeof(dev_path), "/sys/class/block/", name, "/dev");
                    if (read_file(dev_path, devbuf, sizeof(devbuf)) &&
                        parse_dev(devbuf, &major, &minor)) {
                        long rc = syscall4(SYS_mknodat, AT_FDCWD, (long)node_path,
                                           S_IFBLK | 0600, (long)make_dev(major, minor));
                        if (rc != 0 && rc != -17) {
                            log_num("block node mknodat rc=", (s64)rc);
                        } else {
                            log_msg("metadata block node ready");
                        }
                        syscall1(SYS_close, dfd);
                        return 1;
                    }
                }
            }
            off += d->d_reclen;
        }
    }
    syscall1(SYS_close, dfd);
    return 0;
}

static void debug_copy_str(char *dst, const char *src, int cap)
{
    int i = 0;
    while (src[i] && i < cap - 1) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = 0;
}

static void debug_trim_trailing(char *s)
{
    int n = (int)c_strlen(s);
    while (n > 0) {
        char c = s[n - 1];
        if (c == '\n' || c == '\r' || c == ' ' || c == '\t')
            n--;
        else
            break;
    }
    s[n] = 0;
}

static int debug_valid_id(const char *s)
{
    int n = 0;
    if (!s || !s[0])
        return 0;
    for (; s[n]; n++) {
        char c = s[n];
        int ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                 (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '.';
        if (!ok || n >= 60)
            return 0;
    }
    return 1;
}

static int debug_read_id(const char *path, char *out, int outsz)
{
    char tmp[128];
    if (!read_file(path, tmp, sizeof(tmp)))
        return 0;
    debug_trim_trailing(tmp);
    if (!debug_valid_id(tmp))
        return 0;
    debug_copy_str(out, tmp, outsz);
    return 1;
}

static void fd_write_str(int fd, const char *s)
{
    write_all(fd, s, c_strlen(s));
}

static void fd_write_num(int fd, const char *key, s64 value)
{
    char line[256];
    u64 n = 0;
    n = log_append_str(line, n, sizeof(line), key);
    n = log_append_str(line, n, sizeof(line), "=");
    if (value < 0) {
        if (n < sizeof(line) - 3)
            line[n++] = '-';
        value = -value;
    }
    n = log_append_u64(line, n, sizeof(line), (u64)value);
    if (n < sizeof(line) - 1)
        line[n++] = '\n';
    write_all(fd, line, n);
}

static void fd_write_kv(int fd, const char *key, const char *value)
{
    char line[512];
    u64 n = 0;
    n = log_append_str(line, n, sizeof(line), key);
    n = log_append_str(line, n, sizeof(line), "=");
    n = log_append_str(line, n, sizeof(line), value ? value : "");
    if (n < sizeof(line) - 1)
        line[n++] = '\n';
    write_all(fd, line, n);
}

static int debug_write_text(const char *path, const char *text)
{
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path,
                       O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return 0;
    int ok = write_all((int)fd, text, c_strlen(text));
    syscall1(SYS_fsync, fd);
    syscall1(SYS_close, fd);
    return ok;
}

static void debug_append_line(const char *path, const char *line)
{
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path,
                       O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0)
        return;
    write_all((int)fd, line, c_strlen(line));
    write_all((int)fd, "\n", 1);
    syscall1(SYS_fsync, fd);
    syscall1(SYS_close, fd);
}

static int debug_mount_metadata(void)
{
    if (!g_meta_node_ready)
        return 0;
    ensure_dir("/x663_meta", 0755);
    long rc = syscall5(SYS_mount, (long)"/dev/x663_metadata", (long)"/x663_meta",
                       (long)"ext4", (long)(MS_NOSUID | MS_NODEV | MS_NOATIME), 0);
    return rc == 0;
}

static void debug_umount_path(const char *path)
{
    long rc = syscall2(SYS_umount2, (long)path, 0);
    if (rc != 0) {
        log_num("debug umount failed rc=", (s64)rc);
        syscall2(SYS_umount2, (long)path, MNT_DETACH);
    }
}

static void debug_dump_file_section(int out, const char *path, u64 max_bytes)
{
    fd_write_str(out, "\n===== ");
    fd_write_str(out, path);
    fd_write_str(out, " =====\n");
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path, O_RDONLY, 0);
    if (fd < 0) {
        fd_write_str(out, "(unavailable)\n");
        return;
    }
    u64 total = 0;
    int truncated = 0;
    char last = '\n';
    for (;;) {
        if (total >= max_bytes) {
            char probe;
            if (syscall3(SYS_read, fd, (long)&probe, 1) > 0)
                truncated = 1;
            break;
        }
        u64 want = max_bytes - total;
        if (want > sizeof(g_copy_buf))
            want = sizeof(g_copy_buf);
        long n = syscall3(SYS_read, fd, (long)g_copy_buf, (long)want);
        if (n <= 0)
            break;
        write_all(out, g_copy_buf, (u64)n);
        total += (u64)n;
        last = (char)g_copy_buf[n - 1];
    }
    syscall1(SYS_close, fd);
    if (truncated)
        fd_write_str(out, "\n...truncated...\n");
    if (last != '\n')
        fd_write_str(out, "\n");
}

static int debug_copy_stream(const char *src, const char *dst, u64 max_bytes)
{
    long in = syscall4(SYS_openat, AT_FDCWD, (long)src, O_RDONLY, 0);
    if (in < 0)
        return 0;
    long out = syscall4(SYS_openat, AT_FDCWD, (long)dst,
                        O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        syscall1(SYS_close, in);
        return 0;
    }
    u64 total = 0;
    int ok = 1;
    while (total < max_bytes) {
        u64 want = max_bytes - total;
        if (want > sizeof(g_copy_buf))
            want = sizeof(g_copy_buf);
        long n = syscall3(SYS_read, in, (long)g_copy_buf, (long)want);
        if (n < 0) {
            ok = 0;
            break;
        }
        if (n == 0)
            break;
        if (!write_all((int)out, g_copy_buf, (u64)n)) {
            ok = 0;
            break;
        }
        total += (u64)n;
    }
    syscall1(SYS_fsync, out);
    syscall1(SYS_close, out);
    syscall1(SYS_close, in);
    return ok;
}

static void debug_copy_dir_files(const char *src_dir, const char *dst_dir, u64 max_bytes)
{
    ensure_dir(dst_dir, 0755);
    long dfd = syscall4(SYS_openat, AT_FDCWD, (long)src_dir, O_RDONLY | O_DIRECTORY, 0);
    if (dfd < 0)
        return;
    char buf[4096];
    for (;;) {
        long n = syscall3(SYS_getdents64, dfd, (long)buf, sizeof(buf));
        if (n <= 0)
            break;
        long off = 0;
        while (off < n) {
            struct linux_dirent64 *d = (struct linux_dirent64 *)(buf + off);
            if (d->d_reclen == 0 || off + d->d_reclen > n)
                break;
            const char *name = d->d_name;
            if (c_strcmp(name, ".") != 0 && c_strcmp(name, "..") != 0 &&
                d->d_type != 4) {
                char src[256];
                char dst[256];
                build_path(src, sizeof(src), src_dir, "/", name);
                build_path(dst, sizeof(dst), dst_dir, "/", name);
                debug_copy_stream(src, dst, max_bytes);
            }
            off += d->d_reclen;
        }
    }
    syscall1(SYS_close, dfd);
}

static void debug_copy_pstore(const char *dst_dir)
{
    ensure_dir("/x663_pstore", 0755);
    long rc = syscall5(SYS_mount, (long)"pstore", (long)"/x663_pstore",
                       (long)"pstore", (long)(MS_NOSUID | MS_NODEV | MS_NOEXEC), 0);
    if (rc != 0)
        return;
    debug_copy_dir_files("/x663_pstore", dst_dir, 4ULL * 1024 * 1024);
    debug_umount_path("/x663_pstore");
}

static void debug_dump_blocks(int out)
{
    fd_write_str(out, "\n===== /sys/class/block =====\n");
    long dfd = syscall4(SYS_openat, AT_FDCWD, (long)"/sys/class/block",
                        O_RDONLY | O_DIRECTORY, 0);
    if (dfd < 0) {
        fd_write_str(out, "(unavailable)\n");
        return;
    }
    char buf[4096];
    char small[512];
    for (;;) {
        long n = syscall3(SYS_getdents64, dfd, (long)buf, sizeof(buf));
        if (n <= 0)
            break;
        long off = 0;
        while (off < n) {
            struct linux_dirent64 *d = (struct linux_dirent64 *)(buf + off);
            if (d->d_reclen == 0 || off + d->d_reclen > n)
                break;
            const char *name = d->d_name;
            if (c_strcmp(name, ".") != 0 && c_strcmp(name, "..") != 0) {
                fd_write_str(out, "\n[");
                fd_write_str(out, name);
                fd_write_str(out, "]\n");
                char base[256];
                char path[256];
                build_path(base, sizeof(base), "/sys/class/block/", name, "");
                static const char *fields[] = { "dev", "size", "partition", "uevent" };
                for (u64 i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
                    build_path(path, sizeof(path), base, "/", fields[i]);
                    if (read_file(path, small, sizeof(small))) {
                        debug_trim_trailing(small);
                        fd_write_kv(out, fields[i], small);
                    }
                }
            }
            off += d->d_reclen;
        }
    }
    syscall1(SYS_close, dfd);
}

static void debug_write_param(int out, const char *label, const char *key,
                              int cmdline_ok, const char *cmdline,
                              int bootconfig_ok, const char *bootconfig)
{
    char value[128];
    if (cmdline_ok && get_cmdline_value(cmdline, key, value, sizeof(value))) {
        fd_write_kv(out, label, value);
        return;
    }
    if (bootconfig_ok && get_bootconfig_value(bootconfig, key, value, sizeof(value))) {
        fd_write_kv(out, label, value);
        return;
    }
    fd_write_kv(out, label, "(unset)");
}

static void debug_remove_tree(const char *path, int depth)
{
    if (depth > 8)
        return;
    long dfd = syscall4(SYS_openat, AT_FDCWD, (long)path, O_RDONLY | O_DIRECTORY, 0);
    if (dfd >= 0) {
        char buf[4096];
        for (;;) {
            long n = syscall3(SYS_getdents64, dfd, (long)buf, sizeof(buf));
            if (n <= 0)
                break;
            long off = 0;
            while (off < n) {
                struct linux_dirent64 *d = (struct linux_dirent64 *)(buf + off);
                if (d->d_reclen == 0 || off + d->d_reclen > n)
                    break;
                const char *name = d->d_name;
                if (c_strcmp(name, ".") != 0 && c_strcmp(name, "..") != 0) {
                    char child[512];
                    build_path(child, sizeof(child), path, "/", name);
                    long rc = syscall3(SYS_unlinkat, AT_FDCWD, (long)child, 0);
                    if (rc != 0) {
                        debug_remove_tree(child, depth + 1);
                        syscall3(SYS_unlinkat, AT_FDCWD, (long)child, AT_REMOVEDIR);
                    }
                }
                off += d->d_reclen;
            }
        }
        syscall1(SYS_close, dfd);
    }
    syscall3(SYS_unlinkat, AT_FDCWD, (long)path, AT_REMOVEDIR);
}

static void debug_prune_boots(const char *base, const char *boots)
{
    char hist_path[256];
    build_path(hist_path, sizeof(hist_path), base, "/history.txt", "");
    if (!read_file(hist_path, g_prune_hist, sizeof(g_prune_hist)))
        return;

    int keep_count = 0;
    const char *p = g_prune_hist;
    while (*p) {
        const char *line = p;
        while (*p && *p != '\n')
            p++;
        int len = (int)(p - line);
        if (*p == '\n')
            p++;
        if (len == 0)
            continue;
        if (len > 256)
            len = 256;
        if (keep_count >= DEBUG_MAX_BOOTS) {
            for (int i = 1; i < DEBUG_MAX_BOOTS; i++) {
                debug_copy_str(g_prune_ids[i - 1], g_prune_ids[i], sizeof(g_prune_ids[0]));
                debug_copy_str(g_prune_lines[i - 1], g_prune_lines[i], sizeof(g_prune_lines[0]));
            }
            keep_count = DEBUG_MAX_BOOTS - 1;
        }
        char tmp_line[256];
        for (int i = 0; i < len; i++)
            tmp_line[i] = line[i];
        tmp_line[len] = 0;
        debug_copy_str(g_prune_lines[keep_count], tmp_line, sizeof(g_prune_lines[0]));
        g_prune_ids[keep_count][0] = 0;
        if (len > 8 && c_memcmp(tmp_line, "boot_id=", 8) == 0) {
            char id[64];
            int idlen = 0;
            while (8 + idlen < len && tmp_line[8 + idlen] != ' ' && idlen < 63) {
                id[idlen] = tmp_line[8 + idlen];
                idlen++;
            }
            id[idlen] = 0;
            if (debug_valid_id(id))
                debug_copy_str(g_prune_ids[keep_count], id, sizeof(g_prune_ids[0]));
        }
        keep_count++;
    }

    if (keep_count == 0)
        return;

    long dfd = syscall4(SYS_openat, AT_FDCWD, (long)boots, O_RDONLY | O_DIRECTORY, 0);
    if (dfd >= 0) {
        char buf[4096];
        for (;;) {
            long n = syscall3(SYS_getdents64, dfd, (long)buf, sizeof(buf));
            if (n <= 0)
                break;
            long off = 0;
            while (off < n) {
                struct linux_dirent64 *d = (struct linux_dirent64 *)(buf + off);
                if (d->d_reclen == 0 || off + d->d_reclen > n)
                    break;
                const char *name = d->d_name;
                if (c_strcmp(name, ".") != 0 && c_strcmp(name, "..") != 0) {
                    int keep = 0;
                    for (int i = 0; i < keep_count; i++) {
                        if (g_prune_ids[i][0] && c_strcmp(name, g_prune_ids[i]) == 0) {
                            keep = 1;
                            break;
                        }
                    }
                    if (!keep) {
                        char child[512];
                        build_path(child, sizeof(child), boots, "/", name);
                        debug_remove_tree(child, 0);
                    }
                }
                off += d->d_reclen;
            }
        }
        syscall1(SYS_close, dfd);
    }

    long hfd = syscall4(SYS_openat, AT_FDCWD, (long)hist_path,
                        O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (hfd >= 0) {
        for (int i = 0; i < keep_count; i++) {
            write_all((int)hfd, g_prune_lines[i], c_strlen(g_prune_lines[i]));
            write_all((int)hfd, "\n", 1);
        }
        syscall1(SYS_fsync, hfd);
        syscall1(SYS_close, hfd);
    }
}

static void debug_early_snapshot(int cmdline_ok, const char *cmdline, int cmdline_truncated,
                                 int bootconfig_ok, const char *bootconfig,
                                 int bootconfig_truncated, int force_normal, int charger,
                                 int slot_ok, const char *slot)
{
    if (!g_meta_node_ready) {
        log_msg("debug snapshot skipped: metadata node missing");
        return;
    }
    if (!debug_mount_metadata()) {
        log_msg("debug snapshot skipped: metadata mount failed");
        return;
    }

    char base[256];
    char boots[256];
    char boot_dir[256];
    char prev_id[64];
    char boot_id[64];
    char tmp_path[256];
    build_path(base, sizeof(base), "/x663_meta", "/x663-debug", "");
    build_path(boots, sizeof(boots), base, "/boots", "");
    ensure_dir(base, 0755);
    ensure_dir(boots, 0755);

    prev_id[0] = 0;
    build_path(tmp_path, sizeof(tmp_path), base, "/last_boot_id", "");
    if (!debug_read_id(tmp_path, prev_id, sizeof(prev_id)))
        prev_id[0] = 0;

    boot_id[0] = 0;
    if (!debug_read_id("/proc/sys/kernel/random/boot_id", boot_id, sizeof(boot_id)))
        debug_copy_str(boot_id, "unknown", sizeof(boot_id));

    build_path(boot_dir, sizeof(boot_dir), boots, "/", boot_id);
    ensure_dir(boot_dir, 0755);

    char pstore_dst[256];
    if (prev_id[0] && c_strcmp(prev_id, boot_id) != 0) {
        char prev_dir[256];
        build_path(prev_dir, sizeof(prev_dir), boots, "/", prev_id);
        ensure_dir(prev_dir, 0755);
        build_path(pstore_dst, sizeof(pstore_dst), prev_dir, "/pstore", "");
    } else {
        build_path(pstore_dst, sizeof(pstore_dst), boot_dir, "/pstore-at-start", "");
    }
    ensure_dir(pstore_dst, 0755);
    debug_copy_pstore(pstore_dst);

    build_path(tmp_path, sizeof(tmp_path), boot_dir, "/summary.txt", "");
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)tmp_path,
                       O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        fd_write_kv((int)fd, "boot_id", boot_id);
        fd_write_kv((int)fd, "cmdline_ok", cmdline_ok ? "1" : "0");
        fd_write_kv((int)fd, "cmdline_truncated", cmdline_truncated ? "1" : "0");
        fd_write_kv((int)fd, "bootconfig_ok", bootconfig_ok ? "1" : "0");
        fd_write_kv((int)fd, "bootconfig_truncated", bootconfig_truncated ? "1" : "0");
        fd_write_num((int)fd, "force_normal", force_normal);
        fd_write_num((int)fd, "charger", charger);
        fd_write_num((int)fd, "slot_ok", slot_ok);
        fd_write_kv((int)fd, "slot", slot_ok ? slot : "(unknown)");
        debug_write_param((int)fd, "androidboot.force_normal_boot",
                          "androidboot.force_normal_boot", cmdline_ok, cmdline,
                          bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "boot_mode", "boot_mode", cmdline_ok, cmdline,
                          bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "androidboot.mode", "androidboot.mode",
                          cmdline_ok, cmdline, bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "androidboot.slot_suffix", "androidboot.slot_suffix",
                          cmdline_ok, cmdline, bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "androidboot.slot", "androidboot.slot",
                          cmdline_ok, cmdline, bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "androidboot.verifiedbootstate",
                          "androidboot.verifiedbootstate", cmdline_ok, cmdline,
                          bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "androidboot.bootreason", "androidboot.bootreason",
                          cmdline_ok, cmdline, bootconfig_ok, bootconfig);
        debug_write_param((int)fd, "androidboot.veritymode", "androidboot.veritymode",
                          cmdline_ok, cmdline, bootconfig_ok, bootconfig);
        syscall1(SYS_fsync, fd);
        syscall1(SYS_close, fd);
    }

    build_path(tmp_path, sizeof(tmp_path), boot_dir, "/cmdline.txt", "");
    debug_write_text(tmp_path, cmdline_ok ? cmdline : "(unavailable)\n");
    build_path(tmp_path, sizeof(tmp_path), boot_dir, "/bootconfig.txt", "");
    debug_write_text(tmp_path, bootconfig_ok ? bootconfig : "(unavailable)\n");

    build_path(tmp_path, sizeof(tmp_path), boot_dir, "/redirector-early.txt", "");
    fd = syscall4(SYS_openat, AT_FDCWD, (long)tmp_path,
                  O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        fd_write_str((int)fd, "X663 redirector early snapshot\n");
        fd_write_kv((int)fd, "boot_id", boot_id);
        static const char *proc_files[] = {
            "/proc/cmdline",
            "/proc/bootconfig",
            "/proc/version",
            "/proc/uptime",
            "/proc/cpuinfo",
            "/proc/meminfo",
            "/proc/mounts",
            "/proc/partitions",
            "/proc/devices",
            "/proc/filesystems",
            "/proc/modules",
            "/proc/sys/kernel/printk",
            "/proc/sys/kernel/printk_devkmsg",
            "/proc/sys/kernel/random/boot_id",
            "/proc/device-tree/model",
            "/proc/device-tree/compatible",
            "/proc/device-tree/chosen/bootargs",
            "/proc/device-tree/firmware/android/compatible",
            "/proc/device-tree/firmware/android/bootloader",
            "/proc/device-tree/firmware/android/serialno",
            "/proc/device-tree/firmware/android/veritymode",
        };
        for (u64 i = 0; i < sizeof(proc_files) / sizeof(proc_files[0]); i++)
            debug_dump_file_section((int)fd, proc_files[i], 262144);
        debug_dump_blocks((int)fd);
        syscall1(SYS_fsync, fd);
        syscall1(SYS_close, fd);
    }

    build_path(tmp_path, sizeof(tmp_path), boot_dir, "/kernel-config.gz", "");
    debug_copy_stream("/proc/config.gz", tmp_path, 1048576);

    char hist_path[256];
    build_path(hist_path, sizeof(hist_path), base, "/history.txt", "");
    char hist_line[512];
    u64 hn = 0;
    hn = log_append_str(hist_line, hn, sizeof(hist_line), "boot_id=");
    hn = log_append_str(hist_line, hn, sizeof(hist_line), boot_id);
    hn = log_append_str(hist_line, hn, sizeof(hist_line), " force_normal=");
    hn = log_append_u64(hist_line, hn, sizeof(hist_line), (u64)force_normal);
    hn = log_append_str(hist_line, hn, sizeof(hist_line), " charger=");
    hn = log_append_u64(hist_line, hn, sizeof(hist_line), (u64)charger);
    hn = log_append_str(hist_line, hn, sizeof(hist_line), " slot_ok=");
    hn = log_append_u64(hist_line, hn, sizeof(hist_line), (u64)slot_ok);
    if (slot_ok) {
        hn = log_append_str(hist_line, hn, sizeof(hist_line), " slot=");
        hn = log_append_str(hist_line, hn, sizeof(hist_line), slot);
    }
    hist_line[hn] = 0;
    debug_append_line(hist_path, hist_line);
    debug_prune_boots(base, boots);

    char id_line[80];
    u64 in = 0;
    while (boot_id[in] && in < sizeof(id_line) - 3) {
        id_line[in] = boot_id[in];
        in++;
    }
    id_line[in++] = '\n';
    id_line[in] = 0;
    build_path(tmp_path, sizeof(tmp_path), base, "/last_boot_id", "");
    debug_write_text(tmp_path, id_line);

    debug_copy_str(g_debug_boot_id, boot_id, sizeof(g_debug_boot_id));
    g_debug_boot_id_valid = 1;
    debug_umount_path("/x663_meta");
    log_msg("debug snapshot saved");
}

static void debug_write_decision(const char *decision)
{
    if (!g_debug_boot_id_valid || !g_meta_node_ready)
        return;
    if (!debug_mount_metadata())
        return;
    char path[256];
    build_path(path, sizeof(path), "/x663_meta/x663-debug/boots/",
               g_debug_boot_id, "/decision.txt");
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path,
                       O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd >= 0) {
        fd_write_kv((int)fd, "decision", decision);
        syscall1(SYS_fsync, fd);
        syscall1(SYS_close, fd);
    }
    debug_umount_path("/x663_meta");
}

static int wait_for_vendor_boot(const char *slot, char *devpath, int devcap, u64 *part_size)
{
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = 100000000L;
    for (int i = 0; i < 20; i++) {
        if (find_vendor_boot(slot, devpath, devcap, part_size))
            return 1;
        syscall2(SYS_nanosleep, (long)&ts, 0);
    }
    return 0;
}

static u32 load32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u64 round_up(u64 value, u64 align)
{
    return (value + align - 1) & ~(align - 1);
}

static int load_vendor_ramdisk(const char *devpath, u64 part_size, u64 *offset, u64 *size,
                               int verbose)
{
    int fd = (int)syscall4(SYS_openat, AT_FDCWD, (long)devpath, O_RDONLY, 0);
    u8 header[2112];
    if (fd < 0) {
        if (verbose)
            log_num("openat vendor_boot rc=", (s64)fd);
        return 0;
    }
    if (verbose)
        log_num("openat vendor_boot fd=", (s64)fd);
    if (!read_exact(fd, header, sizeof(header))) {
        syscall1(SYS_close, fd);
        return 0;
    }

    u32 version = load32(header + 8);
    u32 page_size = load32(header + 12);
    u32 ramdisk_size = load32(header + 24);
    u32 header_size = load32(header + 2096);

    if (c_memcmp(header, "VNDRBOOT", 8) != 0 || version != 3 ||
        (page_size != 2048 && page_size != 4096) || header_size < 2112 ||
        ramdisk_size == 0 || ramdisk_size > PAGE_BUDGET) {
        if (verbose) {
            log_bytes("header first8=", header, 8);
            log_num("header version=", (s64)version);
            log_num("header page_size=", (s64)page_size);
            log_num("header ramdisk_size=", (s64)ramdisk_size);
            log_num("header header_size=", (s64)header_size);
        }
        syscall1(SYS_close, fd);
        return 0;
    }

    u64 off = round_up(header_size, page_size);
    u64 end = off + ramdisk_size;
    if (off > PAGE_BUDGET || end > PAGE_BUDGET ||
        (part_size != 0 && end > part_size)) {
        if (verbose) {
            log_num("header offset=", (s64)off);
            log_num("header end=", (s64)end);
            log_num("partition bytes=", (s64)part_size);
        }
        syscall1(SYS_close, fd);
        return 0;
    }

    syscall1(SYS_close, fd);
    *offset = off;
    *size = ramdisk_size;
    return 1;
}

static int copy_ramdisk(const char *devpath, u64 offset, u64 size)
{
    int in = (int)syscall4(SYS_openat, AT_FDCWD, (long)devpath, O_RDONLY, 0);
    if (in < 0)
        return 0;
    if (syscall3(SYS_lseek, in, (long)offset, SEEK_SET) != (long)offset) {
        syscall1(SYS_close, in);
        return 0;
    }

    int out = (int)syscall4(SYS_openat, AT_FDCWD, (long)"/tmp/vendor_ramdisk.cpio.gz",
                            O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (out < 0) {
        syscall1(SYS_close, in);
        return 0;
    }

    u8 buf[65536];
    u64 left = size;
    while (left) {
        u64 want = left > sizeof(buf) ? sizeof(buf) : left;
        long n = syscall3(SYS_read, in, (long)buf, (long)want);
        if (n <= 0 || !write_all(out, buf, (u64)n)) {
            syscall1(SYS_close, out);
            syscall1(SYS_close, in);
            return 0;
        }
        left -= (u64)n;
    }

    syscall1(SYS_close, out);
    syscall1(SYS_close, in);
    return 1;
}

static void init_log(void)
{
    ensure_dir("/dev", 0755);
    syscall4(SYS_mknodat, AT_FDCWD, (long)"/dev/kmsg", S_IFCHR | 0600,
             (long)make_dev(1, 11));
    syscall4(SYS_mknodat, AT_FDCWD, (long)"/dev/console", S_IFCHR | 0600,
             (long)make_dev(5, 1));
    syscall4(SYS_mknodat, AT_FDCWD, (long)"/dev/null", S_IFCHR | 0666,
             (long)make_dev(1, 3));
    syscall4(SYS_mknodat, AT_FDCWD, (long)"/dev/zero", S_IFCHR | 0666,
             (long)make_dev(1, 5));
    syscall4(SYS_mknodat, AT_FDCWD, (long)"/dev/urandom", S_IFCHR | 0666,
             (long)make_dev(1, 9));
    log_fd = (int)syscall4(SYS_openat, AT_FDCWD, (long)"/dev/kmsg", O_WRONLY, 0);
    console_fd = (int)syscall4(SYS_openat, AT_FDCWD, (long)"/dev/console", O_WRONLY, 0);
    if (log_fd < 0)
        log_fd = console_fd;
}

static void close_logs(void)
{
    if (log_fd > 2)
        syscall1(SYS_close, log_fd);
    if (console_fd > 2 && console_fd != log_fd)
        syscall1(SYS_close, console_fd);
    log_fd = -1;
    console_fd = -1;
}

static void __attribute__((noinline)) build_join2(char *dst, const char *a, const char *b)
{
    while (*a)
        *dst++ = *a++;
    while (*b)
        *dst++ = *b++;
    *dst = 0;
}

static int has_magisk_first_stage(void)
{
    long fd = syscall4(SYS_openat, AT_FDCWD, (long)"/data/magiskinit", O_RDONLY, 0);
    if (fd < 0)
        return 0;
    syscall1(SYS_close, fd);
    return 1;
}

static int patch_init_binary(void)
{
    char path[32];
    char needle[32];
    char repl[32];
    build_join2(path, "/system/bin", "/init");
    build_join2(needle, "/system/bin", "/init");
    build_join2(repl, "/data/magisk", "init");

    long fd = syscall4(SYS_openat, AT_FDCWD, (long)path, O_RDWR, 0);
    if (fd < 0) {
        log_num("magisk init open rc=", (s64)fd);
        return -1;
    }

    u8 buf[65536 + 16];
    u64 base = 0;
    u64 carry = 0;
    int matches = 0;
    int write_errors = 0;

    for (;;) {
        long n = syscall4(SYS_pread64, fd, (long)(buf + carry),
                          (long)(sizeof(buf) - carry), (long)(base + carry));
        if (n < 0) {
            log_num("magisk init read rc=", (s64)n);
            syscall1(SYS_close, fd);
            return -2;
        }
        u64 total = carry + (u64)n;
        if (total >= 16) {
            u64 limit = total - 15;
            for (u64 i = 0; i < limit;) {
                if (c_memcmp(buf + i, (const void *)needle, 16) == 0) {
                    long w = syscall4(SYS_pwrite64, fd, (long)repl, 16,
                                      (long)(base + i));
                    if (w == 16) {
                        c_memcpy(buf + i, repl, 16);
                        matches++;
                    } else {
                        write_errors++;
                    }
                    i += 16;
                } else {
                    i++;
                }
            }
            if (n == 0)
                break;
            c_memcpy(buf, buf + (total - 15), 15);
            base += total - 15;
            carry = 15;
        } else {
            if (n == 0)
                break;
            carry = total;
        }
    }

    syscall1(SYS_close, fd);
    if (write_errors) {
        log_num("magisk init write errors=", (s64)write_errors);
        return -3;
    }
    return matches;
}

static void __attribute__((noreturn)) exec_lineage_init(int proc_mounted, int sys_mounted,
                                                        const char *reason,
                                                        char **argv, char **envp)
{
    debug_write_decision(reason ? reason : "lineage-init");
    if (sys_mounted)
        syscall2(SYS_umount2, (long)"/sys", MNT_DETACH);
    if (proc_mounted)
        syscall2(SYS_umount2, (long)"/proc", MNT_DETACH);
    close_logs();
    char path[32];
    build_join2(path, "/system/bin", "/init");
    syscall3(SYS_execve, (long)path, (long)argv, (long)envp);
    init_log();
    log_msg("exec Lineage init failed");
    syscall1(SYS_exit_group, 1);
    for (;;)
        ;
}

static int __attribute__((used)) redirector_main(long argc, char **argv, char **envp)
{
    (void)argc;
    init_log();
    log_msg("started");

    ensure_dir("/tmp", 0777);
    ensure_dir("/proc", 0755);
    ensure_dir("/sys", 0755);
    int proc_mounted = 0;
    int sys_mounted = 0;

    if (syscall5(SYS_mount, (long)"proc", (long)"/proc", (long)"proc", 0, 0) == 0)
        proc_mounted = 1;
    if (syscall5(SYS_mount, (long)"sysfs", (long)"/sys", (long)"sysfs", 0, 0) == 0)
        sys_mounted = 1;

    debug_write_text("/proc/sys/kernel/printk_devkmsg", "on\n");
    debug_write_text("/proc/sys/kernel/printk_ratelimit", "0\n");
    debug_write_text("/proc/sys/kernel/printk", "8 8 1 8\n");

    static char cmdline[X663_CMDLINE_MAX];
    static char bootconfig[X663_CMDLINE_MAX];
    int cmdline_ok = read_file("/proc/cmdline", cmdline, sizeof(cmdline));
    int cmdline_truncated = g_last_read_truncated;
    int bootconfig_ok = read_file("/proc/bootconfig", bootconfig, sizeof(bootconfig));
    int bootconfig_truncated = g_last_read_truncated;

    char value[64];
    int force_normal = 0;
    if (cmdline_ok && get_cmdline_value(cmdline, "androidboot.force_normal_boot", value, sizeof(value)) &&
        c_strcmp(value, "1") == 0)
        force_normal = 1;
    if (!force_normal && bootconfig_ok &&
        get_bootconfig_value(bootconfig, "androidboot.force_normal_boot", value, sizeof(value)) &&
        c_strcmp(value, "1") == 0)
        force_normal = 1;

    int charger = 0;
    if (cmdline_ok && get_cmdline_value(cmdline, "androidboot.mode", value, sizeof(value)) &&
        c_strcmp(value, "charger") == 0)
        charger = 1;
    if (!charger && bootconfig_ok &&
        get_bootconfig_value(bootconfig, "androidboot.mode", value, sizeof(value)) &&
        c_strcmp(value, "charger") == 0)
        charger = 1;

    char slot[3];
    slot[0] = 0;
    slot[1] = 0;
    slot[2] = 0;
    int slot_ok = get_slot(cmdline_ok ? cmdline : 0, bootconfig_ok ? bootconfig : 0, slot);

    int sysfs_block_ok = dir_exists("/sys/class/block");
    if (sysfs_block_ok) {
        if (create_block_node("md_udc", "/dev/x663_metadata"))
            g_meta_node_ready = 1;
        else
            log_msg("metadata partition not found; boot counter disabled");
    }

    debug_early_snapshot(cmdline_ok, cmdline, cmdline_truncated,
                         bootconfig_ok, bootconfig, bootconfig_truncated,
                         force_normal, charger, slot_ok, slot_ok ? slot : "");

    if (!cmdline_ok && !bootconfig_ok) {
        log_msg("cannot read kernel command line");
        exec_lineage_init(proc_mounted, sys_mounted, "cmdline-unavailable", argv, envp);
    }
    if (cmdline_truncated || bootconfig_truncated) {
        log_num("cmdline/bootconfig truncated at bytes=", X663_CMDLINE_MAX - 1);
        log_msg("taking safe Lineage init path on truncated cmdline");
        exec_lineage_init(proc_mounted, sys_mounted, "cmdline-truncated", argv, envp);
    }

    if (!force_normal && charger) {
        log_msg("charger mode; starting Lineage init");
        exec_lineage_init(proc_mounted, sys_mounted, "charger-mode", argv, envp);
    }

    if (force_normal) {
        if (has_magisk_first_stage()) {
            log_msg("magisk first stage detected");
            int patched = patch_init_binary();
            if (patched < 0)
                log_num("magisk init patch failed rc=", (s64)patched);
            else
                log_num("magisk init patch matches=", (s64)patched);
        }
        log_msg("force_normal_boot=1; starting Lineage init");
        exec_lineage_init(proc_mounted, sys_mounted, "force-normal-boot", argv, envp);
    }

    if (!slot_ok) {
        log_msg("cannot determine active slot");
        exec_lineage_init(proc_mounted, sys_mounted, "slot-unknown", argv, envp);
    }
    log_msg(slot[1] == 'a' ? "active slot _a" : "active slot _b");

    if (!sysfs_block_ok) {
        log_msg("sysfs block directory unavailable");
        exec_lineage_init(proc_mounted, sys_mounted, "no-sysfs-block", argv, envp);
    }

    char devpath[128];
    u64 part_size = 0;
    if (!wait_for_vendor_boot(slot, devpath, sizeof(devpath), &part_size)) {
        log_msg("vendor_boot partition not found");
        exec_lineage_init(proc_mounted, sys_mounted, "vendor-boot-not-found", argv, envp);
    }
    log_msg("vendor_boot partition found");

    u64 offset = 0;
    u64 size = 0;
    int loaded = 0;
    int attempt = 0;
    for (; attempt < 20; attempt++) {
        if (attempt > 0 && g_vendor_mknod_rc != 0 && g_vendor_mknod_rc != -17) {
            g_vendor_mknod_rc = syscall4(
                SYS_mknodat, AT_FDCWD, (long)devpath,
                S_IFBLK | 0600, (long)make_dev(g_vendor_major, g_vendor_minor));
            log_num("mknodat retry rc=", (s64)g_vendor_mknod_rc);
        }
        if (load_vendor_ramdisk(devpath, part_size, &offset, &size,
                                attempt < 3 || attempt == 19)) {
            loaded = 1;
            break;
        }
        log_num("vendor_boot load failed attempt=", (s64)attempt);
        if (attempt < 19) {
            struct timespec ts;
            ts.tv_sec = 0;
            ts.tv_nsec = 100000000L;
            syscall2(SYS_nanosleep, (long)&ts, 0);
        }
    }
    if (!loaded) {
        log_msg("invalid VNDRBOOT header");
        exec_lineage_init(proc_mounted, sys_mounted, "vendor-boot-invalid", argv, envp);
    }
    log_num("VNDRBOOT accepted attempt=", (s64)attempt);
    log_msg("VNDRBOOT v3 header accepted");

    if (!copy_ramdisk(devpath, offset, size)) {
        log_msg("vendor ramdisk copy failed");
        exec_lineage_init(proc_mounted, sys_mounted, "vendor-ramdisk-copy-failed", argv, envp);
    }
    log_msg("vendor ramdisk copied");

    ensure_dir("/twrp_root", 0755);
    if (!dir_exists("/twrp_root")) {
        log_msg("cannot create /twrp_root");
        exec_lineage_init(proc_mounted, sys_mounted, "twrp-root-failed", argv, envp);
    }

    debug_write_decision("twrp-redirect-script");

    if (sys_mounted) {
        syscall2(SYS_umount2, (long)"/sys", MNT_DETACH);
        sys_mounted = 0;
    }

    char *sh_argv[3];
    sh_argv[0] = "/system/bin/sh";
    sh_argv[1] = "/twrp_redirect.sh";
    sh_argv[2] = 0;
    log_msg("starting TWRP redirect script");
    close_logs();
    syscall3(SYS_execve, (long)"/system/bin/sh", (long)sh_argv, (long)envp);
    init_log();
    log_msg("exec /system/bin/sh failed");
    exec_lineage_init(proc_mounted, sys_mounted, "twrp-shell-exec-failed", argv, envp);
}

__asm__(
    ".global _start\n"
    ".type _start,%function\n"
    "_start:\n"
    "  mov x29, #0\n"
    "  mov x30, #0\n"
    "  ldr x0, [sp]\n"
    "  add x1, sp, #8\n"
    "  add x2, x1, x0, lsl #3\n"
    "  add x2, x2, #8\n"
    "  bl redirector_main\n"
    "  mov x0, #1\n"
    "  mov x8, #94\n"
    "  svc #0\n"
    "1:\n"
    "  b 1b\n"
    ".size _start, .-_start\n"
);
