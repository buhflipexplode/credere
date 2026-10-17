/*
 * SPDX-License-Identifier: 0BSD
 *
 * Copyright (C) 2025 by buhflipexplode <buhflipexplode@proton.me>
 *
 * Memory allocation that does not return on failure: each function either
 * returns usable memory or ends the program with a message and status 1.
 */

#include <err.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xmalloc.h"

/* A request for no bytes still gets a unique, freeable block. */
void *
xmalloc(size_t size)
{
	void *p;

	p = malloc(size != 0 ? size : 1);
	if (p == NULL)
		errx(1, "out of memory (%zu bytes)", size);
	return p;
}

void *
xcalloc(size_t nmemb, size_t size)
{
	void *p;

	if (nmemb == 0 || size == 0)
		nmemb = size = 1;
	p = calloc(nmemb, size);
	if (p == NULL)
		errx(1, "out of memory (%zu x %zu bytes)", nmemb, size);
	return p;
}

/* The multiplication is checked for overflow by reallocarray(). */
void *
xreallocarray(void *ptr, size_t nmemb, size_t size)
{
	void *p;

	if (nmemb == 0 || size == 0)
		nmemb = size = 1;
	p = reallocarray(ptr, nmemb, size);
	if (p == NULL)
		errx(1, "out of memory (%zu x %zu bytes)", nmemb, size);
	return p;
}

char *
xstrdup(const char *str)
{
	char *p;

	p = strdup(str);
	if (p == NULL)
		errx(1, "out of memory (string of %zu bytes)", strlen(str));
	return p;
}

int
xasprintf(char **ret, const char *fmt, ...)
{
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vasprintf(ret, fmt, ap);
	va_end(ap);
	if (n < 0)
		errx(1, "out of memory (formatted string)");
	return n;
}
