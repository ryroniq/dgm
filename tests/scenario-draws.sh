#!/bin/sh
# bars are drawn once per burst of events (markbar/flushbars): an action
# draws each bar it changes exactly once. with two monitors, a focus change
# still draws both, since either may show the selection
. "$R/tests/lib.sh"
start draws 2

# checkdraws DESC WANT KEY...: press KEY..., expect WANT bars drawn
checkdraws() {
	desc=$1 want=$2
	shift 2
	before=$(barval draws)
	key "$@"
	got=$(( $(barval draws) - before ))
	if [ "$got" = "$want" ]; then
		printf 'ok   %-46s %s draw(s)\n' "$desc" "$got"
	else
		fail "$(printf '%-46s %s draw(s), want %s' "$desc" "$got" "$want")"
	fi
}

open a; open b; open c
checkdraws "focus change: both monitors' bars"      2 super+j
checkdraws "client_swap: the selected bar"          1 super+shift+j
checkdraws "Mod+q: both bars (focus)"               2 super+q
checkdraws "incnclient splitting sel off: both (focus)" 2 super+ctrl+j
checkdraws "narrow: both bars (focus)"              2 super+apostrophe
checkdraws "a class: both bars (focus)"             2 super+F1
checkdraws "split: the selected bar"                1 super+n

# dragging a tiled window past the snap distance floats it mid-drag; the bar
# (its floating mark) must be drawn then, not on release
key super+apostrophe
key super+ctrl+apostrophe
key super+w
id=$ID_c
x=$(xwininfo -id $id | awk '/Absolute upper-left X/ { print $4 }')
y=$(xwininfo -id $id | awk '/Absolute upper-left Y/ { print $4 }')
xdotool mousemove $((x + 50)) $((y + 50)); sleep 0.3
before=$(barval draws)
xdotool keydown super mousedown 1; sleep 0.2
xdotool mousemove $((x + 150)) $((y + 150)); sleep 0.3
during=$(( $(barval draws) - before ))
xdotool mouseup 1 keyup super; sleep 0.3
if [ "$during" -ge 1 ]; then
	printf 'ok   %-46s %s draw(s)\n' "drag floats a window: drawn before release" "$during"
else
	fail "drag floats a window: bar not drawn before release"
fi

stop
