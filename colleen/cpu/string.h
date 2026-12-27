/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What psid.c needs of the C library: the FM-1's compiler comes without its headers. */
#pragma once
#include <stddef.h>
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
