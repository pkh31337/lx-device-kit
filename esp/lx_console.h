// SPDX-License-Identifier: Apache-2.0
// For an exclusive console on ESP-IDF v5.5.6. Never wait on user input in the
// task that also polls controls. No extra ring buffer, task or interrupt.
#pragma once
#include "sdkconfig.h"
#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#endif

static inline bool lx_console_begin(void)
{
    int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    if (flags < 0) return false;
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    // With no driver, the VFS reads the FIFO once during its prefetch.
    // O_NONBLOCK skips that step and checks a ring buffer that does not
    // exist. The polling backend returns EWOULDBLOCK on an empty FIFO.
    if (usb_serial_jtag_is_driver_installed()) return false;
    usb_serial_jtag_vfs_use_nonblocking();
    flags &= ~O_NONBLOCK;
#else
    flags |= O_NONBLOCK;
#endif
    return fcntl(STDIN_FILENO, F_SETFL, flags) >= 0;
}

static inline size_t lx_console_poll(char *out, size_t capacity)
{
    size_t n = 0;
    while (n < capacity && read(STDIN_FILENO, out+n, 1) == 1) {
        if (out[n++] == '\n' || out[n-1] == '\r') break;
    }
    return n;
}
