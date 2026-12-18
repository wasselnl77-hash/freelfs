/* fluserdir.h -- where the user's folders are (Desktop, Documents, Downloads, Music, Pictures, Videos)
 * SPDX-License-Identifier: Apache-2.0
 *
 * Header only, libc only. The answer is, in this order:
 *   1. XDG_<KEY>_DIR in $XDG_CONFIG_HOME/user-dirs.dirs (or ~/.config/user-dirs.dirs), when that folder exists
 *      and is not the home folder itself;
 *   2. ~/<Name> (capitalized, what a new account has) when it exists;
 *   3. ~/<name> (lowercase, what FreeLFS accounts made before A2c have) when only that exists;
 *   4. ~/<Name>, which does not exist yet: the caller creates it (fl_user_dir_make).
 * Nothing is ever renamed or moved, so an older home keeps working.
 * KEY is "DESKTOP", "DOCUMENTS", "DOWNLOAD", "MUSIC", "PICTURES" or "VIDEOS"; NAME the capitalized folder name.
 */
#ifndef FLUSERDIR_H
#define FLUSERDIR_H

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static inline int fl__is_dir(const char *p)
{
	struct stat st;
	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

/* Writes the folder into out; returns 1 when it exists, 0 when it is the default that has to be made
 * (out is set in both cases), -1 when there is no home. */
static inline int fl_user_dir(const char *key, const char *name, char *out, size_t cap)
{
	const char *home = getenv("HOME");
	if (!home || !*home || cap < 2)
		return -1;
	char path[PATH_MAX];
	const char *cfg = getenv("XDG_CONFIG_HOME");
	if (cfg && *cfg)
		snprintf(path, sizeof path, "%s/user-dirs.dirs", cfg);
	else
		snprintf(path, sizeof path, "%s/.config/user-dirs.dirs", home);
	FILE *fp = fopen(path, "r");
	if (fp) {
		char want[64], line[PATH_MAX + 64];
		snprintf(want, sizeof want, "XDG_%s_DIR", key);
		size_t kl = strlen(want);
		while (fgets(line, sizeof line, fp)) {
			char *s = line;
			while (*s == ' ' || *s == '\t')
				s++;
			if (strncmp(s, want, kl) || s[kl] != '=')
				continue;
			s += kl + 1;
			if (*s == '"')
				s++;
			s[strcspn(s, "\"\r\n")] = 0;
			char val[PATH_MAX];
			if (!strncmp(s, "$HOME", 5))
				snprintf(val, sizeof val, "%s%s", home, s + 5);
			else
				snprintf(val, sizeof val, "%s", s);
			if (val[0] == '/' && strcmp(val, home) && fl__is_dir(val)) {
				fclose(fp);
				snprintf(out, cap, "%s", val);
				return 1;
			}
		}
		fclose(fp);
	}
	snprintf(out, cap, "%s/%s", home, name);
	if (fl__is_dir(out))
		return 1;
	char low[PATH_MAX];
	snprintf(low, sizeof low, "%s/%s", home, name);
	for (char *c = low + strlen(home) + 1; *c; c++)
		*c = (char)tolower((unsigned char)*c);
	if (fl__is_dir(low)) {
		snprintf(out, cap, "%s", low);
		return 1;
	}
	return 0;
}

/* The same, and the folder is made when it is not there (mkdir -p). 0 on success. */
static inline int fl_user_dir_make(const char *key, const char *name, char *out, size_t cap)
{
	int r = fl_user_dir(key, name, out, cap);
	if (r < 0)
		return -1;
	if (r == 0) {
		char tmp[PATH_MAX];
		snprintf(tmp, sizeof tmp, "%s", out);
		for (char *p = tmp + 1; *p; p++)
			if (*p == '/') {
				*p = 0;
				if (mkdir(tmp, 0755) != 0 && !fl__is_dir(tmp))
					return -1;
				*p = '/';
			}
		if (mkdir(tmp, 0755) != 0 && !fl__is_dir(tmp))
			return -1;
	}
	return 0;
}

#endif
