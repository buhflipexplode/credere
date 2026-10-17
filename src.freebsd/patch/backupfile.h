/*
 * SPDX-License-Identifier: 0BSD
 *
 * Copyright (C) 2025 by buhflipexplode <buhflipexplode@proton.me>
 *
 * Names of backup files.
 */

#ifndef BACKUPFILE_H
#define BACKUPFILE_H

/* The kinds of backup (-V, VERSION_CONTROL). */
enum backup_type {
	none,			/* no backup */
	simple,			/* FILE.orig (or the suffix in use) */
	numbered_existing,	/* numbered if FILE.~N~ exists, else simple */
	numbered		/* always FILE.~N~ */
};

extern enum backup_type backup_type;
extern const char	*simple_backup_suffix;

/* The name for the backup of FILE, in malloc'ed memory; NULL if none. */
char		*find_backup_file_name(const char *file);

/*
 * The backup type for a -V or VERSION_CONTROL value.  A missing or empty
 * value means numbered_existing; an unknown or ambiguous one ends the
 * program.
 */
enum backup_type get_version(const char *version);

#endif /* BACKUPFILE_H */
