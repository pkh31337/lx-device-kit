// SPDX-License-Identifier: Apache-2.0
// Host test double. Stdin/stdout carry encrypted bytes only. No radio, sockets or microphone.
// The harness passes a fresh, private directory. Approval modes are deliberately test-only.
#define _POSIX_C_SOURCE 200809L
#include "lx_secure.h"
#include "tone.h"

#include "mbedtls/error.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static uint8_t grant[32];
static bool known;
static const char *mode;
static size_t limit;
static int calls;
#if defined(LX_FIXTURE_PROVIDER)
extern lx_source lx_fixture_source(void);
static bool fixture_permission(void *ctx,uint32_t *mask) {
    (void)ctx;
    *mask=LX_CAP_RECORD_READ|LX_CAP_STATE_READ;
    return known;
}
#elif defined(LX_CUSTOM_PROVIDER)
#include "factory.h"
static bool test_permission(void *ctx,uint32_t *mask) {
    (void)ctx;
    *mask=LX_CAP_RECORD_READ;
    return known;
}
lx_source lx_file_source(const char *name);
#else
static uint64_t now;
static bool realtime;
static lx_result (*tone_pull)(void *,lx_audio *);
static uint32_t loops;
static uint64_t millis(void) {
    if (!realtime) return now;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000+(uint64_t)t.tv_nsec/1000000;
}
static void advance(unsigned ms) {
    if (realtime) {
        struct timespec d={.tv_sec=ms/1000,.tv_nsec=(ms%1000)*1000000L};
        while (nanosleep(&d,&d) && errno==EINTR) {}
    } else now += ms;
}
static lx_result loop_tone(void *ctx,lx_audio *batch) {
    lx_tone *t=ctx;
    lx_result result=tone_pull(ctx,batch);
    if (result!=LX_OK) return result;
    batch->first+=loops*500;
    if (batch->last && ++loops<360) {
        t->started+=10000;
        t->frame=0;
        batch->last=false;
    }
    return result;
}
static bool consent(void) { return strcmp(mode, "deny-live") != 0; }
static void indicator(bool active) { fprintf(stderr, "live %d\n", active); }

#endif

static int load(const char *path, void *buf, size_t n) {
    FILE *f = fopen(path,"rb");
    if (!f) return errno == ENOENT ? 0 : -1;
    int ok = fread(buf, n, 1, f) == 1 && fgetc(f) == EOF && !ferror(f);
    return fclose(f) || !ok ? -1 : 1;
}
static bool save(const char *path, const void *buf, size_t n) {
    FILE *f = fopen(path,"wbx");
    if (!f) return false;
    bool ok = fwrite(buf, n, 1, f) == 1;
    return !fclose(f) && ok;
}
static bool candidate(void *arg, const uint8_t *p) {
    (void)arg;
    return known ? !memcmp(grant,p,32) : strcmp(mode,"closed") != 0;
}
static bool shown;
static bool present(void *arg, const uint8_t *d, const uint8_t *p) {
    (void)arg;
    if (known) return !memcmp(p,grant,32);
    if (!memcmp(d,p,32) || !strcmp(mode,"hidden")) return false;
    shown=true;
    return true;
}
static bool approve(void *arg, const uint8_t *d, const uint8_t *p) {
    (void)arg;
    (void)d;
    if (!strcmp(mode, "refuse")) return false;
    if (known) return !memcmp(grant,p,32);
    if (!shown || !save("test.grant", p,32)) return false;
    memcpy(grant,p,32);
    known = true;
    return true;
}
static bool active(void *arg, const uint8_t *p) {
    (void)arg;
    ++calls;
    if (!strcmp(mode,"expire") && calls > 2) return false;
    return known && !memcmp(p,grant,32);
}
#if !defined(LX_FIXTURE_PROVIDER) && !defined(LX_CUSTOM_PROVIDER)
static bool authorized(uint32_t *mask) {
    *mask=LX_CAP_RECORD_READ|LX_CAP_AUDIO_LIVE;
    return known;
}
#endif
static lx_result revoke(void *arg) {
    (void)arg;
    if (remove("test.grant")) return LX_IO;
    known = false;
    return LX_OK;
}
static int rx(void *arg, unsigned char *p, size_t len) {
    (void)arg;
    ssize_t n = read(STDIN_FILENO,p,len < limit ? len : limit);
    return n < 0 ? -1 : (int)n;
}
static int tx(void *arg, const unsigned char *p, size_t len) {
    (void)arg;
    ssize_t n = write(STDOUT_FILENO,p,len < limit ? len : limit);
    return n > 0 ? (int)n : -1;
}
int main(int argc, char **argv) {
    if (argc != 6 || strcmp(argv[1],"--test") || chdir(argv[2])) {
        fprintf(stderr, "usage: peer --test PRIVATE_DIR CAPS MODE MAX_BYTES\n");
        return 2;
    }
    umask(0077);
    unsigned caps = (unsigned)atoi(argv[3]);
    mode = argv[4];
    limit = (size_t)atoi(argv[5]);
    if (limit < 1 || limit > 512 || caps < 1) return 2;
#ifdef LX_FIXTURE_PROVIDER
    if(caps!=(LX_CAP_RECORD_READ|LX_CAP_STATE_READ)) return 2;
#else
    if(caps>3) return 2;
#endif
    lx_identity id;
    int saved = load("test.device",&id,sizeof(id));
    if (saved < 0 || (!saved && (lx_make_identity(&id) || !save("test.device",&id,sizeof(id))))) return 3;
    uint8_t hash[32];
    if (lx_fingerprint(&id, hash)) return 3;
    for (int i=0; i<32; ++i) fprintf(stderr,"%02x",hash[i]);
    fprintf(stderr,"\n");
    int pin = load("test.grant",grant,32);
    if (pin < 0) return 3;
    known = pin > 0;
#if defined(LX_FIXTURE_PROVIDER)
    lx_source src = lx_fixture_source();
    if(src.caps!=caps || src.authorize) return 4;
    src.authorize=fixture_permission;
#elif defined(LX_CUSTOM_PROVIDER)
    lx_source src = lx_file_source(LX_FACTORY_NAME);
    if (caps != LX_CAP_RECORD_READ || src.caps != caps || src.authorize) return 4;
    src.authorize=test_permission;
#else
    lx_tone tone = {.millis=millis,.wait_ms=advance,.confirm_live=consent,.authorized=authorized,.indicator=indicator};
    lx_source src = lx_tone_source(&tone,"My Device",caps);
    realtime=!strcmp(mode,"hour");
    if (realtime || !strcmp(mode,"fast-hour")) {
        tone_pull=src.pull;
        src.pull=loop_tone;
    }
#endif
    src.revoke = revoke;
    lx_io io = {.tx=tx,.rx=rx,.candidate=candidate,.present=present,.approve=approve,.active=active};
    int status = lx_serve(&id,&src,&io);
    if (status < -99) {
        char detail[200];
        mbedtls_strerror(status, detail, sizeof(detail));
        fprintf(stderr, "%s\n",detail);
    }
    fprintf(stderr,"end %d calls %d\n",status,calls);
    return 0;
}
