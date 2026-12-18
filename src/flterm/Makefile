# flterm -- the FreeLFS terminal
# SPDX-License-Identifier: Apache-2.0

CC ?= cc
CFLAGS ?= -O2 -g
CFLAGS += -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter
PKGS = flui
PREFIX ?= /usr
DESTDIR ?=

OBJS = main.o term.o keys.o boxdraw.o

flterm: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) $$(pkg-config --libs $(PKGS)) -lutil

%.o: %.c flterm.h
	$(CC) $(CFLAGS) $$(pkg-config --cflags $(PKGS)) -c -o $@ $<

# The emulator and the key/mouse encoders against byte strings (no window, no flui; keys.c needs only the
# xkbcommon keysym header). XKB_INC: where xkbcommon/xkbcommon-keysyms.h is (the rootfs when the host has none).
XKB_INC ?= $(HOME)/freelfs-work/rootfs-x86_64/usr/include
SAN ?= -fsanitize=address,undefined -fno-sanitize-recover=undefined
check: test-term test-box
	./test-term
	./test-box

test-term: test-term.c term.c keys.c flterm.h
	$(CC) -std=c17 -D_GNU_SOURCE -g -O1 $(SAN) -Wall -Wextra -Wno-unused-parameter -I$(XKB_INC) -o $@ test-term.c term.c keys.c

test-box: test-box.c boxdraw.c boxdraw.h
	$(CC) -std=c17 -D_GNU_SOURCE -g -O1 $(SAN) -Wall -Wextra -Wno-unused-parameter -o $@ test-box.c boxdraw.c

install: flterm
	install -Dm755 flterm $(DESTDIR)$(PREFIX)/bin/flterm
	install -Dm644 flterm.desktop $(DESTDIR)$(PREFIX)/share/applications/flterm.desktop
	install -Dm644 README $(DESTDIR)$(PREFIX)/share/doc/flterm/README

clean:
	rm -f flterm test-term test-box $(OBJS)

.PHONY: install clean check
