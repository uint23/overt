CC = cc
CFLAGS = -std=c99 -Wall -Wextra -Os -D_POSIX_C_SOURCE=200809L
PREFIX = /usr/local
BINDIR = $(PREFIX)/bin

all: overt

overt:
	$(CC) $(CFLAGS) overt.c -o overt

clean:
	rm -f overt

install: overt
	mkdir -p $(BINDIR)
	cp -f overt $(BINDIR)
	chmod 755 $(BINDIR)/overt

uninstall:
	rm -f $(BINDIR)/overt

.PHONY: all clean install uninstall
