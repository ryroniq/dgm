#!/bin/sh
# two monitors (Xinerama): each keeps its own groups; focusmon, and
# client_move_mon joining the target monitor's current group
. "$R/tests/lib.sh"
start mons 2

open a; open b
checkmons "open a b on the first monitor"        ">[A *ba] [A *]"    ab   b
cmd focusmon 1
checkmons "focusmon +1: the empty second"        "[A *ba] >[A *]"    ab   ""
open c
checkmons "open c there"                         "[A *ba] >[A *c]"   abc  c
cmd focusmon -1
checkmons "focusmon -1"                          ">[A *ba] [A *c]"   abc  b
cmd client_move_mon -1
checkmons "move b over: joins c's group"         ">[A *a] [A *bc]"   abc  a
cmd toggle_narrow
checkmons "narrow on the first"                  ">[G *a] [A *bc]"   abc  a
cmd client_move_mon -1
checkmons "move a over: the first is left empty" ">[G *] [A *abc]"   abc  ""
cmd focusmon 1
checkmons "focusmon +1"                          "[G *] >[A *abc]"   abc  a

stop
