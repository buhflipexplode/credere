/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1991, 1993, 1994
 *	The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Steve Hayman of the Computer Science Department, Indiana University,
 * Michiro Hikida and David Goodenough.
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

#include <sys/cdefs.h>
#include <sys/param.h>
#include <sys/types.h>

#include <err.h>
#include <errno.h>
#include <getopt.h>
#include <langinfo.h>
#include <limits.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <ctype.h>
#include <wchar.h>
#include <wctype.h>

#include "credere-version.h"

/*
 * There's a structure per input file which encapsulates the state of the
 * file.  We repeatedly read lines from each file until we've read in all
 * the consecutive lines from the file with a common join field.  Then we
 * compare the set of lines with an equivalent set from the other file.
 */
typedef struct {
	char *line;		/* line */
	char *raw;		/* the line as it was read, for messages */
	u_long rawalloc;	/* raw allocated count */
	u_long lineno;		/* line number in its file */
	u_long linealloc;	/* line allocated count */
	char **fields;		/* line field(s) */
	u_long fieldcnt;	/* line field(s) count */
	u_long fieldalloc;	/* line field(s) allocated count */
} LINE;

typedef struct {
	FILE *fp;		/* file descriptor */
	u_long joinf;		/* join field (-1, -2, -j) */
	int unpair;		/* output unpairable lines (-a) */
	u_long number;		/* 1 for file 1, 2 for file 2 */
	int jset;		/* the join field has been set */
	const char *name;	/* file name, for messages */
	u_long lineno;		/* lines read */
	char *prevkey;		/* join field of the last line read */
	int haveprev;		/* prevkey is set */
	int warned;		/* the disorder of this file was reported */

	LINE cur;		/* the line that is being looked at */
	int havecur;		/* cur is a line (the file is not used up) */
	LINE *set;		/* set of lines with same field */
	u_long setcnt;		/* set count */
	u_long setalloc;	/* set allocated count */
} INPUT;
static INPUT input1 = { .number = 1 },
    input2 = { .number = 2 };

typedef struct {
	u_long	filenum;	/* file number */
	u_long	fieldno;	/* field number */
} OLIST;
static OLIST *olist;		/* output field list */
static u_long olistcnt;		/* output field list count */
static u_long olistalloc;	/* output field allocated count */

static int joinout = 1;		/* show lines with matched join fields (-v) */
static int needsep;		/* need separator character */
static int spans = 1;		/* span multiple delimiters (-t) */
static char *empty;		/* empty field replacement string (-e) */
static wchar_t default_tabchar[] = L" \t\n";
static wchar_t *tabchar = default_tabchar; /* delimiter characters (-t) */
static int icase;		/* ignore case (-i) */
static int eol = '\n';		/* end of line character (-z) */
static int headerflag;		/* the first lines are headers (--header) */
static int autoflag;		/* the output list comes from the first lines */
static int check_order;		/* 1: --check-order, -1: --nocheck-order */
static int seen_unpairable;	/* a line that has no pair was seen */
static int disorder;		/* a file is not sorted (and it was said) */

static int  cmp(LINE *, u_long, LINE *, u_long);
static void fieldarg(char *);
static void obsolete(char **);
static u_long filearg(const char *);
static void autolist(LINE *, LINE *);
static void badopt(const char *, ...) __dead2;
static void checkline(INPUT *, LINE *);
static void header(INPUT *, INPUT *);
static void help(void) __dead2;
static int nextline(INPUT *, LINE *);
static void group(INPUT *);
static void parseline(LINE *, char *, ssize_t);
static const char *qname(const char *);
static void setjoin(INPUT *, u_long);
static u_long fieldnum(const char *);
static void joinlines(INPUT *, INPUT *);
static int  mbscoll(const char *, const char *);
static char *mbssep(char **, const wchar_t *);
static void outfield(LINE *, u_long, int);
static void outoneline(INPUT *, LINE *);
static void outtwoline(INPUT *, LINE *, INPUT *, LINE *);
static wchar_t *towcs(const char *);

#define	CHECK_OPT	(CHAR_MAX + 1)
#define	NOCHECK_OPT	(CHAR_MAX + 2)
#define	HEADER_OPT	(CHAR_MAX + 3)
#define	HELP_OPT	(CHAR_MAX + 4)
#define	VERSION_OPT	(CHAR_MAX + 5)

static const struct option long_options[] = {
	{"ignore-case",		no_argument,		NULL, 'i'},
	{"check-order",		no_argument,		NULL, CHECK_OPT},
	{"nocheck-order",	no_argument,		NULL, NOCHECK_OPT},
	{"header",		no_argument,		NULL, HEADER_OPT},
	{"zero-terminated",	no_argument,		NULL, 'z'},
	{"help",		no_argument,		NULL, HELP_OPT},
	{"version",		no_argument,		NULL, VERSION_OPT},
	{NULL,			no_argument,		NULL, 0}
};

int
main(int argc, char *argv[])
{
	INPUT *F1, *F2;
	int ch, cval;

	setlocale(LC_ALL, "");

	F1 = &input1;
	F2 = &input2;

	obsolete(argv);
	while ((ch = getopt_long(argc, argv, "a:e:ij:1:2:o:t:v:z",
	    long_options, NULL)) != -1) {
		switch (ch) {
		case '1':
			setjoin(F1, fieldnum(optarg));
			break;
		case '2':
			setjoin(F2, fieldnum(optarg));
			break;
		case 'a':
			switch (filearg(optarg)) {
			case 1:
				F1->unpair = 1;
				break;
			default:
				F2->unpair = 1;
				break;
			}
			break;
		case 'e':
			empty = optarg;
			break;
		case 'i':
			icase = 1;
			break;
		case 'j':
			setjoin(F1, fieldnum(optarg));
			setjoin(F2, fieldnum(optarg));
			break;
		case 'o':
			fieldarg(optarg);
			break;
		case 't':
			spans = 0;
			if (optarg[0] != '\0' && (mbrtowc(&tabchar[0], optarg,
			    MB_LEN_MAX, NULL) != strlen(optarg)))
				errx(1, "multi-character tab %s", qname(optarg));
			if (optarg[0] == '\0')
				tabchar[0] = L'\0';
			tabchar[1] = L'\0';
			break;
		case 'v':
			joinout = 0;
			switch (filearg(optarg)) {
			case 1:
				F1->unpair = 1;
				break;
			default:
				F2->unpair = 1;
				break;
			}
			break;
		case 'z':
			eol = '\0';
			break;
		case CHECK_OPT:
			check_order = 1;
			break;
		case NOCHECK_OPT:
			check_order = -1;
			break;
		case HEADER_OPT:
			headerflag = 1;
			break;
		case HELP_OPT:
			help();
			break;
		case VERSION_OPT:
			credere_version();
			exit(0);
		case '?':
		default:
			badopt(NULL);
		}
	}
	argc -= optind;
	argv += optind;

	if (argc < 1)
		badopt("missing operand");
	if (argc < 2)
		badopt("missing operand after %s", qname(argv[0]));
	if (argc > 2)
		badopt("extra operand %s", qname(argv[2]));

	/* Open the files; "-" means stdin. */
	F1->name = argv[0];
	F2->name = argv[1];
	if (!strcmp(*argv, "-"))
		F1->fp = stdin;
	else if ((F1->fp = fopen(*argv, "r")) == NULL)
		err(1, "%s", *argv);
	++argv;
	if (!strcmp(*argv, "-"))
		F2->fp = stdin;
	else if ((F2->fp = fopen(*argv, "r")) == NULL)
		err(1, "%s", *argv);
	if (F1->fp == stdin && F2->fp == stdin)
		errx(1, "both files cannot be standard input");

	if (headerflag)
		header(F1, F2);
	F1->havecur = nextline(F1, &F1->cur);
	F2->havecur = nextline(F2, &F2->cur);
	if (autoflag && olistcnt == 0)
		autolist(F1->havecur ? &F1->cur : NULL,
		    F2->havecur ? &F2->cur : NULL);
	while (F1->havecur && F2->havecur) {
		cval = cmp(&F1->cur, F1->joinf, &F2->cur, F2->joinf);
		if (cval == 0) {
			/* Oh joy, oh rapture, oh beauty divine! */
			group(F1);
			group(F2);
			if (joinout)
				joinlines(F1, F2);
		} else if (cval < 0) {
			/* File 1 takes the lead... */
			seen_unpairable = 1;
			if (F1->unpair)
				outoneline(F1, &F1->cur);
			F1->havecur = nextline(F1, &F1->cur);
		} else {
			/* File 2 takes the lead... */
			seen_unpairable = 1;
			if (F2->unpair)
				outoneline(F2, &F2->cur);
			F2->havecur = nextline(F2, &F2->cur);
		}
	}

	/*
	 * Now that one of the files is used up, optionally output any
	 * remaining lines from the other file.
	 */
	if (F1->havecur || F2->havecur)
		seen_unpairable = 1;
	if (F1->unpair)
		while (F1->havecur) {
			outoneline(F1, &F1->cur);
			F1->havecur = nextline(F1, &F1->cur);
		}
	if (F2->unpair)
		while (F2->havecur) {
			outoneline(F2, &F2->cur);
			F2->havecur = nextline(F2, &F2->cur);
		}
	if (disorder) {
		fflush(stdout);
		errx(1, "input is not in sorted order");
	}
	exit(0);
}

/*
 * Read the next line of a file into lp and check its order.  The result is
 * 0 at the end of the file.
 */
static int
nextline(INPUT *F, LINE *lp)
{
	char *buf = NULL;
	size_t blen = 0;
	ssize_t len;

	if ((len = getdelim(&buf, &blen, eol, F->fp)) < 0) {
		free(buf);
		return (0);
	}
	F->lineno++;
	parseline(lp, buf, len);
	free(buf);
	lp->lineno = F->lineno;
	checkline(F, lp);
	return (1);
}

/*
 * Make a set of the lines of a file that have the join field of the line
 * that is being looked at, and look at the line that follows them.
 */
static void
group(INPUT *F)
{
	LINE tmp;
	int more;

	if (F->setcnt == F->setalloc) {
		F->setalloc += 50;
		if ((F->set = realloc(F->set,
		    F->setalloc * sizeof(LINE))) == NULL)
			err(1, NULL);
		memset(F->set + F->setalloc - 50, 0, 50 * sizeof(LINE));
	}
	/* the line goes into the set; the structures swap, to keep memory */
	tmp = F->set[0];
	F->set[0] = F->cur;
	F->cur = tmp;
	F->setcnt = 1;
	for (;;) {
		if ((more = nextline(F, &F->cur)) == 0)
			break;
		if (cmp(&F->cur, F->joinf, &F->set[0], F->joinf) != 0)
			break;
		if (F->setcnt == F->setalloc) {
			F->setalloc += 50;
			if ((F->set = realloc(F->set,
			    F->setalloc * sizeof(LINE))) == NULL)
				err(1, NULL);
			memset(F->set + F->setalloc - 50, 0,
			    50 * sizeof(LINE));
		}
		tmp = F->set[F->setcnt];
		F->set[F->setcnt++] = F->cur;
		F->cur = tmp;
	}
	F->havecur = more;
}

/*
 * Copy the line that was read (len bytes at buf, with its end of line
 * character if there is one) into lp and split it into fields.
 */
static void
parseline(LINE *lp, char *buf, ssize_t len)
{
	char *bp, *fieldp;

	if (lp->linealloc <= (size_t)(len + 1)) {
		lp->linealloc += MAX(100, len + 1 - lp->linealloc);
		if ((lp->line =
		    realloc(lp->line, lp->linealloc)) == NULL)
			err(1, NULL);
	}
	memmove(lp->line, buf, len);
	/* Replace trailing end of line, if it exists. */
	if (buf[len - 1] == eol)
		len--;
	lp->line[len] = '\0';
	/* the fields cut the line in pieces; keep it for the messages */
	if (lp->rawalloc <= (size_t)len) {
		lp->rawalloc = len + 100;
		if ((lp->raw = realloc(lp->raw, lp->rawalloc)) == NULL)
			err(1, NULL);
	}
	memcpy(lp->raw, lp->line, len + 1);
	bp = lp->line;

	/* Split the line into fields, allocate space as necessary. */
	lp->fieldcnt = 0;
	while ((fieldp = mbssep(&bp, tabchar)) != NULL) {
		if (spans && *fieldp == '\0')
			continue;
		if (lp->fieldcnt == lp->fieldalloc) {
			lp->fieldalloc += 50;
			if ((lp->fields = realloc(lp->fields,
			    lp->fieldalloc * sizeof(char *))) == NULL)
				err(1, NULL);
		}
		lp->fields[lp->fieldcnt++] = fieldp;
	}
}

/*
 * Compare the join field of a line with the one of the line before it in
 * the file.  Unless --nocheck-order was given, a line that sorts before
 * the one before it is said to be out of order: always with
 * --check-order (and join ends), otherwise only once a line that has no
 * pair has been seen, and once for each file.
 */
static void
checkline(INPUT *F, LINE *lp)
{
	const char *key;
	char *copy;
	int bad;

	key = lp->fieldcnt > F->joinf ? lp->fields[F->joinf] : "";
	bad = 0;
	if (F->haveprev && check_order != -1 &&
	    (check_order == 1 || seen_unpairable) &&
	    mbscoll(key, F->prevkey) < 0)
		bad = 1;
	if ((copy = strdup(key)) == NULL)
		err(1, NULL);
	free(F->prevkey);
	F->prevkey = copy;
	F->haveprev = 1;
	if (!bad)
		return;
	if (check_order == 1) {
		fflush(stdout);
		errx(1, "%s:%lu: is not sorted: %s", F->name, lp->lineno,
		    lp->raw);
	}
	if (!F->warned) {
		F->warned = 1;
		disorder = 1;
		fflush(stdout);
		warnx("%s:%lu: is not sorted: %s", F->name, lp->lineno,
		    lp->raw);
	}
}

static char *
mbssep(char **stringp, const wchar_t *delim)
{
	char *s, *tok;
	const wchar_t *spanp;
	wchar_t c, sc;
	size_t n;

	if ((s = *stringp) == NULL)
		return (NULL);
	for (tok = s;;) {
		n = mbrtowc(&c, s, MB_LEN_MAX, NULL);
		if (n == (size_t)-1 || n == (size_t)-2)
			errc(1, EILSEQ, NULL);	/* XXX */
		s += n;
		spanp = delim;
		do {
			if ((sc = *spanp++) == c) {
				if (c == 0)
					s = NULL;
				else
					s[-n] = '\0';
				*stringp = s;
				return (tok);
			}
		} while (sc != 0);
	}
}

static int
cmp(LINE *lp1, u_long fieldno1, LINE *lp2, u_long fieldno2)
{
	if (lp1->fieldcnt <= fieldno1)
		return (lp2->fieldcnt <= fieldno2 ? 0 : -1);
	if (lp2->fieldcnt <= fieldno2)
		return (1);
	return (mbscoll(lp1->fields[fieldno1], lp2->fields[fieldno2]));
}

static int
mbscoll(const char *s1, const char *s2)
{
	wchar_t *w1, *w2, *w;
	char *c1, *c2, *c;
	int ret;

	if (MB_CUR_MAX == 1) {
		if (!icase)
			return (strcoll(s1, s2));
		/* compare the capital forms of the bytes */
		if ((c1 = strdup(s1)) == NULL || (c2 = strdup(s2)) == NULL)
			err(1, NULL);
		for (c = c1; *c != '\0'; c++)
			*c = toupper((unsigned char)*c);
		for (c = c2; *c != '\0'; c++)
			*c = toupper((unsigned char)*c);
		ret = strcoll(c1, c2);
		free(c1);
		free(c2);
		return (ret);
	}
	if ((w1 = towcs(s1)) == NULL || (w2 = towcs(s2)) == NULL)
		err(1, NULL);	/* XXX */
	if (icase) {
		for (w = w1; *w != L'\0'; w++)
			*w = towupper(*w);
		for (w = w2; *w != L'\0'; w++)
			*w = towupper(*w);
	}
	ret = wcscoll(w1, w2);
	free(w1);
	free(w2);
	return (ret);
}

static wchar_t *
towcs(const char *s)
{
	wchar_t *wcs;
	size_t n;

	if ((n = mbsrtowcs(NULL, &s, 0, NULL)) == (size_t)-1)
		return (NULL);
	if ((wcs = malloc((n + 1) * sizeof(*wcs))) == NULL)
		return (NULL);
	mbsrtowcs(wcs, &s, n + 1, NULL);
	return (wcs);
}

static void
joinlines(INPUT *F1, INPUT *F2)
{
	u_long cnt1, cnt2;

	/* Output the results of a join comparison, the lines of the sets. */
	for (cnt1 = 0; cnt1 < F1->setcnt; ++cnt1)
		for (cnt2 = 0; cnt2 < F2->setcnt; ++cnt2)
			outtwoline(F1, &F1->set[cnt1], F2, &F2->set[cnt2]);
}

static void
outoneline(INPUT *F, LINE *lp)
{
	u_long cnt;

	/*
	 * Output a single line from one of the files, according to the
	 * join rules.  This happens when we are writing unmatched single
	 * lines.  Output empty fields in the right places.
	 */
	if (olist)
		for (cnt = 0; cnt < olistcnt; ++cnt) {
			if (olist[cnt].filenum == (unsigned)F->number)
				outfield(lp, olist[cnt].fieldno, 0);
			else if (olist[cnt].filenum == 0)
				outfield(lp, F->joinf, 0);
			else
				outfield(lp, 0, 1);
		}
	else {
		/*
		 * Output the join field, then the remaining fields.
		 */
		outfield(lp, F->joinf, 0);
		for (cnt = 0; cnt < lp->fieldcnt; ++cnt)
			if (F->joinf != cnt)
				outfield(lp, cnt, 0);
	}
	(void)putchar(eol);
	if (ferror(stdout))
		err(1, "stdout");
	needsep = 0;
}

static void
outtwoline(INPUT *F1, LINE *lp1, INPUT *F2, LINE *lp2)
{
	u_long cnt;

	/* Output a pair of lines according to the join list (if any). */
	if (olist)
		for (cnt = 0; cnt < olistcnt; ++cnt)
			if (olist[cnt].filenum == 0) {
				if (lp1->fieldcnt > F1->joinf)
					outfield(lp1, F1->joinf, 0);
				else
					outfield(lp2, F2->joinf, 0);
			} else if (olist[cnt].filenum == 1)
				outfield(lp1, olist[cnt].fieldno, 0);
			else /* if (olist[cnt].filenum == 2) */
				outfield(lp2, olist[cnt].fieldno, 0);
	else {
		/*
		 * Output the join field, then the remaining fields from F1
		 * and F2.  (A header line may lack the field in one file.)
		 */
		if (lp1->fieldcnt > F1->joinf || lp2->fieldcnt <= F2->joinf)
			outfield(lp1, F1->joinf, 0);
		else
			outfield(lp2, F2->joinf, 0);
		for (cnt = 0; cnt < lp1->fieldcnt; ++cnt)
			if (F1->joinf != cnt)
				outfield(lp1, cnt, 0);
		for (cnt = 0; cnt < lp2->fieldcnt; ++cnt)
			if (F2->joinf != cnt)
				outfield(lp2, cnt, 0);
	}
	(void)putchar(eol);
	if (ferror(stdout))
		err(1, "stdout");
	needsep = 0;
}

static void
outfield(LINE *lp, u_long fieldno, int out_empty)
{
	if (needsep++)
		(void)printf("%lc", (wint_t)*tabchar);
	if (!ferror(stdout)) {
		if (lp->fieldcnt <= fieldno || out_empty) {
			if (empty != NULL)
				(void)printf("%s", empty);
		} else {
			if (*lp->fields[fieldno] == '\0')
				return;
			(void)printf("%s", lp->fields[fieldno]);
		}
	}
	if (ferror(stdout))
		err(1, "stdout");
}

/*
 * Convert an output list argument "2.1, 1.3, 2.4" into an array of output
 * fields.  The argument "auto" asks for the list that autolist() makes.
 */
static void
fieldarg(char *option)
{
	u_long fieldno, filenum;
	char *end, *token;

	if (strcmp(option, "auto") == 0) {
		autoflag = 1;
		return;
	}
	if (*option == '\0')
		errx(1, "invalid file number in field spec: %s", qname(option));
	while ((token = strsep(&option, ", \t")) != NULL) {
		if (*token == '\0')
			continue;
		if (strcmp(token, "0") == 0)
			filenum = fieldno = 0;
		else if ((token[0] == '1' || token[0] == '2') &&
		    token[1] == '.') {
			filenum = token[0] - '0';
			errno = 0;
			fieldno = strtoul(token + 2, &end, 10);
			if (token[2] == '\0' || *end != '\0' || errno != 0 ||
			    fieldno == 0)
				errx(1, "invalid field number: %s",
				    qname(token + 2));
			--fieldno;
		} else
			errx(1, "invalid file number in field spec: %s",
			    qname(token));
		if (olistcnt == olistalloc) {
			olistalloc += 50;
			if ((olist = realloc(olist,
			    olistalloc * sizeof(OLIST))) == NULL)
				err(1, NULL);
		}
		olist[olistcnt].filenum = filenum;
		olist[olistcnt].fieldno = fieldno;
		++olistcnt;
	}
}

/*
 * -o auto: the join field, then the other fields of the first line of
 * file 1 and then those of the first line of file 2 (NULL: the file has no
 * line).
 */
static void
autolist(LINE *l1, LINE *l2)
{
	u_long n, i;

	if (olistcnt != 0)
		return;
	olistalloc = 1 + (l1 != NULL ? l1->fieldcnt : 0) +
	    (l2 != NULL ? l2->fieldcnt : 0);
	if ((olist = calloc(olistalloc, sizeof(OLIST))) == NULL)
		err(1, NULL);
	olistcnt = 1;			/* the join field, 0 */
	n = l1 != NULL ? l1->fieldcnt : 0;
	for (i = 0; i < n; i++)
		if (i != input1.joinf) {
			olist[olistcnt].filenum = 1;
			olist[olistcnt++].fieldno = i;
		}
	n = l2 != NULL ? l2->fieldcnt : 0;
	for (i = 0; i < n; i++)
		if (i != input2.joinf) {
			olist[olistcnt].filenum = 2;
			olist[olistcnt++].fieldno = i;
		}
}

/*
 * --header: the first line of each file is a header.  It is written as
 * a pair of lines that join, and takes no part in the join.
 */
static void
header(INPUT *F1, INPUT *F2)
{
	LINE l1, l2;
	INPUT *F[2];
	LINE *l[2];
	char *buf;
	size_t blen;
	ssize_t len;
	int i, have[2];

	F[0] = F1;
	F[1] = F2;
	l[0] = &l1;
	l[1] = &l2;
	memset(&l1, 0, sizeof(l1));
	memset(&l2, 0, sizeof(l2));
	for (i = 0; i < 2; i++) {
		buf = NULL;
		blen = 0;
		have[i] = 0;
		if ((len = getdelim(&buf, &blen, eol, F[i]->fp)) >= 0) {
			F[i]->lineno++;
			parseline(l[i], buf, len);
			have[i] = 1;
		}
		free(buf);
	}
	if (autoflag && olistcnt == 0)
		autolist(have[0] ? &l1 : NULL, have[1] ? &l2 : NULL);
	if (have[0] || have[1])
		outtwoline(F1, &l1, F2, &l2);
}

/*
 * GNU join (as the original join) takes "-o 1.1 2.1" for "-o 1.1 -o 2.1":
 * the words after -o that look like a field of file 1 or 2 are more
 * fields of the list.
 */
static void
obsolete(char **argv)
{
	size_t len;
	char **p, *ap, *t;

	while ((ap = *++argv) != NULL) {
		/* Return if "--". */
		if (ap[0] == '-' && ap[1] == '-' && ap[2] == '\0')
			return;
		/* skip if not an option */
		if (ap[0] != '-')
			continue;
		if (ap[1] == 'o' && ap[2] == '\0') {
			for (p = argv + 2; *p; ++p) {
				if (p[0][0] == '0' || ((p[0][0] != '1' &&
				    p[0][0] != '2') || p[0][1] != '.'))
					break;
				len = strlen(*p);
				if (len - 2 != strspn(*p + 2, "0123456789"))
					break;
				if ((t = malloc(len + 3)) == NULL)
					err(1, NULL);
				t[0] = '-';
				t[1] = 'o';
				memmove(t + 2, *p, len + 1);
				*p = t;
			}
			argv = p - 1;
		}
	}
}

/*
 * The 1 or 2 that is the file number of an argument of -a or -v.
 */
static u_long
filearg(const char *arg)
{
	if (strcmp(arg, "1") == 0)
		return (1);
	if (strcmp(arg, "2") == 0)
		return (2);
	errx(1, "invalid file number: %s", qname(arg));
}

/*
 * The number that is the argument of -1, -2 and -j: 1 or more.
 */
static u_long
fieldnum(const char *arg)
{
	char *end;
	u_long v;

	errno = 0;
	v = strtoul(arg, &end, 10);
	if (arg[0] == '\0' || *end != '\0' || errno != 0 || v < 1 ||
	    strchr(arg, '-') != NULL)
		errx(1, "invalid field number: %s", qname(arg));
	return (v);
}

/*
 * Set the join field (1 based) of a file.  Two options that name another
 * field for the same file are an error.
 */
static void
setjoin(INPUT *F, u_long field)
{
	if (F->jset && F->joinf != field - 1)
		errx(1, "incompatible join fields %lu, %lu", F->joinf,
		    field - 1);
	F->joinf = field - 1;
	F->jset = 1;
}

/*
 * A name in quotes for a message, as GNU join writes it: the quotation
 * marks of Unicode in a UTF-8 locale and apostrophes otherwise.
 */
static const char *
qname(const char *name)
{
	static char *buf;
	const char *lq, *rq;
	size_t len;

	if (strcasecmp(nl_langinfo(CODESET), "UTF-8") == 0) {
		lq = "\xe2\x80\x98";
		rq = "\xe2\x80\x99";
	} else
		lq = rq = "'";
	len = strlen(lq) + strlen(name) + strlen(rq) + 1;
	if ((buf = realloc(buf, len)) == NULL)
		err(1, NULL);
	snprintf(buf, len, "%s%s%s", lq, name, rq);
	return (buf);
}

/*
 * Report a wrong command line the way GNU join does and exit with 1.
 */
static void
badopt(const char *fmt, ...)
{
	va_list ap;

	if (fmt != NULL) {
		fprintf(stderr, "%s: ", getprogname());
		va_start(ap, fmt);
		vfprintf(stderr, fmt, ap);
		va_end(ap);
		fputc('\n', stderr);
	}
	fprintf(stderr, "Try '%s --help' for more information.\n",
	    getprogname());
	exit(1);
}

static void
help(void)
{
	(void)printf("%s %s\n%s\n%s\n",
	    "usage: join [-a fileno | -v fileno ] [-e string] [-1 field]",
	    "[-2 field]",
	    "            [-i] [-j field] [-o list | auto] [-t char] [-z]",
	    "            [--check-order | --nocheck-order] [--header] file1 file2");
	exit(0);
}
