// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lx_folder.h"
#include "lx_bulk.h"
#ifdef __cplusplus
extern "C" {
#endif
// Hold the same volume lock used for regular commands during the whole RUN.
lx_storage lx_folder_bulk(lx_folder *);
#ifdef __cplusplus
}
#endif
