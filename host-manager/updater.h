/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SWDS_UPDATER_H
#define SWDS_UPDATER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define HOST_RELEASE "0.5.7"
typedef struct { char tag[32], url[256], hash[65]; uint32_t size; } HostUpdate;
typedef bool (*UpdateProgress)(const char *message, void *arg);
/* 1: update, 0: latest, -1: failure. */
int update_check(HostUpdate *out, char *err, size_t cap, UpdateProgress progress, void *arg);
bool update_install(const HostUpdate *u, char *err, size_t cap, UpdateProgress progress, void *arg);
#endif
