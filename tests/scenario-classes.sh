#!/bin/sh
# the class filter: selecting, cycling and reordering classes; the screen
# shows the current group's windows of the class only; new windows and
# dialogs under the filter; the filter with narrow; the fallback when the
# current class's last window closes, down to having no classes left
. "$R/tests/lib.sh"
start classes

open a "" X; open b "" X; open c "" Y; open d "" Z
checkcls "open a b (X), c (Y), d (Z)"               "A X Y Z"        abcd  d
key super+ctrl+apostrophe
checkcls "toggle_class: the focused window's class" "C X Y *Z"       d     d
key super+F1
checkcls "Mod+F1: the 1st class, in the group"      "C *X Y ^Z"      ab    b
key super+ctrl+apostrophe
checkcls "toggle_class again: off"                  "A *X Y ^Z"      abcd  b
key super+1
key super+ctrl+apostrophe
checkcls "on: the focused one's, not the last one"  "C ^X Y *Z"      d     d
key super+F1
checkcls "Mod+F1 again"                             "C *X Y ^Z"      ab    b
key super+i
checkcls "Mod+i: the next class"                    "C ^X *Y Z"      c     c
key super+Tab
checkcls "Mod+Tab: the previous class"              "C *X ^Y Z"      ab    b
key super+o
checkcls "Mod+o: the last class"                    "C ^X Y *Z"      d     d

open e "" X
checkcls "a new window switches to its class"       "C *X Y ^Z"      e     e
check    "past the cap: its own group, shown alone" "C *e|^dcba"     e     e
open t e T
checkcls "a dialog of another class stays hidden"   "C *X Y ^Z T"    e     e
checkurgent "and is marked urgent"                  t
open f "" W
checkcls "a new class"                              "C ^X Y Z T *W"  f     f
key super+shift+p
checkcls "class_stack +1: to the front"             "C *W ^X Y Z T"  f     f
key super+shift+i
checkcls "class_swap +1"                            "C ^X *W Y Z T"  f     f

close f
checkcls "current class gone: the previous one"     "C *X Y Z T"     e     e
key super+w
check    "Mod+w: the group's windows of the class"  "C ^et!|*dcba"   ab    b
key super+F2
key super+q
check    "a group without the class: nothing shown" "C *et!|^dcba"   ""    ""
checkbadge "its label is drawn alone, where it is"  1
key super+w
key super+F1
key super+ctrl+apostrophe
check    "toggle_class: the filter goes"            "A ^et!|*dcba"   abcd  b
key super+ctrl+apostrophe
check    "and back, on the same class"              "C ^et!|*dcba"   ab    b
key super+apostrophe
check    "narrowed: both filters"                   "CG ^et!|*dcba"  ab    b
key super+F2
check    "a class while narrowed: both stay"        "CG ^et!|*dcba"  c     c
key super+F1
checkcls "the class's latest in the group"          "CG *X ^Y Z T"   ab    b
key super+apostrophe
check    "Mod+apostrophe: narrow goes, class stays" "C ^et!|*dcba"   ab    b
key super+ctrl+apostrophe
check    "toggle_class: every client again"         "A ^et!|*dcba"   abcd  b

key super+F1
close t; close d
checkcls "other classes gone"                       "C *X ^Y"        ab    b
key super+F2
checkcls "Mod+F2"                                   "C ^X *Y"        c     c
close c
checkcls "gone again, the previous one"             "C *X"           ab    b
close a; close b; close e
checkcls "no classes left: the filter is off"       "A"              ""    ""

stop
