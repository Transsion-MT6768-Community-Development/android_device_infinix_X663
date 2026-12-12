// SPDX-License-Identifier: Apache-2.0
// Copyright (C) 2026 ALBINsRAJ2025
// X663 OTG VBUS control

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define OTG_STATE "/sys/devices/platform/extcon_usb/extcon/extcon0/state"
#define OTG_CTL "/sys/devices/platform/odm/odm:tran_battery/OTG_CTL"

static int read_otg_state(void)
{
    char buf[256];
    int fd;
    ssize_t n;

    fd = open(OTG_STATE, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0)
        return -1;
    buf[n] = '\0';
    return strstr(buf, "USB-HOST=1") != NULL;
}

static int write_otg_ctl(int on)
{
    char value = on ? '1' : '0';
    int fd;

    fd = open(OTG_CTL, O_WRONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    if (write(fd, &value, 1) != 1) {
        close(fd);
        return -1;
    }
    close(fd);
    return 0;
}

int main(void)
{
    int last = -1;

    write_otg_ctl(0);
    for (;;) {
        int state = read_otg_state();

        if (state >= 0 && state != last && write_otg_ctl(state == 1) == 0)
            last = state;
        sleep(1);
    }
}
