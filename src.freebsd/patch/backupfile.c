/*
 * SPDX-License-Identifier: 0BSD
 *
 * Copyright (C) 2025 by buhflipexplode <buhflipexplode@proton.me>
 *
 * Backup file names, as described in the patch(1) manual: the simple
 * name (FILE with a suffix, ".orig" by default) and the numbered name
 * FILE.~N~ where N is one more than the highest number in use.  The type
 * is chosen by -V or by the VERSION_CONTROL environment variable; the
 * values are t or numbered, nil or existing, never or simple, none (or
 * off), and any unambiguous abbreviation of them.
 */

#include <sys/types.h>

#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backupfile.h"

enum backup_type backup_type = none;
const char	*simple_backup_suffix = ".orig";

static const struct {
	const char	*name;
	enum backup_type type;
} version_names[] = {
	{ "t",		numbered },
	{ "numbered",	numbered },
	{ "nil",	numbered_existing },
	{ "existing",	numbered_existing },
	{ "never",	simple },
	{ "simple",	simple },
	{ "none",	none },
	{ "off",	none },
};

enum backup_type
get_version(const char *version)
{
	enum backup_type found = none;
	size_t i, len, hits = 0;

	if (version == NULL || *version == '\0')
		return numbered_existing;
	len = strlen(version);
	for (i = 0; i < sizeof(version_names) / sizeof(version_names[0]); i++) {
		if (strncmp(version_names[i].name, version, len) != 0)
			continue;
		if (hits != 0 && version_names[i].type != found)
			errx(2, "ambiguous version control type '%s'", version);
		found = version_names[i].type;
		hits++;
	}
	if (hits == 0)
		errx(2, "unknown version control type '%s'", version);
	return found;
}

/*
 * The highest N among the files "BASE.~N~" in directory DIR, or 0 if there
 * is none.
 */
static long
highest_number(const char *dir, const char *base)
{
	DIR *d;
	struct dirent *e;
	size_t blen = strlen(base);
	long best = 0, n;
	char *end;

	if ((d = opendir(dir)) == NULL)
		return 0;
	while ((e = readdir(d)) != NULL) {
		if (strncmp(e->d_name, base, blen) != 0 ||
		    e->d_name[blen] != '.' || e->d_name[blen + 1] != '~')
			continue;
		if (e->d_name[blen + 2] < '0' || e->d_name[blen + 2] > '9')
			continue;
		errno = 0;
		n = strtol(e->d_name + blen + 2, &end, 10);
		if (errno != 0 || end[0] != '~' || end[1] != '\0')
			continue;
		if (n > best)
			best = n;
	}
	closedir(d);
	return best;
}

char *
find_backup_file_name(const char *file)
{
	const char *slash, *base;
	char *dir, *name = NULL;
	long n;

	if (backup_type == numbered || backup_type == numbered_existing) {
		slash = strrchr(file, '/');
		base = slash != NULL ? slash + 1 : file;
		if (slash == NULL)
			dir = strdup(".");
		else if (slash == file)
			dir = strdup("/");
		else
			dir = strndup(file, (size_t)(slash - file));
		if (dir == NULL)
			return NULL;
		n = highest_number(dir, base);
		free(dir);
		if ((n > 0 || backup_type == numbered) && n < LONG_MAX) {
			if (asprintf(&name, "%s.~%ld~", file, n + 1) < 0)
				return NULL;
			return name;
		}
	}
	if (asprintf(&name, "%s%s", file, simple_backup_suffix) < 0)
		return NULL;
	return name;
}
