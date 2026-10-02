/* See LICENSE file for copyright and license details.
 *
 * Groups: contiguous runs of a monitor's client list whose clients share one
 * Group. Group order is list order; there is no separate list of groups. All
 * membership changes go through grp_link()/grp_leave() and the rules built on
 * them below, which keep each group one run and Group.n equal to its length.
 *
 * Deliberately free of X, so it links into both dgm and grouptest. Before
 * including it, declare `typedef struct Group Group;`, define LayoutParams,
 * and define Client and Monitor with at least:
 *	Client:  Client *next; Group *group; int istransient;
 *	Monitor: Client *clients; Group *curgrp, *prevgrp;
 * ecalloc() (util.h) and INT_MAX (limits.h) must be available. A NULL curgrp is the empty "new
 * group" slot after the last group. */

struct Group {
	LayoutParams params;
	int n;                /* members, transients included; freed at 0 */
};

static inline Group *
grp_new(const LayoutParams *p)
{
	Group *g = ecalloc(1, sizeof(Group));
	g->params = *p;
	return g;
}

/* link to g's first member; for NULL (or a group without members) the link
 * at the end of the list */
static inline Client **
grp_head(Monitor *m, Group *g)
{
	Client **pp;
	for (pp = &m->clients; *pp && (*pp)->group != g; pp = &(*pp)->next);
	return pp;
}

/* link right after g's last member */
static inline Client **
grp_tail(Monitor *m, Group *g)
{
	Client **pp = grp_head(m, g);
	while (*pp && (*pp)->group == g)
		pp = &(*pp)->next;
	return pp;
}

static inline Client *
grp_last(Monitor *m, Group *g)
{
	Client *c, *last = NULL;
	for (c = *grp_head(m, g); c && c->group == g; c = c->next)
		last = c;
	return last;
}

/* g's size as the user sees it: its members but transients, which are
 * dialogs riding along with their parent. used for the grow cap and the bar;
 * membership itself (Group.n) counts every member */
static inline int
grp_size(Monitor *m, Group *g)
{
	int n = 0;
	for (Client *c = *grp_head(m, g); c && c->group == g; c = c->next)
		n += !c->istransient;
	return n;
}

/* the group after g, NULL if g is the last */
static inline Group *
grp_next(Monitor *m, Group *g)
{
	Client *c = *grp_tail(m, g);
	return c ? c->group : NULL;
}

static inline int
grp_count(Monitor *m)
{
	int n = 0;
	Group *last = NULL;
	for (Client *c = m->clients; c; c = c->next)
		if (c->group != last) {
			last = c->group;
			n++;
		}
	return n;
}

/* the group at idx, NULL (the new-group slot) past the last one */
static inline Group *
grp_at(Monitor *m, int idx)
{
	Group *last = NULL;
	for (Client *c = m->clients; c; c = c->next)
		if (c->group != last) {
			last = c->group;
			if (idx-- == 0)
				return last;
		}
	return NULL;
}

/* index of g; NULL gives the new-group slot's, which is grp_count() */
static inline int
grp_index(Monitor *m, Group *g)
{
	int i = -1;
	Group *last = NULL;
	for (Client *c = m->clients; c; c = c->next)
		if (c->group != last) {
			last = c->group;
			i++;
			if (last == g)
				return i;
		}
	return i + 1;
}

/* take c out of the list without touching its membership */
static inline void
grp_unlink(Monitor *m, Client *c)
{
	Client **pp;
	for (pp = &m->clients; *pp && *pp != c; pp = &(*pp)->next);
	if (*pp)
		*pp = c->next;
	c->next = NULL;
}

/* put c at *pp without touching its membership */
static inline void
grp_splice(Client **pp, Client *c)
{
	c->next = *pp;
	*pp = c;
}

/* link c at *pp as a member of g; pp must be within or at an edge of g's run */
static inline void
grp_link(Client **pp, Client *c, Group *g)
{
	grp_splice(pp, c);
	c->group = g;
	g->n++;
}

/* unlink c and drop it from its group, freeing the group once empty. an
 * emptied curgrp is replaced by the group that followed it (or the new-group
 * slot), so closing the last window of a group shows the one after it */
static inline void
grp_leave(Monitor *m, Client *c)
{
	Group *g = c->group, *next;

	if (!g) {
		grp_unlink(m, c);
		return;
	}
	next = grp_next(m, g);
	grp_unlink(m, c);
	c->group = NULL;
	if (--g->n > 0)
		return;

	if (m->curgrp == g)
		m->curgrp = next;
	if (m->prevgrp == g || m->prevgrp == m->curgrp)
		m->prevgrp = NULL;
	free(g);
}

/* a new or arriving regular window: grows curgrp at its head while its size
 * (grp_size) is below cap; otherwise it starts a group of its own with
 * `defaults`, in front of curgrp, which becomes prevgrp. on the new-group
 * slot the new group goes at the end */
static inline void
grp_attach(Monitor *m, Client *c, int cap, const LayoutParams *defaults)
{
	Group *g = m->curgrp;

	if (g && grp_size(m, g) < cap) {
		grp_link(grp_head(m, g), c, g);
		return;
	}
	grp_link(grp_head(m, g), c, grp_new(defaults));
	if (g)
		m->prevgrp = g;
	m->curgrp = c->group;
}

/* a transient: joins its parent's group, right after the parent, without
 * counting toward its size */
static inline void
grp_attach_after(Client *c, Client *parent)
{
	grp_link(&parent->next, c, parent->group);
}

/* a group of 1 at the head of the list */
static inline void
grp_attach_front(Monitor *m, Client *c, const LayoutParams *defaults)
{
	grp_link(&m->clients, c, grp_new(defaults));
}

/* move c to the head (dir < 0) or tail (dir > 0) of its group; with whole
 * set, of the whole list instead, joining the first/last group there */
static inline void
grp_stack(Monitor *m, Client *c, int dir, int whole)
{
	Group *g = c->group;

	if (whole) {
		Client *edge = m->clients;
		if (dir > 0)
			for (; edge->next; edge = edge->next);
		if (edge == c)
			return;
		if (edge->group != g) {
			grp_leave(m, c);
			grp_link(dir < 0 ? &m->clients : grp_tail(m, edge->group), c, edge->group);
			return;
		}
		/* the edge is in c's own group: an in-group move does it */
	}
	if (g->n < 2)
		return;
	grp_unlink(m, c);
	grp_splice(dir < 0 ? grp_head(m, g) : grp_tail(m, g), c);
}

/* move c past nb, its next (dir > 0) or previous (dir < 0) shown client.
 * with step set, crossing into another group is a move of its own: c joins
 * nb's group at the near end, keeping its position (used where every client
 * is shown, so a group label is crossed one step at a time). otherwise c
 * lands right past nb and takes nb's group */
static inline void
grp_swap(Monitor *m, Client *c, Client *nb, int dir, int step)
{
	Group *tg = nb->group;
	int cross = tg != c->group;
	Client **pp;

	if (cross)
		grp_leave(m, c);
	else
		grp_unlink(m, c);

	if (cross && step)
		pp = dir > 0 ? grp_head(m, tg) : grp_tail(m, tg);
	else if (dir > 0)
		pp = &nb->next;
	else
		for (pp = &m->clients; *pp != nb; pp = &(*pp)->next);

	if (cross)
		grp_link(pp, c, tg);
	else
		grp_splice(pp, c);
}

/* move g's boundary with the next group by one client, without moving any
 * client: dir > 0 takes the next group's first member, dir < 0 hands g's
 * last member to the next group, or to a new group (with g's params) when g
 * is the last one. g never drops below one member */
static inline void
grp_resize(Monitor *m, Group *g, int dir)
{
	if (dir > 0) {
		Client *first = *grp_tail(m, g);
		if (!first)
			return;
		grp_leave(m, first);
		grp_link(grp_tail(m, g), first, g);
	} else {
		if (g->n < 2)
			return;
		Client *last = grp_last(m, g);
		Group *next = grp_next(m, g);
		grp_leave(m, last);
		grp_link(next ? grp_head(m, next) : grp_tail(m, g), last,
		         next ? next : grp_new(&g->params));
	}
}

/* give c a group of its own, copying its group's params, right in front of
 * that group, which becomes prevgrp while the new one becomes curgrp. a
 * group of 1 is left as it is */
static inline void
grp_split(Monitor *m, Client *c)
{
	Group *g = c->group;

	if (g->n < 2)
		return;
	grp_leave(m, c);
	grp_link(grp_head(m, g), c, grp_new(&g->params));
	m->prevgrp = g;
	m->curgrp = c->group;
}

/* move g's whole run so that it becomes group `to` (clamped to the ends) */
static inline void
grp_move(Monitor *m, Group *g, int to)
{
	Client **head = grp_head(m, g), **tail, *first = *head, **pp;
	Group *last = NULL;
	int i = -1;

	if (!first)
		return;
	/* cut the run out; tail stays a handle on its last member's ->next */
	tail = grp_tail(m, g);
	*head = *tail;
	*tail = NULL;

	for (pp = &m->clients; *pp; pp = &(*pp)->next)
		if ((*pp)->group != last) {
			last = (*pp)->group;
			if (++i == to)
				break;
		}
	*tail = *pp;
	*pp = first;
}

/* move c to the head of the group at idx, or into a new group at the end
 * when idx is the new-group slot or past it. a sole member moving to a new
 * group takes its group along instead, so it keeps its params */
static inline void
grp_move_to(Monitor *m, Client *c, int idx, const LayoutParams *defaults)
{
	Group *tg = grp_at(m, idx);

	if (tg == c->group)
		return;
	if (!tg && c->group->n == 1) {
		grp_move(m, c->group, INT_MAX);
		return;
	}
	grp_leave(m, c);
	grp_link(grp_head(m, tg), c, tg ? tg : grp_new(defaults));
}

/* 1 if every group is a single run holding all of its n members */
static inline int
grp_check(Monitor *m)
{
	for (Client *c = m->clients, *prev = NULL; c; prev = c, c = c->next) {
		if (prev && prev->group == c->group)
			continue;

		Client *p;
		int run = 0;
		for (p = c; p && p->group == c->group; p = p->next)
			run++;
		if (!c->group || run != c->group->n)
			return 0;
		for (; p; p = p->next)
			if (p->group == c->group)
				return 0;
	}
	return 1;
}

/* gather every group's members into one run where the group first appears,
 * keeping the order of groups and of members within each. returns how many
 * clients had to move: 0 whenever the list was already consistent */
static inline int
grp_normalize(Monitor *m)
{
	Client **pp = &m->clients, *prev = NULL;
	int moved = 0;

	while (*pp) {
		Client *c = *pp;
		if (prev && prev->group != c->group && grp_head(m, c->group) != pp) {
			/* c's group has an earlier run that already ended */
			*pp = c->next;
			grp_splice(grp_tail(m, c->group), c);
			moved++;
			continue;
		}
		prev = c;
		pp = &c->next;
	}
	return moved;
}
