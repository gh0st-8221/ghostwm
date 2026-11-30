CC ?= cc
PREFIX ?= /usr/local
BINDIR = $(DESTDIR)$(PREFIX)/bin
WAYLAND_SESSIONS = $(DESTDIR)$(PREFIX)/share/wayland-sessions
WLROOTS_PKG ?= wlroots-0.18
CFLAGS ?= -O2
WLROOTS_INCLUDEDIR ?= $(shell pkg-config --cflags-only-I $(WLROOTS_PKG) | tr ' ' '\n' | sed -n 's/^-I//p' | grep '/wlroots' | head -n1)
WAYLAND_PROTOCOLS_DIR ?= $(shell pkg-config --variable=pkgdatadir wayland-protocols)
WLR_PROTOCOLS_DIR ?= /usr/share/wlr-protocols
PROTOCOLS_DIR ?= build/protocols
CFLAGS += -I$(PROTOCOLS_DIR) -std=c11 -Wall -Wextra -Wpedantic -Werror=implicit-function-declaration -Werror=return-type -DWLR_USE_UNSTABLE $(shell pkg-config --cflags $(WLROOTS_PKG) wayland-server xkbcommon)
LDLIBS = $(shell pkg-config --libs $(WLROOTS_PKG) wayland-server xkbcommon) -lm

all: protocols ghostwm-wayland

protocols:
	WAYLAND_PROTOCOLS_DIR=$(WAYLAND_PROTOCOLS_DIR) WLR_PROTOCOLS_DIR=$(WLR_PROTOCOLS_DIR) sh ./scripts/gen-protocol-headers.sh $(PROTOCOLS_DIR) $(WLROOTS_INCLUDEDIR)

ghostwm-wayland: ghostwm-wayland.c | protocols
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS) $(LDLIBS)

install: ghostwm-wayland
	install -Dm755 ghostwm-wayland $(BINDIR)/ghostwm-wayland
	install -Dm644 ghostwm-wayland.desktop $(WAYLAND_SESSIONS)/ghostwm-wayland.desktop

uninstall:
	rm -f $(BINDIR)/ghostwm-wayland $(WAYLAND_SESSIONS)/ghostwm-wayland.desktop

clean:
	rm -f ghostwm-wayland
	rm -rf $(PROTOCOLS_DIR)

.PHONY: all install uninstall clean protocols
