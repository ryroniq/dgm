# Helpers for tests/scenario-*.sh, sourced after run.sh exported R and OUT.
#
# Windows are named by single letters; each is a tests/mkwin client titled
# by its name, of the class given to `open` or else its name. `check`
# compares three things against what the scenario expects:
#   groups   dgm's _DGM_DEBUG_GROUPS: the view's filters (A none, G narrow,
#            C the class filter, CG both), then client names in list order, '|' between groups, '*' curgrp (a last "|*", or "*"
#            alone: the new-group slot), '^' prevgrp, '!' after an urgent
#            client; "BROKEN" marks a list that failed grp_check, a window
#            shown but not listed, or a focus that isn't shown
#   visible  the names of the windows on screen, sorted (dgm hides windows by
#            moving them to negative x)
#   focus    the name of the focused window, empty for none

NAMES=
FAILS=0

# start NAME [SCREENS]: with SCREENS > 1, that many Xinerama screens, one
# dgm monitor each. Xvfb puts every screen at the origin and dgm merges
# identical geometries, so their sizes differ (800x600, 700x500, ...); they
# overlap, which the group/focus checks don't mind. the pointer starts on
# the first
start() {
	SCENARIO=$1
	echo "== $SCENARIO"
	LOG=$OUT/$SCENARIO
	if [ "${2:-1}" -gt 1 ]; then
		screens="+xinerama"
		i=0
		while [ $i -lt $2 ]; do
			screens="$screens -screen $i $((800 - 100 * i))x$((600 - 100 * i))x24"
			i=$((i + 1))
		done
	else
		screens="-screen 0 1200x700x24"
	fi
	Xvfb -displayfd 3 $screens -nolisten tcp 3>"$LOG.display" 2>/dev/null &
	XVFB=$!
	while [ ! -s "$LOG.display" ]; do sleep 0.1; done
	export DISPLAY=:$(cat "$LOG.display")
	xdotool mousemove 10 10   # dgm picks its first selected monitor by the pointer
	# terminals dgm spawns (st) run a plain sh, so no prompt retitles them
	SHELL=/bin/sh ENV= ASAN_OPTIONS=detect_leaks=1 "$OUT/dgm" 2>"$LOG.dgm.log" &
	DGM=$!
	sleep 1
}

stop() {
	for n in $NAMES; do
		eval "kill \$PID_$n 2>/dev/null"
	done
	sleep 0.5
	cmd quit   # cleanup(), then LeakSanitizer
	sleep 1
	if kill -0 $DGM 2>/dev/null; then
		fail "dgm did not quit"
		kill $DGM
	elif ! wait $DGM; then
		fail "dgm exited with an error"
	fi
	if grep -qE 'ERROR: (AddressSanitizer|LeakSanitizer)|runtime error:' "$LOG.dgm.log"; then
		fail "sanitizer report in $LOG.dgm.log"
	elif grep -q 'ptrace appears to be blocked' "$LOG.dgm.log"; then
		# LeakSanitizer inspects the exiting process with ptrace; where that's
		# blocked, the leak check just doesn't run: nothing checked, nothing found
		echo "note: leak check skipped, ptrace is blocked here"
	fi
	kill $XVFB 2>/dev/null
	wait 2>/dev/null
	echo "   $FAILS failure(s)"
	[ $FAILS = 0 ]
}

fail() {
	FAILS=$((FAILS + 1))
	echo "FAIL $*"
}

# open NAME [PARENT [CLASS]]: map a window, transient for PARENT's if that
# isn't empty, of class CLASS (by default its own name)
open() {
	parent=
	[ -n "$2" ] && parent=$(eval echo \$ID_$2)
	MKWIN_CLASS="${3:-$1}" "$OUT/mkwin" "$1" $parent >"$LOG.id.$1" &
	eval "PID_$1=$!"
	NAMES="$NAMES $1"
	sleep 0.4
	eval "ID_$1=\$(cat \"\$LOG.id.$1\")"
}

# adopt NAME [TITLE]: track a window another program mapped, like open does:
# the first mapped one titled TITLE (default st) that isn't tracked yet
adopt() {
	i=0
	while [ $i -lt 50 ]; do
		for id in $(xdotool search --onlyvisible --name "^${2:-st}\$" 2>/dev/null); do
			case " $ADOPTED " in *" $id "*) continue ;; esac
			ADOPTED="$ADOPTED $id"
			eval "ID_$1=$id PID_$1=$(xdotool getwindowpid $id)"
			NAMES="$NAMES $1"
			sleep 0.3
			return
		done
		sleep 0.1
		i=$((i + 1))
	done
	fail "no new window titled ${2:-st} appeared"
}

close() {
	eval "kill \$PID_$1"
	NAMES=$(echo "$NAMES" | sed "s/ $1\b//")
	sleep 0.4
}

key() {
	xdotool key "$@"
	sleep 0.3
}

# cmd FUNC [ARG]: press the key bound to FUNC in config.def.h, with ARG as
# its argument ({.i = -1}: -1, {0}: 0; any binding of FUNC without ARG), so
# the scenarios don't depend on the layout of the keys
cmd() {
	k=$(awk -v f="$1" -v a="$2" '$1 == f && (a == "" || $2 == a) { print $3; exit }' "$OUT/keys")
	if [ -z "$k" ]; then
		fail "no key bound to $*"
		return
	fi
	key "$k"
}

groups() {
	xprop -root _DGM_DEBUG_GROUPS | sed -n 's/^[^"]*"\(.*\)"$/\1/p'
}

# every monitor's groups, in brackets, '>' marking the selected monitor
mons() {
	xprop -root _DGM_DEBUG_MONS | sed -n 's/^[^"]*"\(.*\)"$/\1/p'
}

# the view's filters, then the classes in bar order, '*' current, '^' previous
classes() {
	xprop -root _DGM_DEBUG_CLASSES | sed -n 's/^[^"]*"\(.*\)"$/\1/p'
}

# barval KEY: one value of the bar as dgm hit-tests it (see debugstate in
# dgm.c): c t g (comma-separated right edges of class entries, task entries
# and the taskbar's group labels, the current group's marked '*'), C G l p
# s (right edges of the class part, the group label after it while narrowed,
# layout symbol, params and status), cl cr tl tr (right edges of the class list's and taskbar's scroll
# arrows), lt n mf (the params shown), draws (bars drawn so far)
barval() {
	xprop -root _DGM_DEBUG_BAR | sed -n 's/^[^"]*"\(.*\)"$/\1/p' |
		tr ' ' '\n' | sed -n "s/^$1=//p"
}

# clickbar REGION [BUTTON]: click just inside the right edge of a bar region:
# cN, tN or gN for the Nth class entry, task entry or group label, else a
# barval key (C G l p s, or cl cr tl tr for the scroll arrows)
clickbar() {
	case $1 in
	c[0-9]*) x=$(barval c | cut -d, -f${1#c}) ;;
	t[0-9]*) x=$(barval t | cut -d, -f${1#t}) ;;
	g[0-9]*) x=$(barval g | cut -d, -f${1#g} | tr -d '*') ;;
	*)       x=$(barval $1) ;;
	esac
	xdotool mousemove $((x - 3)) 5 click ${2:-1}
	sleep 0.3
}

visible() {
	for n in $NAMES; do
		x=$(xwininfo -id $(eval echo \$ID_$n) | awk '/Absolute upper-left X/ { print $4 }')
		[ "${x#-}" = "$x" ] && echo $n
	done | sort | tr -d '\n'
}

focused() {
	xdotool getwindowfocus getwindowname 2>/dev/null
}

# check DESC GROUPS VISIBLE FOCUS
check() {
	_check "$1" "$(groups)" "$2" "$3" "$4"
}

# checkmons DESC MONS VISIBLE FOCUS: like check, with every monitor's groups
checkmons() {
	_check "$1" "$(mons)" "$2" "$3" "$4"
}

# checkcls DESC CLASSES VISIBLE FOCUS: like check, with the classes
checkcls() {
	_check "$1" "$(classes)" "$2" "$3" "$4"
}

# checkbar DESC KEY WANT: one barval
checkbar() {
	got=$(barval $2)
	if [ "$got" = "$3" ]; then
		printf 'ok   %-46s %s=%s\n' "$1" "$2" "$got"
	else
		fail "$(printf '%-46s %s=\"%s\", want \"%s\"' "$1" "$2" "$got" "$3")"
	fi
}

# checkshown DESC KEY: the bar region KEY is drawn (its barval isn't 0)
checkshown() {
	got=$(barval $2)
	if [ "${got:-0}" != 0 ]; then
		printf 'ok   %-46s %s=%s\n' "$1" "$2" "$got"
	else
		fail "$(printf '%-46s %s not drawn' "$1" "$2")"
	fi
}

# checkbadge DESC N: the Nth group label in the taskbar is the current
# group's (0: none is)
checkbadge() {
	got=$(barval g | tr , '\n' | grep -n '^\*' | cut -d: -f1)
	if [ "${got:-0}" = "$2" ]; then
		printf 'ok   %-46s badge=%s\n' "$1" "${got:-0}"
	else
		fail "$(printf '%-46s badge %s, want %s (g=%s)' "$1" "${got:-0}" "$2" "$(barval g)")"
	fi
}

# checkurgent DESC NAME: NAME is marked urgent
checkurgent() {
	case $(groups) in
	*"$2!"*) printf 'ok   %-46s %s!\n' "$1" "$2" ;;
	*)       fail "$(printf '%-46s %s not urgent: %s' "$1" "$2" "$(groups)")" ;;
	esac
}

# _check DESC GOT WANT VISIBLE FOCUS
_check() {
	v=$(visible) f=$(focused)
	if [ "$2" = "$3" ] && [ "$v" = "$4" ] && [ "$f" = "$5" ]; then
		printf 'ok   %-46s %s\n' "$1" "$2"
	else
		fail "$(printf '%-46s groups \"%s\" visible \"%s\" focus \"%s\"' "$1" "$2" "$v" "$f")"
		printf '     %-46s want   \"%s\" visible \"%s\" focus \"%s\"\n' "" "$3" "$4" "$5"
	fi
}

# a screenshot of the bar, for looking at by hand
bar() {
	scrot -o -a 0,0,1200,22 "$LOG.bar-$1.png" 2>/dev/null || true
}
