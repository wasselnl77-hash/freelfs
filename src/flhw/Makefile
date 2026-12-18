# flhw -- the Hardware app, and flhw-set, its privileged helper
# SPDX-License-Identifier: Apache-2.0

CC ?= cc
CFLAGS ?= -O2 -g
CFLAGS += -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-format-truncation
PKGS = flui
PREFIX ?= /usr
DESTDIR ?=

all: flhw flhw-set

flhw: flhw.o hw.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ flhw.o hw.o $$(pkg-config --libs $(PKGS))

%.o: %.c hw.h
	$(CC) $(CFLAGS) $$(pkg-config --cflags $(PKGS)) -c -o $@ $<

flhw-set: flhw-set.c flauth-check.h
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ flhw-set.c

check: flhw-set.c
	tests/set-test.sh

install: all
	install -Dm755 flhw $(DESTDIR)$(PREFIX)/bin/flhw
	# setuid root for the group seat: the recipe's owner= line sets 4750 root:seat
	install -Dm755 flhw-set $(DESTDIR)$(PREFIX)/libexec/flhw-set
	install -Dm644 flhw.desktop $(DESTDIR)$(PREFIX)/share/applications/flhw.desktop
	install -Dm644 README $(DESTDIR)$(PREFIX)/share/doc/flhw/README

clean:
	rm -f flhw flhw-set *.o

.PHONY: all check install clean
