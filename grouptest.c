/* See LICENSE file for copyright and license details.
 *
 * Tests for group.h, the X-free group bookkeeping. Lists are written as
 * "ab|c|de": letters are clients in list order, '|' separates groups. The
 * rendering of a monitor marks curgrp with '*' (a last "|*", or "*" alone,
 * is the new-group slot) and prevgrp with '^'. Every check also asserts that the
 * list is consistent (grp_check). Build and run with `make test`. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

typedef struct Group Group;
typedef struct { float mfact; unsigned int lt_idx; } LayoutParams;
typedef struct Client Client;
struct Client { Client *next; Group *group; int istransient; char name; };
typedef struct { Client *clients; Group *curgrp, *prevgrp; } Monitor;

#include "group.h"

static const LayoutParams defaults = { 0.5, 1 };
static Client pool[26];
static int failures;

static Client *
C(char name)
{
	return &pool[name - 'a'];
}

/* build m from a spec like "ab|c|de"; curgrp becomes group `cur` (-1: none) */
static void
build(Monitor *m, const char *spec, int cur)
{
	Client **pp = &m->clients;
	Group *g = NULL;

	memset(m, 0, sizeof(*m));
	for (const char *s = spec; *s; s++) {
		if (*s == '|' || !g)
			g = grp_new(&defaults);
		if (*s == '|')
			continue;
		Client *c = C(*s);
		c->name = *s;
		c->istransient = 0;
		grp_link(pp, c, g);
		pp = &c->next;
	}
	m->curgrp = cur >= 0 ? grp_at(m, cur) : NULL;
}

static const char *
render(Monitor *m)
{
	static char buf[128];
	char *b = buf;
	Group *last = NULL;

	for (Client *c = m->clients; c; c = c->next) {
		if (c->group != last) {
			if (last)
				*b++ = '|';
			if (c->group == m->curgrp)
				*b++ = '*';
			if (c->group == m->prevgrp)
				*b++ = '^';
			last = c->group;
		}
		*b++ = c->name;
	}
	if (!m->curgrp) {
		if (last)
			*b++ = '|';
		*b++ = '*';
	}
	*b = '\0';
	return buf;
}

static void
expect(Monitor *m, const char *what, const char *want)
{
	const char *got = render(m);
	int ok = strcmp(got, want) == 0 && grp_check(m);

	if (!ok)
		failures++;
	printf("%s %-44s %s%s%s\n", ok ? "ok  " : "FAIL", what, got,
	       ok ? "" : "   want ", ok ? "" : want);
	if (!grp_check(m))
		printf("     ^ list inconsistent (grp_check)\n");
}

static void
expect_int(const char *what, int got, int want)
{
	if (got != want)
		failures++;
	printf("%s %-44s %d%s\n", got == want ? "ok  " : "FAIL", what, got,
	       got == want ? "" : " (wrong)");
}

/* leave every client, which must free every group (checked under ASan) */
static void
teardown(Monitor *m)
{
	while (m->clients)
		grp_leave(m, m->clients);
}

static void
test_lookup(void)
{
	Monitor m;

	build(&m, "ab|c|de", 0);
	expect_int("count", grp_count(&m), 3);
	expect_int("index of group at 2", grp_index(&m, grp_at(&m, 2)), 2);
	expect_int("index of NULL is the new-group slot", grp_index(&m, NULL), 3);
	expect_int("at past the end is NULL", grp_at(&m, 3) == NULL, 1);
	expect_int("last of group 0 is b", grp_last(&m, grp_at(&m, 0)) == C('b'), 1);
	expect_int("next of group 1 is group 2", grp_next(&m, grp_at(&m, 1)) == grp_at(&m, 2), 1);
	expect_int("next of last group is NULL", grp_next(&m, grp_at(&m, 2)) == NULL, 1);
	teardown(&m);
}

static void
test_attach(void)
{
	Monitor m;

	build(&m, "", -1);
	C('a')->name = 'a'; C('b')->name = 'b'; C('c')->name = 'c';
	C('d')->name = 'd'; C('e')->name = 'e';
	grp_attach(&m, C('a'), 3, &defaults);
	expect(&m, "attach on the new-group slot", "*a");
	grp_attach(&m, C('b'), 3, &defaults);
	grp_attach(&m, C('c'), 3, &defaults);
	expect(&m, "grow at the head up to cap 3", "*cba");
	grp_attach(&m, C('d'), 3, &defaults);
	expect(&m, "at cap: own group in front", "*d|^cba");
	grp_attach(&m, C('e'), 3, &defaults);
	expect(&m, "new group grows again", "*ed|^cba");
	m.prevgrp = NULL;
	m.curgrp = NULL;
	C('f')->name = 'f';
	grp_attach(&m, C('f'), 3, &defaults);
	expect(&m, "on the slot again: new group at the end", "ed|cba|*f");
	teardown(&m);

	build(&m, "ab|c", 1);
	C('t')->name = 't';
	C('t')->istransient = 1;
	grp_attach_after(C('t'), C('a'));
	expect(&m, "transient joins its parent's group after it", "atb|*c");
	expect_int("a transient isn't counted in the size", grp_size(&m, C('a')->group), 2);
	expect_int("but is a member", C('a')->group->n, 3);
	m.curgrp = C('a')->group;
	grp_attach(&m, C('y'), 3, &defaults);
	C('y')->name = 'y';
	expect(&m, "so the group still grows up to cap 3", "*yatb|c");
	grp_attach(&m, C('z'), 3, &defaults);
	C('z')->name = 'z';
	expect(&m, "and stops there", "*z|^yatb|c");
	C('x')->name = 'x';
	grp_attach_front(&m, C('x'), &defaults);
	expect(&m, "front: group of 1 at the head", "x|*z|^yatb|c");
	teardown(&m);
}

static void
test_leave(void)
{
	Monitor m;

	build(&m, "abc|d|ef", 1);
	m.prevgrp = grp_at(&m, 0);
	grp_leave(&m, C('b'));
	expect(&m, "close a member", "^ac|*d|ef");
	grp_leave(&m, C('d'));
	expect(&m, "close curgrp's last: view moves to the next", "^ac|*ef");
	grp_leave(&m, C('a'));
	grp_leave(&m, C('c'));
	expect(&m, "empty prevgrp is cleared", "*ef");
	grp_leave(&m, C('e'));
	grp_leave(&m, C('f'));
	expect(&m, "last group gone: new-group slot", "*");
}

static void
test_stack(void)
{
	Monitor m;

	build(&m, "ab|cde|f", 1);
	grp_stack(&m, C('e'), -1, 0);
	expect(&m, "in group: to the head", "ab|*ecd|f");
	grp_stack(&m, C('e'), 1, 0);
	expect(&m, "in group: to the tail", "ab|*cde|f");
	grp_stack(&m, C('d'), -1, 1);
	expect(&m, "whole list: head joins group 0", "dab|*ce|f");
	grp_stack(&m, C('c'), 1, 1);
	expect(&m, "whole list: tail joins the last group", "dab|*e|fc");
	grp_stack(&m, C('e'), 1, 1);
	expect(&m, "whole list: a sole member leaves its group", "dab|*fce");
	teardown(&m);

	build(&m, "ab", 0);
	grp_stack(&m, C('b'), -1, 1);
	expect(&m, "whole list, edge in own group: in-group move", "*ba");
	teardown(&m);
}

static void
test_swap(void)
{
	Monitor m;

	build(&m, "ab|de", 0);
	grp_swap(&m, C('a'), C('b'), 1, 1);
	expect(&m, "within a group", "*ba|de");
	grp_swap(&m, C('a'), C('d'), 1, 1);
	expect(&m, "step: cross the label forward", "*b|ade");
	grp_swap(&m, C('a'), C('d'), 1, 1);
	expect(&m, "step: then move within the group", "*b|dae");
	grp_swap(&m, C('d'), C('b'), -1, 1);
	expect(&m, "step: cross the label backward", "*bd|ae");
	teardown(&m);

	build(&m, "ab|cd", 0);
	grp_swap(&m, C('a'), C('c'), 1, 0);
	expect(&m, "no step: land past nb, take its group", "*b|cad");
	teardown(&m);

	build(&m, "a|bc", 0);
	grp_swap(&m, C('a'), C('b'), 1, 1);
	expect(&m, "step: a sole member merges forward", "*abc");
	teardown(&m);
}

static void
test_move_to(void)
{
	Monitor m;

	build(&m, "ab|c|d", 0);
	grp_move_to(&m, C('a'), 2, &defaults);
	expect(&m, "to an existing group's head", "*b|c|ad");
	grp_move_to(&m, C('c'), 3, &defaults);
	expect(&m, "to the new-group slot", "*b|ad|c");
	grp_move_to(&m, C('b'), 1, &defaults);
	expect(&m, "curgrp emptied: view moves to the next", "*bad|c");
	grp_move_to(&m, C('a'), 0, &defaults);
	expect(&m, "to its own group: nothing", "*bad|c");
	teardown(&m);

	build(&m, "a|bc|d", 0);
	C('a')->group->params.lt_idx = 7;
	grp_move_to(&m, C('a'), 3, &defaults);
	expect(&m, "a sole member takes its group to the end", "bc|d|*a");
	expect_int("keeping its params", C('a')->group->params.lt_idx, 7);
	grp_move_to(&m, C('a'), 3, &defaults);
	expect(&m, "already the last, alone: nothing", "bc|d|*a");
	teardown(&m);
}

static void
test_resize(void)
{
	Monitor m;

	build(&m, "ab|cd|e", 0);
	grp_resize(&m, grp_at(&m, 0), 1);
	expect(&m, "+1 takes the next group's first", "*abc|d|e");
	grp_resize(&m, grp_at(&m, 0), 1);
	expect(&m, "+1 on a single next group merges it", "*abcd|e");
	grp_resize(&m, grp_at(&m, 0), -1);
	expect(&m, "-1 hands the last to the next group", "*abc|de");
	grp_resize(&m, grp_at(&m, 1), -1);
	expect(&m, "-1 on the last group: new group of 1", "*abc|d|e");
	grp_resize(&m, grp_at(&m, 2), -1);
	expect(&m, "-1 on a group of 1: nothing", "*abc|d|e");
	grp_resize(&m, grp_at(&m, 2), 1);
	expect(&m, "+1 on the last group: nothing", "*abc|d|e");
	teardown(&m);
}

static void
test_split(void)
{
	Monitor m;

	build(&m, "a|bcd|e", 1);
	grp_split(&m, C('c'));
	expect(&m, "own group in front, the rest becomes prev", "a|*c|^bd|e");
	expect_int("the new group copies the params", C('c')->group->params.lt_idx, defaults.lt_idx);
	grp_split(&m, C('c'));
	expect(&m, "a group of 1: nothing", "a|*c|^bd|e");
	grp_split(&m, C('b'));
	expect(&m, "split the head member", "a|c|*b|^d|e");
	teardown(&m);
}

static void
test_move(void)
{
	Monitor m;

	build(&m, "ab|c|de", 2);
	grp_move(&m, m.curgrp, 0);
	expect(&m, "block to the front", "*de|ab|c");
	grp_move(&m, m.curgrp, 1000);
	expect(&m, "block to the end (clamped)", "ab|c|*de");
	grp_move(&m, m.curgrp, 1);
	expect(&m, "block into the middle", "ab|*de|c");
	teardown(&m);
}

static void
test_normalize(void)
{
	Monitor m;
	Group *q, *w, *e;

	/* a(Q) b(W) c(Q) d(E) e(W), linked by hand around the helpers */
	memset(&m, 0, sizeof(m));
	q = grp_new(&defaults);
	w = grp_new(&defaults);
	e = grp_new(&defaults);
	const char *names = "abcde";
	Group *gs[] = { q, w, q, e, w };
	Client **pp = &m.clients;
	for (int i = 0; i < 5; i++) {
		Client *c = C(names[i]);
		c->name = names[i];
		grp_link(pp, c, gs[i]);
		pp = &c->next;
	}
	m.curgrp = q;
	expect_int("scattered groups fail grp_check", grp_check(&m), 0);
	expect_int("normalize moves 2 clients", grp_normalize(&m), 2);
	expect(&m, "gathered at first appearance", "*ac|be|d");
	expect_int("normalize on a consistent list moves 0", grp_normalize(&m), 0);
	teardown(&m);
}

int
main(void)
{
	test_lookup();
	test_attach();
	test_leave();
	test_stack();
	test_swap();
	test_move_to();
	test_resize();
	test_split();
	test_move();
	test_normalize();

	printf("%s: %d failure%s\n", failures ? "FAILED" : "passed", failures,
	       failures == 1 ? "" : "s");
	return failures != 0;
}
