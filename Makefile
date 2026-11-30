CC ?= cc
PKG_CONFIG ?= pkg-config
PREFIX ?= /usr/local
BINDIR = $(DESTDIR)$(PREFIX)/bin
WAYLAND_SESSIONS = $(DESTDIR)$(PREFIX)/share/wayland-sessions
WLROOTS_PKG ?= wlroots-0.18
CFLAGS ?= -O2
WLROOTS_INCLUDEDIR ?= $(shell $(PKG_CONFIG) --cflags-only-I $(WLROOTS_PKG) 2>/dev/null | tr ' ' '\n' | sed -n 's/^-I//p' | grep '/wlroots' | head -n1)
WAYLAND_PROTOCOLS_DIR ?= $(shell $(PKG_CONFIG) --variable=pkgdatadir wayland-protocols 2>/dev/null)
WLR_PROTOCOLS_DIR ?= /usr/share/wlr-protocols
PROTOCOLS_DIR ?= build/protocols
PKG_CFLAGS = $(shell $(PKG_CONFIG) --cflags $(WLROOTS_PKG) wayland-server xkbcommon 2>/dev/null)
PKG_LIBS = $(shell $(PKG_CONFIG) --libs $(WLROOTS_PKG) wayland-server xkbcommon 2>/dev/null)
CFLAGS += -I$(PROTOCOLS_DIR) -std=c11 -Wall -Wextra -Wpedantic -Werror=implicit-function-declaration -Werror=return-type -DWLR_USE_UNSTABLE $(PKG_CFLAGS)
LDLIBS = $(PKG_LIBS) -lm

all: ghostwm-wayland

check-deps:
	@command -v $(PKG_CONFIG) >/dev/null 2>&1 || { printf '%s\n' 'Missing pkg-config. Install it with: sudo pacman -S --needed pkgconf' >&2; exit 1; }
	@$(PKG_CONFIG) --exists $(WLROOTS_PKG) || { printf '%s\n' 'Missing $(WLROOTS_PKG). Install build dependencies, then run: sh scripts/build-wlroots-0.18.sh' >&2; exit 1; }
	@$(PKG_CONFIG) --exists wayland-server xkbcommon wayland-protocols || { printf '%s\n' 'Missing Wayland development packages. Install: sudo pacman -S --needed wayland wayland-protocols libxkbcommon' >&2; exit 1; }
	@test -n "$(WLROOTS_INCLUDEDIR)" -a -d "$(WLROOTS_INCLUDEDIR)/wlr" || { printf '%s\n' 'Could not locate wlroots headers. Check the wlroots pkg-config installation.' >&2; exit 1; }
	@test -d "$(WAYLAND_PROTOCOLS_DIR)" || { printf '%s\n' 'Could not locate wayland-protocols XML files. Install the wayland-protocols package.' >&2; exit 1; }
	@test -d "$(WLR_PROTOCOLS_DIR)" || { printf '%s\n' 'Missing wlr-protocols XML files. Run: git clone --depth 1 https://github.com/swaywm/wlr-protocols.git /tmp/wlr-protocols, then build with WLR_PROTOCOLS_DIR=/tmp/wlr-protocols.' >&2; exit 1; }

protocols: check-deps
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

.PHONY: all check-deps install uninstall clean protocols
