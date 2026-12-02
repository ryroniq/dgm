#!/bin/sh
# moving between groups: group_adjacent to the neighbouring group (not into
# the new-group slot), group_select first/last/previous, each showing the
# group with its most recently focused window; every change of the group
# shown makes the group left the previous one, a plain focus change across
# a label too; group_swap/group_stack move the group
. "$R/tests/lib.sh"
start overview

for n in a b c d e f g h i; do open $n; done
check "open a..i: three groups"                     "A *i|^hgfe|dcba"  i     i
cmd group_adjacent 1
check "+1: the next group, its latest window"       "A ^i|*hgfe|dcba"  efgh  h
cmd group_adjacent 1
check "+1 again"                                    "A i|^hgfe|*dcba"  abcd  d
cmd group_adjacent 1
check "+1 on the last group: nothing"               "A i|^hgfe|*dcba"  abcd  d
cmd group_adjacent -1
check "-1: the previous group"                      "A i|*hgfe|^dcba"  efgh  h
cmd group_select 0
check "select 0: the group before"                   "A i|^hgfe|*dcba"  abcd  d
cmd group_select 1
check "select 1: the first group"                      "A *i|hgfe|^dcba"  i     i
cmd group_select -1
check "select -1: the last group"                       "A ^i|hgfe|*dcba"  abcd  d
cmd focusstack -1
check "a focus change across a label: prev too"     "A i|*hgfe|^dcba"  efgh  e
cmd focusstack -1
check "one within the group: prev stays"            "A i|*hgfe|^dcba"  efgh  f

cmd group_swap 1
check "group_swap +1: with the next group"           "A i|^dcba|*hgfe"  efgh  f
cmd group_stack 1
check "group_stack +1: to the front"                   "A *hgfe|i|^dcba"  efgh  f
cmd group_stack -1
check "group_stack -1: to the end"                     "A i|^dcba|*hgfe"  efgh  f
cmd group_swap -1
check "group_swap -1: with the previous"             "A i|*hgfe|^dcba"  efgh  f

cmd group_new
check "group_new: the slot"                     "A i|^hgfe|dcba|*" ""    ""
cmd group_adjacent -1
check "-1 from the slot: the last group"             "A i|hgfe|*dcba"  abcd  d

stop
