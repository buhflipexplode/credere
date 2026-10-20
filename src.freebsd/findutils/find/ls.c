/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1989, 1993
 *	The Regents of the University of California.  All rights reserved.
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

#include <sys/param.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <err.h>
#include <errno.h>
#include <fts.h>
#include <grp.h>
#include <inttypes.h>
#include <langinfo.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <time_bsd.h>
#include <unistd.h>

#include "find.h"

/* Derived from the print routines in the ls(1) source code. */

static void printlink(FILE *, char *);
static void printname(FILE *, const char *);
static void printtime(FILE *, time_t);

/*
 * Prints a file name as GNU find does for -ls: a space, a backslash and a
 * double quote have a backslash in front, the control characters \b \f \n
 * \r and \t are written so, and any other control character or byte above
 * 0x7e as a backslash and three octal digits.
 */
static void
printname(FILE *fp, const char *name)
{
	const unsigned char *p;

	for (p = (const unsigned char *)name; *p != '\0'; p++) {
		switch (*p) {
		case ' ':
		case '\\':
		case '"':
			(void)fprintf(fp, "\\%c", *p);
			continue;
		case '\b':
			(void)fputs("\\b", fp);
			continue;
		case '\f':
			(void)fputs("\\f", fp);
			continue;
		case '\n':
			(void)fputs("\\n", fp);
			continue;
		case '\r':
			(void)fputs("\\r", fp);
			continue;
		case '\t':
			(void)fputs("\\t", fp);
			continue;
		}
		if (*p < ' ' || *p > '~')
			(void)fprintf(fp, "\\%03o", *p);
		else
			(void)putc(*p, fp);
	}
}

void
printlong(FILE *fp, char *name, char *accpath, struct stat *sb)
{
	char modep[15];
	struct passwd *pw = NULL;
	struct group *gr = NULL;
	char *uname = NULL;
	char *gname = NULL;

	pw = getpwuid(sb->st_uid);
	if (pw == NULL)
		uname = "root";
	else
		uname = pw->pw_name;

	gr = getgrgid(sb->st_gid);
	if (gr == NULL)
		gname = "root";
	else
		gname = gr->gr_name;

	(void)fprintf(fp, "%9ju %6ju ", (uintmax_t)sb->st_ino,
	    (uintmax_t)(sb->st_blocks + 1) / 2);
	(void)strmode(sb->st_mode, modep);
	/* strmode() ends the string with a space; the field has one */
	modep[10] = '\0';
	(void)fprintf(fp, "%s %3ju %-*s %-*s ", modep, (uintmax_t)sb->st_nlink,
	    MAXLOGNAME - 1,
	    uname, MAXLOGNAME - 1,
	    gname);

	if (S_ISCHR(sb->st_mode) || S_ISBLK(sb->st_mode))
		(void)fprintf(fp, "%#8jx ", (uintmax_t)sb->st_rdev);
	else
		(void)fprintf(fp, "%8"PRId64" ", sb->st_size);
	printtime(fp, sb->st_mtime);
	printname(fp, name);
	if (S_ISLNK(sb->st_mode))
		printlink(fp, accpath);
	(void)putc('\n', fp);
}

static void
printtime(FILE *fp, time_t ftime)
{
	char longstring[80];
	static time_t lnow;
	const char *format;
	static int d_first = 0;
	struct tm *tm;

#ifdef D_MD_ORDER
	if (d_first < 0)
		d_first = (*nl_langinfo(D_MD_ORDER) == 'd');
#endif
	if (lnow == 0)
		lnow = time(NULL);

#define	SIXMONTHS	((365 / 2) * 86400)
	if (ftime + SIXMONTHS > lnow && ftime < lnow + SIXMONTHS)
		/* mmm dd hh:mm || dd mmm hh:mm */
		format = d_first ? "%e %b %R " : "%b %e %R ";
	else
		/* mmm dd  yyyy || dd mmm  yyyy */
		format = d_first ? "%e %b  %Y " : "%b %e  %Y ";
	if ((tm = localtime(&ftime)) != NULL)
		strftime_bsd(longstring, sizeof(longstring), format, tm);
	else
		strlcpy(longstring, "bad date val ", sizeof(longstring));
	fputs(longstring, fp);
}

static void
printlink(FILE *fp, char *name)
{
	ssize_t lnklen;
	char path[MAXPATHLEN];

	if ((lnklen = readlink(name, path, MAXPATHLEN - 1)) == -1) {
		warn("%s", name);
		return;
	}
	path[lnklen] = '\0';
	(void)fputs(" -> ", fp);
	printname(fp, path);
}
