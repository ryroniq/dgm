#!/bin/sh
# the dwim keys work on groups with the class filter off, narrowed or not: u/i
# to the neighbouring group (not into the new-group slot), y/o first/last,
# Tab previous, each showing the group with its most recently focused window;
# every change of the group shown makes the group left the previous one, a
# plain focus change across a label too; Shift+ moves the group
. "$R/tests/lib.sh"
start overview

for n in a b c d e f g h i; do open $n; done
check "open a..i: three groups"                     "A *i|^hgfe|dcba"  i     i
key super+i
check "Mod+i: the next group, its latest window"    "A ^i|*hgfe|dcba"  efgh  h
key super+i
check "Mod+i again"                                 "A i|^hgfe|*dcba"  abcd  d
key super+i
check "Mod+i on the last group: nothing"            "A i|^hgfe|*dcba"  abcd  d
key super+u
check "Mod+u: the previous group"                   "A i|*hgfe|^dcba"  efgh  h
key super+Tab
check "Mod+Tab: the group before"                   "A i|^hgfe|*dcba"  abcd  d
key super+y
check "Mod+y: the first group"                      "A *i|hgfe|^dcba"  i     i
key super+o
check "Mod+o: the last group"                       "A ^i|hgfe|*dcba"  abcd  d
key super+k
check "a focus change across a label: prev too"     "A i|*hgfe|^dcba"  efgh  e
key super+k
check "one within the group: prev stays"            "A i|*hgfe|^dcba"  efgh  f

key super+shift+i
check "Mod+Shift+i: swap with the next group"       "A i|^dcba|*hgfe"  efgh  f
key super+shift+y
check "Mod+Shift+y: to the front"                   "A *hgfe|i|^dcba"  efgh  f
key super+shift+o
check "Mod+Shift+o: to the end"                     "A i|^dcba|*hgfe"  efgh  f
key super+shift+u
check "Mod+Shift+u: swap with the previous"         "A i|*hgfe|^dcba"  efgh  f

key super+equal
check "Mod+equal: the new-group slot"               "A i|^hgfe|dcba|*" ""    ""
key super+u
check "Mod+u from the slot: the last group"         "A i|hgfe|*dcba"  abcd  d

stop
