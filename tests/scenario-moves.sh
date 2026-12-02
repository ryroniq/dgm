#!/bin/sh
# moving windows with every client listed (label crossings, stacking within
# the group; the view follows the moved window's group) and narrowed (within
# the group), transients (not counted toward the cap, urgent when landing out
# of view), the new-group slot, the cap, whole-group moves and splitting
. "$R/tests/lib.sh"
start moves

open a; open b; open c; open d; open e; open f
check "open a..f"                                  "A *fe|^dcba"          ef     f
cmd client_swap 1
check "swap: within a group"                       "A *ef|^dcba"          ef     f
cmd client_swap 1
check "swap: crossing a label is a step, shown"    "A ^e|*fdcba"          abcdf  f
cmd client_swap 1
check "swap: then within the next group"           "A ^e|*dfcba"          abcdf  f
cmd client_swap -1; cmd client_swap -1
check "swap: back across"                          "A *ef|^dcba"          ef     f
cmd client_stack
check "stack: to its group's head, not the list's" "A *fe|^dcba"          ef     f
cmd client_stack
check "stack at the group's head: nothing"         "A *fe|^dcba"          ef     f

cmd group_select 2
check "group_select 2"                                      "A ^fe|*dcba"          abcd   d
cmd toggle_narrow
check "narrow"                                     "G ^fe|*dcba"          abcd   d
cmd client_swap -1
check "narrowed swap at the group's head: nothing" "G ^fe|*dcba"          abcd   d
cmd client_select 4
check "client_select 4"                            "G ^fe|*dcba"          abcd   a
cmd focusstack 1
check "narrowed focusstack wraps"                   "G ^fe|*dcba"          abcd   d

open t d
check "a transient joins its parent's group"       "G ^fe|*dtcba"         abcdt  t
open u f
check "one for a hidden group's window: urgent"    "G ^fu!e|*dtcba"       abcdt  t
cmd client_select_urg
check "client_select_urg: its group"          "G *fue|^dtcba"        efu    u
cmd group_select 0
check "group_select 0"                              "G ^fue|*dtcba"        abcdt  t
cmd group_select 10
check "past the last group: the new-group slot"    "G fue|^dtcba|*"      ""     ""
open g
check "a window there starts a group"              "G fue|^dtcba|*g"     g      g
cmd group_select 2; open x
check "at the cap: its own group in front"         "G fue|*x|^dtcba|g"   x      x
close x
check "closing it returns to the group"            "G fue|*dtcba|g"      abcdt  t

cmd group_swap 1
check "group_swap +1"                              "G fue|g|*dtcba"      abcdt  t
cmd group_stack 1
check "group_stack +1: to the front"               "G *dtcba|fue|g"      abcdt  t

cmd client_select 3
check "client_select 3"                            "G *dtcba|fue|g"      abcdt  c
cmd client_split
check "client_split: its own group in front"       "G *c|^dtba|fue|g"    c      c
cmd client_split
check "client_split on a group of 1: nothing"      "G *c|^dtba|fue|g"    c      c
cmd group_select 0
check "group_select 0: the rest"                  "G ^c|*dtba|fue|g"    abdt   t
close c
check "closing the split-off group"                "G *dtba|fue|g"       abdt   t

cmd toggle_narrow
check "every client listed again"                  "A *dtba|fue|g"       abdt   t
open v e
check "a dialog for another group's window: urgent" "A *dtba|fuev!|g"    abdt   t
cmd client_select_urg
check "to its group"                          "A ^dtba|*fuev|g"     efuv   v

stop
