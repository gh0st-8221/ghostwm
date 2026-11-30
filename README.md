# ghostwm Wayland

Native Wayland compositor written in C with wlroots.

The `wayland-port` branch contains the Wayland implementation. The original X11 implementation remains in `ghostwm.c`.

## Build

The Makefile currently targets wlroots 0.18.

On Arch Linux, install the build dependencies:

```sh
sudo pacman -S --needed base-devel pkgconf wlroots wayland wayland-protocols xkbcommon
```

Build:

```sh
make WLROOTS_PKG=wlroots-0.18
```

Install:

```sh
sudo make install WLROOTS_PKG=wlroots-0.18
```

Start the `ghostwm Wayland` session from a display manager, or launch it from a TTY.

## Configuration

Configuration is read from `~/.config/ghostwm/config.toml`.

Supported settings include:

- `[general]`: `border_width`, `default_width`, `default_height`, `workspaces`
- `[monitors]`: `setup`, `default`
- `[autostart]`: repeated `cmd` values
- `[keys]`: key combinations mapped to commands

The compositor supports native xdg-shell clients, workspaces, tiling and floating placement, directional focus and movement, fullscreen, minimize/restore, keyboard shortcuts, autostart, configuration reload with SIGUSR1, and an XWayland server bootstrap. XWayland window management is not yet at feature parity with native xdg-shell clients.

The Wayland implementation is an initial port. Features that depend on X11-specific behavior, including RandR monitor ordering, DPMS controls, pointer warping, and the original Rofi window-list integration, require Wayland-specific replacements.
