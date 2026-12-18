# flwelcome -- the welcome window shown at login
# SPDX-License-Identifier: Apache-2.0

CC ?= cc
CFLAGS ?= -O2 -g
CFLAGS += -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter
PKGS = flui libpng
PREFIX ?= /usr
SYSCONFDIR ?= /etc
DESTDIR ?=

flwelcome: flwelcome.c
	$(CC) $(CFLAGS) $$(pkg-config --cflags $(PKGS)) $(LDFLAGS) -o $@ $< $$(pkg-config --libs $(PKGS))

install: flwelcome
	install -Dm755 flwelcome $(DESTDIR)$(PREFIX)/bin/flwelcome
	install -Dm644 captain.png $(DESTDIR)$(PREFIX)/share/flwelcome/captain.png
	install -Dm644 icon.png $(DESTDIR)$(PREFIX)/share/pixmaps/flwelcome.png
	install -Dm644 flwelcome.desktop $(DESTDIR)$(PREFIX)/share/applications/flwelcome.desktop
	install -Dm644 flwelcome-autostart.desktop $(DESTDIR)$(SYSCONFDIR)/xdg/autostart/flwelcome.desktop
	install -Dm644 README $(DESTDIR)$(PREFIX)/share/doc/flwelcome/README
	install -Dm644 tour.txt $(DESTDIR)$(PREFIX)/share/doc/flwelcome/tour.txt

clean:
	rm -f flwelcome

.PHONY: install clean
