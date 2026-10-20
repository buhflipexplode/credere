/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1990, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * John B. Roll Jr.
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
 *
 * $xMach: xargs.c,v 1.6 2002/02/23 05:27:47 tim Exp $
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <limits.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <langinfo.h>
#include <locale.h>
#include <paths.h>
#include <regex.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "credere-version.h"
#include "pathnames.h"

static void	parse_input(FILE *, int, char *[]);
static void	prerun(int, char *[]);
static int	prompt(void);
static char	**slot_environ(int);
static void	run(char **);
static void	usage(void);
static void	usage_help(FILE *, int);
static void	badopt(const char *, ...);
static long	optnum(const char *, const char *, long);
static const char *qname(const char *);
static void	show_limits(long, long, long, long);
bool		strnsubst(char **, const char *, const char *, size_t);
static pid_t	xwait(int block, int *status);
static void	xexit(const char *, const int);
static void	waitchildren(const char *, int);
static void	pids_init(void);
static int	pids_empty(void);
static int	pids_full(void);
static void	pids_add(pid_t pid);
static int	pids_remove(pid_t pid);
static int	findslot(pid_t pid);
static int	findfreeslot(void);
static void	clearslot(int slot);

static char echo[] = _PATH_ECHO;
static char **av, **bxp, **ep, **endxp, **xp;
static char *argp, *bbp, *ebp, *inpline, *p, *replstr;
static const char *eofstr;
static long eoflen;
static int count, insingle, indouble, oflag, pflag, tflag, Rflag, rval, zflag, aflag;
static int rflag, ran, zdelim;
static int Lopt, lastblank, sawtok, cont;	/* -L: a logical line */
static int showlimits;
static const char *slotvar;
static size_t cmdmax;
static int cnt, Iflag, jfound, Lflag, Sflag, wasquoted, xflag;
static long unsigned int curprocs, maxprocs;
static pid_t *childpids;

static volatile int childerr;

extern char **environ;

#define	VERSION_OPT	(CHAR_MAX + 1)
#define	HELP_OPT	(CHAR_MAX + 2)
#define	SHOWLIMITS_OPT	(CHAR_MAX + 3)
#define	SLOTVAR_OPT	(CHAR_MAX + 4)
#define	DEFAULT_CMDLINE	(128 * 1024)

static const char *optstr = "+0a:d:E:e::I:i::J:L:l::n:oP:pR:S:s:rtx";

static const struct option long_options[] =
{
	{"arg-file",		required_argument,	NULL,	'a'},
	{"delimiter",		required_argument,	NULL,	'd'},
	{"eof",			optional_argument,	NULL,	'e'},
	{"replace",		optional_argument,	NULL,	'i'},
	{"max-lines",		optional_argument,	NULL,	'l'},
	{"open-tty",		no_argument,		NULL,	'o'},
	{"exit",		no_argument,		NULL,	'x'},
	{"interactive",		no_argument,		NULL,	'p'},
	{"max-args",		required_argument,	NULL,	'n'},
	{"max-chars",		required_argument,	NULL,	's'},
	{"max-procs",		required_argument,	NULL,	'P'},
	{"no-run-if-empty",	no_argument,		NULL,	'r'},
	{"null",		no_argument,		NULL,	'0'},
	{"verbose",		no_argument,		NULL,	't'},
	{"version",		no_argument,		NULL,	VERSION_OPT},
	{"help",		no_argument,		NULL,	HELP_OPT},
	{"show-limits",		no_argument,		NULL,	SHOWLIMITS_OPT},
	{"process-slot-var",	required_argument,	NULL,	SLOTVAR_OPT},

	{NULL,			no_argument,		NULL,	0},
};

int
main(int argc, char *argv[])
{
	long arg_max, envsize, posix_max, usable;
	int ch, Jflag, nargs, nflag, nline;
	size_t linelen;
	struct rlimit rl;
	const char *errstr;
	FILE *inpfile = stdin;

	inpline = replstr = NULL;
	ep = environ;
	eofstr = "";
	eoflen = 0;
	Jflag = nflag = 0;

	(void)setlocale(LC_ALL, "");

	/*
	 * POSIX.2 limits the exec line length to ARG_MAX - 2K.  Running that
	 * caused some E2BIG errors, so it was changed to ARG_MAX - 4K.  Given
	 * that the smallest argument is 2 bytes in length, this means that
	 * the number of arguments is limited to:
	 *
	 *	 (ARG_MAX - 4K - LENGTH(utility + arguments)) / 2.
	 *
	 * We arbitrarily limit the number of arguments to 5000.  This is
	 * allowed by POSIX.2 as long as the resulting minimum exec line is
	 * at least LINE_MAX.  Realloc'ing as necessary is possible, but
	 * probably not worthwhile.
	 */
	nargs = 5000;
	if ((arg_max = sysconf(_SC_ARG_MAX)) == -1)
		errx(1, "sysconf(_SC_ARG_MAX) failed");
	/*
	 * The limits as GNU xargs counts them: the room for the arguments
	 * is ARG_MAX less 2 KiB less the bytes of the environment, which
	 * the command that xargs runs gets too, so they are taken once
	 * more for the command line that can be used.
	 */
	envsize = 0;
	while (*ep != NULL) {
		/* 1 byte for each '\0' */
		envsize += strlen(*ep++) + 1;
	}
	posix_max = arg_max - 2048 - envsize;
	usable = posix_max - envsize;
	if (usable <= 0)
		errx(1, "environment is too large for exec");
	/*
	 * The command line that xargs builds is at most 128 KiB, unless -s
	 * asks for more, as in GNU xargs.
	 */
	nline = usable > DEFAULT_CMDLINE ? DEFAULT_CMDLINE : (int)usable;
	maxprocs = 1;
	while ((ch = getopt_long(argc, argv, optstr, long_options, NULL)) != -1)
		switch (ch) {
		case 'a':
			/* open with cloexec to not leak it to utility children */
			inpfile = fopen(optarg, "rbe");
			if (!inpfile)
				err(1, "Cannot open input file %s", qname(optarg));
			aflag = 1;
			break;
		case 'd':
			/* one character, or \n, \t, \r, \0 or \\ */
			zflag = 1;
			if (optarg[0] != '\\' && optarg[0] != '\0' &&
			    optarg[1] == '\0')
				zdelim = optarg[0];
			else if (strcmp(optarg, "\\n") == 0)
				zdelim = '\n';
			else if (strcmp(optarg, "\\t") == 0)
				zdelim = '\t';
			else if (strcmp(optarg, "\\r") == 0)
				zdelim = '\r';
			else if (strcmp(optarg, "\\0") == 0)
				zdelim = '\0';
			else if (strcmp(optarg, "\\\\") == 0)
				zdelim = '\\';
			else
				errx(1, "Invalid input delimiter specification "
				    "%s: the delimiter must be either a single "
				    "character or an escape sequence starting "
				    "with \\.", optarg);
			break;
		case 'E':
		case 'e':
			/* -e without an argument turns the end of file string off */
			eofstr = optarg != NULL ? optarg : "";
			eoflen = strlen(eofstr);
			break;
		case 'i':
			ch = 'I';
			optarg = optarg != NULL ? optarg : "{}";
			/* FALLTHROUGH */
		case 'I':
			if (Lopt) {
				warnx("warning: options --max-lines and "
				    "--replace/-I/-i are mutually exclusive, "
				    "ignoring previous --max-lines value");
				Lopt = 0;
			}
			Jflag = 0;
			Iflag = 1;
			Lflag = 1;
			replstr = optarg;
			break;
		case 'J':
			Iflag = 0;
			Jflag = 1;
			replstr = optarg;
			break;
		case 'l':
			ch = 'L';
			optarg = optarg != NULL ? optarg : "1";
			/* FALLTHROUGH */
		case 'L':
			if (Iflag) {
				warnx("warning: options --replace and -L are "
				    "mutually exclusive, ignoring previous "
				    "--replace value");
				Iflag = 0;
				replstr = NULL;
			}
			if (nflag) {
				warnx("warning: options --max-args and -L are "
				    "mutually exclusive, ignoring previous "
				    "--max-args value");
				nflag = 0;
				nargs = 5000;
			}
			Lflag = (int)optnum(optarg, "-L", 1);
			Lopt = 1;
			break;
		case 'n':
			if (Lopt) {
				warnx("warning: options --max-lines and "
				    "--max-args/-n are mutually exclusive, "
				    "ignoring previous --max-lines value");
				Lopt = 0;
				Lflag = 0;
			}
			nflag = 1;
			nargs = (int)optnum(optarg, "-n", 1);
			if (nargs > arg_max)
				nargs = (int)arg_max;
			break;
		case 'o':
			oflag = 1;
			break;
		case 'P':
			maxprocs = (long unsigned int)optnum(optarg, "-P", 0);
			if (getrlimit(RLIMIT_NPROC, &rl) != 0)
				errx(1, "getrlimit failed");
			if (maxprocs == 0 || maxprocs > rl.rlim_cur)
				maxprocs = rl.rlim_cur;
			break;
		case 'p':
			pflag = 1;
			break;
		case 'R':
			Rflag = (int)strtonum(optarg, INT_MIN, INT_MAX, &errstr);
			if (errstr)
				badopt("invalid number \"%s\" for -R option",
				    optarg);
			if (!Rflag)
				badopt("value %s for -R option should be "
				    "non-zero", optarg);
			break;
		case 'r':
			rflag = 1;
			break;
		case 'S':
			Sflag = (int)strtonum(optarg, 0, INT_MAX, &errstr);
			if (errstr)
				badopt("invalid number \"%s\" for -S option",
				    optarg);
			break;
		case 's':
			nline = (int)optnum(optarg, "-s", 1);
			break;
		case SHOWLIMITS_OPT:
			showlimits = 1;
			break;
		case SLOTVAR_OPT:
			if (strchr(optarg, '=') != NULL)
				errx(1, "option --process-slot-var may not be "
				    "set to a value which includes `='");
			if (optarg[0] == '\0' || unsetenv(optarg) != 0)
				errx(1, "failed to unset environment variable "
				    "%s: %s", optarg, strerror(EINVAL));
			slotvar = optarg;
			break;
		case HELP_OPT:
			usage_help(stdout, 0);
			break;
		case 't':
			tflag = 1;
			break;
		case 'x':
			xflag = 1;
			break;
		case '0':
			zflag = 1;
			break;
		case VERSION_OPT:
			credere_version();
			exit(0);
		case '?':
		default:
			badopt(NULL);
	}
	argc -= optind;
	argv += optind;

	if (nline > usable) {
		warnx("value %d for -s option should be <= %ld", nline,
		    usable);
		nline = (int)usable;
	}
	if (showlimits)
		show_limits(envsize, posix_max, usable, nline);

	if (!Iflag && Rflag)
		usage();
	if (!Iflag && Sflag)
		usage();
	if (Iflag && !Rflag)
		Rflag = 5;
	if (Iflag || Lflag)
		xflag = 1;
	if (replstr != NULL && *replstr == '\0')
		errx(1, "replstr may not be empty");

	pids_init();

	/*
	 * Allocate pointers for the utility name, the utility arguments,
	 * the maximum arguments to be read from stdin and the trailing
	 * NULL.
	 */
	linelen = 1 + argc + (size_t)nargs + 1;
	if ((av = bxp = malloc(linelen * sizeof(char *))) == NULL)
		errx(1, "malloc failed");

	/*
	 * Use the user's name for the utility as argv[0], just like the
	 * shell.  Echo is the default.  Set up pointers for the user's
	 * arguments.
	 */
	if (*argv == NULL)
		cnt = strlen(*bxp++ = echo);
	else {
		do {
			if (Jflag && strcmp(*argv, replstr) == 0) {
				char **avj;
				jfound = 1;
				argv++;
				for (avj = argv; *avj; avj++)
					cnt += strlen(*avj) + 1;
				break;
			}
			cnt += strlen(*bxp++ = *argv) + 1;
		} while (*++argv != NULL);
	}

	/*
	 * Set up begin/end/traversing pointers into the array.  The -n
	 * count doesn't include the trailing NULL pointer, so the malloc
	 * added in an extra slot.
	 */
	endxp = (xp = bxp) + nargs;

	/*
	 * Allocate buffer space for the arguments read from stdin and the
	 * trailing NULL.  Buffer space is defined as the default or specified
	 * space, minus the length of the utility name and arguments.  Set up
	 * begin/end/traversing pointers into the array.  The -s count does
	 * include the trailing NULL, so the malloc didn't add in an extra
	 * slot.
	 */
	/* the command line size (-s), with the default for -I's limit */
	cmdmax = (size_t)nline;
	nline -= cnt;
	if (nline <= 0)
		errx(1, "cannot fit single argument within argument list size "
		    "limit");

	if ((bbp = malloc((size_t)(nline + 1))) == NULL)
		errx(1, "malloc failed");
	ebp = (argp = p = bbp) + nline - 1;
	for (;;)
		parse_input(inpfile, argc, argv);
}

static void
parse_input(FILE *inp, int argc, char *argv[])
{
	int ch, foundeof;
	char **avj;

	foundeof = 0;

	ch = getc(inp);
	if (zflag && ch == zdelim)
		ch = '\0';
	switch (ch) {
	case EOF:
		/* No arguments since last exec. */
		if (p == bbp) {
			/* as GNU xargs, run the utility once without input */
			if (!ran && !rflag && !Iflag)
				prerun(argc, av);
			waitchildren(*av, 1);
			exit(rval);
		}
		goto arg1;
	case ' ':
	case '\t':
		/* Quotes escape tabs and spaces. */
		if (insingle || indouble || zflag)
			goto addch;
		/* With -I a line is one argument, and the blanks stay. */
		if (Iflag && (p != argp || wasquoted))
			goto addch;
		lastblank = 1;
		goto arg2;
	case '\0':
		if (zflag) {
			/*
			 * Increment 'count', so that nulls will be treated
			 * as end-of-line, as well as end-of-argument.  This
			 * is needed so -0 works properly with -I and -L.
			 */
			count++;
			goto arg2;
		}
		goto addch;
	case '\n':
		if (zflag)
			goto addch;
		/*
		 * Indicate end-of-line (used by -L).  An empty line is none,
		 * and a line that ends with a blank goes on in the next
		 * line.
		 */
		if (sawtok) {
			cont = Lopt && lastblank;
			if (!cont)
				count++;
		}
		sawtok = lastblank = 0;

		/* Quotes do not escape newlines. */
arg1:		if (insingle || indouble) {
			warnx("unmatched %s quote; by default quotes are "
			    "special to xargs unless you use the -0 option",
			    insingle ? "single" : "double");
			xexit(*av, 1);
		}
arg2:
		foundeof = eoflen != 0 && p - argp == eoflen &&
		    strncmp(argp, eofstr, eoflen) == 0;

		/* Do not make empty args unless they are quoted */
		if ((argp != p || wasquoted) && !foundeof) {
			*p++ = '\0';
			*xp++ = argp;
			if (Iflag) {
				size_t curlen;

				if (inpline == NULL)
					curlen = 0;
				else {
					/*
					 * If this string is not zero
					 * length, append a space for
					 * separation before the next
					 * argument.
					 */
					if ((curlen = strlen(inpline)))
						strcat(inpline, " ");
				}
				curlen++;
				/*
				 * Allocate enough to hold what we will
				 * be holding in a second, and to append
				 * a space next time through, if we have
				 * to.
				 */
				inpline = realloc(inpline, curlen + 2 +
				    strlen(argp));
				if (inpline == NULL) {
					warnx("realloc failed");
					xexit(*av, 1);
				}
				if (curlen == 1)
					strcpy(inpline, argp);
				else
					strcat(inpline, argp);
			}
		}

		/*
		 * If max'd out on args or buffer, or reached EOF,
		 * run the command.  If xflag and max'd out on buffer
		 * but not on args, object.  Having reached the limit
		 * of input lines, as specified by -L is the same as
		 * maxing out on arguments.
		 */
		if (xp == endxp || p > ebp || ch == EOF ||
		    (Lflag > 0 && Lflag <= count && xflag) || foundeof) {
			if (xflag && xp != endxp && p > ebp) {
				warnx("argument list too long");
				xexit(*av, 1);
			}
			if (jfound) {
				for (avj = argv; *avj; avj++)
					*xp++ = *avj;
			}
			/* with -I a line without an argument is no command */
			if (!(Iflag && xp == bxp))
				prerun(argc, av);
			if (ch == EOF || foundeof) {
				waitchildren(*av, 1);
				exit(rval);
			}
			p = bbp;
			xp = bxp;
			count = 0;
		}
		argp = p;
		wasquoted = 0;
		break;
	case '\'':
		if (indouble || zflag)
			goto addch;
		insingle = !insingle;
		wasquoted = 1;
		sawtok = 1;
		lastblank = 0;
		break;
	case '"':
		if (insingle || zflag)
			goto addch;
		indouble = !indouble;
		wasquoted = 1;
		sawtok = 1;
		lastblank = 0;
		break;
	case '\\':
		if (zflag)
			goto addch;
		/*
		 * Backslash escapes anything, is escaped by quotes.  At the
		 * end of the input it is dropped (the next read ends the
		 * input).
		 */
		if (!insingle && !indouble && (ch = getc(inp)) == EOF)
			break;
		/* FALLTHROUGH */
	default:
addch:		sawtok = 1;
		lastblank = 0;
		if (p < ebp) {
			*p++ = ch;
			break;
		}

		/* If only one argument, not enough buffer space. */
		if (bxp == xp) {
			warnx("argument line too long");
			xexit(*av, 1);
		}
		/* Didn't hit argument limit, so if xflag object. */
		if (xflag) {
			warnx("argument list too long");
			xexit(*av, 1);
		}

		if (jfound) {
			for (avj = argv; *avj; avj++)
				*xp++ = *avj;
		}
		prerun(argc, av);
		xp = bxp;
		cnt = ebp - argp;
		memcpy(bbp, argp, (size_t)cnt);
		p = (argp = bbp) + cnt;
		*p++ = ch;
		break;
	}
}

/*
 * Do things necessary before run()'ing, such as -I substitution,
 * and then call run().
 */
static void
prerun(int argc, char *argv[])
{
	char **tmp, **tmp2, **avj;
	int repls;

	repls = Rflag;

	if (argc == 0 || repls == 0) {
		*xp = NULL;
		run(argv);
		return;
	}

	avj = argv;

	/*
	 * Allocate memory to hold the argument list, and
	 * a NULL at the tail.
	 */
	tmp = malloc((argc + 1) * sizeof(char *));
	if (tmp == NULL) {
		warnx("malloc failed");
		xexit(*argv, 1);
	}
	tmp2 = tmp;

	/*
	 * Save the first argument and iterate over it, we
	 * cannot do strnsubst() to it.
	 */
	if ((*tmp++ = strdup(*avj++)) == NULL) {
		warnx("strdup failed");
		xexit(*argv, 1);
	}

	/*
	 * For each argument to utility, if we have not used up
	 * the number of replacements we are allowed to do, and
	 * if the argument contains at least one occurrence of
	 * replstr, call strnsubst(), else just save the string.
	 * Iterations over elements of avj and tmp are done
	 * where appropriate.
	 */
	while (--argc) {
		*tmp = *avj++;
		if (repls && strstr(*tmp, replstr) != NULL) {
			if (strnsubst(tmp++, replstr, inpline,
			    Sflag != 0 ? (size_t)Sflag : cmdmax)) {
				warnx("command too long");
				xexit(*argv, 1);
			}
			if (repls > 0)
				repls--;
		} else {
			if ((*tmp = strdup(*tmp)) == NULL) {
				warnx("strdup failed");
				xexit(*argv, 1);
			}
			tmp++;
		}
	}

	/*
	 * Run it.
	 */
	*tmp = NULL;
	run(tmp2);

	/*
	 * Walk from the tail to the head, free along the way.
	 */
	for (; tmp2 != tmp; tmp--)
		free(*tmp);
	/*
	 * Now free the list itself.
	 */
	free(tmp2);

	/*
	 * Free the input line buffer, if we have one.
	 */
	if (inpline != NULL) {
		free(inpline);
		inpline = NULL;
	}
}

static void
run(char **argv)
{
	pid_t pid;
	int fd;
	char **avec, **envp;

	ran = 1;
	/*
	 * If the user wants to be notified of each command before it is
	 * executed, notify them.  If they want the notification to be
	 * followed by a prompt, then prompt them.
	 */
	if (tflag || pflag) {
		(void)fprintf(stderr, "%s", *argv);
		for (avec = argv + 1; *avec != NULL; ++avec)
			(void)fprintf(stderr, " %s", *avec);
		/*
		 * If the user has asked to be prompted, do so.
		 */
		if (pflag) {
			/*
			 * If they asked not to exec, return without execution
			 * but if they asked to, go to the execution.  A tty
			 * that cannot be opened ends xargs, as in GNU xargs.
			 */
			if (prompt())
				goto exec;
			return;
		}
		(void)fprintf(stderr, "\n");
		(void)fflush(stderr);
	}
exec:
	childerr = 0;
	envp = NULL;
	if (slotvar != NULL) {
		/* the number of the slot that pids_add() is going to take */
		envp = slot_environ(findfreeslot());
	}
	switch (pid = vfork()) {
	case -1:
		warn("vfork");
		xexit(*argv, 1);
		break;
	case 0:
		if (oflag) {
			if ((fd = open(_PATH_TTY, O_RDONLY)) == -1) {
				/*
				 * As GNU xargs ends the command, with a
				 * signal: xargs reports it and ends with
				 * status 125.
				 */
				dprintf(STDERR_FILENO, "%s: '%s': %s\n",
				    getprogname(), _PATH_TTY,
				    strerror(errno));
				signal(SIGABRT, SIG_DFL);
				abort();
			}
		} else if (aflag) {
			/* don't redirect anything by default for -a */
			fd = -1;
		} else {
			fd = open(_PATH_DEVNULL, O_RDONLY);
		}
		if (fd > STDIN_FILENO) {
			if (dup2(fd, STDIN_FILENO) != 0)
				err(1, "can't dup2 to stdin");
			close(fd);
		}
		if (envp != NULL)
			execvpe(argv[0], argv, envp);
		else
			execvp(argv[0], argv);
		childerr = errno;
		_exit(1);
	}
	free(envp);
	pids_add(pid);
	waitchildren(*argv, 0);
}

/*
 * Wait for a tracked child to exit and return its pid and exit status.
 *
 * Ignores (discards) all untracked child processes.
 * Returns -1 and sets errno to ECHILD if no tracked children exist.
 * If block is set, waits indefinitely for a child process to exit.
 * If block is not set and no children have exited, returns 0 immediately.
 */
static pid_t
xwait(int block, int *status) {
	pid_t pid;

	if (pids_empty()) {
		errno = ECHILD;
		return (-1);
	}

	while ((pid = waitpid(-1, status, block ? 0 : WNOHANG)) > 0)
		if (pids_remove(pid))
			break;

	return (pid);
}

static void
xexit(const char *name, const int exit_code) {
	waitchildren(name, 1);
	exit(exit_code);
}

static void
waitchildren(const char *name, int waitall)
{
	pid_t pid;
	int status;
	int cause_exit = 0;

	while ((pid = xwait(waitall || pids_full(), &status)) > 0) {
		/*
		 * If we couldn't invoke the utility or if utility exited
		 * because of a signal or with a value of 255, warn (per
		 * POSIX), and then wait until all other children have
		 * exited before exiting 1-125. POSIX requires us to stop
		 * reading if child exits because of a signal or with 255,
		 * but it does not require us to exit immediately; waiting
		 * is preferable to orphaning.
		 */
		if (childerr != 0 && cause_exit == 0) {
			errno = childerr;
			waitall = 1;
			cause_exit = errno == ENOENT ? 127 : 126;
			warn("%s", name);
		} else if (WIFSIGNALED(status)) {
			waitall = 1;
			cause_exit = 125;
			warnx("%s: terminated by signal %d",
			    name, WTERMSIG(status));
		} else if (WEXITSTATUS(status) == 255) {
			waitall = 1;
			cause_exit = 124;
			warnx("%s: exited with status 255; aborting", name);
		} else if (WEXITSTATUS(status))
 			rval = 123;
	}

 	if (cause_exit)
		exit(cause_exit);
	if (pid == -1 && errno != ECHILD)
		err(1, "waitpid");
}

#define	NOPID	(0)

static void
pids_init(void)
{
	long unsigned int i;

	if ((childpids = malloc(maxprocs * sizeof(*childpids))) == NULL)
		errx(1, "malloc failed");

	for (i = 0; i < maxprocs; i++)
		clearslot(i);
}

static int
pids_empty(void)
{

	return (curprocs == 0);
}

static int
pids_full(void)
{

	return (curprocs >= maxprocs);
}

static void
pids_add(pid_t pid)
{
	int slot;

	slot = findfreeslot();
	childpids[slot] = pid;
	curprocs++;
}

static int
pids_remove(pid_t pid)
{
	int slot;

	if ((slot = findslot(pid)) < 0)
		return (0);

	clearslot(slot);
	curprocs--;
	return (1);
}

static int
findfreeslot(void)
{
	int slot;

	if ((slot = findslot(NOPID)) < 0)
		errx(1, "internal error: no free pid slot");
	return (slot);
}

static int
findslot(pid_t pid)
{
	long unsigned int slot;

	for (slot = 0; slot < maxprocs; slot++)
		if (childpids[slot] == pid)
			return (slot);
	return (-1);
}

static void
clearslot(int slot)
{

	childpids[slot] = NOPID;
}

/*
 * Prompt the user about running a command.
 */
/*
 * The environment for a command that --process-slot-var gives the number
 * of its slot, in the variable that the option names.
 */
static char **
slot_environ(int slot)
{
	char **envp, **e;
	size_t n, len;

	for (n = 0; environ[n] != NULL; n++)
		;
	if ((envp = calloc(n + 2, sizeof(*envp))) == NULL)
		errx(1, "malloc failed");
	len = strlen(slotvar);
	for (n = 0, e = environ; *e != NULL; e++)
		if (strncmp(*e, slotvar, len) != 0 || (*e)[len] != '=')
			envp[n++] = *e;
	/* the string stays with the process: leaked on purpose, it is small */
	if (asprintf(&envp[n], "%s=%d", slotvar, slot) < 0)
		errx(1, "malloc failed");
	return (envp);
}

static int
prompt(void)
{
	regex_t cre;
	size_t rsize = 0;
	int match;
	char *response = NULL;
	FILE *ttyfp;

	if ((ttyfp = fopen(_PATH_TTY, "r")) == NULL)
		err(1, "failed to open /dev/tty for reading");
	(void)fprintf(stderr, "?...");
	(void)fflush(stderr);
	if (getline(&response, &rsize, ttyfp) < 0)
		errx(1, "Failed to read from stdin");
	if (regcomp(&cre, nl_langinfo(YESEXPR), REG_EXTENDED) != 0) {
		(void)fclose(ttyfp);
		return (0);
	}
	match = regexec(&cre, response, 0, NULL, 0);
	free(response);
	(void)fclose(ttyfp);
	regfree(&cre);
	return (match == 0);
}

/*
 * Prints the usage, on standard output for --help and on standard error
 * otherwise, and exits with status.
 */
static void
usage_help(FILE *fp, int status)
{

	fprintf(fp,
"usage: xargs [-0opt] [-E eofstr] [-I replstr [-R replacements] [-S replsize]]\n"
"             [-J replstr] [-L number] [-n number [-x]] [-P maxprocs]\n"
"             [-s size] [--process-slot-var name] [--show-limits]\n"
"             [utility [argument ...]]\n");
	exit(status);
}

/*
 * Reports a wrong option the way GNU xargs does: the message, if there is
 * one, and a pointer to --help.  Status 1.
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
usage(void)
{

	badopt(NULL);
}

/*
 * The number that the option opt has as argument, at least min.
 */
static long
optnum(const char *arg, const char *opt, long min)
{
	char *end;
	long v;

	errno = 0;
	v = strtol(arg, &end, 10);
	if (arg[0] == '\0' || *end != '\0' || errno == ERANGE)
		badopt("invalid number \"%s\" for %s option", arg, opt);
	if (v < min)
		badopt("value %s for %s option should be >= %ld", arg, opt,
		    min);
	return (v);
}

/*
 * A name in quotes for a message, as GNU xargs writes it: the quotation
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
		errx(1, "malloc failed");
	snprintf(buf, len, "%s%s%s", lq, name, rq);
	return (buf);
}

/*
 * --show-limits: what GNU xargs prints to standard error before it
 * starts.
 */
static void
show_limits(long envsize, long posix_max, long usable, long bufsize)
{

	fprintf(stderr, "Your environment variables take up %ld bytes\n"
	    "POSIX upper limit on argument length (this system): %ld\n"
	    "POSIX smallest allowable upper limit on argument length "
	    "(all systems): 4096\n"
	    "Maximum length of command we could actually use: %ld\n"
	    "Size of command buffer we are actually using: %ld\n"
	    "Maximum parallelism (--max-procs must be no greater): %d\n",
	    envsize, posix_max, usable, bufsize, INT_MAX);
}
