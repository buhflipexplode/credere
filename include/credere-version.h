/* SPDX-License-Identifier: 0BSD */
/*
 * The line that every credere program prints for --version:
 *
 *	NAME (credere) VERSION
 *
 * NAME is the name that the program was run under and VERSION is the
 * upstream version plus Curve's suffix, as meson.build defines it.
 */
#ifndef CREDERE_VERSION_H
#define CREDERE_VERSION_H

#include <stdio.h>
#include <stdlib.h>

#ifndef CREDERE_VERSION
#error "CREDERE_VERSION is defined by meson.build"
#endif

#define credere_version()						\
	printf("%s (credere) %s\n", getprogname(), CREDERE_VERSION)

#endif /* CREDERE_VERSION_H */
