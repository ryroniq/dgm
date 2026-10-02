#!/bin/sh
# the scroll arrows of the class list (5 classes at most) and the taskbar
# (10 windows at most, fewer when they don't fit): 12 windows of 12 classes
# overflow both whatever the font
. "$R/tests/lib.sh"
start scroll

for n in a b c d e f g h i j k l; do open $n; done
check      "open a..l, groups of tile's cap 4"       "A *lkji|^hgfe|dcba"  ijkl  l

checkbar   "taskbar at its start: no left arrow"     tl 0
checkshown "but a right one"                         tr
checkbadge "the 1st label is the current group's"    1
clickbar tr 1
check      "right arrow: the last window"            "A ^lkji|hgfe|*dcba"  abcd  a
checkshown "scrolled to the end: a left arrow"       tl
checkbar   "and no right one"                        tr 0
clickbar tl 1
check      "left arrow: the first window"            "A *lkji|hgfe|^dcba"  ijkl  l

checkbar   "classes at their start: no left arrow"   cl 0
checkshown "but a right one"                         cr
clickbar cr 1
checkcls   "right arrow: the last class"             "C a b c d e f g h i j k *l"   l  l
checkshown "scrolled to the end: a left arrow"       cl
checkbar   "and no right one"                        cr 0
clickbar cl 1
checkcls   "left arrow: the first class"             "C *a b c d e f g h i j k ^l"  a  a
clickbar cr 5
checkcls   "wheel on an arrow scrolls the classes"   "C ^a *b c d e f g h i j k l"  b  b

stop
