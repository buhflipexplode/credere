/*
 * SPDX-License-Identifier: 0BSD
 *
 * Copyright (C) 2025 by buhflipexplode <buhflipexplode@proton.me>
 *
 * Memory allocation that does not return on failure.
 */

#ifndef XMALLOC_H
#define XMALLOC_H

#include <stddef.h>

void	*xmalloc(size_t);
void	*xcalloc(size_t, size_t);
void	*xreallocarray(void *, size_t, size_t);
char	*xstrdup(const char *);
int	 xasprintf(char **, const char *, ...)
		__attribute__((__format__ (printf, 2, 3)))
		__attribute__((__nonnull__ (2)));

#endif /* XMALLOC_H */
