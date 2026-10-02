#!/bin/sh
# growing groups, the cap, the screen showing curgrp, narrow, incnclient,
# stacking within a narrowed group, closing, returning to the previous group,
# curgrp following focus (every change of it making the group left the
# previous one), normalize, moving a window to another group or a new one,
# and the new-group slot key
. "$R/tests/lib.sh"
start groups

open a; open b; open c; open d; open e
check "open a..e: grow up to tile's cap of 4"   "A *e|^dcba"   e     e
key super+w
check "Mod+w: the 2nd group shown"              "A ^e|*dcba"   abcd  d
key super+backslash
check "Mod+backslash: narrow"                   "G ^e|*dcba"   abcd  d
key super+ctrl+j
check "incnclient -1: the last member splits"   "G ^e|*dcb|a"  bcd   d
key super+shift+l
check "narrowed client_stack: the group's tail" "G ^e|*cbd|a"  bcd   d
close c
check "close c"                                 "G ^e|*bd|a"   bd    d
key super+Tab
check "Mod+Tab: the previous group"             "G *e|^bd|a"   e     e
key super+backslash
check "Mod+backslash again: every client listed" "A *e|^bd|a"  e     e
key super+ctrl+k
check "incnclient +1: the next group's first"   "A *eb|^d|a"   be    e
key super+3
check "focusing another group's window shows it" "A ^eb|*d|a"  d     d
open z
check "a new window joins the focused group"    "A ^eb|*zd|a"  dz    z
key super+k
check "k across a label: that group, prev set"  "A *eb|^zd|a"  be    b
key super+Tab
check "Mod+Tab: back, its latest window"        "A ^eb|*zd|a"  dz    z
key super+shift+minus
check "normalize on a consistent list: nothing" "A ^eb|*zd|a"  dz    z

# Mod+Shift+group key: client_move_group, the view following the window
key super+shift+e
check "Mod+Shift+e: z to the 3rd group's head"  "A eb|^d|*za"  az    z
key super+shift+r
check "Mod+Shift+r: past the last, a new group" "A eb|d|^a|*z" z     z
key super+shift+q
check "Mod+Shift+q: back, its group dissolves"  "A *zeb|d|a"   bez   z
key super+shift+q
check "into its own group: nothing"             "A *zeb|d|a"   bez   z

key super+equal
check "Mod+equal: the new-group slot"           "A ^zeb|d|a|*" ""    ""
key super+j
check "no window there: j does nothing"         "A ^zeb|d|a|*" ""    ""
open y
check "a window there starts a group"           "A ^zeb|d|a|*y" y    y

key super+q
check "Mod+q"                                   "A *zeb|d|a|^y" bez  z
key super+shift+equal
check "Mod+Shift+equal: z to a new group"       "A ^eb|d|a|y|*z"  z  z
key super+shift+equal
check "again, alone and last: nothing"          "A ^eb|d|a|y|*z"  z  z
key super+e
key super+shift+equal
check "alone mid-list: its group moves to the end" "A eb|d|y|^z|*a" a  a
close a
check "closing the last group's last: the slot" "A eb|d|y|^z|*"  ""  ""

stop
