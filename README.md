# ghostwm Wayland

Native Wayland compositor in C using wlroots 0.18. The original X11 window manager remains available in `ghostwm.c`; this branch builds the Wayland compositor as the default executable.

## Features

- Native xdg-shell windows and XWayland windows
- Tiling and floating layouts
- Up to nine independent workspaces per output
- Directional focus and window movement
- Fullscreen, minimize, close and floating toggle
- Multi-output support, output ordering and directional output selection
- Server-side colored borders
- Alt+left drag to move and Alt+right drag to resize floating windows
- Rofi-based Alt-Tab switcher for native Wayland and XWayland windows
- Keyboard shortcuts, autostart and SIGUSR1 configuration reload
- Output-management protocol for `wlr-randr` and `kanshi`
- Output-power-management protocol and idle display timeout
- Native Wayland cursor handling and focus-follows-mouse
- Layer-shell panels and backgrounds with exclusive-zone work-area support
- Foreign-toplevel integration for taskbars and window switchers
- Session locking, idle inhibition and keyboard-shortcut inhibition
- XDG activation, fractional scaling, viewporter, presentation-time and primary-selection protocols
- XKB layout selection through the standard `XKB_DEFAULT_*` environment variables

## Build on Arch Linux

Install the build tools and wlroots dependencies:

```sh
sudo pacman -S --needed base-devel git meson ninja pkgconf wayland wayland-protocols libxkbcommon libinput libdrm pixman libseat libdisplay-info libliftoff libxcb xorg-xwayland
```

The compositor targets wlroots 0.18.2. If `pkg-config --exists wlroots-0.18` fails, build and install that version:

```sh
sh scripts/build-wlroots-0.18.sh
```

Generate the wlroots protocol headers and build:

```sh
git clone --depth 1 https://github.com/swaywm/wlr-protocols.git /tmp/wlr-protocols
WLR_PROTOCOLS_DIR=/tmp/wlr-protocols make WLROOTS_PKG=wlroots-0.18
```

Install:

```sh
sudo make install WLROOTS_PKG=wlroots-0.18
```

The installed session is named `ghostwm Wayland`. Select it in your display manager. To start from a TTY, log in on a text console and run `ghostwm-wayland` from a seat-enabled session.

## Configuration

The compositor reads `~/.config/ghostwm/config.toml`. A complete example is in [config.example.toml](config.example.toml).

- `[general]`: `border_width`, `default_width`, `default_height`, `workspaces`, `sleep_timeout`
- `[colors]`: `bg`, `fg`, `border`, `focus` as quoted hexadecimal values
- `[monitors]`: `setup`, `default`, `order`
- `[autostart]`: one quoted `cmd` per command
- `[keys]`: quoted key combinations mapped to commands

The `monitors.setup` command can invoke `wlr-randr` or `kanshi`. The compositor exposes the output-management protocol so these tools can configure output modes and positions. `monitors.order` accepts output names or resolutions separated by commas or spaces.

Supported commands:

```text
fullscreen
minimize
close-window
alt-tab
toggle-tiling
toggle-floating
focus-left
focus-right
focus-up
focus-down
move-left
move-right
move-up
move-down
workspace N
move-to-workspace N
focus-monitor TARGET
send-to-monitor TARGET
```

Monitor targets can be output names, one-based indices, resolutions such as `2560x1440`, or `left`, `right`, `up`, `down`, `next`, and `prev`.

Reload configuration without restarting:

```sh
pkill -USR1 ghostwm-wayland
```

## Runtime requirements

- A working DRM/seat session or a wlroots-supported nested backend
- XWayland for legacy X11 applications
- Rofi for the window switcher
- `wlr-randr` or `kanshi` for interactive output configuration

The CI build uses Debian's wlroots 0.18 development package and verifies that the compositor starts with a headless backend and publishes its Wayland protocol globals. A real GPU/seat session is still needed for hardware-specific validation.
