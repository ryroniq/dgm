#!/bin/sh
# the class filter: selecting, cycling and reordering classes; the screen
# shows the current group's windows of the class only; new windows and
# dialogs under the filter; the filter with narrow; the fallback when the
# current class's last window closes, down to having no classes left
. "$R/tests/lib.sh"
start classes

open a "" X; open b "" X; open c "" Y; open d "" Z
checkcls "open a b (X), c (Y), d (Z)"               "A X Y Z"        abcd  d
key super+shift+1
checkcls "Mod+Shift+1: the 1st class, in the group" "C *X Y Z"       ab    b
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
key super+shift+y
checkcls "class_stack +1: to the front"             "C *W ^X Y Z T"  f     f
key super+shift+i
checkcls "class_swap +1"                            "C ^X *W Y Z T"  f     f

close f
checkcls "current class gone: the previous one"     "C *X Y Z T"     e     e
key super+w
check    "Mod+w: the group's windows of the class"  "C ^et!|*dcba"   ab    b
key super+shift+2
key super+q
check    "a group without the class: nothing shown" "C *et!|^dcba"   ""    ""
checkbadge "its label is drawn alone, where it is"  1
key super+w
key super+shift+1
key super+backslash
check    "Mod+backslash: the filter goes"           "A ^et!|*dcba"   abcd  b
key super+backslash
key super+shift+2
check    "narrowed, then a class: both filters"     "CG ^et!|*dcba"  c     c
key super+shift+1
checkcls "the class's latest in the group"          "CG *X ^Y Z T"   ab    b
key super+backslash
check    "Mod+backslash: both go"                   "A ^et!|*dcba"   abcd  b

key super+shift+1
close t; close d
checkcls "other classes gone"                       "C *X ^Y"        ab    b
key super+shift+2
checkcls "Mod+Shift+2"                              "C ^X *Y"        c     c
close c
checkcls "gone again, the previous one"             "C *X"           ab    b
close a; close b; close e
checkcls "no classes left: the filter is off"       "A"              ""    ""

stop
