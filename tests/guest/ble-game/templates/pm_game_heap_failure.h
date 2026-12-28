/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PM_GAME_HEAP_FAILURE_H
#define PM_GAME_HEAP_FAILURE_H
#include <stddef.h>

/* Ordinary task, only after genuine malloc returned NULL. No replacement. */
void pm_game_heap_failure(size_t requested_bytes);
#endif
