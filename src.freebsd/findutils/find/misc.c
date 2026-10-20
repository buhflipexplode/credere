/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1990, 1993, 1994
 *	The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Cimarron D. Taylor of the University of California, Berkeley.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <sys/types.h>
#include <sys/stat.h>

#include <err.h>
#include <errno.h>
#include <fts.h>
#include <stdio.h>
#include <langinfo.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "find.h"

#if defined(__linux__) && !defined(__GLIBC__)
#include <rpmatch.h>
#endif

/*
 * brace_subst --
 *	Replace occurrences of {} in s1 with s2 and return the result string.
 */
void
brace_subst(char *orig, char **store, char *path, size_t len)
{
	const char *pastorigend, *p, *q;
	char *dst;
	size_t newlen, plen;

	plen = strlen(path);
	newlen = strlen(orig) + 1;
	pastorigend = orig + newlen;
	for (p = orig; (q = strstr(p, "{}")) != NULL; p = q + 2) {
		if (plen > 2 && newlen + plen - 2 < newlen)
			errx(2, "brace_subst overflow");
		newlen += plen - 2;
	}
	if (newlen > len) {
		*store = reallocf(*store, newlen);
		if (*store == NULL)
			err(2, NULL);
	}
	dst = *store;
	for (p = orig; (q = strstr(p, "{}")) != NULL; p = q + 2) {
		memcpy(dst, p, q - p);
		dst += q - p;
		memcpy(dst, path, plen);
		dst += plen;
	}
	memcpy(dst, p, pastorigend - p);
}

/*
 * queryuser --
 *	print a message to standard error and then read input from standard
 *	input. If the input is an affirmative response (according to the
 *	current locale) then 1 is returned.
 */
int
queryuser(char *argv[])
{
	char *p, resp[256];

	(void)fprintf(stderr, "\"%s", *argv);
	while (*++argv)
		(void)fprintf(stderr, " %s", *argv);
	(void)fprintf(stderr, "\"? ");
	(void)fflush(stderr);

	if (fgets(resp, sizeof(resp), stdin) == NULL)
		*resp = '\0';
	if ((p = strchr(resp, '\n')) != NULL)
		*p = '\0';
	else {
		(void)fprintf(stderr, "\n");
		(void)fflush(stderr);
	}
        return (rpmatch(resp) == 1);
}

/*
 * qname --
 *	Return name in quotes for a message, as GNU find does: the single
 *	quotation marks of Unicode in a UTF-8 locale and apostrophes
 *	otherwise.  The result is in a static buffer.
 */
const char *
qname(const char *name)
{
	static char *buf;
	const char *lq, *rq;
	char *q;
	size_t len;

	if (strcasecmp(nl_langinfo(CODESET), "UTF-8") == 0) {
		lq = "\xe2\x80\x98";
		rq = "\xe2\x80\x99";
	} else
		lq = rq = "'";
	/* the quotes, and room for a backslash and three digits a byte */
	len = strlen(lq) + 4 * strlen(name) + strlen(rq) + 1;
	if ((buf = reallocf(buf, len)) == NULL)
		err(1, NULL);
	q = stpcpy(buf, lq);
	for (; *name != '\0'; name++) {
		switch (*name) {
		case '\a': q = stpcpy(q, "\\a"); continue;
		case '\b': q = stpcpy(q, "\\b"); continue;
		case '\f': q = stpcpy(q, "\\f"); continue;
		case '\n': q = stpcpy(q, "\\n"); continue;
		case '\r': q = stpcpy(q, "\\r"); continue;
		case '\t': q = stpcpy(q, "\\t"); continue;
		case '\v': q = stpcpy(q, "\\v"); continue;
		case '\\': q = stpcpy(q, "\\\\"); continue;
		}
		if ((unsigned char)*name < ' ' || *name == 0x7f)
			q += sprintf(q, "\\%03o", (unsigned char)*name);
		else
			*q++ = *name;
	}
	strcpy(q, rq);
	return (buf);
}

/*
 * open_output --
 *	Open the file of -fprint, -fprint0, -fprintf and -fls for writing.
 *	/dev/stdout and /dev/stderr are the streams of find itself, and a
 *	file that an earlier primary opened is shared, so that the output
 *	of the two goes in order and not over each other.
 */
FILE *
open_output(const char *fn)
{
	static struct {
		char *name;
		FILE *fp;
	} *files;
	static size_t nfiles;
	size_t i;
	FILE *fp;

	if (strcmp(fn, "/dev/stdout") == 0)
		return (stdout);
	if (strcmp(fn, "/dev/stderr") == 0)
		return (stderr);
	for (i = 0; i < nfiles; i++)
		if (strcmp(files[i].name, fn) == 0)
			return (files[i].fp);
	if ((fp = fopen(fn, "w")) == NULL)
		err(1, "%s", qname(fn));
	if ((files = reallocarray(files, nfiles + 1, sizeof(*files))) == NULL ||
	    (files[nfiles].name = strdup(fn)) == NULL)
		err(1, NULL);
	files[nfiles++].fp = fp;
	return (fp);
}
