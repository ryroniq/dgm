# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

**dgm** (Dynamic Group Manager) is a personal fork of [suckless dwm](https://dwm.suckless.org) 6.8, patched with the relevant upstream bugfixes and then redesigned: stock dwm's tags are gone. Windows are grouped automatically by their position in the client list into **groups**, and separately by `WM_CLASS` into **classes**. Each monitor always shows one group in its own layout, while the taskbar lists every window (or, narrowed, only that group's); a class filter narrows both. `dgm.c` is heavily diverged from stock dwm — patches from suckless.org/patches won't apply, and generic dwm docs don't describe its behavior.

### Design principle

The point of the group design is *automaticness*, the way dwm's layouts are automatic: the user decides as little as possible (mainly the order of windows) and the window manager does the rest. Manual bookkeeping — assigning/deassigning tags, creating/merging/splitting workspaces, OR-ing tag views — is exactly what this fork moved away from (my several earlier forks turned out to be hard for me to use, as I'm bad at managing and remembering tags and workspaces). Prefer rules the WM applies by itself; manual commands and operations are only as fallbacks (`client_split`, `group_new` are such fallbacks).

In practice there are one to three groups at hand for the work in progress; an interruption or a new idea means opening a window or picking up an existing group and bringing it to the front, and so on. So the central operation is **bringing something to the front**, like dwm's zoom: `client_stack` (to its group's head) and `group_stack` (the group to the head of the list). Everything else is convenience.

## Build & test

```sh
make              # builds ./dgm (copies config.def.h -> config.h on first build only)
make clean install
make test         # unit tests of group.h (grouptest.c), no X needed
make xtest        # headless tests of the real dgm under Xvfb (tests/)
```

- `config.h` is generated from `config.def.h` **only if it doesn't already exist** (it's `.gitignore`d). After editing `config.def.h`, `rm config.h` or your changes are silently ignored. The tests always build against `config.def.h`, never `config.h`.
- `config.def.h` is `config.ryroniq.h` (my own config, for the draft Ryroniq layout: `deflayer ry1` in `/etc/kanata/ryroniq2.kbd`, translated through its `defsrc`) with the base-layer letter keys translated to the qwerty keys at the same physical positions; everything else is the same. Keep the two in step: a binding changed in one gets the same change, at the same position, in the other. The key layout is still changing, so this file names commands, not keys; see `config.def.h` for the bindings.
- `make dist` runs `make clean` first, which deletes the built `./dgm` and objects.

### Unit tests: `make test`

`grouptest.c` links `group.h` (and `util.c`) against minimal stand-in `Client`/`Monitor` types, built with `-fsanitize=address,undefined`. Lists are written as `"ab|c|de"` (letters are clients in list order, `|` separates groups; the rendering marks curgrp `*`, prevgrp `^`, and the new-group slot as a last `|*` or a lone `*`). Every check also asserts `grp_check()`, and teardown must free every group (LeakSanitizer). Any change to `group.h` needs matching tests here.

### Headless tests: `make xtest`

`tests/run.sh` builds dgm from the tree with `config.def.h`, `-DDEBUG` and sanitizers into a temp dir, then runs every `tests/scenario-*.sh`, each against its own Xvfb (display picked with `-displayfd`). `SCENARIOS="tests/scenario-bar.sh ..." sh tests/run.sh` runs a subset. Needs `Xvfb`, `xdotool`, `xprop`, `xwininfo`; `scrot` for optional bar screenshots; and `st` on `$PATH` (the bar scenario's middle clicks spawn it). Logs are kept in the temp dir only when something fails.

- `tests/lib.sh` has the helpers: `open NAME [PARENT [CLASS]]` maps a `tests/mkwin` client (title NAME, class CLASS or NAME, optionally transient for PARENT), `adopt NAME` tracks a window another program mapped (e.g. a spawned `st`), `close`, `cmd FUNC [ARG]` (presses the key bound to that command in `config.def.h`, e.g. `cmd group_swap -1`; `run.sh` derives the table from the preprocessed `keys[]`, so scenarios survive layout changes; a command without a binding fails the check), `key` (a raw xdotool key), `clickbar REGION [BUTTON]`, and assertions `check` (groups + visible windows + focus), `checkmons`, `checkcls`, `checkbar`, `checkshown`, `checkbadge` (which taskbar group label is the current group's), `checkurgent`.
- Assertions read state that a `-DDEBUG` build publishes on the root window once `flushbars()` has drawn the dirty bars (`debugstate()` in `dgm.c`): `_DGM_DEBUG_GROUPS` (selmon's groups in grouptest's notation after the view's filters `A` none / `G` narrow / `C` class / `CG` both, `!` after urgent clients, `BROKEN` if `grp_check` fails, a shown client isn't listed, or the selection isn't shown), `_DGM_DEBUG_MONS` (every monitor, `>` on selmon), `_DGM_DEBUG_CLASSES`, and `_DGM_DEBUG_BAR` (the x edges `buttonpress` hit-tests, including the taskbar's group labels with the current one marked `*`, the params shown, and a bar draw counter). Clicks are aimed with these edges, so tests don't depend on font widths. None of this exists in normal builds.
- `stop` quits dgm through its key binding (`cmd quit`) and fails on a non-zero exit or a real sanitizer report. Where `ptrace` is blocked, LeakSanitizer can't run at exit; that's reported as a skipped leak check, not a failure.
- Multiple monitors: this Xvfb places every Xinerama screen at the origin, and dgm merges identical geometries, so `start NAME 2` makes screens of different sizes (800x600, 700x500) that overlap. Fine for group/focus/visibility checks, not for pointer positions across monitors.
- **Not covered:** monitor removal in `updategeom()` (Xvfb's screens are fixed at startup), and `banish_pointer` on a monitor that isn't at the origin.

Add or update a scenario for any behavior change; expected values are the verified results, so a failing check means either a regression or an intended change to record.

## Source layout

- `dgm.c` — everything X- and event-related: handlers, layouts, bar, commands (single TU).
- `group.h` — the group bookkeeping, **free of X** so `grouptest.c` can link it. `static inline` `grp_*` functions. It requires the includer to define `LayoutParams`, `Client` (`next`, `group`, `istransient`), `Monitor` (`clients`, `curgrp`, `prevgrp`), `ecalloc()` and `INT_MAX` before including it; `dgm.c` includes it right after `struct Monitor`.
- `drw.c`/`drw.h`, `util.c`/`util.h` — stock.
- `config.def.h` — the only config file.
- `grouptest.c`, `tests/` — see above.

### Code conventions

- Every function in `dgm.c` has a `static` prototype in the declaration list, and definitions are in alphabetical order (`main` last), like stock dwm. Only `main` is exported; keep it that way (`nm dgm.o`).
- Naming: this fork's own bindable commands (`const Arg *` functions bound in `keys[]`/`buttons[]`) are `snake_case` (`client_split`, `group_new`, `class_adjacent` …); ones kept from stock dwm keep their stock camelCase names even though they're just as bindable (`focusstack`, `setmfact`, `movemouse` …). Internal helpers also use stock-style names (`viewgroup`, `layoutgroup`, `markbar`). Never start a file-scope name with `_` — those are reserved in C.
- Never call `drawbar()` directly: call `markbar(m)` (or `markbar(NULL)` for all monitors). `run()` calls `flushbars()` once the event queue is empty, so each bar is drawn once per burst of events; the move/resize drag loops flush at the end of every iteration since they don't return to `run()`. `scenario-draws.sh` pins the number of draws per action.

## Groups

A group is a **contiguous run** of a monitor's client list whose clients share one `Group` (`struct Group { LayoutParams params; int n; }`). Group order is list order; there's no separate list of groups. The first member is where tiling puts the master, but params belong to the group, never to a client — which window leads never changes the layout.

- `Monitor.curgrp` is the current group, `prevgrp` the previous one (for `group_select` 0); both are pointers, so they keep meaning the same group when others change. `curgrp == NULL` is the **new-group slot**: an empty view after the last group, where the next window starts a new group.
- **All membership changes go through `grp_link()`/`grp_leave()`** (or the rules built on them in `group.h`). They keep each group one run and `n` equal to its members; `grp_leave` frees a group once empty and moves `curgrp`/`prevgrp` off it (an emptied curgrp becomes the group that followed it). Relinking clients by hand breaks contiguity. `grp_check()` verifies the invariant: every unit test asserts it and the debug build reports `BROKEN` when it fails. Since the tests have shown the invariant holds, there's no repair command (the former `group_normalize`); a `BROKEN` is a bug to fix where it happens.
- `Group.n` counts every member; `grp_size()` excludes transients and is what the bar shows and the grow cap uses.

Rules (all in `group.h` unless noted):

- **New window** (`attach()` → `grp_attach`): joins `curgrp` at its head while `grp_size < growmax` of the group's layout (per layout in `layouts[]`), else starts a group of 1 with `default_lt_params` *in front of* curgrp, which becomes prevgrp — so closing that new group's last window returns to the original. On the new-group slot it starts a group at the end. curgrp is always the focused window's group (below).
- **Transients** (managed `WM_TRANSIENT_FOR` parent): join the parent's group right after it (`grp_attach_after`), flagged `istransient`, not counted by `grp_size`. Orphaned dialogs and dialog-type windows without a parent are deliberately left alone as ordinary floating windows.
- A new window that lands **out of view** (e.g. a dialog for a window in another group or class) is marked urgent and not selected (`manage()`; selecting it would drag curgrp along); the urgent jump (`showclient`, `client_select_urg` or clicking the bar's urgent list) goes to the window's **group**, switching the class filter to its class if that's on.
- `client_split`: the window gets its own group in front of its old one (copying its params). `client_move_group` (with a group key's index, or `INT_MAX` for a new group): to another group's head or a new group at the end; a sole member takes its whole group along instead, keeping its params. `incnclient` (also bar params clicks) moves the boundary with the next group by one client — nothing moves in the list. `group_stack`/`group_swap` move a whole group (`> 0` to the front / with the next); `class_stack`/`class_swap` do the same to a class in the class list (see Classes).
- Moving windows (`client_stack`, `client_swap`) works on the listed clients: narrowed within the group. With every client listed, crossing a group label is one step of its own (the window joins the neighbouring group at the near end without moving); with the class filter the window lands next to its neighbour and takes its group. `client_stack` always moves to the head/tail of the window's own group, narrowed or not (`grp_stack`'s `whole` mode, to the whole list's ends, is unused). The view follows the moved window's group.
- **curgrp follows the selection** (`followsel()`, from `focus()` and `arrange()`, before `showhide`): focusing a listed client of another group shows that group, and new windows join the focused window's group. **Every change of curgrp makes the group left prevgrp** (`setcurgrp()`; `grp_attach`/`grp_split` do the same themselves), whether by a group key or by `focusstack` across a label. `group_adjacent` stops at the last group: the slot is entered only deliberately (`group_new`, the group keys past the end, `client_move_group`).

## Views

There are no view modes. The screen always shows **curgrp** in its own layout (`curlayout()`; monocle stands in on the empty slot), and `layoutgroup()` — what the bar shows and setlayout/setmfact/incnclient edit — is always curgrp. Two independent per-monitor flags filter, each turned on and off by its own commands, plus `hidden` ("show desktop", which hides and unlists everything until a view command clears it):

- `narrow` — the taskbar lists only curgrp's clients, so focusstack/client_select/the moves stay within the group.
- `classview` — only `curcls`'s clients are shown and listed: the screen is curgrp ∩ curcls ("double filtering"). The `group_*` and `class_*` commands have bindings of their own and work the same whatever the filter.

`isvisible()` is "on screen" (curgrp, class filter); `islisted()` is "in the taskbar and reachable by the window keys" (narrow, class filter). **Every shown client is listed, and the selection is always shown** — `debuggroups()` reports `BROKEN` otherwise. `focus()` accepts any listed client and falls back to the most recently focused shown one.

- `toggle_narrow` (also a left click on the current group's label): un-narrows if narrowed (`view_all`, also a right click on a group label), else narrows. It never touches the class filter.
- `toggle_class`: turns the class filter on for the focused window's class (`viewclass()`, so the selection and curgrp stay; nothing without a selection) or off (`class_off`); it never touches narrow. `class_off` (a right click on the class list) only turns it off. Class keys (`class_select`, a left click on a class) turn it on via `viewclass()`.
- `viewgroup()` switches curgrp and focuses the group's most recently focused shown client; it leaves the flags alone. Group keys and `client_move_group` never narrow.
- `viewclass()` turns the class filter on and focuses the class's most recently focused listed client, moving curgrp to its group.

## Classes

`struct Class` is a list of `WM_CLASS` buckets in creation order. `crules[]` in `config.def.h` can merge real classes into one bucket via `rename` (e.g. `st-256color` → `st`) — a merge, not just a label. `curcls`/`prevcls` per monitor; `releaseclass()` frees an emptied class and falls back to prevcls, then the first class, then turns the class filter off. A new non-transient window under the class filter switches the filter to its class.

The class commands act on `classtarget()`: `curcls` under the class filter, else the focused window's class (`curcls` is then just the last class viewed, so it isn't used). With the filter off, `class_adjacent` turns it on for that class (the first class without a selection); with it on, it steps to the neighbouring class and turns the filter off past either end of the class list. `class_stack` (`> 0` to the front, `< 0` to the end) and `class_swap` reorder the class list and never touch the filter.

## The bar

`drawbar()` draws, left to right: class list (with `<`/`>` scroll arrows past `BAR_CLASS_MAX`), the current group's label **only while narrowed** (`x_group`), urgent list, layout symbol + group size (`n / growmax` when the layout has a cap) + mfact of curgrp, status text, then the taskbar: `<`/`>` arrows (drawn in `SchemeGroup` while curgrp's run is scrolled past them), and per entry a group label where the group changes (and on the first entry; **only while not narrowed**), a number label from `clabels[]` and the title (the selected one's in `SchemeGroup`, or `SchemeTransient` for a transient). Either way curgrp's label is the badge, inverted `SchemeGroup` with a 1px gap after it, so it also shows whether the view is narrowed by where it is. Narrowed it stays in one place, so it takes the wheel (`group_adjacent`); taskbar labels move as groups change, so the wheel on them does what it does on the tasks (`ClkClientList`, focusstack). Unnarrowed, the entries from the badge to the next label are exactly the windows on screen. A current group with no listed entries (the new-group slot, or a group without clients of the filtered class) gets its badge alone at its place in the list, between the neighbouring groups' entries or after the last for the slot (`drawemptylabel()`, `x_empty_l`..`x_empty`; the scroll centers there). On the slot the layout region is empty, so unnarrowed the first taskbar label sits right after the classes, where the narrowed label would be.

Colors: the badge, the selected title and the taskbar arrows are always `SchemeGroup` (blue); the class list is `SchemeClass` (emerald), with the current class inverted while the class filter is on. Only the focused border follows the filter (`SCHEME_INDEX`: `SchemeGroup`, or `SchemeClass` with the class filter on). The selected number label is inverted neutral (`SchemeClntLbl`), an urgent one inverted `SchemeUrgent`.

While drawing, `drawbar()` records each region's right x edge in the `Monitor` (`x_*` fields and the `classclick`/`urgentclick`/`clientclick` arrays, per monitor; `clientclick[].lx` is the right edge of an entry's group label). `buttonpress()` hit-tests those in the same order — **the two must stay in lockstep**: add or reorder a region in one, change the other, and extend `debugstate()`/`scenario-bar.sh`. Buttons per region are in `buttons[]` (`ClkClass`, `ClkGroup`, `ClkLayout`, `ClkLayoutParam`, `ClkClientList`, `ClkClientWin`). A group label click first goes to that group, then: Button1 on the current group's label toggles narrow (handled in `buttonpress()`), other buttons go through `buttons[]` as `ClkGroup`. Left clicks on class entries, arrows and urgent entries, task left/right clicks, and the status click are handled in `buttonpress()` itself; a task middle click first switches to the task's group, then goes through `buttons[]`.

## Other fork specifics

- `reload()` exits with `EXIT_RELOAD` (1); restarting on that code is up to a wrapper loop (e.g. in `.xinitrc`). `quit()` refuses while any window is open.
- `view_all_spawn` (middle click on the class list) un-narrows (the class filter stays, switching to the new window's class) and starts a terminal at the head of the list as its own group, which is shown; recognized by `_NET_WM_PID` (`front_pid`); programs that don't set it just attach normally.
- `banish_pointer` cycles the pointer through the selected monitor's corners.
- `dmenucmd` runs `mydmenu`, a custom dmenu not in this repo; `termcmd` is `st`.
