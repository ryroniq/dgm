#!/bin/sh
# moving windows with every client listed (label crossings, whole-list
# stacking; the view follows the moved window's group) and narrowed (within
# the group), transients (not counted toward the cap, urgent when landing out
# of view), the new-group slot, the cap, whole-group moves and splitting
. "$R/tests/lib.sh"
start moves

open a; open b; open c; open d; open e; open f
check "open a..f"                                  "A *fe|^dcba"          ef     f
key super+shift+j
check "swap: within a group"                       "A *ef|^dcba"          ef     f
key super+shift+j
check "swap: crossing a label is a step, shown"    "A ^e|*fdcba"          abcdf  f
key super+shift+j
check "swap: then within the next group"           "A ^e|*dfcba"          abcdf  f
key super+shift+k; key super+shift+k
check "swap: back across"                          "A *ef|^dcba"          ef     f
key super+shift+l
check "stack to the tail: the last group"          "A ^e|*dcbaf"          abcdf  f
key super+shift+h
check "stack to the head: group 0"                 "A *fe|^dcba"          ef     f

key super+w
check "Mod+w"                                      "A ^fe|*dcba"          abcd   d
key super+backslash
check "narrow"                                     "G ^fe|*dcba"          abcd   d
key super+shift+k
check "narrowed swap at the group's head: nothing" "G ^fe|*dcba"          abcd   d
key super+l
check "Mod+l: the group's last"                    "G ^fe|*dcba"          abcd   a
key super+j
check "narrowed j wraps within the group"          "G ^fe|*dcba"          abcd   d

open t d
check "a transient joins its parent's group"       "G ^fe|*dtcba"         abcdt  t
open u f
check "one for a hidden group's window: urgent"    "G ^fu!e|*dtcba"       abcdt  t
key super+period
check "Mod+period: to the urgent one's group"      "G *fue|^dtcba"        efu    u
key super+Tab
check "Mod+Tab: back"                              "G ^fue|*dtcba"        abcdt  t
key super+m
check "past the last group: the new-group slot"    "G fue|^dtcba|*"      ""     ""
open g
check "a window there starts a group"              "G fue|^dtcba|*g"     g      g
key super+w; open x
check "at the cap: its own group in front"         "G fue|*x|^dtcba|g"   x      x
close x
check "closing it returns to the group"            "G fue|*dtcba|g"      abcdt  t

key super+shift+i
check "group_swap +1"                              "G fue|g|*dtcba"      abcdt  t
key super+shift+y
check "group_stack +1: to the front"               "G *dtcba|fue|g"      abcdt  t

key super+3
check "Mod+3: the group's 3rd window"              "G *dtcba|fue|g"      abcdt  c
key super+minus
check "client_split: its own group in front"       "G *c|^dtba|fue|g"    c      c
key super+minus
check "client_split on a group of 1: nothing"      "G *c|^dtba|fue|g"    c      c
key super+Tab
check "Mod+Tab: back to the rest"                  "G ^c|*dtba|fue|g"    abdt   t
close c
check "closing the split-off group"                "G *dtba|fue|g"       abdt   t

key super+backslash
check "every client listed again"                  "A *dtba|fue|g"       abdt   t
open v e
check "a dialog for another group's window: urgent" "A *dtba|fuev!|g"    abdt   t
key super+period
check "Mod+period: to its group"                   "A ^dtba|*fuev|g"     efuv   v

stop
