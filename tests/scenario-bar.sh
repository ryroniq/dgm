#!/bin/sh
# clicks on every bar region, located through _DGM_DEBUG_BAR, with each
# button bound there in config.def.h; the middle clicks spawn st, which must
# be on $PATH
. "$R/tests/lib.sh"
start bar

open a "" X; open b "" X; open c "" Y
check    "open a b (X), c (Y)"                      "A *cba"       abc  c
checkcls "no class chosen yet"                      "A X Y"        abc  c

clickbar c1 5
checkcls "class wheel with none chosen: the 1st"    "C *X Y"       ab   b
clickbar c1 5
checkcls "class wheel: the next"                    "C ^X *Y"      c    c
clickbar c1 1
checkcls "class entry left click"                   "C *X ^Y"      ab   b
key super+apostrophe
check    "narrowed too: both filters"               "CG *cba"      ab   b
clickbar C 3
check    "class part right click: the class filter off" "G *cba"   abc  b
key super+apostrophe
check    "Mod+apostrophe: every client listed"      "A *cba"       abc  b

checkbadge "one group: its label is current"        1
checkbar "no label after the classes"               G 0
clickbar g1 1
check    "the current group's label: narrow"        "G *cba"       abc  b
checkshown "narrowed: its label after the classes"  G
checkbadge "and none in the taskbar"                0
clickbar G 1
check    "a click on it: every client listed"       "A *cba"       abc  b
checkbar "and it's gone"                            G 0

checkbar "the group's layout"                       lt 1
clickbar l 3
checkbar "layout right click: tile_r"               lt 2
clickbar l 2
checkbar "layout middle click: monocle"             lt 0
clickbar l 1
checkbar "layout left click: tile"                  lt 1

checkbar "the group's size"                         n 3
clickbar p 1
checkbar "params left click on the last group"      n 3
clickbar p 3
check    "params right click: the last splits off"  "A *cb|a"      bc   b
clickbar p 4
checkbar "params wheel up: mfact +0.01"             mf 0.51
clickbar p 5
checkbar "params wheel down: mfact -0.01"           mf 0.50

checkbadge "two groups: the 1st label is current"   1
clickbar g2 1
check    "another group's label: that group"        "A ^cb|*a"     a    a
checkbadge "its label is now the current one"       2
key super+apostrophe
clickbar G 4
check    "narrowed, label wheel: the previous group" "G *cb|^a"    bc   b
clickbar G 5
check    "and the next"                             "G ^cb|*a"     a    a
clickbar G 3
check    "label right click: narrow off"            "A ^cb|*a"     a    a
clickbar g2 5
check    "wheel on a taskbar label: the next window" "A *cb|^a"    bc   c
clickbar g2 1
clickbar g1 1
check    "left click on the 1st label"              "A *cb|^a"     bc   c

clickbar t1 1
check    "task left click: focus"                   "A *cb|^a"     bc   c
clickbar t1 5
check    "task wheel: the next window"              "A *cb|^a"     bc   b
clickbar t3 3
check    "task right click: narrow to its group"    "G ^cb|*a"     a    a

key super+y
check    "the new-group slot"                       "G cb|^a|*"    ""   ""
checkshown "narrowed there: the slot's label"      G
checkbadge "and none in the taskbar"                0
clickbar G 1
check    "its label: every client listed"           "A cb|^a|*"    ""   ""
checkbadge "the slot's label comes last"            3
clickbar g1 1
check    "the 1st label from the slot"              "A *cb|a"      bc   b

xsetroot -name hello
sleep 0.3
checkshown "status text shown"                      s
clickbar s 1
checkbar "status click: cleared"                    s 0

# the terminals are named s, u, v here; their title, in the groups, is "st"
clickbar t1 2; adopt s
check    "task middle click: a terminal in the group" "A *stcb|a"       bcs    st
clickbar g2 2; adopt u
check    "label middle click: one in that group"    "A ^stcb|*sta"     au     st
clickbar t1 2; adopt w
check    "task middle click in another group: there" "A *ststcb|^sta"  bcsw   st
clickbar C 2; adopt v
check    "class part middle click: in front, shown" "A *st|^ststcb|sta" v     st

stop
