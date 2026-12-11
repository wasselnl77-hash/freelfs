/* A virtual laptop lid for the m34 tests: a uinput device with the switch SW_LID. It reads lines from the FIFO given as
 * argument: "1" closes the lid, "0" opens it, "q" ends. Run as root in the guest (/dev/uinput).
 * SPDX-License-Identifier: MIT */
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/uinput.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void emit(int fd, int type, int code, int val)
{
	struct input_event e = {0};
	e.type = type;
	e.code = code;
	e.value = val;
	if (write(fd, &e, sizeof e) < 0)
		perror("write");
}

int main(int argc, char **argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: lid FIFO\n");
		return 2;
	}
	int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (fd < 0) {
		perror("/dev/uinput");
		return 1;
	}
	ioctl(fd, UI_SET_EVBIT, EV_SW);
	ioctl(fd, UI_SET_SWBIT, SW_LID);
	struct uinput_setup us = {0};
	us.id.bustype = BUS_VIRTUAL;
	us.id.vendor = 0x1234;
	us.id.product = 0x5678;
	strcpy(us.name, "FreeLFS test lid switch");
	if (ioctl(fd, UI_DEV_SETUP, &us) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
		perror("uinput setup");
		return 1;
	}
	puts("lid ready");
	fflush(stdout);
	int f = open(argv[1], O_RDWR);
	char c;
	while (f >= 0 && read(f, &c, 1) == 1) {
		if (c == '1' || c == '0') {
			emit(fd, EV_SW, SW_LID, c == '1');
			emit(fd, EV_SYN, SYN_REPORT, 0);
			printf("lid %s\n", c == '1' ? "closed" : "opened");
			fflush(stdout);
		} else if (c == 'q') {
			break;
		}
	}
	ioctl(fd, UI_DEV_DESTROY);
	return 0;
}
