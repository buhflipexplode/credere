/*
 * SPDX-License-Identifier: 0BSD
 *
 * Copyright 2025 buhflipexplode
 *
 * Permission to use, copy, modify, and/or distribute this software for any
 * purpose with or without fee is hereby granted.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

/*
 * Replacement of replstr in an argument of xargs -I.
 *
 * Written from the description of -I and -S in xargs(1) and from the way
 * xargs.c calls the function, without reference to any earlier
 * implementation.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

bool	strnsubst(char **, const char *, const char *, size_t);

/*
 * strnsubst(strp, match, repl, maxsize)
 *
 * Replace every occurrence of the string "match" in *strp with the string
 * "repl", scanning from left to right; text that has been inserted is not
 * scanned again, so a "repl" that contains "match" does not recurse.  On
 * success *strp points to a new string obtained from malloc(3), which the
 * caller releases with free(3), and the result is false.  The old string is
 * neither changed nor freed; it belongs to the caller.
 *
 * maxsize is the size of the buffer, in bytes, that the result may take,
 * including its terminating NUL, as -S gives it; 0 means no limit.  The
 * limit applies to a string that holds at least one occurrence.  A string
 * without one is copied as it is, whatever its length, and so is a "match"
 * that is empty (which would match everywhere).  A null "repl" is the empty
 * string.
 *
 * The result is true, and *strp stays as it was, when the substituted
 * string does not fit in maxsize bytes, when its length does not fit in a
 * size_t, or when memory runs out.  The string is never cut short: a command
 * argument that was silently shortened could name another file than the
 * input does, so the caller is told and ends the run.
 */
bool
strnsubst(char **strp, const char *match, const char *repl, size_t maxsize)
{
	const char *src, *hit;
	char *out, *dst;
	size_t srclen, matchlen, repllen, nhits, total;

	if (strp == NULL || *strp == NULL || match == NULL)
		return (true);
	if (repl == NULL)
		repl = "";
	src = *strp;
	srclen = strlen(src);
	matchlen = strlen(match);
	repllen = strlen(repl);

	/* Pass 1: count the occurrences. */
	nhits = 0;
	if (matchlen != 0) {
		for (hit = strstr(src, match); hit != NULL;
		    hit = strstr(hit + matchlen, match))
			nhits++;
	}

	/*
	 * Length of the result: srclen - nhits * matchlen + nhits * repllen.
	 * The first subtraction cannot go below zero (the occurrences lie
	 * inside src); the sum is checked for overflow.
	 */
	total = srclen - nhits * matchlen;
	if (repllen != 0) {
		if (nhits > (SIZE_MAX - total - 1) / repllen)
			return (true);
		total += nhits * repllen;
	}
	if (total == SIZE_MAX)
		return (true);

	if (nhits != 0 && maxsize != 0 && total + 1 > maxsize)
		return (true);

	out = malloc(total + 1);
	if (out == NULL)
		return (true);

	/* Pass 2: build the result. */
	dst = out;
	for (;;) {
		hit = (nhits != 0) ? strstr(src, match) : NULL;
		if (hit == NULL) {
			memcpy(dst, src, strlen(src) + 1);
			break;
		}
		memcpy(dst, src, (size_t)(hit - src));
		dst += hit - src;
		memcpy(dst, repl, repllen);
		dst += repllen;
		src = hit + matchlen;
	}

	*strp = out;
	return (false);
}
