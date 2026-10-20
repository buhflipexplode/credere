/*-
 * Copyright (c) 2023, Netflix, Inc
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <sys/types.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fts.h>
#include <grp.h>
#include <pwd.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "find.h"

/* translate \X to proper escape, or to itself if no special meaning */
static const char *esc = "\a\bcde\fghijklm\nopq\rs\tu\v";

static inline bool
isoct(char c)
{
	return (c >= '0' && c <= '7');
}

static inline bool
isesc(char c)
{
	return (c >= 'a' && c <= 'v' && esc[c - 'a'] != c);
}

static char *
escape(const char *str, bool *flush, bool *warned)
{
	char c;
	int value;
	char *tmpstr;
	size_t tmplen;
	FILE *fp;

	fp = open_memstream(&tmpstr, &tmplen);

	/*
	 * Copy the str string into a new struct sbuf and return that expanding
	 * the different ANSI escape sequences.
	 */
	*flush = false;
	for (c = *str++; c; c = *str++) {
		if (c != '\\') {
			putc(c, fp);
			continue;
		}
		c = *str++;

		/*
		 * User error \ at end of string
		 */
		if (c == '\0') {
			putc('\\', fp);
			break;
		}

		/*
		 * \c terminates output now and is supposed to flush the output
		 * too...
		 */
		if (c == 'c') {
			*flush = true;
			break;
		}

		/*
		 * Is it octal? If so, decode up to 3 octal characters.
		 */
		if (isoct(c)) {
			value = 0;
			for (int i = 3; i-- > 0 && isoct(c);
			     c = *str++) {
				value <<= 3;
				value += c - '0';
			}
			str--;
			putc((char)value, fp);
			continue;
		}

		/*
		 * It's an ANSI X3.159-1989 escape, use the mini-escape lookup
		 * table to translate.
		 */
		if (isesc(c)) {
			putc(esc[c - 'a'], fp);
			continue;
		}

		/*
		 * Otherwise, it's self inserting. gnu find specifically says
		 * not to rely on this behavior though. gnu find will issue
		 * a warning here, while printf(1) won't.
		 */
		if (!*warned) {
			warn("Unknown character %c after \\.", c);
			*warned = true;
		}
		putc(c, fp);
	}
	fclose(fp);

	return (tmpstr);
}

/* Length of the starting point (command line argument) of entry in its path. */
static size_t
startlen(FTSENT *entry)
{
	while (entry->fts_level > FTS_ROOTLEVEL)
		entry = entry->fts_parent;
	return (entry->fts_pathlen);
}

/*
 * Times have ten decimals: the nine of the nanoseconds and a zero, as in the
 * output of GNU find.
 */
static void
fp_ctime(FILE *fp, struct timespec ts)
{
	struct tm tm;
	char s[64];

	localtime_r(&ts.tv_sec, &tm);
	strftime(s, sizeof(s), "%a %b %e %H:%M:%S", &tm);
	fprintf(fp, "%s.%09ld0 %d", s, ts.tv_nsec, tm.tm_year + 1900);
}

/*
 * Times are displayed in local time.  %T@ is seconds since the epoch (used in
 * the Linux kernel build), %T+ date and time as 2020-01-01+00:00:00.0000000000
 * and %TS the seconds with decimals.
 */
static void
fp_strftime(FILE *fp, struct timespec ts, char mod)
{
	struct tm tm;
	char buffer[128];
	char fmt[3] = "% ";

	if (mod == '@')	{
		fprintf(fp, "%jd.%09ld0", (intmax_t)ts.tv_sec, ts.tv_nsec);
		return;
	}

	localtime_r(&ts.tv_sec, &tm);
	if (mod == 'S') {
		fprintf(fp, "%02d.%09ld0", tm.tm_sec, ts.tv_nsec);
		return;
	}
	if (mod == '+') {
		strftime(buffer, sizeof(buffer), "%Y-%m-%d+%H:%M:%S", &tm);
		fprintf(fp, "%s.%09ld0", buffer, ts.tv_nsec);
		return;
	}
	fmt[1] = mod;
	if (strftime(buffer, sizeof(buffer), fmt, &tm) == 0)
		errx(1, "Format bad or data too long for buffer"); /* Can't really happen ??? */
	fputs(buffer, fp);
}

/*
 * check_format --
 *	Looks at the format of -printf and -fprintf when find reads its
 *	arguments.  A % at the very end is an error, as in GNU find.
 */
void
check_format(const char *fmt)
{
	for (; *fmt != '\0'; fmt++) {
		if (*fmt != '%')
			continue;
		if (fmt[1] == '\0')
			errx(1, "error: %% at end of format string");
		if (fmt[1] == '%')
			fmt++;
	}
}

void
do_printf(PLAN *plan, FTSENT *entry, FILE *fout)
{
	char buf[4096];
	struct stat sb;
	struct stat *sp;
	const char *path, *pend;
	char *all, *fmt, *text;
	ssize_t ret;
	size_t len, textlen;
	int c, width, prec;
	static bool unknown_warned;
	const char *dirstart;
	bool flush, warned, left, zero, number;
	FILE *dest;

	dest = fout;
	warned = (plan->flags & F_HAS_WARNED) != 0;
	all = fmt = escape(plan->pf_fmt, &flush, &warned);
	if (warned)
		plan->flags |= F_HAS_WARNED;
	for (c = *fmt++; c; c = *fmt++) {
		sp = entry->fts_statp;
		if (c != '%') {
			putc(c, fout);
			continue;
		}
		/* the directive as written, for one that is not known */
		dirstart = fmt - 1;
		/* flags, field width and precision */
		left = zero = false;
		width = 0;
		prec = -1;
		for (c = *fmt++; c && strchr("-+ #0", c) != NULL; c = *fmt++) {
			if (c == '-')
				left = true;
			else if (c == '0')
				zero = true;
		}
		for (; isdigit(c); c = *fmt++)
			width = width * 10 + c - '0';
		if (c == '.') {
			prec = 0;
			for (c = *fmt++; isdigit(c); c = *fmt++)
				prec = prec * 10 + c - '0';
		}
		number = strchr("bdDGiknsSUm", c) != NULL;
		if (width > 0 || prec >= 0)
			fout = open_memstream(&text, &textlen);
		/* Style(9) deviation: case order same as gnu find info doc */
		switch (c) {
		case '%':
			putc(c, fout);
			break;
		case 'p': /* Path to file */
			fputs(entry->fts_path, fout);
			break;
		case 'f': /* filename w/o dirs */
			fputs(entry->fts_name, fout);
			break;
		case 'h':
			/*
			 * path, relative to the starting point, of the file, or
			 * '.' if that's empty for some reason.
			 */
			path = entry->fts_path;
			pend = strrchr(path, '/');
			if (pend == NULL)
				putc('.', fout);
			else
				fwrite(path, pend - path, 1, fout);
			break;
		case 'P': /* file with the starting point removed */
			path = entry->fts_path + startlen(entry);
			if (*path == '/')
				path++;
			fputs(path, fout);
			break;
		case 'H': /* starting point */
			fwrite(entry->fts_path, 1, startlen(entry), fout);
			break;
		case 'g': { /* gid human readable */
			struct group *gr = getgrgid(sp->st_gid);
			if (!gr) fprintf(fout, "%u", (unsigned)sp->st_gid);
			else fputs(gr->gr_name, fout);
			break;
		}
		case 'G': /* gid numeric */
			fprintf(fout, "%d", sp->st_gid);
			break;
		case 'u': { /* uid human readable */
			struct passwd *pr = getpwuid(sp->st_uid);
			if (!pr) fprintf(fout, "%u", (unsigned)sp->st_uid);
			else fputs(pr->pw_name, fout);
			break;
		}
		case 'U': /* uid numeric */
			fprintf(fout, "%d", sp->st_uid);
			break;
		case 'm': /* mode in octal */
			fprintf(fout, "%o", sp->st_mode & 07777);
			break;
		case 'M': /* Mode in ls-standard form */
			strmode(sp->st_mode, buf);
			fwrite(buf, 10, 1, fout);
			break;
		case 'k': /* kbytes used by file */
			fprintf(fout, "%jd", (intmax_t)sp->st_blocks / 2);
			break;
		case 'b': /* blocks used by file */
			fprintf(fout, "%jd", (intmax_t)sp->st_blocks);
			break;
		case 's': /* size in bytes of file */
			fprintf(fout, "%ju", (uintmax_t)sp->st_size);
			break;
		case 'S': /* sparseness of file */
			fprintf(fout, "%g",
			    (double)sp->st_blocks * 512 / (double)sp->st_size);
			break;
		case 'd': /* Depth in tree */
			fprintf(fout, "%ld", (long)entry->fts_level);
			break;
		case 'D': /* device number */
			fprintf(fout, "%ju", (uintmax_t)sp->st_dev);
			break;
		case 'F': /* Filesystem type */
			if ((path = f_fstypename(sp->st_dev)) != NULL)
				fputs(path, fout);
			break;
		case 'l': /* object of symbolic link */
			ret = readlink(entry->fts_accpath, buf, sizeof(buf));
			if (ret > 0)
				fwrite(buf, ret, 1, fout);
			break;
		case 'i': /* inode # */
			fprintf(fout, "%ju", (uintmax_t)sp->st_ino);
			break;
		case 'n': /* number of hard links */
			fprintf(fout, "%ju", (uintmax_t)sp->st_nlink);
			break;
		case 'Y': /* -type of file, following 'l' types L loop ? error */
			if (S_ISLNK(sp->st_mode)) {
				if (stat(entry->fts_accpath, &sb) != 0) {
					switch (errno) {
					case ELOOP:
						putc('L', fout);
						break;
					case ENOENT:
						putc('N', fout);
						break;
					default:
						putc('?', fout);
						break;
					}
					break;
				}
				sp = &sb;
			}
			/* FALLTHROUGH */
		case 'y': /* -type of file, incl 'l' */
			switch (sp->st_mode & S_IFMT) {
			case S_IFIFO:
				putc('p', fout);
				break;
			case S_IFCHR:
				putc('c', fout);
				break;
			case S_IFDIR:
				putc('d', fout);
				break;
			case S_IFBLK:
				putc('b', fout);
				break;
			case S_IFREG:
				putc('f', fout);
				break;
			case S_IFLNK:
				putc('l', fout);
				break;
			case S_IFSOCK:
				putc('s', fout);
				break;
			default:
				putc('U', fout);
				break;
			}
			break;
		case 'a': /* access time ctime */
			fp_ctime(fout, sp->st_atim);
			break;
		case 'A': /* access time with next char strftime format */
			fp_strftime(fout, sp->st_atim, *fmt++);
			break;
		case 'B': /* birth time with next char strftime format */
			fmt++;
			break;	/* blank on systems that don't support it */
		case 'c': /* status change time ctime */
			fp_ctime(fout, sp->st_ctim);
			break;
		case 'C': /* status change time with next char strftime format */
			fp_strftime(fout, sp->st_ctim, *fmt++);
			break;
		case 't': /* modification change time ctime */
			fp_ctime(fout, sp->st_mtim);
			break;
		case 'T': /* modification time with next char strftime format */
			fp_strftime(fout, sp->st_mtim, *fmt++);
			break;
		case 'Z': /* empty string for compat SELinux context string */
			break;
		/* Any FeeeBSD-specific modifications here -- none yet */
		default:
			/* as GNU find does: a warning, and the text as it is */
			if (!unknown_warned) {
				warnx("warning: unrecognized format directive "
				    "`%.*s'", (int)(fmt - dirstart), dirstart);
				unknown_warned = true;
			}
			fwrite(dirstart, 1, fmt - dirstart, fout);
			if (c == '\0')
				fmt--;
			width = 0;
			prec = -1;
			break;
		}
		if (fout != dest) {
			/* pad or cut what the directive wrote */
			fclose(fout);
			fout = dest;
			len = textlen;
			if (prec >= 0 && !number && (size_t)prec < len)
				len = prec;
			for (; !left && (size_t)width > len; width--)
				putc(zero && number ? '0' : ' ', fout);
			fwrite(text, 1, len, fout);
			for (; (size_t)width > len; width--)
				putc(' ', fout);
			free(text);
		}
	}
	if (flush)
		fflush(fout);
	free(all);
}
