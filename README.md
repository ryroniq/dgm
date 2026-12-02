# dgm - dynamic group manager

dgm (Dynamic Group Manager) is an extremely fast, small, and dynamic window
manager for X.

This is a personal fork of dwm 6.8 without tags. Windows are grouped
automatically: by their position in the window list into groups, which grow
as windows open in them, and by `WM_CLASS` into classes. Each monitor shows
the focused window's group in its layout, while the bar lists every window,
or only the group's when narrowed; a class filter narrows both to one class.
The point is to decide as little as possible yourself — mainly the order of
windows — and let the window manager do the rest, the way dwm's layouts
already automate arranging windows on screen.

The design follows how the work actually goes: usually one to three groups
are at hand for whatever is in progress. When an interruption or a new idea
comes, you open a window or pick up an existing group and bring it to the
front; when that's done or something else comes up, you pick up the next one
and repeat. So the one operation dgm really needs is **bringing things to
the front**, as Mod+Return does for a window in stock dwm: in dgm it moves a
window to the head of its group, and the same works for a whole group in the
list. Everything else (switching between neighbouring groups, narrowing the
bar, the class filter, reordering) is convenience on top of that.

`dgm.1` describes the behavior and default keys, `CLAUDE.md` the design and
code, and `config.def.h` the bindings, which differ substantially from stock
dwm's.

## Requirements

In order to build dgm you need the Xlib header files.

## Installation

Edit `config.mk` to match your local setup (dgm is installed into
the `/usr/local` namespace by default).

Afterwards enter the following command to build and install dgm (if
necessary as root):

```sh
make clean install
```

`config.h` is generated from `config.def.h` only if it doesn't already
exist, so after editing `config.def.h` run `rm config.h` (or `make clean`)
before rebuilding, or your changes will be silently ignored.

## Testing

```sh
make test     # unit tests of the group bookkeeping, no X needed
make xtest    # dgm itself under a headless Xvfb server
```

`make xtest` needs Xvfb, xdotool, xprop, xwininfo and st (see `tests/run.sh`).

## Running dgm

Add the following line to your `.xinitrc` to start dgm using startx:

```sh
exec dgm
```

In order to connect dgm to a specific display, make sure that
the `DISPLAY` environment variable is set correctly, e.g.:

```sh
DISPLAY=foo.bar:1 exec dgm
```

(This will start dgm on display `:1` of the host `foo.bar`.)

In order to display status info in the bar, you can do something
like this in your `.xinitrc`:

```sh
while xsetroot -name "`date` `uptime | sed 's/.*,//'`"
do
	sleep 1
done &
exec dgm
```

## Configuration

The configuration of dgm is done by creating a custom `config.h`
and (re)compiling the source code.
