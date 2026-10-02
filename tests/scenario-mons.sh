#!/bin/sh
# two monitors (Xinerama): each keeps its own groups; focusmon, and
# client_move_mon joining the target monitor's current group
. "$R/tests/lib.sh"
start mons 2

open a; open b
checkmons "open a b on the first monitor"        ">[A *ba] [A *]"    ab   b
key super+End
checkmons "focusmon +1: the empty second"        "[A *ba] >[A *]"    ab   ""
open c
checkmons "open c there"                         "[A *ba] >[A *c]"   abc  c
key super+Home
checkmons "focusmon -1"                          ">[A *ba] [A *c]"   abc  b
key super+shift+Home
checkmons "move b over: joins c's group"         ">[A *a] [A *bc]"   abc  a
key super+backslash
checkmons "narrow on the first"                  ">[G *a] [A *bc]"   abc  a
key super+shift+Home
checkmons "move a over: the first is left empty" ">[G *] [A *abc]"   abc  ""
key super+End
checkmons "focusmon +1"                          "[G *] >[A *abc]"   abc  a

stop
