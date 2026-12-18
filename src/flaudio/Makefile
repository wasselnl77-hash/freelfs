# flaudio -- choose the sound output by hand (jack detection that never fires)
# SPDX-License-Identifier: Apache-2.0

CC ?= cc
CFLAGS ?= -O2 -g
CFLAGS += -std=c17 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter
PREFIX ?= /usr
DESTDIR ?=

flaudio: flaudio.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

# no PipeWire needed: parses the real pw-dump of an HP 255 G10 (ALC236) and runs set against fake pw-cli / wpctl;
# also checks that the copies of the client (src/flpanel, src/flsettings) are the same file
check: flaudio
	python3 -I tests/check.py ./flaudio
	cmp audioout.h.in ../flpanel/audioout.h
	cmp audioout.h.in ../flsettings/audioout.h

install: flaudio
	install -Dm755 flaudio $(DESTDIR)$(PREFIX)/bin/flaudio
	install -Dm644 README $(DESTDIR)$(PREFIX)/share/doc/flaudio/README

clean:
	rm -f flaudio

.PHONY: check install clean
