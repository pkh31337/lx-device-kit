// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
// Call once after platform startup, then service the USB console on the same task.
void lx_starter_setup(void);
void lx_starter_loop(void);
#ifdef __cplusplus
}
#endif
