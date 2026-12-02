#!/bin/sh
# banish_pointer: the pointer goes to the selected monitor's corners, in the
# order top-left, top-right, bottom-left, bottom-right, then round again.
# no windows are open, so hovering can't move focus
. "$R/tests/lib.sh"
start pointer

# checkptr DESC X Y
checkptr() {
	eval "$(xdotool getmouselocation --shell)"
	if [ "$X,$Y" = "$2,$3" ]; then
		printf 'ok   %-46s %s,%s\n' "$1" "$X" "$Y"
	else
		fail "$(printf '%-46s at %s,%s, want %s,%s' "$1" "$X" "$Y" "$2" "$3")"
	fi
}

xdotool mousemove 600 350
cmd banish_pointer
checkptr "from mid-screen: top-left"        0    0
cmd banish_pointer
checkptr "then top-right"                   1199 0
cmd banish_pointer
checkptr "then bottom-left"                 0    699
cmd banish_pointer
checkptr "then bottom-right"                1199 699
cmd banish_pointer
checkptr "and round to top-left"            0    0

stop
