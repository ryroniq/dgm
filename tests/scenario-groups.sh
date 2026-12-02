#!/bin/sh
# growing groups, the cap, the screen showing curgrp, narrow, incnclient,
# stacking within a narrowed group, closing, returning to the previous group,
# curgrp following focus (every change of it making the group left the
# previous one), moving a window to another group or a new one, and the
# new-group slot key
. "$R/tests/lib.sh"
start groups

open a; open b; open c; open d; open e
check "open a..e: grow up to tile's cap of 4"   "A *e|^dcba"   e     e
cmd group_select 2
check "group_select 2: shown"                   "A ^e|*dcba"   abcd  d
cmd toggle_narrow
check "toggle_narrow"                           "G ^e|*dcba"   abcd  d
cmd incnclient -1
check "incnclient -1: the last member splits"   "G ^e|*dcb|a"  bcd   d
cmd focusstack -1
check "focusstack -1 wraps narrowed"             "G ^e|*dcb|a"  bcd   b
cmd client_stack
check "client_stack: the group's head"          "G ^e|*bdc|a"  bcd   b
close c
check "close c"                                 "G ^e|*bd|a"   bd    b
cmd group_select 0
check "group_select 0: the previous"             "G *e|^bd|a"   e     e
cmd toggle_narrow
check "toggle_narrow: every client listed"        "A *e|^bd|a"   e     e
cmd incnclient 1
check "incnclient +1: the next group's first"   "A *eb|^d|a"   be    e
cmd client_select 3
check "focusing another group's window shows it" "A ^eb|*d|a"  d     d
open z
check "a new window joins the focused group"    "A ^eb|*zd|a"  dz    z
cmd focusstack -1
check "focus across a label: prev set too"      "A *eb|^zd|a"  be    b
cmd group_select 0
check "group_select 0: its latest window"        "A ^eb|*zd|a"  dz    z

# client_move_group, the view following the window
cmd client_move_group 3
check "to the 3rd group's head"               "A eb|^d|*za"  az    z
cmd client_move_group 4
check "to the 4th, past the last: a new group" "A eb|d|^a|*z" z     z
cmd client_move_group 1
check "back to the 1st, its group dissolves"   "A *zeb|d|a"   bez   z
cmd client_move_group 1
check "into its own group: nothing"             "A *zeb|d|a"   bez   z

cmd group_new
check "group_new: the slot"                 "A ^zeb|d|a|*" ""    ""
cmd focusstack 1
check "no window there: focusstack, nothing"         "A ^zeb|d|a|*" ""    ""
open y
check "a window there starts a group"           "A ^zeb|d|a|*y" y    y

cmd group_select 1
check "group_select 1"                                   "A *zeb|d|a|^y" bez  z
cmd client_move_group INT_MAX
check "to a new group (INT_MAX)"             "A ^eb|d|a|y|*z"  z  z
cmd client_move_group INT_MAX
check "again, alone and last: nothing"          "A ^eb|d|a|y|*z"  z  z
cmd group_select 3
cmd client_move_group INT_MAX
check "alone mid-list: its group moves to the end" "A eb|d|y|^z|*a" a  a
close a
check "closing the last group's last: the slot" "A eb|d|y|^z|*"  ""  ""

stop
