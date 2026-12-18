/* common.h -- what the installer window and its helper agree on
 * SPDX-License-Identifier: Apache-2.0
 *
 * Sizes, the rules for the first account's name, and the reserved-name list
 * both sides read. The helper checks everything again; the window uses the
 * same functions so what it accepts the helper accepts.
 */
#ifndef FLINSTALL_COMMON_H
#define FLINSTALL_COMMON_H

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FI_MIB (1024LL * 1024)
#define FI_GIB (1024LL * FI_MIB)
#define FI_ESP_BYTES (512 * FI_MIB)
#define FI_MIN_BOOT_BYTES (200 * FI_MIB)  /* manual: smallest /boot */
#define FI_MIN_ROOT_BYTES (6 * FI_GIB)    /* the system is about 3 GB; leave room */
/* The administrator (root) account on the installed system is a runtime choice (the account step):
 * "same" = root gets the first user's password, "own" = root gets a separate password. Root is never
 * left empty. The live ISO itself has root locked. */

#define FI_PW_MIN 8
#define FI_PW_MAX 128

#define FI_RESERVED_MAX 512
struct fi_reserved {
	int n;
	char name[FI_RESERVED_MAX][36];
};

static inline void fi_reserved_add(struct fi_reserved *r, const char *n)
{
	if (r->n < FI_RESERVED_MAX && n[0] && strlen(n) < sizeof r->name[0])
		strcpy(r->name[r->n++], n);
}

/* names in ROOT/etc/passwd and ROOT/etc/group (first field) and the entries of ROOT/usr;
 * paths are given in full by the caller (root may reach them through links) */
static inline void fi_reserved_file(struct fi_reserved *r, const char *path)
{
	FILE *f = fopen(path, "r");
	char line[512];
	if (!f)
		return;
	while (fgets(line, sizeof line, f)) {
		char *c = strchr(line, ':');
		if (c) {
			*c = 0;
			fi_reserved_add(r, line);
		}
	}
	fclose(f);
}

static inline void fi_reserved_dir(struct fi_reserved *r, const char *path)
{
	DIR *d = opendir(path);
	struct dirent *e;
	if (!d)
		return;
	while ((e = readdir(d)))
		if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
			fi_reserved_add(r, e->d_name);
	closedir(d);
}

/* NULL when NAME is fine, else a sentence for the person. The live user "tester" is not
 * reserved: it is not on the installed system. */
static inline const char *fi_user_error(const char *name, const struct fi_reserved *r, char *buf, size_t cap)
{
	size_t n = strlen(name);
	if (!n)
		return "Pick a name.";
	if (n > 32)
		return "At most 32 characters.";
	if (!(name[0] >= 'a' && name[0] <= 'z') && name[0] != '_')
		return "Start with a lowercase letter.";
	for (size_t i = 0; i < n; i++) {
		char c = name[i];
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
			return "Use only lowercase letters, digits, - and _.";
	}
	if (name[0] == '_' && n == 1)
		return "Pick a longer name.";
	if (r)
		for (int i = 0; i < r->n; i++)
			if (!strcmp(name, r->name[i]) && strcmp(name, "tester")) {
				snprintf(buf, cap, "\"%s\" is already used by the system. Pick another name.", name);
				return buf;
			}
	return NULL;
}

static inline const char *fi_password_error(const char *pw)
{
	size_t n = strlen(pw);
	if (n < FI_PW_MIN)
		return "At least 8 characters.";
	if (n > FI_PW_MAX)
		return "Too long.";
	return NULL;
}

/* What the hardware check refuses (red) or warns about (amber). RAM is MemTotal, which is a bit less than the
 * size on the box: a "1 GB" machine shows about 0.9 GiB, a "2 GB" one about 1.9 GiB. */
#define FI_MIN_DISK_BYTES 8000000000LL            /* "8 GB" (the system is about 3.6 GB): refuse smaller target disks */
#define FI_WARN_DISK_BYTES 16000000000LL          /* amber below "16 GB" */
#define FI_MIN_RAM_KB (700LL * 1024)              /* red below ~1 GB */
#define FI_WARN_RAM_KB (1800LL * 1024)            /* amber below ~2 GB */

/* a keyboard as the window sends it: an xkb layout, or layout:variant ("fr", "fr:azerty", "de:nodeadkeys").
 * Only the characters xkb names use; the helper also checks that the layout exists on the system. */
static inline int fi_keyboard_ok(const char *id)
{
	size_t n = strlen(id), colon = n;
	if (!n || n > 40)
		return 0;
	for (size_t i = 0; i < n; i++) {
		char c = id[i];
		if (c == ':' && colon == n && i > 0 && i < n - 1)
			colon = i;
		else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			return 0;
	}
	return 1;
}

/* NULL when NAME is a good host name (RFC 1123: letters, digits and hyphens, no hyphen at either end, at most
 * 63 characters; one label, no dots), else a sentence for the person. */
static inline const char *fi_hostname_error(const char *name)
{
	size_t n = strlen(name);
	if (!n)
		return "Pick a computer name.";
	if (n > 63)
		return "At most 63 characters.";
	if (name[0] == '-' || name[n - 1] == '-')
		return "Do not start or end with a hyphen.";
	for (size_t i = 0; i < n; i++) {
		char c = name[i];
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
			return "Use only lowercase letters, digits and -.";
	}
	return NULL;
}

/* "anna" -> "anna-freelfs"; underscores become hyphens, the rest is lowercase letters and digits */
static inline void fi_hostname_default(const char *user, char *out, size_t cap)
{
	char b[64];
	size_t n = 0;
	for (const char *c = user; *c && n < 40; c++) {
		if ((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9'))
			b[n++] = *c;
		else if ((*c == '_' || *c == '-') && n && b[n - 1] != '-')
			b[n++] = '-';
	}
	while (n && b[n - 1] == '-')
		n--;
	b[n] = 0;
	if (n)
		snprintf(out, cap, "%s-freelfs", b);
	else
		snprintf(out, cap, "freelfs");
}

static inline int fi_locale_ok(const char *l)
{
	/* aa_BB.UTF-8 or aaa_BB.UTF-8 */
	size_t i = 0;
	while (l[i] >= 'a' && l[i] <= 'z')
		i++;
	if (i < 2 || i > 3 || l[i] != '_')
		return 0;
	i++;
	if (!(l[i] >= 'A' && l[i] <= 'Z') || !(l[i + 1] >= 'A' && l[i + 1] <= 'Z'))
		return 0;
	return !strcmp(l + i + 2, ".UTF-8");
}

/* a zone name as fltime-set accepts it: letters, digits, _ + - . and /, no empty or dotted part */
static inline int fi_zone_ok(const char *z)
{
	size_t n = strlen(z);
	if (!n || n > 48 || z[0] == '/' || z[n - 1] == '/')
		return 0;
	if (!strncmp(z, "posix/", 6) || !strncmp(z, "right/", 6))
		return 0;
	int part = 0;
	for (size_t i = 0; i < n; i++) {
		char c = z[i];
		if (c == '/') {
			if (!part)
				return 0;
			part = 0;
			continue;
		}
		if (!part && c == '.')
			return 0;
		if (!isalnum((unsigned char)c) && c != '_' && c != '+' && c != '-' && c != '.')
			return 0;
		part++;
	}
	return part > 0;
}

#endif
