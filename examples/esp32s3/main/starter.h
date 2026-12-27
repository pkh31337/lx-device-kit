// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "sdkconfig.h"
#include "lx_radio.h"
#include "tone.h"
uint64_t kit_millis(void);
void wait_ms(unsigned ms);
void local_init(void);
void local_light(bool on);
bool local_pressed(void);
void local_capture(bool keep);
void local_clear(void);
bool local_busy(void);
void local_add_file(lx_source *source);
void local_expire(void);
#if CONFIG_LX_PDM || CONFIG_LX_INMP441
#include <stdatomic.h>
bool local_boot_voice(void);
bool studio_init(lx_source *,bool);
bool studio_busy(void);
void studio_toggle(void);
bool local_audio(bool (*consume)(void *,int16_t *),void *ctx,atomic_bool *stop);
#endif
