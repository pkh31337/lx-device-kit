// SPDX-License-Identifier: Apache-2.0
// One single-threaded host recorder. Its runner supplies a fresh directory
// and two simulated approvals. Do not install this practice port on hardware.
#if !defined(LX_PRACTICE_HOST) || defined(ESP_PLATFORM) || defined(ARDUINO)
#error "Use kit.py test-project on the host"
#endif
#include "lx_recorder.h"
#include <assert.h>
#include <string.h>

// A real board obtains the current rights of the authenticated peer from
// protected local storage. An absent peer must never become a guest.
extern bool practice_rights(uint32_t *rights);

static lx_folder card;
static lx_recorder recorder;
static lx_card_report report;
static bool held, mounted;
static uint64_t change;
static const lx_descriptor identity = {
    .model="Practice", .board="Host", .firmware="1.0.0",
    .enrollment=LX_ENROLL_PANEL, .controllers=1, .wake=LX_WAKE_LOCAL,
    .updates=LX_PATH_NONE
};

static bool authorize(void *ctx, uint32_t *rights) {
    (void)ctx;
    return practice_rights(rights);
}

// An actual port uses the recorder writer's lock and physical card mount.
// Never format the card on a mount failure. The values here are simulated.
static void lock(void *ctx) { (void)ctx; assert(!held); held=true; }
static void unlock(void *ctx) { (void)ctx; assert(held); held=false; }
static uint64_t free_bytes(void) { return 256u << 20; }
static lx_result mount(void *ctx) {
    (void)ctx;
    assert(held && !mounted);
    mounted=true;
    return LX_OK;
}
static void unmount(void *ctx) {
    (void)ctx;
    assert(held && mounted && !card.file && !card.dir && !card.view.generation);
    mounted=false;
}
static lx_result check(void *ctx, uint32_t need) {
    (void)ctx;
    uint32_t rights=0;
    // On a board also return LX_RECORDING or LX_POWER as soon as needed.
    return practice_rights(&rights) && !(need & ~rights) ? LX_OK : LX_DENIED;
}
static bool interrupted(void) { return check(NULL,0)!=LX_OK; }

// Publish a snapshot only after a complete walk. Polling this cache does
// not remount a card, disturb an active transfer or start a second scan.
static void after(void *ctx, uint32_t op, lx_result result) {
    (void)ctx;
    if (op==LX_OP_DELETE && result==LX_OK) {
        report=(lx_card_report){.layout=LX_RECORDER, .state=LX_CARD_UNKNOWN};
        ++change;
    }
    if (op!=LX_OP_SNAPSHOT) return;
    if (result!=LX_OK || !card.view.generation) {
        report=(lx_card_report){.layout=LX_RECORDER, .state=LX_CARD_FAULT};
        return;
    }
    report=(lx_card_report){.layout=LX_RECORDER, .state=LX_CARD_READY,
        .count=card.view.count, .capacity=512u<<20, .free_bytes=free_bytes(),
        .recordings=card.original_bytes, .newest=card.newest};
    memcpy(report.medium,card.view.medium,sizeof report.medium);
}
static lx_result catalog(void *ctx, lx_card_report *out) {
    (void)ctx;
    *out=report;
    return LX_OK;
}
static lx_result state(void *ctx, lx_state *out) {
    (void)ctx;
    *out=(lx_state){.capacity=512u<<20, .free_bytes=free_bytes(), .percent=101};
    return LX_OK;
}
static lx_result activity(void *ctx, lx_activity *out) {
    (void)ctx;
    uint32_t rights=0;
    if (!practice_rights(&rights)) return LX_DENIED;
    *out=(lx_activity){.change=change, .available=rights};
    return LX_OK;
}

bool practice_source(lx_source *out, const char *name) {
    if (!lx_folder_init(&card,".",interrupted,free_bytes)) return false;
    card.names_are_utc=true;
    *out=(lx_source){
        .name=name, .descriptor=&identity, .authorize=authorize,
        .state=state, .activity=activity, .catalog=catalog,
        .caps=LX_CAP_STATE_READ | LX_CAP_RECORD_READ | LX_CAP_RECORD_DELETE |
              LX_CAP_ANALYSIS_READ | LX_CAP_ANALYSIS_WRITE | LX_CAP_COPY_READ |
              LX_CAP_COPY_WRITE | LX_CAP_COPY_DELETE
    };
    const lx_media_port port={.lock=lock, .unlock=unlock, .mount=mount,
        .unmount=unmount, .check=check, .after=after};
    return lx_recorder_bind(&recorder,out,&port,&card,NULL);
}
