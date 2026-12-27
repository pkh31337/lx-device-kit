// SPDX-License-Identifier: Apache-2.0
#pragma once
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
