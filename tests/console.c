// SPDX-License-Identifier: Apache-2.0
// Model both console backends and keep the amount of work per poll bounded.
#include <assert.h>
#include <stdbool.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
static int flags, failure, calls;
static bool installed, selected;
static const char *input;
static int get_or_set(int fd, int op, int value) {
    assert(fd==STDIN_FILENO);
    if(op==failure) return -1;
    if(op==F_GETFL) return flags;
    assert(op==F_SETFL);
    flags=value;
    return 0;
}
static ssize_t next_byte(int fd, void *p, size_t n) {
    assert(fd==STDIN_FILENO && n==1);
    ++calls;
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    // Without a driver the ring holds no bytes. The first FIFO probe matters.
    assert(selected && !installed);
    if(flags & O_NONBLOCK) return -1;
#else
    assert(flags & O_NONBLOCK);
#endif
    if(!*input) return -1;
    *(char*)p=*input++;
    return 1;
}
#define read next_byte
#define fcntl get_or_set
#include "lx_console.h"

int main(void) {
    failure=F_GETFL;
    assert(!lx_console_begin());
    failure=F_SETFL;
    assert(!lx_console_begin());
    failure=-1;
    installed=true;
    selected=false;
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    assert(!lx_console_begin() && !selected);
#endif
    installed=false;
    for(int i=0;i<2;i++) {
        flags=i ? O_NONBLOCK|O_APPEND : O_APPEND;
        assert(lx_console_begin() && (flags & O_APPEND));
        char row[64];
        input="status\r\npair\n";
        assert(lx_console_poll(row,0)==0);
        assert(lx_console_poll(row,64)==7 && !memcmp(row,"status\r",7));
        assert(lx_console_poll(row,64)==1 && row[0]=='\n');
        assert(lx_console_poll(row,2)==2 && !memcmp(row,"pa",2));
        assert(lx_console_poll(row,64)==3 && !memcmp(row,"ir\n",3));
        calls=0;
        assert(!lx_console_poll(row,64) && calls==1);
        input="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890+-\n";
        calls=0;
        assert(lx_console_poll(row,64)==64 && calls==64);
        assert(lx_console_poll(row,64)==1 && row[0]=='\n');
    }
    return 0;
}
