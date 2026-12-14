/* hw.c -- reading the computer for the Hardware app: /sys, /proc, the PCI name list (/usr/share/hwdata/pci.ids),
 * and flhw-set for the two things a normal account cannot read (the firmware lines of the kernel log, the boot
 * loader's file). Every path starts with $FLHW_ROOT (tests point it at a copied tree).
 * SPDX-License-Identifier: MIT */
#include "hw.h"

#include <ctype.h>
#include <stdarg.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <flui.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../flui/fluserdir.h"

#define _(s) fl_tr(s)
#define N_(s) (s)

static const char *root(void)
{
	const char *r = getenv("FLHW_ROOT");
	return r && *r ? r : "";
}

/* the first line of ROOT/PATH, trimmed; "" when it cannot be read */
static char *rd(char *out, size_t cap, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static char *rd(char *out, size_t cap, const char *fmt, ...)
{
	char rel[PATH_MAX], p[PATH_MAX + 256];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(rel, sizeof rel, fmt, ap);
	va_end(ap);
	snprintf(p, sizeof p, "%s%s", rel[0] == '/' && root()[0] && strncmp(rel, root(), strlen(root())) ? root() : "", rel);
	out[0] = 0;
	FILE *f = fopen(p, "r");
	if (!f)
		return out;
	if (!fgets(out, (int)cap, f))
		out[0] = 0;
	fclose(f);
	size_t n = strlen(out);
	while (n && isspace((unsigned char)out[n - 1]))
		out[--n] = 0;
	char *s = out;
	while (isspace((unsigned char)*s))
		s++;
	if (s != out)
		memmove(out, s, strlen(s) + 1);
	return out;
}

static long rdnum(const char *path, long def)
{
	char b[64];
	rd(b, sizeof b, "%s", path);
	if (!b[0])
		return def;
	char *e;
	long v = strtol(b, &e, 0);
	return e == b ? def : v;
}

/* the last part of what the link at DIR/NAME points to; "" when there is none */
static void link_base(const char *dir, const char *name, char *out, size_t cap)
{
	char p[PATH_MAX], t[PATH_MAX];
	snprintf(p, sizeof p, "%s/%s", dir, name);
	ssize_t n = readlink(p, t, sizeof t - 1);
	out[0] = 0;
	if (n <= 0)
		return;
	t[n] = 0;
	const char *b = strrchr(t, '/');
	snprintf(out, cap, "%s", b ? b + 1 : t);
}

static void sys_path(char *out, size_t cap, const char *rel)
{
	snprintf(out, cap, "%s%s", root(), rel);
}

static int icontains(const char *hay, const char *needle)
{
	return strcasestr(hay, needle) != NULL;
}

/* ---- names ---------------------------------------------------------------------------------------------- */

static char *pci_ids;
static size_t pci_ids_len;

static void pci_ids_load(void)
{
	if (pci_ids)
		return;
	char p[PATH_MAX];
	snprintf(p, sizeof p, "%s/usr/share/hwdata/pci.ids", root());
	FILE *f = fopen(p, "r");
	if (!f)
		return;
	struct stat st;
	if (fstat(fileno(f), &st) == 0 && st.st_size > 0 && st.st_size < 16 << 20) {
		pci_ids = malloc((size_t)st.st_size + 2);
		if (pci_ids) {
			pci_ids[0] = '\n';
			pci_ids_len = fread(pci_ids + 1, 1, (size_t)st.st_size, f) + 1;
			pci_ids[pci_ids_len] = 0;
		}
	}
	fclose(f);
}

/* "Advanced Micro Devices, Inc. [AMD/ATI]" -> "AMD/ATI"; "Intel Corporation" -> "Intel" */
static void short_vendor(const char *in, char *out, size_t cap)
{
	const char *b = strrchr(in, '['), *e = b ? strchr(b, ']') : NULL;
	if (b && e && e > b + 1) {
		snprintf(out, cap, "%.*s", (int)(e - b - 1), b + 1);
		return;
	}
	snprintf(out, cap, "%s", in);
	static const char *const tails[] = {" Corporation", " Corp.", ", Inc.", " Inc.", " Co., Ltd.", " Co., Ltd",
	                                    " Semiconductor", " Technology", " Electronics", " Limited", " Ltd.", " GmbH"};
	for (int again = 1; again;) {
		again = 0;
		for (size_t i = 0; i < sizeof tails / sizeof tails[0]; i++) {
			size_t n = strlen(out), t = strlen(tails[i]);
			if (n > t && !strcmp(out + n - t, tails[i])) {
				out[n - t] = 0;
				again = 1;
			}
		}
	}
}

/* the name pci.ids gives VENDOR:DEVICE (hex, no 0x), shortened: "AMD/ATI Radeon RX 6600"; 0 when unknown */
static int pci_name(unsigned ven, unsigned dev, char *out, size_t cap)
{
	pci_ids_load();
	if (!pci_ids)
		return 0;
	char key[16];
	snprintf(key, sizeof key, "\n%04x  ", ven);
	const char *v = strstr(pci_ids, key);
	if (!v)
		return 0;
	v += strlen(key);
	char vname[128];
	size_t vl = strcspn(v, "\n");
	snprintf(vname, sizeof vname, "%.*s", (int)vl, v);
	char vshort[96];
	short_vendor(vname, vshort, sizeof vshort);
	/* the device lines follow, each "\tDDDD  name", until the next line without a tab */
	snprintf(key, sizeof key, "\n\t%04x  ", dev);
	const char *end = v + vl;
	while ((end = strchr(end, '\n')) && (end[1] == '\t' || end[1] == '#'))
		end++;
	const char *d = strstr(v, key);
	if (!d || (end && d > end)) {
		snprintf(out, cap, "%s %s %04x", vshort, _("device"), dev);
		return 1;
	}
	d += strlen(key);
	char dname[160];
	snprintf(dname, sizeof dname, "%.*s", (int)strcspn(d, "\n"), d);
	const char *b = strrchr(dname, '['), *e = b ? strchr(b, ']') : NULL;
	/* "Navi 23 [Radeon RX 6600/6600 XT]" -> the name in brackets; "... Controller [1T1R]" keeps the full name */
	if (b && e && e > b + 1 && e[1] == 0 && memchr(b, ' ', (size_t)(e - b)))
		snprintf(out, cap, "%s %.*s", vshort, (int)(e - b - 1), b + 1);
	else
		snprintf(out, cap, "%s %s", vshort, dname);
	return 1;
}

const char *hw_cat_name(int cat)
{
	static const char *const n[HC_N] = {N_("Graphics"), N_("Wi-Fi"), N_("Network"), N_("Bluetooth"), N_("Sound"),
	                                    N_("Camera"), N_("Disks and card readers"), N_("Keyboard, mouse and touchpad"),
	                                    N_("USB"), N_("Other devices")};
	return cat >= 0 && cat < HC_N ? _(n[cat]) : "";
}

const char *hw_cat_icon(int cat)
{
	static const char *const n[HC_N] = {"display", "wifi", "general", "bluetooth", "music",
	                                    "pictures", "drive", "keyboard", "general", "about"};
	return cat >= 0 && cat < HC_N ? n[cat] : "about";
}

/* ---- devices --------------------------------------------------------------------------------------------- */

static struct hw_dev *add(struct hw_info *h)
{
	if (h->ndev % 32 == 0) {
		struct hw_dev *n = realloc(h->dev, (size_t)(h->ndev + 32) * sizeof *n);
		if (!n)
			return NULL;
		h->dev = n;
	}
	struct hw_dev *d = &h->dev[h->ndev++];
	memset(d, 0, sizeof *d);
	return d;
}

static void driver_of(const char *dir, char *drv, size_t dcap, char *mod, size_t mcap)
{
	char p[PATH_MAX];
	link_base(dir, "driver", drv, dcap);
	mod[0] = 0;
	if (drv[0]) {
		snprintf(p, sizeof p, "%s/driver", dir);
		link_base(p, "module", mod, mcap);
	}
}

/* the first entry of DIR/SUB ("net" -> "wlan0"), "" if none */
static void first_entry(const char *dir, const char *sub, char *out, size_t cap)
{
	char p[PATH_MAX];
	snprintf(p, sizeof p, "%s/%s", dir, sub);
	out[0] = 0;
	DIR *d = opendir(p);
	if (!d)
		return;
	for (struct dirent *e; (e = readdir(d));)
		if (e->d_name[0] != '.') {
			snprintf(out, cap, "%s", e->d_name);
			break;
		}
	closedir(d);
}

/* the sound codecs of a PCI sound card: "Realtek ALC236" (HDMI ones left out) */
static void audio_codecs(const char *dir, char *out, size_t cap)
{
	char card[32];
	first_entry(dir, "sound", card, sizeof card);
	out[0] = 0;
	if (strncmp(card, "card", 4))
		return;
	for (int i = 0; i < 4; i++) {
		char c[128];
		rd(c, sizeof c, "/proc/asound/%s/codec#%d", card, i);
		if (strncmp(c, "Codec: ", 7) || icontains(c, "HDMI"))
			continue;
		size_t l = strlen(out);
		snprintf(out + l, cap - l, "%s%s", l ? ", " : "", c + 7);
	}
}

static void scan_pci(struct hw_info *h)
{
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/bus/pci/devices");
	DIR *d = opendir(base);
	if (!d)
		return;
	for (struct dirent *e; (e = readdir(d));) {
		if (e->d_name[0] == '.')
			continue;
		char dir[PATH_MAX], p[PATH_MAX + 32];
		snprintf(dir, sizeof dir, "%s/%s", base, e->d_name);
		snprintf(p, sizeof p, "%s/class", dir);
		unsigned cls = (unsigned)rdnum(p, 0) >> 8;
		snprintf(p, sizeof p, "%s/vendor", dir);
		unsigned ven = (unsigned)rdnum(p, 0);
		snprintf(p, sizeof p, "%s/device", dir);
		unsigned dev = (unsigned)rdnum(p, 0);
		char drv[48], mod[48];
		driver_of(dir, drv, sizeof drv, mod, sizeof mod);
		int cat;
		switch (cls >> 8) {
		case 0x03: cat = HC_GRAPHICS; break;
		case 0x02: cat = cls == 0x0280 ? HC_WIRELESS : HC_NETWORK; break;
		case 0x04: cat = cls == 0x0403 || cls == 0x0401 ? HC_AUDIO : HC_OTHER; break;
		case 0x01: cat = HC_STORAGE; break;
		case 0x0c: cat = cls == 0x0c03 ? HC_USB : HC_OTHER; break;
		case 0x0d: cat = cls == 0x0d11 ? HC_BLUETOOTH : HC_WIRELESS; break;
		case 0x06: continue; /* bridges: the inside of the chipset, nothing to see */
		case 0x08: cat = cls == 0x0805 ? HC_STORAGE : HC_OTHER; break;
		default: cat = HC_OTHER; break;
		}
		/* a disk controller with a driver shows as its disks (below); without one, the controller itself */
		if (cat == HC_STORAGE && cls != 0x0805 && drv[0])
			continue;
		struct hw_dev *x = add(h);
		if (!x)
			break;
		x->cat = cat;
		snprintf(x->bus, sizeof x->bus, "PCI");
		snprintf(x->addr, sizeof x->addr, "%s", e->d_name);
		snprintf(x->ids, sizeof x->ids, "%04x:%04x", ven, dev);
		snprintf(x->driver, sizeof x->driver, "%s", drv);
		snprintf(x->module, sizeof x->module, "%s", mod);
		snprintf(x->sys, sizeof x->sys, "%s", dir);
		snprintf(p, sizeof p, "%s/modalias", dir);
		rd(x->modalias, sizeof x->modalias, "%s", p);
		if (!pci_name(ven, dev, x->name, sizeof x->name))
			snprintf(x->name, sizeof x->name, "%s %04x:%04x", _("PCI device"), ven, dev);
		/* "no driver" is worth a warning only where people miss something (the IOMMU, a sensor never has one) */
		x->status = drv[0] ? HS_OK : cat == HC_OTHER ? HS_INFO : HS_NODRIVER;
		if (cat == HC_WIRELESS || cat == HC_NETWORK)
			first_entry(dir, "net", x->detail, sizeof x->detail);
		else if (cat == HC_AUDIO)
			audio_codecs(dir, x->detail, sizeof x->detail);
		else if (cat == HC_GRAPHICS) {
			snprintf(p, sizeof p, "%s/boot_vga", dir);
			if (rdnum(p, 0) == 1)
				snprintf(x->detail, sizeof x->detail, "%s", _("shows the start screen"));
		}
	}
	closedir(d);
}

/* the category of a USB device from its interfaces; -1 to leave it out (hubs, disks: those show elsewhere) */
static int usb_kind(const char *base, const char *name, char *drv, size_t dcap, char *mod, size_t mcap, char *alias,
                    size_t acap)
{
	DIR *d = opendir(base);
	if (!d)
		return HC_OTHER;
	int cat = -2;
	size_t nl = strlen(name);
	drv[0] = mod[0] = alias[0] = 0;
	for (struct dirent *e; (e = readdir(d));) {
		if (strncmp(e->d_name, name, nl) || e->d_name[nl] != ':')
			continue;
		char dir[PATH_MAX], p[PATH_MAX + 32], idrv[48], imod[48];
		snprintf(dir, sizeof dir, "%s/%s", base, e->d_name);
		snprintf(p, sizeof p, "%s/bInterfaceClass", dir);
		char b[8];
		long ic = strtol(rd(b, sizeof b, "%s", p), NULL, 16);
		driver_of(dir, idrv, sizeof idrv, imod, sizeof imod);
		if (!alias[0]) {
			snprintf(p, sizeof p, "%s/modalias", dir);
			rd(alias, acap, "%s", p);
		}
		if (idrv[0] && !strstr(drv, idrv)) {
			size_t l = strlen(drv);
			snprintf(drv + l, dcap - l, "%s%s", l ? ", " : "", idrv);
			if (!mod[0])
				snprintf(mod, mcap, "%s", imod);
		}
		int c = ic == 0x01 ? HC_AUDIO : ic == 0x03 ? HC_INPUT : ic == 0x08 ? -1 : ic == 0x0e ? HC_CAMERA
		      : ic == 0xe0 ? HC_BLUETOOTH : ic == 0x09 ? -1 : ic == 0x02 || ic == 0x0a ? HC_NETWORK : HC_OTHER;
		if (c == HC_OTHER && (strstr(idrv, "rtw") || strstr(idrv, "rtl8") || strstr(idrv, "mt7") || strstr(idrv, "ath") ||
		                      strstr(idrv, "iwl") || strstr(idrv, "brcmf") || strstr(idrv, "8821") || strstr(idrv, "8852")))
			c = HC_WIRELESS;
		/* the most telling interface wins: a webcam with a microphone is a camera, a headset with buttons is sound */
		static const int rank[HC_N] = {0, 8, 5, 9, 6, 10, 0, 4, 0, 1};
		if (cat == -2 || (c >= 0 && (cat < 0 || rank[c] > rank[cat])))
			cat = c;
		if (c == -1 && cat == -2)
			cat = -1;
	}
	closedir(d);
	return cat == -2 ? HC_OTHER : cat;
}

static void scan_usb(struct hw_info *h)
{
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/bus/usb/devices");
	DIR *d = opendir(base);
	if (!d)
		return;
	for (struct dirent *e; (e = readdir(d));) {
		if (e->d_name[0] == '.' || strchr(e->d_name, ':') || !strncmp(e->d_name, "usb", 3))
			continue;
		char dir[PATH_MAX], p[PATH_MAX + 32], b[16];
		snprintf(dir, sizeof dir, "%s/%s", base, e->d_name);
		snprintf(p, sizeof p, "%s/bDeviceClass", dir);
		if (strtol(rd(b, sizeof b, "%s", p), NULL, 16) == 0x09)
			continue; /* a hub */
		char drv[96], mod[48], alias[200];
		int cat = usb_kind(base, e->d_name, drv, sizeof drv, mod, sizeof mod, alias, sizeof alias);
		if (cat < 0)
			continue;
		struct hw_dev *x = add(h);
		if (!x)
			break;
		char man[96], prod[128], vid[8], pid[8];
		snprintf(p, sizeof p, "%s/manufacturer", dir);
		rd(man, sizeof man, "%s", p);
		snprintf(p, sizeof p, "%s/product", dir);
		rd(prod, sizeof prod, "%s", p);
		snprintf(p, sizeof p, "%s/idVendor", dir);
		rd(vid, sizeof vid, "%s", p);
		snprintf(p, sizeof p, "%s/idProduct", dir);
		rd(pid, sizeof pid, "%s", p);
		x->cat = cat;
		snprintf(x->bus, sizeof x->bus, "USB");
		snprintf(x->addr, sizeof x->addr, "%s", e->d_name);
		snprintf(x->ids, sizeof x->ids, "%s:%s", vid, pid);
		snprintf(x->driver, sizeof x->driver, "%s", drv);
		snprintf(x->module, sizeof x->module, "%s", mod);
		snprintf(x->modalias, sizeof x->modalias, "%s", alias);
		snprintf(x->sys, sizeof x->sys, "%s", dir);
		if (prod[0] && man[0] && !icontains(prod, man) && strlen(man) < 40)
			snprintf(x->name, sizeof x->name, "%s %s", man, prod);
		else if (prod[0])
			snprintf(x->name, sizeof x->name, "%s", prod);
		else
			snprintf(x->name, sizeof x->name, "%s %s:%s", _("USB device"), vid, pid);
		x->status = drv[0] ? HS_OK : HS_NODRIVER;
	}
	closedir(d);
}

static void human_size(unsigned long long bytes, char *out, size_t cap)
{
	double v = (double)bytes;
	const char *u[] = {"B", "KB", "MB", "GB", "TB"};
	int i = 0;
	while (v >= 1000 && i < 4) {
		v /= 1000;
		i++;
	}
	snprintf(out, cap, v < 10 && i ? "%.1f %s" : "%.0f %s", v, u[i]);
}

static void scan_block(struct hw_info *h)
{
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/block");
	DIR *d = opendir(base);
	if (!d)
		return;
	for (struct dirent *e; (e = readdir(d));) {
		const char *n = e->d_name;
		if (n[0] == '.' || !strncmp(n, "loop", 4) || !strncmp(n, "ram", 3) || !strncmp(n, "zram", 4) ||
		    !strncmp(n, "dm-", 3) || !strncmp(n, "md", 2) || !strncmp(n, "nbd", 3) || strstr(n, "boot") ||
		    strstr(n, "rpmb"))
			continue;
		char dir[PATH_MAX], p[PATH_MAX + 32], real[PATH_MAX];
		snprintf(dir, sizeof dir, "%s/%s", base, n);
		snprintf(p, sizeof p, "%s/device", dir);
		if (!realpath(p, real))
			continue; /* a virtual block device */
		struct hw_dev *x = add(h);
		if (!x)
			break;
		x->cat = HC_STORAGE;
		x->status = HS_INFO;
		snprintf(x->addr, sizeof x->addr, "%s", n);
		snprintf(x->sys, sizeof x->sys, "%s", real);
		char model[96] = "", vendor[64] = "";
		snprintf(p, sizeof p, "%s/device/model", dir);
		rd(model, sizeof model, "%s", p);
		snprintf(p, sizeof p, "%s/device/vendor", dir);
		rd(vendor, sizeof vendor, "%s", p);
		if (!model[0]) {
			snprintf(p, sizeof p, "%s/device/name", dir); /* SD and eMMC */
			rd(model, sizeof model, "%s", p);
		}
		const char *bus = !strncmp(n, "nvme", 4) ? "NVMe" : !strncmp(n, "mmcblk", 6) ? "SD" : !strncmp(n, "sr", 2) ? "SATA"
		                : strstr(real, "/usb") ? "USB" : !strncmp(n, "vd", 2) ? "virtio" : "SATA";
		if (!strncmp(n, "mmcblk", 6)) {
			char t[16];
			snprintf(p, sizeof p, "%s/device/type", dir);
			if (!strcmp(rd(t, sizeof t, "%s", p), "MMC"))
				bus = "eMMC";
		}
		snprintf(x->bus, sizeof x->bus, "%s", bus);
		if (vendor[0] && strcmp(vendor, "ATA") && !icontains(model, vendor))
			snprintf(x->name, sizeof x->name, "%s %s", vendor, model);
		else
			snprintf(x->name, sizeof x->name, "%s", model[0] ? model : n);
		if (!strncmp(n, "sr", 2))
			snprintf(x->detail, sizeof x->detail, "%s", _("optical drive"));
		else {
			snprintf(p, sizeof p, "%s/size", dir);
			unsigned long long sectors = (unsigned long long)rdnum(p, 0);
			if (sectors)
				human_size(sectors * 512, x->detail, sizeof x->detail);
			else
				snprintf(x->detail, sizeof x->detail, "%s", _("no medium"));
		}
		/* the driver: the nearest device above it that has one, past the generic disk driver (sd) */
		char up[PATH_MAX];
		snprintf(up, sizeof up, "%s", real);
		for (int k = 0; k < 8 && !x->driver[0]; k++) {
			char drv[48], mod[48];
			driver_of(up, drv, sizeof drv, mod, sizeof mod);
			if (drv[0] && strcmp(drv, "sd") && strcmp(drv, "sr") && strcmp(drv, "mmcblk")) {
				snprintf(x->driver, sizeof x->driver, "%s", drv);
				snprintf(x->module, sizeof x->module, "%s", mod);
				char ma[PATH_MAX + 16];
				snprintf(ma, sizeof ma, "%s/modalias", up);
				rd(x->modalias, sizeof x->modalias, "%s", ma);
			}
			char *sl = strrchr(up, '/');
			if (!sl || sl == up)
				break;
			*sl = 0;
		}
	}
	closedir(d);
}

/* keyboards, touchpads and pens that are not USB (those are in scan_usb) */
static void scan_input(struct hw_info *h)
{
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/class/input");
	DIR *d = opendir(base);
	if (!d)
		return;
	int first = h->ndev;
	for (struct dirent *e; (e = readdir(d));) {
		if (strncmp(e->d_name, "input", 5))
			continue;
		char dir[PATH_MAX], p[PATH_MAX + 32], name[128], real[PATH_MAX];
		snprintf(dir, sizeof dir, "%s/%s", base, e->d_name);
		snprintf(p, sizeof p, "%s/name", dir);
		rd(name, sizeof name, "%s", p);
		static const char *const kinds[] = {"keyboard", "touchpad", "mouse", "trackpoint", "touchscreen", "pen", "stylus"};
		int want = 0;
		for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++)
			want |= icontains(name, kinds[i]);
		snprintf(p, sizeof p, "%s/device", dir);
		if (!want || !realpath(p, real) || strstr(real, "/usb"))
			continue;
		/* a touchpad is often a "Mouse" and a "Touchpad" of one device: list the device once */
		struct hw_dev *x = NULL;
		for (int i = first; i < h->ndev; i++)
			if (!strcmp(h->dev[i].sys, real))
				x = &h->dev[i];
		if (x) {
			if (icontains(name, "touchpad"))
				snprintf(x->name, sizeof x->name, "%s", name);
			continue;
		}
		x = add(h);
		if (!x)
			break;
		x->cat = HC_INPUT;
		x->status = HS_INFO;
		snprintf(x->name, sizeof x->name, "%s", name);
		snprintf(x->sys, sizeof x->sys, "%s", real);
		snprintf(x->addr, sizeof x->addr, "%s", e->d_name);
		char bt[8];
		snprintf(p, sizeof p, "%s/id/bustype", dir);
		long bus = strtol(rd(bt, sizeof bt, "%s", p), NULL, 16);
		snprintf(x->bus, sizeof x->bus, "%s", bus == 0x11 ? "PS/2" : bus == 0x18 ? "I2C" : bus == 0x05 ? "Bluetooth"
		                                       : "Platform");
		char vid[8], pid[8];
		snprintf(p, sizeof p, "%s/id/vendor", dir);
		rd(vid, sizeof vid, "%s", p);
		snprintf(p, sizeof p, "%s/id/product", dir);
		rd(pid, sizeof pid, "%s", p);
		snprintf(x->ids, sizeof x->ids, "%s:%s", vid, pid);
		snprintf(p, sizeof p, "%s/modalias", dir);
		rd(x->modalias, sizeof x->modalias, "%s", p);
		driver_of(real, x->driver, sizeof x->driver, x->module, sizeof x->module);
	}
	closedir(d);
}

/* hci0 of a Bluetooth adapter, wlan0 of a Wi-Fi card: the name the kernel log uses for it */
static void bt_names(struct hw_info *h)
{
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/class/bluetooth");
	DIR *d = opendir(base);
	if (!d)
		return;
	for (struct dirent *e; (e = readdir(d));) {
		if (strncmp(e->d_name, "hci", 3) || strchr(e->d_name, ':'))
			continue;
		char p[PATH_MAX], real[PATH_MAX];
		snprintf(p, sizeof p, "%s/%s/device", base, e->d_name);
		if (!realpath(p, real))
			continue;
		int best = -1;
		size_t best_l = 0;
		for (int i = 0; i < h->ndev; i++) {
			char rs[PATH_MAX];
			if (!realpath(h->dev[i].sys, rs))
				snprintf(rs, sizeof rs, "%s", h->dev[i].sys);
			size_t l = strlen(rs);
			if (l > best_l && !strncmp(real, rs, l) && (real[l] == '/' || !real[l])) {
				best = i;
				best_l = l;
			}
		}
		if (best >= 0) { /* the adapter itself, not the USB controller it hangs on */
			snprintf(h->dev[best].detail, sizeof h->dev[best].detail, "%s", e->d_name);
			if (h->dev[best].cat == HC_OTHER)
				h->dev[best].cat = HC_BLUETOOTH;
		}
	}
	closedir(d);
}

/* the firmware lines ("DEVICE FILE") onto the devices; a Wi-Fi card without a network, a Bluetooth adapter, or a device
 * without a driver that misses its firmware is marked */
static void firmware_match(struct hw_info *h)
{
	for (int f = 0; f < h->nfw; f++) {
		char dev[64], file[128];
		if (sscanf(h->fw_lines[f], "%63s %127s", dev, file) != 2)
			continue;
		for (int i = 0; i < h->ndev; i++) {
			struct hw_dev *x = &h->dev[i];
			size_t al = strlen(x->addr);
			int hit = (al && !strcmp(dev, x->addr)) || (x->detail[0] && !strcmp(dev, x->detail)) ||
			          (al && x->cat != HC_STORAGE && !strncmp(dev, x->addr, al) && dev[al] == ':');
			if (!hit || strstr(x->fw_missing, file))
				continue;
			size_t l = strlen(x->fw_missing);
			snprintf(x->fw_missing + l, sizeof x->fw_missing - l, "%s%s", l ? ", " : "", file);
			/* the driver gave up for want of the file (no driver bound), or is bound and the device does not come up */
			if (x->status == HS_NODRIVER ||
			    (x->status == HS_OK && ((x->cat == HC_WIRELESS && !x->detail[0]) || x->cat == HC_BLUETOOTH)))
				x->status = HS_FIRMWARE;
		}
	}
	/* a file found later (installed since the last start) is no longer missing: say so only in the advanced view */
}

/* ---- the computer ----------------------------------------------------------------------------------------- */

static int junk(const char *s)
{
	static const char *const j[] = {"To Be Filled", "System Product Name", "Default string", "System Version",
	                                "Not Applicable", "None", "Type1ProductConfigId", "0123456789", "O.E.M."};
	if (!s[0])
		return 1;
	for (size_t i = 0; i < sizeof j / sizeof j[0]; i++)
		if (icontains(s, j[i]))
			return 1;
	return 0;
}

static void scan_overview(struct hw_info *h)
{
	char ven[96], prod[128], ver[96], p[PATH_MAX];
	rd(ven, sizeof ven, "/sys/class/dmi/id/sys_vendor");
	rd(prod, sizeof prod, "/sys/class/dmi/id/product_name");
	rd(ver, sizeof ver, "/sys/class/dmi/id/product_version");
	if (junk(ven))
		rd(ven, sizeof ven, "/sys/class/dmi/id/board_vendor");
	if (junk(prod))
		rd(prod, sizeof prod, "/sys/class/dmi/id/board_name");
	snprintf(h->vendor, sizeof h->vendor, "%s", junk(ven) ? "" : ven);
	/* Lenovo puts the name people know into the version ("ThinkPad X1 Carbon Gen 9") */
	const char *name = !junk(ver) && icontains(ven, "lenovo") ? ver : prod;
	if (junk(name))
		snprintf(h->model, sizeof h->model, "%s", _("Unknown computer"));
	else if (h->vendor[0] && !icontains(name, h->vendor))
		snprintf(h->model, sizeof h->model, "%.60s %.96s", h->vendor, name);
	else
		snprintf(h->model, sizeof h->model, "%s", name);

	snprintf(p, sizeof p, "%s/proc/cpuinfo", root());
	FILE *f = fopen(p, "r");
	int threads = 0, cores = 0;
	char phys[16][8];
	int nphys = 0;
	if (f) {
		char line[512];
		while (fgets(line, sizeof line, f)) {
			char *c = strchr(line, ':');
			if (!c)
				continue;
			char *v = c + 1;
			while (*v == ' ')
				v++;
			v[strcspn(v, "\n")] = 0;
			if (!strncmp(line, "processor", 9))
				threads++;
			else if (!strncmp(line, "model name", 10) && !h->cpu[0])
				snprintf(h->cpu, sizeof h->cpu, "%s", v);
			else if (!strncmp(line, "cpu cores", 9))
				cores = atoi(v);
			else if (!strncmp(line, "physical id", 11)) {
				int dup = 0;
				for (int i = 0; i < nphys; i++)
					dup |= !strcmp(phys[i], v);
				if (!dup && nphys < 16)
					snprintf(phys[nphys++], sizeof phys[0], "%.7s", v);
			}
		}
		fclose(f);
	}
	/* "AMD Ryzen 5 7520U with Radeon Graphics" stays; the many spaces some firmware pads with go */
	for (char *s = h->cpu; *s; s++)
		while (s[0] == ' ' && s[1] == ' ')
			memmove(s, s + 1, strlen(s));
	h->threads = threads;
	h->cores = cores ? cores * (nphys ? nphys : 1) : threads;

	snprintf(p, sizeof p, "%s/proc/meminfo", root());
	f = fopen(p, "r");
	if (f) {
		char line[256];
		while (fgets(line, sizeof line, f))
			if (!strncmp(line, "MemTotal:", 9))
				h->mem_mb = atol(line + 9) / 1024;
		fclose(f);
	}
	rd(h->kernel, sizeof h->kernel, "/proc/sys/kernel/osrelease");
	rd(h->cmdline, sizeof h->cmdline, "/proc/cmdline");

	char efi[PATH_MAX];
	sys_path(efi, sizeof efi, "/sys/firmware/efi");
	h->secure_boot = -1;
	if (access(efi, F_OK) == 0) {
		snprintf(h->boot, sizeof h->boot, "UEFI");
		snprintf(p, sizeof p, "%s/efivars/SecureBoot-8be4df61-93ca-11d2-aa0d-00e098032b8c", efi);
		int fd = open(p, O_RDONLY | O_CLOEXEC);
		unsigned char b[5];
		if (fd >= 0) {
			if (read(fd, b, 5) == 5)
				h->secure_boot = b[4] == 1;
			close(fd);
		}
	} else {
		snprintf(h->boot, sizeof h->boot, "%s", _("BIOS (legacy)"));
	}

	h->temp_c = -1;
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/class/hwmon");
	DIR *d = opendir(base);
	if (d) {
		for (struct dirent *e; (e = readdir(d)) && h->temp_c < 0;) {
			char nm[32];
			snprintf(p, sizeof p, "%s/%s/name", base, e->d_name);
			rd(nm, sizeof nm, "%s", p);
			if (strcmp(nm, "k10temp") && strcmp(nm, "coretemp") && strcmp(nm, "zenpower") && strcmp(nm, "cpu_thermal"))
				continue;
			snprintf(p, sizeof p, "%s/%s/temp1_input", base, e->d_name);
			long t = rdnum(p, -1);
			if (t > 0)
				h->temp_c = (int)(t / 1000);
		}
		closedir(d);
	}
}

static void scan_batteries(struct hw_info *h)
{
	char base[PATH_MAX];
	sys_path(base, sizeof base, "/sys/class/power_supply");
	DIR *d = opendir(base);
	if (!d)
		return;
	for (struct dirent *e; (e = readdir(d)) && h->nbat < 4;) {
		char dir[PATH_MAX], p[PATH_MAX + 32], t[32];
		snprintf(dir, sizeof dir, "%s/%s", base, e->d_name);
		snprintf(p, sizeof p, "%s/type", dir);
		if (strcmp(rd(t, sizeof t, "%s", p), "Battery"))
			continue;
		snprintf(p, sizeof p, "%s/scope", dir);
		if (!strcmp(rd(t, sizeof t, "%s", p), "Device"))
			continue; /* a mouse's or a headset's battery */
		struct hw_battery *b = &h->bat[h->nbat++];
		memset(b, 0, sizeof *b);
		snprintf(b->name, sizeof b->name, "%.15s", e->d_name);
		snprintf(p, sizeof p, "%s/status", dir);
		rd(b->status, sizeof b->status, "%s", p);
		snprintf(p, sizeof p, "%s/technology", dir);
		rd(b->tech, sizeof b->tech, "%s", p);
		char man[32], mdl[48];
		snprintf(p, sizeof p, "%s/manufacturer", dir);
		rd(man, sizeof man, "%s", p);
		snprintf(p, sizeof p, "%s/model_name", dir);
		rd(mdl, sizeof mdl, "%s", p);
		snprintf(b->model, sizeof b->model, "%s%s%s", man, man[0] && mdl[0] ? " " : "", mdl);
		snprintf(p, sizeof p, "%s/capacity", dir);
		b->capacity = (int)rdnum(p, -1);
		snprintf(p, sizeof p, "%s/cycle_count", dir);
		b->cycles = (int)rdnum(p, -1);
		if (b->cycles == 0)
			b->cycles = -1; /* many batteries say 0 for "not counted" */
		double full, design;
		snprintf(p, sizeof p, "%s/energy_full", dir);
		full = (double)rdnum(p, -1);
		snprintf(p, sizeof p, "%s/energy_full_design", dir);
		design = (double)rdnum(p, -1);
		if (full < 0 || design <= 0) { /* charge (µAh) times the design voltage (µV) */
			snprintf(p, sizeof p, "%s/charge_full", dir);
			double cf = (double)rdnum(p, -1);
			snprintf(p, sizeof p, "%s/charge_full_design", dir);
			double cd = (double)rdnum(p, -1);
			snprintf(p, sizeof p, "%s/voltage_min_design", dir);
			double v = (double)rdnum(p, -1);
			if (cf > 0 && cd > 0 && v > 0) {
				full = cf * v / 1e6;
				design = cd * v / 1e6;
			}
		}
		b->health = full > 0 && design > 0 ? (int)(full * 100 / design + 0.5) : -1;
		if (b->health > 100)
			b->health = 100;
		b->full_wh = full > 0 ? full / 1e6 : 0;
		b->design_wh = design > 0 ? design / 1e6 : 0;
	}
	closedir(d);
}

/* ---- flhw-set ----------------------------------------------------------------------------------------------- */

int hw_helper(char *const args[], char *out, size_t cap)
{
	const char *prog = getenv("FLHW_SET");
	if (!prog || !*prog)
		prog = "/usr/libexec/flhw-set";
	int pfd[2];
	if (pipe2(pfd, O_CLOEXEC) < 0)
		return -1;
	pid_t p = fork();
	if (p < 0) {
		close(pfd[0]);
		close(pfd[1]);
		return -1;
	}
	if (p == 0) {
		signal(SIGCHLD, SIG_DFL);
		int nul = open("/dev/null", O_RDWR);
		dup2(nul, 0);
		dup2(pfd[1], 1);
		dup2(nul, 2);
		char *argv[12];
		int k = 0;
		argv[k++] = (char *)prog;
		for (int i = 0; args[i] && k < 11; i++)
			argv[k++] = args[i];
		argv[k] = NULL;
		execv(prog, argv);
		_exit(errno == ENOENT ? 127 : 126);
	}
	close(pfd[1]);
	size_t n = 0;
	char sink[512];
	for (;;) {
		ssize_t r = out && n + 1 < cap ? read(pfd[0], out + n, cap - 1 - n) : read(pfd[0], sink, sizeof sink);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			break;
		if (out && n + 1 < cap)
			n += (size_t)r;
	}
	if (out)
		out[n] = 0;
	close(pfd[0]);
	int st;
	while (waitpid(p, &st, 0) < 0)
		if (errno != EINTR)
			return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

const char *hw_helper_error(int st)
{
	switch (st) {
	case 1: return _("Not changed: the password was wrong, or the change failed.");
	case 2: return _("Canceled. Nothing was changed.");
	case 3: return _("That was not accepted: check the spelling. Options that the installer sets, or that would open a "
	                 "root shell, and the drivers the computer needs to start cannot be changed here.");
	case 4: return _("Only on an installed system: the live system keeps nothing after a restart.");
	case 5: return _("This driver is built into the kernel; it cannot be kept from loading. A kernel option may "
	                 "turn it off instead.");
	case 77: return _("Your password is needed, but the password dialog (flauth) could not be started. Nothing was changed.");
	case 126: return _("Needs administrator rights: the account has to be in the group seat.");
	case 127: return _("The helper flhw-set is not installed.");
	}
	return _("It did not work (the helper says no).");
}

int hw_adv_read(struct hw_adv *a)
{
	memset(a, 0, sizeof *a);
	static char out[16384];
	char *args[] = {"show", NULL};
	if (hw_helper(args, out, sizeof out) != 0)
		return -1;
	a->helper_ok = 1;
	for (char *sv, *l = strtok_r(out, "\n", &sv); l; l = strtok_r(NULL, "\n", &sv)) {
		if (!strncmp(l, "installed ", 10))
			a->installed = atoi(l + 10);
		else if (!strncmp(l, "extra ", 6))
			snprintf(a->extra, sizeof a->extra, "%s", l + 6);
		else if (!strncmp(l, "block ", 6) && a->nblock < 32)
			snprintf(a->block[a->nblock++], 64, "%.63s", l + 6);
		else if (!strncmp(l, "options ", 8) && a->nopt < 32) {
			const char *v = l + 8;
			size_t k = strcspn(v, " ");
			snprintf(a->opt_mod[a->nopt], 64, "%.*s", (int)(k < 63 ? k : 63), v);
			snprintf(a->opt[a->nopt++], 300, "%.299s", v[k] ? v + k + 1 : "");
		}
	}
	return 0;
}

static void firmware_read(struct hw_info *h)
{
	static char out[16384];
	char *args[] = {"firmware", NULL};
	h->nfw = 0;
	if (hw_helper(args, out, sizeof out) != 0)
		return;
	for (char *sv, *l = strtok_r(out, "\n", &sv); l && h->nfw < 64; l = strtok_r(NULL, "\n", &sv))
		if (!strncmp(l, "fw ", 3))
			snprintf(h->fw_lines[h->nfw++], sizeof h->fw_lines[0], "%.127s", l + 3);
}

/* ---- all of it -------------------------------------------------------------------------------------------- */

static int dev_cmp(const void *a, const void *b)
{
	const struct hw_dev *x = a, *y = b;
	if (x->cat != y->cat)
		return x->cat - y->cat;
	return strcmp(x->addr, y->addr);
}

int hw_scan(struct hw_info *h)
{
	hw_free(h);
	memset(h, 0, sizeof *h);
	scan_overview(h);
	scan_pci(h);
	scan_usb(h);
	scan_block(h);
	scan_input(h);
	bt_names(h);
	firmware_read(h);
	firmware_match(h);
	hw_adv_read(&h->adv);
	scan_batteries(h);
	if (h->ndev)
		qsort(h->dev, (size_t)h->ndev, sizeof *h->dev, dev_cmp);
	for (int i = 0; i < h->ndev; i++)
		if (h->dev[i].cat == HC_GRAPHICS) {
			size_t l = strlen(h->gpu_summary);
			snprintf(h->gpu_summary + l, sizeof h->gpu_summary - l, "%s%s", l ? " + " : "", h->dev[i].name);
		}
	char p[PATH_MAX];
	sys_path(p, sizeof p, "/sys/bus");
	return access(p, F_OK) == 0 ? 0 : -1;
}

void hw_free(struct hw_info *h)
{
	free(h->dev);
	h->dev = NULL;
	h->ndev = 0;
}

static const char *status_text(const struct hw_dev *d)
{
	switch (d->status) {
	case HS_OK: return "driver in use";
	case HS_NODRIVER: return "NO DRIVER";
	case HS_FIRMWARE: return "FIRMWARE MISSING";
	}
	return "-";
}

/* in English on purpose: it is for a bug report or a forum post */
void hw_report(const struct hw_info *h, FILE *f)
{
	char osname[128] = "", build[64] = "";
	FILE *o = fopen("/etc/os-release", "r");
	if (o) {
		char line[256];
		while (fgets(line, sizeof line, o)) {
			line[strcspn(line, "\n")] = 0;
			if (!strncmp(line, "PRETTY_NAME=", 12))
				snprintf(osname, sizeof osname, "%s", line + 12 + (line[12] == '"'));
			else if (!strncmp(line, "BUILD_ID=", 9))
				snprintf(build, sizeof build, "%s", line + 9);
		}
		fclose(o);
		size_t n = strlen(osname);
		if (n && osname[n - 1] == '"')
			osname[n - 1] = 0;
	}
	time_t now = time(NULL);
	char when[64];
	strftime(when, sizeof when, "%Y-%m-%d %H:%M", localtime(&now));
	fprintf(f, "FreeLFS hardware report (made by the Hardware app, %s)\n", when);
	fprintf(f, "System:   %s%s%s\n\n", osname[0] ? osname : "FreeLFS", build[0] ? ", build " : "", build);
	fprintf(f, "Computer: %s\nCPU:      %s (%d cores, %d threads)\nMemory:   %ld MB\nGraphics: %s\n", h->model, h->cpu,
	        h->cores, h->threads, h->mem_mb, h->gpu_summary);
	fprintf(f, "Kernel:   %s\nBoot:     %s%s\n", h->kernel, h->boot,
	        h->secure_boot == 1 ? ", Secure Boot on" : h->secure_boot == 0 ? ", Secure Boot off" : "");
	fprintf(f, "Options:  %s\n", h->cmdline);
	if (h->temp_c >= 0)
		fprintf(f, "CPU temp: %d C\n", h->temp_c);
	for (int i = 0; i < h->nbat; i++) {
		const struct hw_battery *b = &h->bat[i];
		fprintf(f, "Battery %s: %s, %d%% charged, health %d%% (%.1f of %.1f Wh), %d cycles, %s %s\n", b->name, b->status,
		        b->capacity, b->health, b->full_wh, b->design_wh, b->cycles, b->tech, b->model);
	}
	static const char *const cats[HC_N] = {"Graphics", "Wi-Fi", "Network", "Bluetooth", "Sound", "Camera",
	                                       "Disks and card readers", "Keyboard, mouse and touchpad", "USB", "Other devices"};
	for (int c = 0; c < HC_N; c++) {
		int any = 0;
		for (int i = 0; i < h->ndev; i++) {
			const struct hw_dev *d = &h->dev[i];
			if (d->cat != c)
				continue;
			if (!any++)
				fprintf(f, "\n== %s\n", cats[c]);
			fprintf(f, "- %s\n    %s %s%s%s  [%s]", d->name, d->bus, d->addr, d->ids[0] ? "  id " : "", d->ids,
			        status_text(d));
			if (d->driver[0])
				fprintf(f, "  driver %s%s%s", d->driver, d->module[0] && strcmp(d->module, d->driver) ? " (module " : "",
				        d->module[0] && strcmp(d->module, d->driver) ? d->module : "");
			if (d->module[0] && strcmp(d->module, d->driver))
				fputc(')', f);
			if (d->detail[0])
				fprintf(f, "  %s", d->detail);
			fputc('\n', f);
			if (d->fw_missing[0])
				fprintf(f, "    firmware asked for and not found: %s\n", d->fw_missing);
			if (d->modalias[0])
				fprintf(f, "    modalias %s\n", d->modalias);
		}
	}
	if (h->nfw) {
		fprintf(f, "\n== Firmware the kernel asked for and did not find (often harmless: drivers try several versions)\n");
		for (int i = 0; i < h->nfw; i++)
			fprintf(f, "- %s\n", h->fw_lines[i]);
	}
	fprintf(f, "\n== Advanced settings (Hardware app)\n");
	if (!h->adv.helper_ok)
		fprintf(f, "(flhw-set did not answer)\n");
	else if (!h->adv.extra[0] && !h->adv.nblock && !h->adv.nopt)
		fprintf(f, "none\n");
	if (h->adv.extra[0])
		fprintf(f, "extra kernel options: %s\n", h->adv.extra);
	for (int i = 0; i < h->adv.nblock; i++)
		fprintf(f, "blocked driver: %s\n", h->adv.block[i]);
	for (int i = 0; i < h->adv.nopt; i++)
		fprintf(f, "driver options: %s %s\n", h->adv.opt_mod[i], h->adv.opt[i]);
}

int hw_report_save(const struct hw_info *h, char *path, size_t cap)
{
	char dir[PATH_MAX];
	if (fl_user_dir_make("DOCUMENTS", "Documents", dir, sizeof dir) < 0)
		return -1;
	time_t now = time(NULL);
	char stamp[32];
	strftime(stamp, sizeof stamp, "%Y-%m-%d-%H%M", localtime(&now));
	snprintf(path, cap, "%s/hardware-report-%s.txt", dir, stamp);
	FILE *f = fopen(path, "w");
	if (!f)
		return -1;
	hw_report(h, f);
	return fclose(f) == 0 ? 0 : -1;
}
