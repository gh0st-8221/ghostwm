CC ?= cc
PREFIX ?= /usr/local
BINDIR = $(DESTDIR)$(PREFIX)/bin
WAYLAND_SESSIONS = $(DESTDIR)$(PREFIX)/share/wayland-sessions
WLROOTS_PKG ?= wlroots-0.18
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Werror=implicit-function-declaration -Werror=return-type -DWLR_USE_UNSTABLE $(shell pkg-config --cflags $(WLROOTS_PKG) wayland-server xkbcommon)
LDLIBS = $(shell pkg-config --libs $(WLROOTS_PKG) wayland-server xkbcommon) -lm

all: ghostwm-wayland

ghostwm-wayland: ghostwm-wayland.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS) $(LDLIBS)

install: ghostwm-wayland
	install -Dm755 ghostwm-wayland $(BINDIR)/ghostwm-wayland
	install -Dm644 ghostwm-wayland.desktop $(WAYLAND_SESSIONS)/ghostwm-wayland.desktop

uninstall:
	rm -f $(BINDIR)/ghostwm-wayland $(WAYLAND_SESSIONS)/ghostwm-wayland.desktop

clean:
	rm -f ghostwm-wayland

.PHONY: all install uninstall clean
