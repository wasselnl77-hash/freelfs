/* flhw-set -- the privileged half of the Hardware app (flhw): its advanced options.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Installed setuid root and runnable only by the group seat (mode 4750), like fltime-set. Two commands only read and
 * need no password; the others change how the computer starts and ask for the person's password every time (flauth,
 * class hardware, one-shot):
 *
 *   flhw-set show                 the current advanced settings, one per line: "installed 0|1", "extra OPTIONS",
 *                                 "block MODULE", "options MODULE OPTIONS"
 *   flhw-set firmware             the firmware files the kernel asked for and did not find, from the kernel log:
 *                                 "fw DEVICE FILE" (only those lines: the rest of the log stays private)
 *   flhw-set extra OPTIONS        more kernel options for the next starts: the line "extra" of /boot/flboot/flboot.conf
 *                                 ("" removes it). flboot then also offers the newest kernel without them, so a wrong
 *                                 option cannot lock anybody out.
 *   flhw-set block MODULE on|off  keep a driver from loading (/etc/modprobe.d/flhw.conf: blacklist + install /bin/false)
 *   flhw-set options MODULE OPTS  options for a driver (the same file; "" removes them)
 *   flhw-set reset                undo all of it
 *
 * Changes are refused on the live system (nothing would be kept) and for anything that is not plainly a kernel option or
 * a driver name: no init=/rdinit= (a root shell at boot), no root=/ro/rw/rootflags (the installer's own), no live
 * options; no blocking of the drivers the computer needs to start (disk, file system, keyboard). The environment is
 * thrown away and all paths are fixed at build time (the tests build a copy with FLHW_TEST and other paths).
 * Exit status: 0 done, 2 usage, 3 refused argument, 4 not on the live system, 5 the driver is built into the kernel,
 * 1 failed (or the password was wrong), 77 the password is needed and flauth is not available.
 */
#include "flauth-check.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#ifndef ETCDIR
#define ETCDIR "/etc"
#endif
#ifndef ESPDIR
#define ESPDIR "/boot"
#endif
#ifndef MODDIR
#define MODDIR "/lib/modules"
#endif
#ifndef KMSG
#define KMSG "/dev/kmsg"
#endif
#ifndef LIVEMARK
#define LIVEMARK "/run/live"
#endif

#define FLBOOT_CONF ESPDIR "/flboot/flboot.conf"
#define MODPROBE_CONF ETCDIR "/modprobe.d/flhw.conf"
#define MAXLINES 64

static const char *test_release; /* FLHW_TEST builds: the kernel release to look up instead of the running one */

static int fail(int code, const char *why)
{
	fprintf(stderr, "flhw-set: %s\n", why);
	return code;
}

/* ---- checks ------------------------------------------------------------------------------------------------- */

static int chars_ok(const char *s, const char *extra)
{
	for (; *s; s++)
		if (!isalnum((unsigned char)*s) && !strchr(extra, *s))
			return 0;
	return 1;
}

/* a kernel option FreeLFS lets the Hardware app add; 0 with a reason */
static int kopt_ok(const char *t, const char **why)
{
	static const char *const refused[] = {
		"root", "init", "rdinit", "ro", "rw", "rootflags", "rootfstype", "rootwait", "rootdelay", "initrd",
		"single", "emergency", "rescue", "s", "S", "1", "2", "3", "4", "5", "6", "nfsroot", "ip",
	};
	size_t n = strlen(t);
	if (!n || n > 128 || !chars_ok(t, "_.,:=/+-@")) {
		*why = "a kernel option has letters, digits and _ . , : = / + - @ only";
		return 0;
	}
	size_t k = strcspn(t, "=");
	for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++)
		if (strlen(refused[i]) == k && !strncmp(t, refused[i], k)) {
			*why = "that option is set by the installer or would open a root shell; it cannot be added here";
			return 0;
		}
	if (!strncmp(t, "flive.", 6) || !strncmp(t, "rd.", 3)) {
		*why = "options of the live system cannot be added here";
		return 0;
	}
	return 1;
}

/* the options, checked and with single spaces, into out; 0 with a reason */
static int kopts_clean(const char *in, char *out, size_t cap, const char **why)
{
	char buf[600];
	if (strlen(in) >= sizeof buf || strlen(in) > 512) {
		*why = "too long (at most 512 characters)";
		return 0;
	}
	snprintf(buf, sizeof buf, "%s", in);
	out[0] = 0;
	int n = 0;
	for (char *sv, *t = strtok_r(buf, " \t", &sv); t; t = strtok_r(NULL, " \t", &sv)) {
		if (!kopt_ok(t, why))
			return 0;
		if (++n > 32) {
			*why = "at most 32 options";
			return 0;
		}
		size_t l = strlen(out);
		snprintf(out + l, cap - l, "%s%s", l ? " " : "", t);
	}
	return 1;
}

/* a driver name as modprobe writes it (- and _ are the same: stored with _); 0 if it is not one */
static int mod_name(const char *in, char *out, size_t cap)
{
	size_t n = strlen(in);
	if (!n || n > 56 || n >= cap || !chars_ok(in, "_-"))
		return 0;
	for (size_t i = 0; i <= n; i++)
		out[i] = in[i] == '-' ? '_' : (char)tolower((unsigned char)in[i]);
	return 1;
}

static int same_mod(const char *a, size_t alen, const char *b)
{
	if (strlen(b) != alen)
		return 0;
	for (size_t i = 0; i < alen; i++)
		if ((a[i] == '-' ? '_' : a[i]) != b[i])
			return 0;
	return 1;
}

/* in the running kernel's list: 1 a loadable module, 2 built in, 0 unknown */
static int mod_kind(const char *mod)
{
	struct utsname u;
	if (uname(&u) < 0)
		return 0;
	const char *rel = test_release;
	char p[PATH_MAX];
	static const char *const files[2] = {"modules.dep", "modules.builtin"};
	for (int f = 0; f < 2; f++) {
		snprintf(p, sizeof p, "%s/%s/%s", MODDIR, rel && *rel ? rel : u.release, files[f]);
		FILE *fp = fopen(p, "r");
		if (!fp)
			continue;
		char line[4096];
		int found = 0;
		while (!found && fgets(line, sizeof line, fp)) {
			char *end = f == 0 ? strchr(line, ':') : line + strcspn(line, "\n");
			if (!end)
				continue;
			*end = 0;
			char *base = strrchr(line, '/');
			base = base ? base + 1 : line;
			char *ko = strstr(base, ".ko");
			if (ko && same_mod(base, (size_t)(ko - base), mod))
				found = 1;
		}
		fclose(fp);
		if (found)
			return f + 1;
	}
	return 0;
}

/* drivers the computer needs to start or to be used at all */
static int mod_needed(const char *mod)
{
	static const char *const needed[] = {
		"btrfs", "ext4", "vfat", "fat", "nls_cp437", "nls_iso8859_1", "nls_utf8", "efivarfs", "squashfs", "overlay",
		"loop", "zram", "zstd", "zstd_compress", "zstd_decompress", "crc32c_generic", "libcrc32c", "nvme", "nvme_core",
		"ahci", "libahci", "libata", "sd_mod", "scsi_mod", "mmc_block", "sdhci", "sdhci_pci", "dm_mod", "dm_crypt",
		"virtio_blk", "virtio_pci", "virtio_scsi", "xhci_hcd", "xhci_pci", "ehci_hcd", "ehci_pci", "ohci_hcd",
		"usbcore", "usb_common", "usb_storage", "uas", "usbhid", "hid", "hid_generic", "i2c_hid", "i2c_hid_acpi",
		"i8042", "serio", "atkbd", "evdev", "drm", "simpledrm",
	};
	for (size_t i = 0; i < sizeof needed / sizeof needed[0]; i++)
		if (!strcmp(mod, needed[i]))
			return 1;
	return 0;
}

static int modopts_ok(const char *s)
{
	if (strlen(s) > 256)
		return 0;
	char buf[300];
	snprintf(buf, sizeof buf, "%s", s);
	int n = 0;
	for (char *sv, *t = strtok_r(buf, " \t", &sv); t; t = strtok_r(NULL, " \t", &sv)) {
		char *eq = strchr(t, '=');
		if (eq)
			*eq = 0;
		if (!*t || !chars_ok(t, "_.-") || (eq && (!eq[1] || !chars_ok(eq + 1, "_.,:/+-"))) || ++n > 16)
			return 0;
	}
	return 1;
}

/* ---- files -------------------------------------------------------------------------------------------------- */

static int read_lines(const char *path, char lines[][640], int max)
{
	FILE *f = fopen(path, "r");
	if (!f)
		return errno == ENOENT ? 0 : -1;
	int n = 0;
	while (n < max && fgets(lines[n], sizeof lines[n], f)) {
		lines[n][strcspn(lines[n], "\n")] = 0;
		n++;
	}
	int big = !feof(f);
	fclose(f);
	return big ? -1 : n;
}

/* the whole text into PATH: a new file next to it, synced, then renamed over it */
static int write_text(const char *path, const char *text, mode_t mode)
{
	char tmp[PATH_MAX];
	snprintf(tmp, sizeof tmp, "%s.flhw-new", path);
	unlink(tmp);
	int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, mode);
	if (fd < 0)
		return -1;
	size_t len = strlen(text), off = 0;
	while (off < len) {
		ssize_t w = write(fd, text + off, len - off);
		if (w <= 0) {
			close(fd);
			unlink(tmp);
			return -1;
		}
		off += (size_t)w;
	}
	if (fsync(fd) < 0 || close(fd) < 0 || rename(tmp, path) < 0) {
		unlink(tmp);
		return -1;
	}
	return 0;
}

static int starts_word(const char *s, const char *w)
{
	size_t n = strlen(w);
	return !strncmp(s, w, n) && (s[n] == ' ' || s[n] == '\t' || !s[n]);
}

static const char *after_word(const char *s, const char *w)
{
	s += strlen(w);
	while (*s == ' ' || *s == '\t')
		s++;
	return s;
}

static int installed(void)
{
	return access(LIVEMARK, F_OK) != 0 && access(FLBOOT_CONF, F_OK) == 0;
}

/* modprobe.d/flhw.conf as a list of what it says */
struct modconf {
	char block[MAXLINES][64];
	int nblock;
	char opt_mod[MAXLINES][64], opt[MAXLINES][300];
	int nopt;
};

static int modconf_read(struct modconf *m)
{
	static char lines[MAXLINES * 3][640];
	memset(m, 0, sizeof *m);
	int n = read_lines(MODPROBE_CONF, lines, MAXLINES * 3);
	if (n < 0)
		return -1;
	for (int i = 0; i < n; i++) {
		char *l = lines[i];
		if (starts_word(l, "blacklist") && m->nblock < MAXLINES) {
			snprintf(m->block[m->nblock++], 64, "%.63s", after_word(l, "blacklist"));
		} else if (starts_word(l, "options") && m->nopt < MAXLINES) {
			const char *v = after_word(l, "options");
			size_t k = strcspn(v, " \t");
			snprintf(m->opt_mod[m->nopt], 64, "%.*s", (int)(k < 63 ? k : 63), v);
			snprintf(m->opt[m->nopt++], 300, "%.299s", after_word(v + k, ""));
		}
	}
	return 0;
}

static int modconf_write(const struct modconf *m)
{
	if (!m->nblock && !m->nopt)
		return unlink(MODPROBE_CONF) == 0 || errno == ENOENT ? 0 : -1;
	static char text[MAXLINES * 2 * 400];
	int o = snprintf(text, sizeof text,
	                 "# Written by the Hardware app (flhw-set): its advanced driver settings. They apply after a restart.\n"
	                 "# Undo them there (Advanced > Undo all), or delete this file as root.\n");
	for (int i = 0; i < m->nblock; i++)
		o += snprintf(text + o, sizeof text - o, "blacklist %s\ninstall %s /bin/false\n", m->block[i], m->block[i]);
	for (int i = 0; i < m->nopt; i++)
		o += snprintf(text + o, sizeof text - o, "options %s %s\n", m->opt_mod[i], m->opt[i]);
	char dir[PATH_MAX];
	snprintf(dir, sizeof dir, "%s/modprobe.d", ETCDIR);
	mkdir(dir, 0755);
	return write_text(MODPROBE_CONF, text, 0644);
}

/* the "extra" line of flboot.conf: "" when there is none */
static int extra_read(char *out, size_t cap)
{
	static char lines[MAXLINES][640];
	out[0] = 0;
	int n = read_lines(FLBOOT_CONF, lines, MAXLINES);
	if (n < 0)
		return -1;
	for (int i = 0; i < n; i++)
		if (starts_word(lines[i], "extra"))
			snprintf(out, cap, "%s", after_word(lines[i], "extra"));
	return 0;
}

static int extra_write(const char *opts)
{
	static char lines[MAXLINES][640];
	int n = read_lines(FLBOOT_CONF, lines, MAXLINES);
	if (n <= 0)
		return -1;
	/* the first change keeps a copy of the file as the installer wrote it */
	char keep[PATH_MAX];
	snprintf(keep, sizeof keep, "%s.before-flhw", FLBOOT_CONF);
	static char text[MAXLINES * 660];
	int o = 0;
	for (int i = 0; i < n; i++)
		o += snprintf(text + o, sizeof text - o, "%s\n", lines[i]);
	if (access(keep, F_OK) != 0 && write_text(keep, text, 0644) < 0)
		return -1;
	o = 0;
	for (int i = 0; i < n; i++)
		if (!starts_word(lines[i], "extra"))
			o += snprintf(text + o, sizeof text - o, "%s\n", lines[i]);
	if (*opts)
		o += snprintf(text + o, sizeof text - o, "extra %s\n", opts);
	return write_text(FLBOOT_CONF, text, 0644);
}

/* ---- the commands ------------------------------------------------------------------------------------------- */

static int cmd_show(void)
{
	char extra[640];
	struct modconf m;
	printf("installed %d\n", installed());
	if (extra_read(extra, sizeof extra) == 0 && extra[0])
		printf("extra %s\n", extra);
	if (modconf_read(&m) == 0) {
		for (int i = 0; i < m.nblock; i++)
			printf("block %s\n", m.block[i]);
		for (int i = 0; i < m.nopt; i++)
			printf("options %s %s\n", m.opt_mod[i], m.opt[i]);
	}
	return 0;
}

/* "Direct firmware load for FILE failed with error -2", after "DRIVER DEVICE: " */
static int cmd_firmware(void)
{
	int fd = open(KMSG, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return fail(1, "cannot read the kernel log");
	static char seen[128][200];
	int nseen = 0;
	static char rec[65536];
	for (int guard = 0; guard < 200000; guard++) {
		ssize_t r = read(fd, rec, sizeof rec - 1);
		if (r < 0 && errno == EPIPE) /* the record was overwritten while we read: go on with the next */
			continue;
		if (r <= 0)
			break;
		rec[r] = 0;
		/* /dev/kmsg gives one record per read ("PRI,SEQ,TIME,FLAGS;MESSAGE" and " KEY=VALUE" lines); a plain file
		 * (the tests) gives many */
		for (char *sv, *ln = strtok_r(rec, "\n", &sv); ln; ln = strtok_r(NULL, "\n", &sv)) {
			char *msg = ln[0] == ' ' ? NULL : strchr(ln, ';');
			if (!msg)
				continue;
			msg++;
			const char *key = "Direct firmware load for ", *hit = strstr(msg, key);
			if (!hit)
				continue;
			const char *file = hit + strlen(key), *fend = strstr(file, " failed");
			if (!fend || fend == file)
				continue;
			char dev[64] = "-";
			/* "DRIVER DEVICE: Direct ..." */
			const char *sp = strchr(msg, ' ');
			if (sp && sp < hit) {
				const char *colon = strstr(sp + 1, ": ");
				if (colon && colon < hit && colon - sp - 1 < (long)sizeof dev)
					snprintf(dev, sizeof dev, "%.*s", (int)(colon - sp - 1), sp + 1);
			}
			char line[200];
			snprintf(line, sizeof line, "fw %s %.*s", chars_ok(dev, "_.:-") ? dev : "-", (int)(fend - file), file);
			if (!chars_ok(line + 3, " _.,:/+-@"))
				continue;
			int dup = 0;
			for (int i = 0; i < nseen && !dup; i++)
				dup = !strcmp(seen[i], line);
			if (dup || nseen >= 128)
				continue;
			snprintf(seen[nseen++], sizeof seen[0], "%s", line);
			puts(line);
		}
	}
	close(fd);
	return 0;
}

static int cmd_extra(const char *in)
{
	char opts[640];
	const char *why = "";
	if (!kopts_clean(in, opts, sizeof opts, &why))
		return fail(3, why);
	return extra_write(opts) == 0 ? 0 : fail(1, "cannot write " FLBOOT_CONF);
}

static int cmd_block(const char *in, const char *onoff)
{
	char mod[64];
	int on = !strcmp(onoff, "on");
	if (!mod_name(in, mod, sizeof mod) || (!on && strcmp(onoff, "off")))
		return fail(3, "not a driver name, or not on|off");
	struct modconf m;
	if (modconf_read(&m) < 0)
		return fail(1, "cannot read " MODPROBE_CONF);
	int at = -1;
	for (int i = 0; i < m.nblock; i++)
		if (!strcmp(m.block[i], mod))
			at = i;
	if (on && at < 0) {
		if (mod_needed(mod))
			return fail(3, "the computer needs this driver to start; it cannot be blocked here");
		int k = mod_kind(mod);
		if (k == 2)
			return fail(5, "this driver is built into the kernel; it cannot be kept from loading");
		if (k == 0)
			return fail(3, "the running kernel has no driver of that name");
		if (m.nblock >= MAXLINES)
			return fail(3, "too many blocked drivers");
		snprintf(m.block[m.nblock++], 64, "%s", mod);
	} else if (!on && at >= 0) {
		memmove(m.block[at], m.block[at + 1], (size_t)(m.nblock - at - 1) * sizeof m.block[0]);
		m.nblock--;
	}
	return modconf_write(&m) == 0 ? 0 : fail(1, "cannot write " MODPROBE_CONF);
}

static int cmd_options(const char *in, const char *opts)
{
	char mod[64];
	if (!mod_name(in, mod, sizeof mod))
		return fail(3, "not a driver name");
	if (!modopts_ok(opts))
		return fail(3, "driver options are NAME or NAME=VALUE, letters, digits and _ . , : / + - only");
	if (*opts && mod_kind(mod) == 0)
		return fail(3, "the running kernel has no driver of that name");
	struct modconf m;
	if (modconf_read(&m) < 0)
		return fail(1, "cannot read " MODPROBE_CONF);
	int at = -1;
	for (int i = 0; i < m.nopt; i++)
		if (!strcmp(m.opt_mod[i], mod))
			at = i;
	char clean[300] = "", buf[300];
	snprintf(buf, sizeof buf, "%s", opts);
	for (char *sv, *t = strtok_r(buf, " \t", &sv); t; t = strtok_r(NULL, " \t", &sv)) {
		size_t l = strlen(clean);
		snprintf(clean + l, sizeof clean - l, "%s%s", l ? " " : "", t);
	}
	if (!*clean && at >= 0) {
		memmove(m.opt_mod[at], m.opt_mod[at + 1], (size_t)(m.nopt - at - 1) * sizeof m.opt_mod[0]);
		memmove(m.opt[at], m.opt[at + 1], (size_t)(m.nopt - at - 1) * sizeof m.opt[0]);
		m.nopt--;
	} else if (*clean) {
		if (at < 0) {
			if (m.nopt >= MAXLINES)
				return fail(3, "too many driver options");
			at = m.nopt++;
		}
		snprintf(m.opt_mod[at], 64, "%s", mod);
		snprintf(m.opt[at], 300, "%s", clean);
	}
	return modconf_write(&m) == 0 ? 0 : fail(1, "cannot write " MODPROBE_CONF);
}

static int cmd_reset(void)
{
	struct modconf m = {0};
	int r = 0;
	if (modconf_write(&m) < 0)
		r = fail(1, "cannot remove " MODPROBE_CONF);
	char extra[640];
	if (extra_read(extra, sizeof extra) == 0 && extra[0] && extra_write("") < 0)
		r = fail(1, "cannot write " FLBOOT_CONF);
	return r;
}

static int usage(void)
{
	fputs("usage: flhw-set show | firmware | extra OPTIONS | block MODULE on|off | options MODULE OPTIONS | reset\n", stderr);
	return 2;
}

int main(int argc, char **argv)
{
	umask(022);
	if (argc < 2)
		return usage();
	const char *c = argv[1];
	int reads = (!strcmp(c, "show") || !strcmp(c, "firmware")) && argc == 2;
	int ok = reads || (!strcmp(c, "extra") && argc == 3) || (!strcmp(c, "block") && argc == 4) ||
	         (!strcmp(c, "options") && argc == 4) || (!strcmp(c, "reset") && argc == 2);
	if (!ok)
		return usage();
#ifndef FLHW_TEST
	int tried = getenv("FLAUTH_TRIED") != NULL; /* read before the environment is cleared */
	if (geteuid() != 0)
		return fail(1, "not installed setuid root");
#endif
	/* a bad argument is refused before anybody is asked for a password */
	char tmp[640];
	const char *why = "";
	if (!strcmp(c, "extra") && !kopts_clean(argv[2], tmp, sizeof tmp, &why))
		return fail(3, why);
	if ((!strcmp(c, "block") || !strcmp(c, "options")) && !mod_name(argv[2], tmp, sizeof tmp))
		return fail(3, "not a driver name");
	if (!reads && !installed())
		return fail(4, "only on an installed system: the live system keeps nothing");
#ifndef FLHW_TEST
	if (!reads && !flauth_gate(tried, "hardware", "Change how the computer starts (Hardware, advanced).",
	                           "/usr/libexec/flhw-set", argc, argv))
		return fail(77, "your password is needed, but the password dialog (flauth) could not be started. Nothing was changed");
	if (setuid(0) < 0) /* root for real: the gate above read the caller's real uid */
		return fail(1, "setuid failed");
#endif
#ifdef FLHW_TEST
	test_release = getenv("FLHW_TEST_RELEASE") ? strdup(getenv("FLHW_TEST_RELEASE")) : NULL;
#endif
	clearenv();
	setenv("PATH", "/usr/sbin:/usr/bin", 1);
	for (int fd = 3; fd < 256; fd++)
		close(fd);
	if (!strcmp(c, "show"))
		return cmd_show();
	if (!strcmp(c, "firmware"))
		return cmd_firmware();
	if (!strcmp(c, "extra"))
		return cmd_extra(argv[2]);
	if (!strcmp(c, "block"))
		return cmd_block(argv[2], argv[3]);
	if (!strcmp(c, "options"))
		return cmd_options(argv[2], argv[3]);
	return cmd_reset();
}
