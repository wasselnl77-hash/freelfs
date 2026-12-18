/* hw.h -- what the Hardware app knows about the computer, read from /sys and /proc (no root needed), plus the
 * firmware lines and advanced settings flhw-set gives.
 * SPDX-License-Identifier: Apache-2.0 */
#ifndef FLHW_HW_H
#define FLHW_HW_H
#include <stdio.h>

enum hw_cat {
	HC_GRAPHICS, HC_WIRELESS, HC_NETWORK, HC_BLUETOOTH, HC_AUDIO, HC_CAMERA, HC_STORAGE, HC_INPUT, HC_USB, HC_OTHER,
	HC_N
};

enum hw_status {
	HS_OK,        /* a driver is in use */
	HS_NODRIVER,  /* no driver took the device */
	HS_FIRMWARE,  /* the driver is missing a firmware file and the device does not work */
	HS_INFO,      /* nothing to say (a disk, a keyboard) */
};

struct hw_dev {
	int cat, status;
	char name[160];      /* "Realtek RTL8852BE Wi-Fi 6 (802.11ax)" */
	char bus[12];        /* "PCI", "USB", "NVMe", "SATA", "SD", "I2C", "PS/2", "Platform" */
	char addr[40];       /* 0000:02:00.0, 1-3, nvme0n1 */
	char ids[24];        /* vendor:device, "10ec:b852" */
	char driver[48];     /* the driver in use; "" none */
	char module[48];     /* its kernel module (empty when built in) */
	char modalias[200];
	char detail[96];     /* "238 GiB", "wlan0", "hci0" */
	char fw_missing[200];/* firmware files the kernel asked for and did not find, "a.bin, b.bin" */
	char sys[256];       /* the device's directory in /sys */
};

struct hw_battery {
	char name[16], status[24], tech[16], model[64];
	int capacity;        /* % charged, -1 unknown */
	int health;          /* % of the design capacity left, -1 unknown */
	int cycles;          /* -1 unknown */
	double full_wh, design_wh;
};

/* the advanced settings flhw-set reports */
struct hw_adv {
	int installed;       /* 0 on the live system: nothing can be changed */
	char extra[640];
	char block[32][64];
	int nblock;
	char opt_mod[32][64], opt[32][300];
	int nopt;
	int helper_ok;       /* flhw-set answered */
};

struct hw_info {
	char model[160], vendor[96], cpu[160], kernel[96], boot[32], gpu_summary[200];
	int cores, threads, secure_boot; /* secure_boot: 1 on, 0 off, -1 unknown (not UEFI) */
	long mem_mb;
	int temp_c;          /* the CPU's temperature, -1 unknown */
	struct hw_dev *dev;
	int ndev;
	struct hw_battery bat[4];
	int nbat;
	char fw_lines[64][128]; /* "DEVICE FILE" from flhw-set firmware */
	int nfw;
	struct hw_adv adv;
	char cmdline[1024];  /* /proc/cmdline */
};

const char *hw_cat_name(int cat);            /* translated */
const char *hw_cat_icon(int cat);            /* a flflat.h icon name */
int hw_scan(struct hw_info *h);              /* 0, or -1 when /sys could not be read; $FLHW_ROOT prefixes every path */
void hw_free(struct hw_info *h);
int hw_adv_read(struct hw_adv *a);           /* runs flhw-set show; 0 when it answered */
/* the helper: flhw-set ARGS (NULL ended), output into out (may be NULL). The exit status, or -1. $FLHW_SET replaces the
 * program (tests). */
int hw_helper(char *const args[], char *out, size_t cap);
const char *hw_helper_error(int status);     /* translated, for a non-zero status */
void hw_report(const struct hw_info *h, FILE *f); /* the plain-text report, everything incl. the advanced details */
int hw_report_save(const struct hw_info *h, char *path, size_t cap); /* into ~/Documents; 0 and the path */

#endif
