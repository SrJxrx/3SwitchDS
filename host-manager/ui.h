/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef THREE_SWITCH_UI_H
#define THREE_SWITCH_UI_H
#include <stdbool.h>
#include <stdint.h>
#define UI_W 1280
#define UI_H 720
typedef struct {
    bool installed, conflict, boot, ready, enabled, viewer, network, pm_ok;
    char ip[32], launcher[64], notice[128], live[64];
} UiState;
typedef enum { UI_NONE, UI_STREAM, UI_BOOT, UI_REFRESH, UI_UPDATE, UI_EXIT } UiAction;
void ui_draw(uint32_t *pixels, int stride, const UiState *state);
UiAction ui_hit(int x,int y);
#endif
