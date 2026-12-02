#!/bin/sh
# the class filter: selecting, cycling and reordering classes; the screen
# shows the current group's windows of the class only; new windows and
# dialogs under the filter; the filter with narrow; the fallback when the
# current class's last window closes, down to having no classes left
. "$R/tests/lib.sh"
start classes

open a "" X; open b "" X; open c "" Y; open d "" Z
checkcls "open a b (X), c (Y), d (Z)"               "A X Y Z"        abcd  d
cmd toggle_class
checkcls "toggle_class: the focused window's class" "C X Y *Z"       d     d
cmd class_select 1
checkcls "class_select 1: in the group"             "C *X Y ^Z"      ab    b
cmd toggle_class
checkcls "toggle_class again: off"                  "A *X Y ^Z"      abcd  b
cmd client_select 1
cmd toggle_class
checkcls "on: the focused one's, not the last one"  "C ^X Y *Z"      d     d
cmd class_select 1
checkcls "class_select 1 again"                     "C *X Y ^Z"      ab    b
cmd class_adjacent 1
checkcls "class_adjacent +1: the next class"        "C ^X *Y Z"      c     c
cmd class_adjacent -1
checkcls "class_adjacent -1: the previous class"    "C *X ^Y Z"      ab    b
cmd class_select 3
checkcls "class_select 3"                           "C ^X Y *Z"      d     d

open e "" X
checkcls "a new window switches to its class"       "C *X Y ^Z"      e     e
check    "past the cap: its own group, shown alone" "C *e|^dcba"     e     e
open t e T
checkcls "a dialog of another class stays hidden"   "C *X Y ^Z T"    e     e
checkurgent "and is marked urgent"                  t
open f "" W
checkcls "a new class"                              "C ^X Y Z T *W"  f     f
cmd class_stack 1
checkcls "class_stack +1: to the front"             "C *W ^X Y Z T"  f     f
cmd class_swap 1
checkcls "class_swap +1"                            "C ^X *W Y Z T"  f     f

close f
checkcls "current class gone: the previous one"     "C *X Y Z T"     e     e
cmd group_select 2
check    "the 2nd group's windows of the class"    "C ^et!|*dcba"   ab    b
cmd class_select 2
cmd group_select 1
check    "a group without the class: nothing shown" "C *et!|^dcba"   ""    ""
checkbadge "its label is drawn alone, where it is"  1
cmd group_select 2
cmd class_select 1
cmd toggle_class
check    "toggle_class: the filter goes"            "A ^et!|*dcba"   abcd  b
cmd toggle_class
check    "and back, on the same class"              "C ^et!|*dcba"   ab    b
cmd toggle_narrow
check    "narrowed: both filters"                   "CG ^et!|*dcba"  ab    b
cmd class_select 2
check    "a class while narrowed: both stay"        "CG ^et!|*dcba"  c     c
cmd class_select 1
checkcls "the class's latest in the group"          "CG *X ^Y Z T"   ab    b
cmd toggle_narrow
check    "toggle_narrow: narrow goes, class stays"  "C ^et!|*dcba"   ab    b
cmd toggle_class
check    "toggle_class: every client again"         "A ^et!|*dcba"   abcd  b

# with the filter off, the class commands act on the focused window's class,
# not on curcls (the last class viewed)
cmd client_select 3
check    "focus d, of class Z"                      "A ^et!|*dcba"   abcd  d
cmd class_swap 1
checkcls "class_swap +1: Z, not X"                  "A *X ^Y T Z"    abcd  d
cmd class_stack 1
checkcls "class_stack +1: Z to the front"           "A Z *X ^Y T"    abcd  d
cmd class_stack -1
checkcls "class_stack -1: and to the end"           "A *X ^Y T Z"    abcd  d
cmd class_adjacent 1
checkcls "class_adjacent: the filter on, for Z"     "C ^X Y T *Z"    d     d
cmd class_adjacent 1
checkcls "past the last class: the filter off"      "A ^X Y T *Z"    abcd  d

cmd class_select 1
close t; close d
checkcls "other classes gone, Z the previous too"   "C *X Y"         ab    b
cmd class_select 2
checkcls "class_select 2"                           "C ^X *Y"        c     c
close c
checkcls "gone again, the previous one"             "C *X"           ab    b
close a; close b; close e
checkcls "no classes left: the filter is off"       "A"              ""    ""

stop
