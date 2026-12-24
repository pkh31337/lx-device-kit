// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lx_secure.h"
#include "tone.h"

void radio_init(void);
void radio_tick(void);
void radio_drop(void);
bool radio_connected(void);
bool radio_serving(void);
bool radio_active(void);
void serve(int (*receive)(void *,uint8_t *,size_t), int (*send)(void *,const uint8_t *,size_t));
uint64_t kit_millis(void);
void wait_ms(unsigned ms);
void local_init(void);
void local_light(bool on);
bool local_pressed(void);
void local_capture(bool keep);
void local_clear(void);
void local_add_file(lx_source *source);
void local_expire(void);
