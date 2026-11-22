/* See LICENSE file for copyright and license details.
 *
 * dgm is designed like any other X client: it is driven through handling X
 * events. In contrast to other X clients, a window manager selects for
 * SubstructureRedirectMask on the root window, to receive events about
 * window (dis-)appearance. Only one X connection at a time is allowed to
 * select for this event mask.
 *
 * The event handlers of dgm are organized in an array which is accessed
 * whenever a new event has been fetched. This allows event dispatching
 * in O(1) time.
 *
 * Each child of the root window is called a client, except windows which have
 * set the override_redirect flag. Clients are organized in a linked client
 * list on each monitor, the focus history is remembered through a stack list
 * on each monitor. Instead of tags, clients are grouped two ways: by WM_CLASS
 * (see Class), and into groups: contiguous runs of the client list sharing a
 * Group, which holds their layout params (see group.h). Groups grow as windows
 * open in them, and their order is the order of the list.
 *
 * Keys and class rules are organized as arrays and defined in config.h.
 *
 * To understand everything else, start reading main().
 */
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xproto.h>
#include <X11/Xutil.h>
#ifdef XINERAMA
#include <X11/extensions/Xinerama.h>
#endif /* XINERAMA */
#include <X11/Xft/Xft.h>

#include "drw.h"
#include "util.h"

/* macros */
#define BUTTONMASK              (ButtonPressMask|ButtonReleaseMask)
#define CLEANMASK(mask)         (mask & ~(numlockmask|LockMask) & (ShiftMask|ControlMask|Mod1Mask|Mod2Mask|Mod3Mask|Mod4Mask|Mod5Mask))
#define INTERSECT(x,y,w,h,m)    (MAX(0, MIN((x)+(w),(m)->wx+(m)->ww) - MAX((x),(m)->wx)) \
                               * MAX(0, MIN((y)+(h),(m)->wy+(m)->wh) - MAX((y),(m)->wy)))
#define MOUSEMASK               (BUTTONMASK|PointerMotionMask)
#define WIDTH(X)                ((X)->w + 2 * (X)->bw)
#define HEIGHT(X)               ((X)->h + 2 * (X)->bw)
#define TEXTW(X)                (drw_fontset_getwidth(drw, (X)) + lrpad)
#define SCHEME_INDEX(M)         ((M)->classview ? SchemeClass : SchemeGroup)

/* enums */
enum { CurNormal, CurResize, CurMove, CurLast }; /* cursor */
enum { SchemeNormal, SchemeClass, SchemeGroup,
	   SchemeClntLbl, SchemeUrgent, SchemeTransient, SchemeStatus,
	   SchemeLayout, SchemeNclient, SchemeMfact }; /* color schemes */
enum { NetSupported, NetWMName, NetWMState, NetWMCheck,
	   NetWMFullscreen, NetActiveWindow, NetWMWindowType,
	   NetWMWindowTypeDialog, NetClientList, NetWMPid, NetLast }; /* EWMH atoms */
enum { WMProtocols, WMDelete, WMState, WMTakeFocus, WMLast }; /* default atoms */
enum { ClkClass, ClkGroup, ClkLayout, ClkLayoutParam,
	   ClkClientList, ClkClientWin, ClkRootWin, ClkLast }; /* clicks */

typedef union {
	int i;
	float f;
	const void *v;
} Arg;

typedef struct {
	uint click;
	uint mask;
	uint button;
	void (*func)(const Arg *arg);
	const Arg arg;
} Button;

typedef struct {
	float mfact;
	uint lt_idx;
} LayoutParams;

typedef struct Group Group; /* defined in group.h */

typedef struct Class Class;
struct Class {
	Class *next;

	char name[256];
};

/* Matches a client's real WM_CLASS against `class` and, if `rename` is
 * non-empty, uses `rename` as the client's *class key* instead of its real
 * WM_CLASS (see getclass): this is a merge/alias mechanism, not
 * just a display label. Two different `class` entries that share the same
 * `rename` land in the same Class bucket and one bar entry -- that's how e.g.
 * "st-256color" and plain "st" are made to behave as one class. Giving two
 * unrelated apps the same `rename` by accident will merge them the same way. */
typedef struct {
	const char *class;
	const char *rename;
} ClassRule;

typedef struct Monitor Monitor;
typedef struct Client Client;
struct Client {
	char name[256];
	float mina, maxa;
	int x, y, w, h;
	int oldx, oldy, oldw, oldh;
	int basew, baseh, incw, inch, maxw, maxh, minw, minh, hintsvalid;
	int bw, oldbw;
	int isfixed, isfloating, isurgent, neverfocus, oldstate, isfullscreen;
	int istransient;      /* attached next to its parent, not counted: see group.h */
	Client *next;
	Client *snext;
	Window win;

	Monitor *mon;
	Class *class;
	Group *group;
};

typedef struct {
	uint mod;
	KeySym keysym;
	void (*func)(const Arg *);
	const Arg arg;
} Key;

typedef struct {
	const char *symbol;
	void (*arrange)(Monitor *);
	int growmax;          /* member cap for automatic growth, see grp_attach */
} Layout;

/* function declarations */
static int applysizehints(Client *c, int *x, int *y, int *w, int *h, int interact);
static void arrange(Monitor *m);
static void arrangemon(Monitor *m);
static void attach(Client *c);
static void attachstack(Client *c);
static void banish_pointer(const Arg *arg);
static void buttonpress(XEvent *e);
static void checkotherwm(void);
static void class_adjacent(const Arg *arg);
static void class_off(const Arg *arg);
static void class_select(const Arg *arg);
static void class_stack(const Arg *arg);
static void class_swap(const Arg *arg);
static void cleanup(void);
static void cleanupmon(Monitor *mon);
static void clear_status_text(const Arg *arg);
static void client_move_group(const Arg *arg);
static void client_move_mon(const Arg *arg);
static void client_select(const Arg *arg);
static void client_select_urg(const Arg *arg);
static void client_split(const Arg *arg);
static void client_stack(const Arg *arg);
static void client_swap(const Arg *arg);
static void clientmessage(XEvent *e);
static void configure(Client *c);
static void configurenotify(XEvent *e);
static void configurerequest(XEvent *e);
static Monitor *createmon(void);
static const Layout *curlayout(Monitor *m);
static void destroynotify(XEvent *e);
static void detachclass(Class *cls);
static void detachstack(Client *c);
static Monitor *dirtomon(int dir);
static void drawbar(Monitor *m);
static int drawemptylabel(Monitor *m, int x, const char *label, int scm);
static void dwim_adjacent(const Arg *arg);
static void dwim_select(const Arg *arg);
static void dwim_stack(const Arg *arg);
static void dwim_swap(const Arg *arg);
static void enternotify(XEvent *e);
static void expose(XEvent *e);
static void flushbars(void);
static void focus(Client *c);
static void focusin(XEvent *e);
static void focusmon(const Arg *arg);
static void focusstack(const Arg *arg);
static int followsel(Monitor *m);
static Atom getatomprop(Client *c, Atom prop);
static Class *getclass(const char *class);
static int getrootptr(int *x, int *y);
static long getstate(Window w);
static int gettextprop(Window w, Atom atom, char *text, uint size);
static void grabbuttons(Client *c, int focused);
static void grabkeys(void);
static void group_adjacent(const Arg *arg);
static void group_new(const Arg *arg);
static void group_normalize(const Arg *arg);
static void group_select(const Arg *arg);
static void group_stack(const Arg *arg);
static void group_swap(const Arg *arg);
static const char *grouplabel(uint idx, char *buf, size_t size);
static void groupstep(Client *c, int *gidx, Group **last);
static void incnclient(const Arg *arg);
static int islisted(Client *c);
static int isvisible(Client *c);
static void keypress(XEvent *e);
static void killclient(const Arg *arg);
static Class *lastclass(void);
static Group *layoutgroup(Monitor *m);
static LayoutParams *layoutparams(Monitor *m);
static void manage(Window w, XWindowAttributes *wa);
static void mappingnotify(XEvent *e);
static void maprequest(XEvent *e);
static void markbar(Monitor *m);
static void monocle(Monitor *m);
static void motionnotify(XEvent *e);
static void movemouse(const Arg *arg);
static Client *nexttiled(Client *c);
static void propertynotify(XEvent *e);
static void quit(const Arg *arg);
static Monitor *recttomon(int x, int y, int w, int h);
static void releaseclass(Client *c);
static void reload(const Arg *arg);
static void resize(Client *c, int x, int y, int w, int h, int interact);
static void resizeclient(Client *c, int x, int y, int w, int h);
static void resizemouse(const Arg *arg);
static void restack(Monitor *m);
static void run(void);
static void scan(void);
static int sendevent(Client *c, Atom proto);
static void sendmon(Client *c, Monitor *m);
static void setcurgrp(Monitor *m, Group *g);
static void setclientstate(Client *c, long state);
static void setfocus(Client *c);
static void setfullscreen(Client *c, int fullscreen);
static void setlayout(const Arg *arg);
static void setmfact(const Arg *arg);
static void setup(void);
static void seturgent(Client *c, int urg);
static void showclient(Client *c);
static void showhide(Client *c);
static void spawn(const Arg *arg);
static pid_t spawnpid(const Arg *arg);
static void tile(Monitor *m, int reverse);
static void tile_l(Monitor *m);
static void tile_r(Monitor *m);
static void toggle_class(const Arg *arg);
static void toggle_desktop(const Arg *arg);
static void toggle_narrow(const Arg *arg);
static void togglebar(const Arg *arg);
static void togglefloating(const Arg *arg);
static void unfocus(Client *c, int setfocus);
static void unmanage(Client *c, int destroyed);
static void unmapnotify(XEvent *e);
static void updatebarpos(Monitor *m);
static void updatebars(void);
static void updateclientlist(void);
static int updategeom(void);
static void updatenumlockmask(void);
static void updatesizehints(Client *c);
static void updatestatus(void);
static void updatetitle(Client *c);
static void updatewindowtype(Client *c);
static void updatewmhints(Client *c);
static void view_all(const Arg *arg);
static void view_all_spawn(const Arg *arg);
static void viewclass(Class *cls);
static void viewgroup(Monitor *m, Group *g);
static void viewgroupat(Monitor *m, int idx);
static pid_t winpid(Window w);
static Client *wintoclient(Window w);
static Monitor *wintomon(Window w);
static int xerror(Display *dpy, XErrorEvent *ee);
static int xerrordummy(Display *dpy, XErrorEvent *ee);
static int xerrorstart(Display *dpy, XErrorEvent *ee);
#ifdef DEBUG
static void debuggroups(Monitor *m, char *buf, int size, int *len);
static const char *debugmode(Monitor *m);
static void debugpublish(const char *name, const char *buf, int len);
static void debugput(char *buf, int size, int *len, const char *fmt, ...);
static void debugstate(void);
#endif /* DEBUG */

/* variables */
static const char broken[] = "broken";
static int screen;
static int sw, sh;           /* X display screen geometry width, height */
static int bh;               /* bar height */
static int lrpad;            /* sum of left and right padding for text */
static int (*xerrorxlib)(Display *, XErrorEvent *);
static uint numlockmask = 0;
static void (*handler[LASTEvent]) (XEvent *) = {
	[ButtonPress] = buttonpress,
	[ClientMessage] = clientmessage,
	[ConfigureRequest] = configurerequest,
	[ConfigureNotify] = configurenotify,
	[DestroyNotify] = destroynotify,
	[EnterNotify] = enternotify,
	[Expose] = expose,
	[FocusIn] = focusin,
	[KeyPress] = keypress,
	[MappingNotify] = mappingnotify,
	[MapRequest] = maprequest,
	[MotionNotify] = motionnotify,
	[PropertyNotify] = propertynotify,
	[UnmapNotify] = unmapnotify
};
static Atom wmatom[WMLast], netatom[NetLast];
static int running = 1;
static Cur *cursor[CurLast];
static Clr **scheme;
static Display *dpy;
static Drw *drw;
static Monitor *mons, *selmon;
static Window root, wmcheckwin;
static Class *classes;
static pid_t front_pid; /* the next window of this pid attaches at the head, see view_all_spawn */

/* configuration, allows nested code to access above variables */
#include "config.h"

/* defined after config.h: the click arrays are sized by its BAR_*_MAX */
typedef struct {
	int x;
	Class *cls;
} ClassClick;

typedef struct {
	int x;
	Client *c;
	int lx;               /* taskbar: right edge of c's group label, 0 if none */
} ClientClick;

struct Monitor {
	Monitor *next;
	Window barwin;

	Client *clients, *stack, *sel;
	Class *curcls, *prevcls;
	/* the screen shows curgrp, filtered to curcls with classview set, in
	 * curgrp's layout; the taskbar lists every client, or with narrow set
	 * only curgrp's, filtered the same way. see isvisible/islisted */
	int narrow;
	int classview;
	int hidden;           /* show desktop: hides every client regardless of the view */

	Group *curgrp, *prevgrp; /* NULL curgrp: the empty "new group" slot */

	int num;
	int by;               /* bar geometry */
	int mx, my, mw, mh;   /* screen size */
	int wx, wy, ww, wh;   /* window area  */

	char ltsymbol[16];
	int topbar;
	uint showbar;
	int bardirty;         /* marked by markbar(), drawn by flushbars() */

	int x_class_ellipsis_l;
	int x_class_ellipsis_r;
	int x_layout;
	int x_layout_param;
	int x_status_text;
	int x_client_ellipsis_l;
	int x_client_ellipsis_r;
	int x_class;          /* end of the whole class part, incl. ellipses/version */
	int x_group;          /* narrowed: the current group's label after the classes */
	int x_empty_l, x_empty; /* a current group's label without entries in the taskbar */

	/* right x edge of each drawn bar entry, filled by drawbar() and hit-tested
	 * by buttonpress(); an x of 0 terminates a list shorter than its array */
	ClassClick classclick[BAR_CLASS_MAX];
	ClientClick urgentclick[BAR_URGENT_MAX];
	ClientClick clientclick[BAR_CLIENT_MAX];
};

#include "group.h"

static char stext[BAR_STATUS_LENGTH];
const char ellipsis_l[] = "<";
const char ellipsis_r[] = ">";

const char dgm_version[] = "dgm " VERSION;
int return_code = EXIT_SUCCESS;
#ifdef DEBUG
static unsigned long debug_draws; /* drawbar() calls, bars of all monitors */
#endif

/* function implementations */
int
applysizehints(Client *c, int *x, int *y, int *w, int *h, int interact)
{
	int baseismin;
	Monitor *m = c->mon;

	/* set minimum possible */
	*w = MAX(1, *w);
	*h = MAX(1, *h);
	if (interact) {
		if (*x > sw)
			*x = sw - WIDTH(c);
		if (*y > sh)
			*y = sh - HEIGHT(c);
		if (*x + *w + 2 * c->bw < 0)
			*x = 0;
		if (*y + *h + 2 * c->bw < 0)
			*y = 0;
	} else {
		if (*x >= m->wx + m->ww)
			*x = m->wx + m->ww - WIDTH(c);
		if (*y >= m->wy + m->wh)
			*y = m->wy + m->wh - HEIGHT(c);
		if (*x + *w + 2 * c->bw <= m->wx)
			*x = m->wx;
		if (*y + *h + 2 * c->bw <= m->wy)
			*y = m->wy;
	}
	if (*h < bh)
		*h = bh;
	if (*w < bh)
		*w = bh;

	const Layout *lt = curlayout(m);
	if (RESIZEHINTS || c->isfloating || !lt || !lt->arrange) {
		if (!c->hintsvalid)
			updatesizehints(c);
		/* see last two sentences in ICCCM 4.1.2.3 */
		baseismin = c->basew == c->minw && c->baseh == c->minh;
		if (!baseismin) { /* temporarily remove base dimensions */
			*w -= c->basew;
			*h -= c->baseh;
		}
		/* adjust for aspect limits */
		if (c->mina > 0 && c->maxa > 0) {
			if (c->maxa < (float)*w / *h)
				*w = *h * c->maxa + 0.5;
			else if (c->mina < (float)*h / *w)
				*h = *w * c->mina + 0.5;
		}
		if (baseismin) { /* increment calculation requires this */
			*w -= c->basew;
			*h -= c->baseh;
		}
		/* adjust for increment value */
		if (c->incw)
			*w -= *w % c->incw;
		if (c->inch)
			*h -= *h % c->inch;
		/* restore base dimensions */
		*w = MAX(*w + c->basew, c->minw);
		*h = MAX(*h + c->baseh, c->minh);
		if (c->maxw)
			*w = MIN(*w, c->maxw);
		if (c->maxh)
			*h = MIN(*h, c->maxh);
	}
	return *x != c->x || *y != c->y || *w != c->w || *h != c->h;
}

void
arrange(Monitor *m)
{
	/* the selected client may have changed group: curgrp, and with it what
	 * is shown, follows it */
	if (m) {
		followsel(m);
		showhide(m->stack);
	} else for (m = mons; m; m = m->next) {
		followsel(m);
		showhide(m->stack);
	}
	if (m) {
		arrangemon(m);
		restack(m);
	} else for (m = mons; m; m = m->next)
		arrangemon(m);
}

void
arrangemon(Monitor *m)
{
	const Layout *lt = curlayout(m);
	if (!lt)
		return;

	snprintf(m->ltsymbol, sizeof m->ltsymbol, "%s", lt->symbol);
	if (lt->arrange)
		lt->arrange(m);
}

/* where a new or arriving window goes: grp_attach, capped by the growmax of
 * curgrp's layout */
void
attach(Client *c)
{
	Monitor *m = c->mon;
	int cap = m->curgrp ? layouts[m->curgrp->params.lt_idx].growmax : 0;

	grp_attach(m, c, cap, &default_lt_params);
}

void
attachstack(Client *c)
{
	Monitor *m = c->mon;
	c->snext = m->stack;
	m->stack = c;
}

/* move the pointer out of the way, into a corner of the selected monitor:
 * the top-left one, or from a corner on to the next one, cycling top-left,
 * top-right, bottom-left, bottom-right */
void
banish_pointer(const Arg *arg)
{
	Window w, w2;
	int x, y, x2, y2, i;
	unsigned int mask;
	const int l = selmon->mx, r = selmon->mx + selmon->mw - 1;
	const int t = selmon->my, b = selmon->my + selmon->mh - 1;
	const int cx[] = { l, r, l, r }, cy[] = { t, t, b, b };

	if (!XQueryPointer(dpy, root, &w, &w2, &x, &y, &x2, &y2, &mask))
		return;

	for (i = 0; i < 4 && (x != cx[i] || y != cy[i]); i++);
	i = i < 4 ? (i + 1) % 4 : 0;

	XWarpPointer(dpy, None, root, 0, 0, 0, 0, cx[i], cy[i]);
	XFlush(dpy);
}

void
buttonpress(XEvent *e)
{
	uint i, click = ClkRootWin;
	Arg arg = {0};
	Client *c;
	Group *g = NULL;
	Monitor *m;
	XButtonPressedEvent *ev = &e->xbutton;

	/* focus monitor if necessary */
	if ((m = wintomon(ev->window)) && m != selmon) {
		unfocus(selmon->sel, 1);
		selmon = m;
		focus(NULL);
	}
	if (ev->window == selmon->barwin) {
		/* class part: entries, both ellipses, or the version text shown
		 * when there are no classes. left click selects, the rest goes
		 * through buttons[] as ClkClass */
		if (ev->x < selmon->x_class) {
			if (ev->button != Button1) {
				click = ClkClass;
				goto process;
			}

			Class *cls = NULL;
			if (ev->x < selmon->x_class_ellipsis_l) {
				cls = classes;
			} else {
				for (i = 0; i < LENGTH(selmon->classclick); i++) {
					if (!selmon->classclick[i].x)
						break;
					if (ev->x < selmon->classclick[i].x) {
						cls = selmon->classclick[i].cls;
						break;
					}
				}
				if (!cls) /* right ellipsis */
					cls = lastclass();
			}
			viewclass(cls);
			return;
		}

		if (ev->x < selmon->x_group) {
			g = selmon->curgrp;
			goto group;
		}

		for (i = 0; i < LENGTH(selmon->urgentclick); i++) {
			if (!selmon->urgentclick[i].x)
				break;
			if (ev->x < selmon->urgentclick[i].x) {
				showclient(selmon->urgentclick[i].c);
				return;
			}
		}

		if (ev->x < selmon->x_layout) {
			click = ClkLayout;
		} else if (ev->x < selmon->x_layout_param) {
			click = ClkLayoutParam;
		} else if (ev->x < selmon->x_status_text) {
			clear_status_text(NULL);
			return;
		} else {
			click = ClkClientList;

			if (ev->x < m->x_client_ellipsis_l) {
				arg.i = 1;
				goto process;
			}
			if (ev->x >= selmon->x_empty_l && ev->x < selmon->x_empty) {
				g = selmon->curgrp;
				goto label;
			}
			for (i = 0; i < LENGTH(selmon->clientclick); i++) {
				if (!selmon->clientclick[i].x)
					break;
				if (ev->x < selmon->clientclick[i].x) {
					Client *cc = selmon->clientclick[i].c;

					if (ev->x < selmon->clientclick[i].lx) {
						g = cc->group;
						goto label;
					}
					switch (ev->button) {
					case Button2:
						/* a terminal in the clicked client's group */
						if (cc->group != selmon->curgrp)
							viewgroup(selmon, cc->group);
						break;
					case Button1:
						focus(cc);
						restack(selmon);
						return;
					case Button3:
						/* narrow to the clicked client's group, focused */
						focus(cc);
						selmon->narrow = 1;
						arrange(selmon);
						return;
					}

					goto process;
				}
			}
			if (ev->x <= m->x_client_ellipsis_r) {
				arg.i = -1;
				goto process;
			}
		}
	} else if ((c = wintoclient(ev->window))) {
		focus(c);
		restack(selmon);
		XAllowEvents(dpy, ReplayPointer, CurrentTime);
		click = ClkClientWin;
	}
	goto process;

 label:
	/* a group label in the taskbar: they move as groups change, so the
	 * wheel steps through the clients there, as on the tasks */
	if (ev->button == Button4 || ev->button == Button5)
		goto process;

 group:
	/* a group label (g NULL: the new-group slot's): narrowed the one after
	 * the classes, else one in the taskbar. a left click goes to the group,
	 * or on the current one toggles narrow; other buttons go to the group,
	 * then through buttons[] as ClkGroup */
	if (ev->button == Button1 && g == selmon->curgrp) {
		toggle_narrow(NULL);
		return;
	}
	if (g != selmon->curgrp)
		viewgroup(selmon, g);
	if (ev->button == Button1)
		return;
	click = ClkGroup;

 process:
	for (i = 0; i < LENGTH(buttons); i++)
		if (click == buttons[i].click && buttons[i].func && buttons[i].button == ev->button
			&& CLEANMASK(buttons[i].mask) == CLEANMASK(ev->state))
			buttons[i].func(buttons[i].arg.i == 0 ? &arg : &buttons[i].arg);
}

void
checkotherwm(void)
{
	xerrorxlib = XSetErrorHandler(xerrorstart);
	/* this causes an error if some other window manager is running */
	XSelectInput(dpy, DefaultRootWindow(dpy), SubstructureRedirectMask);
	XSync(dpy, False);
	XSetErrorHandler(xerror);
	XSync(dpy, False);
}

void
class_adjacent(const Arg *arg)
{
	Class *cls;
	if (!arg || !classes)
		return;

	/* no class chosen yet (e.g. right after startup): start at the first */
	if (!selmon->curcls) {
		viewclass(classes);
		return;
	}

	if (arg->i > 0) {
		cls = selmon->curcls->next;
		if (!cls)
			cls = classes;
	} else {
		for (cls = classes; cls && cls->next != selmon->curcls; cls = cls->next);
		if (!cls)
			for (cls = selmon->curcls->next; cls && cls->next; cls = cls->next);
		if (!cls) /* curcls is the only class */
			cls = selmon->curcls;
	}

	/* also turns the class filter on and clears hidden, since this is
	 * reachable from the class list on the bar in any view */
	viewclass(cls);
}

/* turn the class filter off; narrow stays as it is */
void
class_off(const Arg *arg)
{
	selmon->classview = 0;
	selmon->hidden = 0;

	focus(selmon->sel);
	arrange(selmon);
}

void
class_select(const Arg *arg)
{
	if (!arg || !classes)
		return;

	Class *cls;
	if (arg->i > 0) {
		cls = classes;
		for (int i = 1; cls && i != arg->i; cls = cls->next, i++);
	} else if (arg->i < 0) {
		cls = lastclass();
	} else {
		cls = selmon->prevcls;
	}

	viewclass(cls);
}

void
class_stack(const Arg *arg)
{
	Class *cls = selmon->curcls;
	if (!arg || !classes || !cls)
		return;

	if (arg->i > 0) {
		if (cls == classes)
			return;

		detachclass(cls);
		cls->next = classes;
		classes = cls;
	} else {
		Class *tail = cls->next;
		for (; tail && tail->next; tail = tail->next);
		if (!tail)
			return;

		detachclass(cls);
		tail->next = cls;
		cls->next = NULL;
	}

	markbar(selmon);
}

void
class_swap(const Arg *arg)
{
	Class *cls = selmon->curcls;
	if (!arg || !classes || !cls)
		return;

	if (arg->i > 0) {
		Class *swap = cls->next;
		if (!swap)
			return;

		detachclass(cls);
		cls->next = swap->next;
		swap->next = cls;
	} else {
		Class *swap = classes;
		if (cls == swap)
			return;
		for (; swap && swap->next != cls; swap = swap->next);
		if (!swap)
			return;

		detachclass(swap);
		swap->next = cls->next;
		cls->next = swap;
	}

	markbar(selmon);
}

void
cleanup(void)
{
	Monitor *m;
	size_t i;

	for (m = mons; m; m = m->next)
		while (m->stack)
			unmanage(m->stack, 0);

	XUngrabKey(dpy, AnyKey, AnyModifier, root);
	while (mons)
		cleanupmon(mons);
	for (i = 0; i < CurLast; i++)
		drw_cur_free(drw, cursor[i]);
	for (i = 0; i < LENGTH(colors); i++)
		drw_scm_free(drw, scheme[i], 3);
	free(scheme);
	XDestroyWindow(dpy, wmcheckwin);
	drw_free(drw);
	XSync(dpy, False);
	XSetInputFocus(dpy, PointerRoot, RevertToPointerRoot, CurrentTime);
	XDeleteProperty(dpy, root, netatom[NetActiveWindow]);
}

void
cleanupmon(Monitor *mon)
{
	Monitor *m;

	if (mon == mons)
		mons = mons->next;
	else {
		for (m = mons; m && m->next != mon; m = m->next);
		m->next = mon->next;
	}
	XUnmapWindow(dpy, mon->barwin);
	XDestroyWindow(dpy, mon->barwin);
	free(mon);
}

void
clear_status_text(const Arg *arg)
{
	if (!strlen(stext))
		return;
	strcpy(stext, "");
	markbar(selmon);
}

void
client_move_group(const Arg *arg)
{
	Client *sel = selmon->sel;
	if (!sel || !arg || arg->i < 0)
		return;

	/* arg->i is 1-based like GROUPKEYS; past the last group: a new group */
	grp_move_to(selmon, sel, MAX(arg->i - 1, 0), &default_lt_params);
	viewgroup(selmon, sel->group); /* the view follows the window */
}

void
client_move_mon(const Arg *arg)
{
	if (!arg || !selmon->sel || !mons->next)
		return;
	sendmon(selmon->sel, dirtomon(arg->i));
}

void
client_select(const Arg *arg)
{
	if (!arg)
		return;

	Client *c, *cand = NULL;

	if (arg->i > 0) {
		int i = 1;
		c = selmon->clients;
		for (; c; c = c->next) {
			if (islisted(c)) {
				if (i == arg->i) {
					cand = c;
					break;
				}
				i++;
			}
		}
	} else if (arg->i < 0) {
		c = selmon->clients;
		for (; c; c = c->next)
			if (islisted(c))
				cand = c;
	} else {
		if (!selmon->sel)
			return;

		for (c = selmon->stack; c && c != selmon->sel; c = c->snext)
			if (islisted(c)) {
				cand = c;
				break;
			}
		if (!cand) {
			for (c = selmon->sel->snext; c && !islisted(c); c = c->snext);
			cand = c;
		}
	}

	if (cand && cand != selmon->sel) {
		focus(cand);
		arrange(selmon);
	}
}

void
client_select_urg(const Arg *arg)
{
	Client *c;
	for (c = selmon->stack; c; c = c->snext)
		if (c->isurgent) {
			showclient(c);
			return;
		}
}

/* give the selected client a group of its own in front of its group, which
 * becomes the previous group: the explicit counterpart of groups growing */
void
client_split(const Arg *arg)
{
	Client *sel = selmon->sel;
	if (!sel)
		return;

	grp_split(selmon, sel);
	arrange(selmon);
}

void
client_stack(const Arg *arg)
{
	Client *sel = selmon->sel;
	if (!arg || !arg->i || !sel)
		return;

	/* narrowed to the head/tail of the group, else of the whole list,
	 * joining the first/last group there. which window leads never changes
	 * a group's params: they belong to the group */
	grp_stack(selmon, sel, arg->i, !selmon->narrow);
	arrange(selmon);
}

void
client_swap(const Arg *arg)
{
	Client *sel = selmon->sel, *nb = NULL, *c;
	if (!arg || !arg->i || !sel)
		return;

	if (arg->i > 0) {
		for (nb = sel->next; nb && !islisted(nb); nb = nb->next);
	} else {
		for (c = selmon->clients; c != sel; c = c->next)
			if (islisted(c))
				nb = c;
	}
	if (!nb)
		return;

	/* with every client listed, crossing a group label is a step of its
	 * own; with the class filter sel lands past nb in nb's group. narrowed,
	 * nb is always in sel's group */
	grp_swap(selmon, sel, nb, arg->i, !selmon->classview);
	arrange(selmon);
}

void
clientmessage(XEvent *e)
{
	XClientMessageEvent *cme = &e->xclient;
	Client *c = wintoclient(cme->window);

	if (!c)
		return;
	if (cme->message_type == netatom[NetWMState]) {
		if (cme->data.l[1] == (long)netatom[NetWMFullscreen]
		|| cme->data.l[2] == (long)netatom[NetWMFullscreen])
			setfullscreen(c, (cme->data.l[0] == 1 /* _NET_WM_STATE_ADD    */
				|| (cme->data.l[0] == 2 /* _NET_WM_STATE_TOGGLE */ && !c->isfullscreen)));
	} else if (cme->message_type == netatom[NetActiveWindow]) {
		if (c != selmon->sel && !c->isurgent)
			seturgent(c, 1);
	}
}

void
configure(Client *c)
{
	XConfigureEvent ce;

	ce.type = ConfigureNotify;
	ce.display = dpy;
	ce.event = c->win;
	ce.window = c->win;
	ce.x = c->x;
	ce.y = c->y;
	ce.width = c->w;
	ce.height = c->h;
	ce.border_width = c->bw;
	ce.above = None;
	ce.override_redirect = False;
	XSendEvent(dpy, c->win, False, StructureNotifyMask, (XEvent *)&ce);
}

void
configurenotify(XEvent *e)
{
	Monitor *m;
	Client *c;
	XConfigureEvent *ev = &e->xconfigure;
	int dirty;

	if (ev->window == root) {
		if (ev->width <= 0 || ev->height <= 0)
			return;

		dirty = (sw != ev->width || sh != ev->height);
		sw = ev->width;
		sh = ev->height;
		if (updategeom() || dirty) {
			drw_resize(drw, sw, bh);
			updatebars();
			for (m = mons; m; m = m->next) {
				for (c = m->clients; c; c = c->next)
					if (c->isfullscreen)
						resizeclient(c, m->mx, m->my, m->mw, m->mh);
				XMoveResizeWindow(dpy, m->barwin, m->wx, m->by, m->ww, bh);
			}
			focus(NULL);
			arrange(NULL);
		}
	}
}

void
configurerequest(XEvent *e)
{
	Client *c;
	Monitor *m;
	XConfigureRequestEvent *ev = &e->xconfigurerequest;
	XWindowChanges wc;

	if ((c = wintoclient(ev->window))) {
		const Layout *lt = curlayout(selmon);

		if (ev->value_mask & CWBorderWidth)
			c->bw = ev->border_width;
		else if (c->isfloating || !lt || !lt->arrange) {
			m = c->mon;
			if (ev->value_mask & CWX) {
				c->oldx = c->x;
				c->x = m->mx + ev->x;
			}
			if (ev->value_mask & CWY) {
				c->oldy = c->y;
				c->y = m->my + ev->y;
			}
			if (ev->value_mask & CWWidth) {
				c->oldw = c->w;
				c->w = ev->width;
			}
			if (ev->value_mask & CWHeight) {
				c->oldh = c->h;
				c->h = ev->height;
			}
			if ((c->x + c->w) > m->mx + m->mw && c->isfloating)
				c->x = m->mx + (m->mw / 2 - WIDTH(c) / 2); /* center in x direction */
			if ((c->y + c->h) > m->my + m->mh && c->isfloating)
				c->y = m->my + (m->mh / 2 - HEIGHT(c) / 2); /* center in y direction */
			if ((ev->value_mask & (CWX|CWY)) && !(ev->value_mask & (CWWidth|CWHeight)))
				configure(c);
			if (isvisible(c))
				XMoveResizeWindow(dpy, c->win, c->x, c->y, c->w, c->h);
		} else
			configure(c);
	} else {
		wc.x = ev->x;
		wc.y = ev->y;
		wc.width = ev->width;
		wc.height = ev->height;
		wc.border_width = ev->border_width;
		wc.sibling = ev->above;
		wc.stack_mode = ev->detail;
		XConfigureWindow(dpy, ev->window, ev->value_mask, &wc);
	}
	XSync(dpy, False);
}

Monitor *
createmon(void)
{
	Monitor *m;

	m = ecalloc(1, sizeof(Monitor));
	snprintf(m->ltsymbol, sizeof m->ltsymbol, "%s", layouts[0].symbol);
	m->topbar = TOPBAR;
	m->showbar = SHOWBAR;

	return m;
}

/* the layout arranging the monitor: curgrp's, in every view. the new-group
 * slot shows nothing; monocle stands in there */
const Layout *
curlayout(Monitor *m)
{
	static const Layout monocle_layout = { "[M]", monocle, 0 };

	if (m->curgrp)
		return &layouts[m->curgrp->params.lt_idx];
	return &monocle_layout;
}

#ifdef DEBUG
/* state published on the root window for the headless tests in tests/ */


/* printf onto buf at *len, never past size */
void
debugput(char *buf, int size, int *len, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	*len += vsnprintf(buf + *len, *len < size ? size - *len : 0, fmt, ap);
	va_end(ap);
}

/* m's groups in the notation of grouptest.c after the view (see debugmode):
 * client names in list order, '|' between groups, '*' curgrp (a last "|*",
 * or "*" alone: the new-group slot), '^' prevgrp, '!' after an urgent
 * client, e.g. "G ^fe|*dcba". BROKEN marks an inconsistent list (grp_check),
 * a client shown but not listed, or a selection that isn't shown */
void
debuggroups(Monitor *m, char *buf, int size, int *len)
{
	Group *last = NULL;
	int ok = grp_check(m) && (!m->sel || isvisible(m->sel));

	debugput(buf, size, len, "%s ", debugmode(m));
	for (Client *c = m->clients; c; c = c->next) {
		if (c->group != last) {
			debugput(buf, size, len, "%s%s%s", last ? "|" : "",
			           c->group == m->curgrp ? "*" : "", c->group == m->prevgrp ? "^" : "");
			last = c->group;
		}
		debugput(buf, size, len, "%s%s", c->name, c->isurgent ? "!" : "");
		if (isvisible(c) && !islisted(c))
			ok = 0;
	}
	if (!m->curgrp)
		debugput(buf, size, len, "%s*", last ? "|" : "");
	if (!ok)
		debugput(buf, size, len, " BROKEN");
}

/* the view's filters: A none, G narrow, C the class filter, CG both */
const char *
debugmode(Monitor *m)
{
	return m->classview ? (m->narrow ? "CG" : "C") : (m->narrow ? "G" : "A");
}

void
debugpublish(const char *name, const char *buf, int len)
{
	XChangeProperty(dpy, root, XInternAtom(dpy, name, False), XA_STRING, 8,
		PropModeReplace, (unsigned char *)buf, len);
}

/* _DGM_DEBUG_GROUPS  selmon's groups, see debuggroups
 * _DGM_DEBUG_MONS    every monitor's, in brackets, '>' marking selmon,
 *                    e.g. ">[G *a] [A *bc]"
 * _DGM_DEBUG_CLASSES the view, then the classes in bar order, '*' the
 *                    current, '^' the previous one, e.g. "C ^X *Y Z"
 * _DGM_DEBUG_BAR     selmon's bar as buttonpress hit-tests it: the right
 *                    edges of the class entries (c), the class list's
 *                    scroll arrows (cl, cr), the class part (C), the group
 *                    label after it while narrowed (G), layout symbol (l),
 *                    params (p), status (s), the taskbar's arrows (tl, tr),
 *                    task entries (t) and group labels in it (g, the current
 *                    group's marked '*', also when it has no entries), 0 or
 *                    empty when not drawn;
 *                    then the params shown (lt, n, mf) and how many bars
 *                    were drawn so far (draws), e.g. "c=22,44 C=44 G=0
 *                    l=100 p=150 s=0 tl=0 tr=0 t=400,700 g=*420 lt=1 n=3
 *                    mf=0.50 draws=12" */
void
debugstate(void)
{
	char buf[4096];
	const int size = sizeof(buf);
	int len = 0, i;
	Monitor *m;
	Group *g;

#define PUBLISH(name) debugpublish(name, buf, MIN(len, size - 1)), len = 0
	debuggroups(selmon, buf, size, &len);
	PUBLISH("_DGM_DEBUG_GROUPS");

	for (m = mons; m; m = m->next) {
		debugput(buf, size, &len, "%s%s[", m == mons ? "" : " ", m == selmon ? ">" : "");
		debuggroups(m, buf, size, &len);
		debugput(buf, size, &len, "]");
	}
	PUBLISH("_DGM_DEBUG_MONS");

	debugput(buf, size, &len, "%s", debugmode(selmon));
	for (Class *cls = classes; cls; cls = cls->next)
		debugput(buf, size, &len, " %s%s%s", cls == selmon->curcls ? "*" : "",
		           cls == selmon->prevcls ? "^" : "", cls->name);
	PUBLISH("_DGM_DEBUG_CLASSES");

	m = selmon;
	debugput(buf, size, &len, "c=");
	for (i = 0; i < BAR_CLASS_MAX && m->classclick[i].x; i++)
		debugput(buf, size, &len, "%s%d", i ? "," : "", m->classclick[i].x);
	debugput(buf, size, &len, " cl=%d cr=%d C=%d G=%d l=%d p=%d s=%d tl=%d tr=%d t=",
	           m->x_class_ellipsis_l, m->x_class_ellipsis_r, m->x_class,
	           m->x_group, m->x_layout, m->x_layout_param, m->x_status_text,
	           m->x_client_ellipsis_l, m->x_client_ellipsis_r);
	for (i = 0; i < BAR_CLIENT_MAX && m->clientclick[i].x; i++)
		debugput(buf, size, &len, "%s%d", i ? "," : "", m->clientclick[i].x);
	debugput(buf, size, &len, " g=");
	int n = 0;
	int empty = m->showbar ? m->x_empty : 0;
	for (i = 0; m->showbar && i < BAR_CLIENT_MAX && m->clientclick[i].x; i++) {
		if (empty && empty < m->clientclick[i].x) {
			debugput(buf, size, &len, "%s*%d", n++ ? "," : "", empty);
			empty = 0;
		}
		if (m->clientclick[i].lx)
			debugput(buf, size, &len, "%s%s%d", n++ ? "," : "",
			           m->clientclick[i].c->group == m->curgrp ? "*" : "",
			           m->clientclick[i].lx);
	}
	if (empty)
		debugput(buf, size, &len, "%s*%d", n ? "," : "", empty);
	if ((g = layoutgroup(m)))
		debugput(buf, size, &len, " lt=%u n=%d mf=%.2f", g->params.lt_idx,
		           grp_size(m, g), g->params.mfact);
	else
		debugput(buf, size, &len, " lt=- n=- mf=-");
	debugput(buf, size, &len, " draws=%lu", debug_draws);
	PUBLISH("_DGM_DEBUG_BAR");
#undef PUBLISH
}
#endif /* DEBUG */

void
drawbar(Monitor *m)
{
	if (!m || !m->showbar)
		return;
#ifdef DEBUG
	debug_draws++;
#endif

	Group *pg = layoutgroup(m);
	LayoutParams *p = pg ? &pg->params : NULL;
	int x, w, i;
	int cls_idx = -1, c_idx = -1;
	uint boxs = drw->fonts->h / 9;
	uint boxw = drw->fonts->h / 6 + 2;
	Class *cls;
	Client *c;
	uint urg = 0;
	char buf[20];

	m->classclick[0].x = 0;
	m->urgentclick[0].x = 0;
	m->clientclick[0].x = 0;

	m->x_class_ellipsis_l = m->x_class_ellipsis_r = 0;
	m->x_client_ellipsis_l = m->x_client_ellipsis_r = 0;
	m->x_layout = m->x_layout_param = m->x_group = 0;
	m->x_status_text = m->x_class = m->x_empty_l = m->x_empty = 0;

	for (i = 0, cls = classes; cls; cls = cls->next, i++) {
		if (cls == m->curcls)
			cls_idx = i;
	}
	const int cls_cnt = i;

	/* cur_first/cur_last: where curgrp's run is among the listed clients */
	/* cur_first/cur_last: where curgrp's run is among the listed clients;
	 * cur_at: how many listed clients come before curgrp */
	int cur_first = -1, cur_last = -1, cur_at = 0, past = 0;
	for (i = 0, c = m->clients; c; c = c->next) {
		if (c->group == m->curgrp)
			past = 1;
		if (islisted(c)) {
			if (c == m->sel)
				c_idx = i;
			if (c->group == m->curgrp) {
				if (cur_first < 0)
					cur_first = i;
				cur_last = i;
			}
			if (!past)
				cur_at++;
			i++;
		}

		if (urg < BAR_URGENT_MAX && c->isurgent) {
			m->urgentclick[urg].c = c;
			urg++;
		}
	}
	const int c_cnt = i;

	/* terminate the list: buttonpress stops at the first zero x, and entries
	 * past urg may still hold a previous draw's x and a since-freed client */
	if (urg < BAR_URGENT_MAX)
		m->urgentclick[urg].x = 0;

	x = 0;

	if (cls_cnt > 0) {
		int start = 0;
		int end = cls_cnt;
		if (cls_cnt > BAR_CLASS_MAX) {
			start = cls_idx - BAR_CLASS_MAX / 2;
			end = cls_idx + (BAR_CLASS_MAX - BAR_CLASS_MAX / 2);
			if (start < 0) {
				end += abs(start);
				start = 0;
			} else if (end > cls_cnt) {
				start -= end - cls_cnt;
				end = cls_cnt;
			}
		}

		cls = classes;
		if (start) {
			for (i = 0; i < start; i++)
				cls = cls->next;

			w = TEXTW(ellipsis_l);
			drw_setscheme(drw, scheme[SchemeNormal]);
			drw_text(drw, x, 0, w, bh, lrpad / 2, ellipsis_l, 0);

			x += w;
			m->x_class_ellipsis_l = x;
		}

		drw_setscheme(drw, scheme[SchemeClass]);
		int bar_i = 0;
		for (i = 0; cls && i < BAR_CLASS_MAX; cls = cls->next, i++, bar_i++) {
			int invert = m->classview && cls == m->curcls;
			w = TEXTW(cls->name);
			drw_text(drw, x, 0, w, bh, lrpad / 2, cls->name, invert);
			if (m->sel && m->sel->class == cls)
				drw_rect(drw, x + boxs, boxs, boxw, boxw, 1, invert);
			x += w;

			m->classclick[bar_i].x = x;
			m->classclick[bar_i].cls = cls;
		}
		if (bar_i < BAR_CLASS_MAX) {
			m->classclick[bar_i].x = 0;
			m->classclick[bar_i].cls = NULL;
		}

		if (end < cls_cnt) {
			w = TEXTW(ellipsis_r);
			drw_setscheme(drw, scheme[SchemeNormal]);
			drw_text(drw, x, 0, w, bh, lrpad / 2, ellipsis_r, 0);

			x += w;
			m->x_class_ellipsis_r = x;
		}
	} else {
		w = TEXTW(dgm_version);
		drw_setscheme(drw, scheme[SchemeNormal]);
		drw_text(drw, x, 0, w, bh, lrpad / 2, dgm_version, 0);
		x += w;
	}
	m->x_class = x;
	if (x > m->mw) goto draw;

	/* narrowed, the current group's label stays here, in one place whatever
	 * group is shown; else it's in the taskbar among the others */
	if (m->narrow) {
		drw_rect(drw, x, 0, 0, bh, 0, 1);
		x += 1;

		const char *glabel = grouplabel(grp_index(m, m->curgrp), buf, sizeof(buf));
		w = TEXTW(glabel);
		drw_setscheme(drw, scheme[SchemeGroup]);
		drw_text(drw, x, 0, w, bh, lrpad / 2, glabel, 1);
		x += w;
		m->x_group = x;
	}
	if (x > m->mw) goto draw;

	if (urg) {
		for (i = 0; i < (int)urg; i++) {
			drw_setscheme(drw, scheme[SchemeNormal]);
			drw_rect(drw, x, 0, 0, bh, 0, 1);
			x += 1;

			c = m->urgentclick[i].c;

			w = TEXTW(c->name);
			if (w > BAR_URGENT_WIDTH)
				w = BAR_URGENT_WIDTH;
			drw_setscheme(drw, scheme[SchemeUrgent]);
			drw_text(drw, x, 0, w, bh, lrpad / 2, c->name, 1);

			x += w;
			m->urgentclick[i].x = x;
		}
	}
	if (x > m->mw) goto draw;

	if (p) {
		w = TEXTW(m->ltsymbol);
		drw_setscheme(drw, scheme[SchemeLayout]);
		drw_text(drw, x, 0, w, bh, lrpad / 2, m->ltsymbol, 0);
		x += w;
		m->x_layout = x;

		snprintf(buf, sizeof(buf), "%d", grp_size(m, pg));
		w = TEXTW(buf);
		drw_setscheme(drw, scheme[SchemeNclient]);
		drw_text(drw, x, 0, w, bh, lrpad / 2, buf, 0);
		x += w;

		snprintf(buf, sizeof(buf), "%0.2f", p->mfact);
		w = TEXTW(buf);
		drw_setscheme(drw, scheme[SchemeMfact]);
		drw_text(drw, x, 0, w, bh, lrpad / 2, buf, 0);
		x += w;
		m->x_layout_param = x;
	}
	if (x > m->mw) goto draw;

	if (strlen(stext)) {
		w = TEXTW(stext);
		if (w > BAR_STATUS_WIDTH)
			w = BAR_STATUS_WIDTH;

		drw_setscheme(drw, scheme[SchemeStatus]);
		drw_text(drw, x, 0, w, bh, lrpad / 2, stext, 1);

		x += w;
		m->x_status_text = x;

		drw_rect(drw, x, 0, 0, bh, 0, 1);
		x += 1;
	}

	/* the taskbar. unnarrowed, each group's first entry gets the group's
	 * label, the current group's inverted: the clients shown are the run it
	 * starts. a current group without entries (the new-group slot, or one
	 * with none of the filtered class) gets its label alone, where it is in
	 * the list (x_empty_l..x_empty) */
	const int w_rest_area = m->mw - x;
	const int empty = cur_first < 0 && !m->hidden && !m->narrow;
	if (w_rest_area > 100 && (c_cnt > 0 || empty)) {
		const char *elabel = NULL;
		char ebuf[20];
		int w_tasks = w_rest_area;
		int end_x = m->mw;

		if (empty) {
			elabel = grouplabel(grp_index(m, m->curgrp), ebuf, sizeof(ebuf));
			w_tasks -= TEXTW(elabel);
			c_idx = cur_at; /* scroll to where it is */
		}

		c = m->clients;
		i = 0;
		int start = 0, end = MIN(c_cnt, BAR_CLIENT_MAX);
		int gidx = -1, prev_gidx = -1;
		Group *glast = NULL;

		w = 0;
		if (c_cnt > 0) {
			w = w_tasks / end;
			if (w < BAR_CLIENT_WIDTH) {
				/* at least one entry, even if narrower than BAR_CLIENT_WIDTH:
				 * w_tasks can be anywhere in (100, BAR_CLIENT_WIDTH) */
				end = MAX(1, w_tasks / BAR_CLIENT_WIDTH);
				w = w_tasks / end;
			}
		}

		if (end < c_cnt) {
			start = c_idx - end / 2;
			end = c_idx + (end - end / 2);
			if (start < 0) {
				end += abs(start);
				start = 0;
			} else if (end > c_cnt) {
				start -= end - c_cnt;
				end = c_cnt;
			}

			/* an arrow takes the view's color while the current group's
			 * run is scrolled past it */
			int w2 = w_tasks;
			if (start) {
				for (; c && i < start; c = c->next) {
					groupstep(c, &gidx, &glast);
					if (islisted(c))
						i++;
				}

				int we = TEXTW(ellipsis_l);
				drw_setscheme(drw, scheme[(cur_first >= 0 && cur_first < start)
				                          || (elabel && cur_at < start) ? SchemeGroup : SchemeNormal]);
				drw_text(drw, x, 0, we, bh, lrpad / 2, ellipsis_l, 0);
				x += we;
				w2 -= we;

				m->x_client_ellipsis_l = x;
			}
			if (end < c_cnt) {
				int we = TEXTW(ellipsis_r);
				drw_setscheme(drw, scheme[cur_last >= end
				                          || (elabel && cur_at > end) ? SchemeGroup : SchemeNormal]);
				drw_text(drw, m->mw - we, 0, we, bh, lrpad / 2, ellipsis_r, 0);
				end_x -= we;
				w2 -= we;

				m->x_client_ellipsis_r = m->mw;
			}

			w = w2 / (end - start);
		}

		int bar_i = 0;
		for (; c && i < end; c = c->next) {
			groupstep(c, &gidx, &glast);
			if (!islisted(c))
				continue;

			if (elabel && i == cur_at) {
				x = drawemptylabel(m, x, elabel, SchemeGroup);
				elabel = NULL;
			}

			int is_sel = c == m->sel;
			int is_selmon = m == selmon && is_sel;
			int is_cur = c->group == m->curgrp;

			int w2 = w;

			/* the first entry always gets one, for context when scrolled */
			m->clientclick[bar_i].lx = 0;
			if (!m->narrow && (bar_i == 0 || gidx != prev_gidx)) {
				const char *glabel = grouplabel(gidx, buf, sizeof(buf));
				int wg = TEXTW(glabel);
				drw_setscheme(drw, scheme[SchemeGroup]);
				drw_text(drw, x, 0, wg, bh, lrpad / 2, glabel, is_cur);

				w2 -= wg;
				x += wg;
				m->clientclick[bar_i].lx = x;

				if (is_cur) {
					drw_rect(drw, x - 1, 1, 1, bh, 0, 1);
				}
			}
			prev_gidx = gidx;

			/* the number label: inverted for the selected client, in the
			 * urgent colors for an urgent one */
			if (i < (int)LENGTH(clabels)) {
				int urgent = c->isurgent && !is_sel;
				int w3 = TEXTW(clabels[i]);
				drw_setscheme(drw, scheme[urgent ? SchemeUrgent : SchemeClntLbl]);
				drw_text(drw, x, 0, w3, bh, lrpad / 2, clabels[i], is_selmon || urgent);
				w2 -= w3;
				x += w3;
			}

			/* a selected transient's title in its own color */
			drw_setscheme(drw, scheme[!is_sel ? SchemeNormal
			                          : c->istransient ? SchemeTransient : SchemeGroup]);
			drw_text(drw, x, 0, w2, bh, lrpad / 2, c->name, 0);

			if (c->isfloating)
				drw_rect(drw, x + boxs, boxs, boxw, boxw, c->isfixed, 0);

			x += w2;

			m->clientclick[bar_i].x = x;
			m->clientclick[bar_i].c = c;
			i++;
			bar_i++;
		}
		if (bar_i < BAR_CLIENT_MAX) {
			m->clientclick[bar_i].x = 0;
			m->clientclick[bar_i].c = NULL;
		}

		if (elabel && cur_at >= start && cur_at <= end)
			x = drawemptylabel(m, x, elabel, SchemeGroup);

		if (x < end_x) {
			drw_setscheme(drw, scheme[SchemeNormal]);
			drw_rect(drw, x, 0, end_x - x, bh, 1, 1);
		}
		x = m->mw;
	}

	if (x < m->mw) {
		drw_setscheme(drw, scheme[SchemeNormal]);
		drw_rect(drw, x, 0, m->mw - x, bh, 1, 1);
	}

 draw:
	drw_map(drw, m->barwin, 0, 0, m->ww, bh);
}

void
destroynotify(XEvent *e)
{
	Client *c;
	XDestroyWindowEvent *ev = &e->xdestroywindow;

	if ((c = wintoclient(ev->window)))
		unmanage(c, 1);
}

void
detachclass(Class *cls)
{
	Class **cpp;
	for (cpp = &classes; *cpp && *cpp != cls; cpp = &(*cpp)->next);
	*cpp = cls->next;
}

void
detachstack(Client *c)
{
	Monitor *m = c->mon;
	Client **tc, *t;

	for (tc = &m->stack; *tc && *tc != c; tc = &(*tc)->snext);
	*tc = c->snext;

	if (c == m->sel) {
		for (t = m->stack; t && !isvisible(t); t = t->snext);
		m->sel = t;
	}
}

Monitor *
dirtomon(int dir)
{
	Monitor *m = NULL;

	if (dir > 0) {
		if (!(m = selmon->next))
			m = mons;
	} else if (selmon == mons)
		for (m = mons; m->next; m = m->next);
	else
		for (m = mons; m->next != selmon; m = m->next);
	return m;
}

/* the label of a current group without entries in the taskbar, at x;
 * returns its right edge */
int
drawemptylabel(Monitor *m, int x, const char *label, int scm)
{
	int w = TEXTW(label);

	drw_setscheme(drw, scheme[scm]);
	drw_text(drw, x, 0, w, bh, lrpad / 2, label, 1);
	m->x_empty_l = x;
	m->x_empty = x + w;
	return m->x_empty;
}

/* the dwim keys work on classes with the class filter on, else on groups */
void
dwim_adjacent(const Arg *arg)
{
	if (selmon->classview)
		class_adjacent(arg);
	else
		group_adjacent(arg);
}

void
dwim_select(const Arg *arg)
{
	if (selmon->classview)
		class_select(arg);
	else
		group_select(arg);
}

void
dwim_stack(const Arg *arg)
{
	if (selmon->classview)
		class_stack(arg);
	else
		group_stack(arg);
}

void
dwim_swap(const Arg *arg)
{
	if (selmon->classview)
		class_swap(arg);
	else
		group_swap(arg);
}

void
enternotify(XEvent *e)
{
	Client *c;
	Monitor *m;
	XCrossingEvent *ev = &e->xcrossing;

	if ((ev->mode != NotifyNormal || ev->detail == NotifyInferior) && ev->window != root)
		return;
	c = wintoclient(ev->window);
	m = c ? c->mon : wintomon(ev->window);
	if (m != selmon) {
		unfocus(selmon->sel, 1);
		selmon = m;
	} else if (!c || c == selmon->sel)
		return;
	focus(c);
}

void
expose(XEvent *e)
{
	Monitor *m;
	XExposeEvent *ev = &e->xexpose;

	if (ev->count == 0 && (m = wintomon(ev->window)))
		markbar(m);
}

void
flushbars(void)
{
	int drawn = 0;

	for (Monitor *m = mons; m; m = m->next)
		if (m->bardirty) {
			m->bardirty = 0;
			drawbar(m);
			drawn = 1;
		}
#ifdef DEBUG
	/* once every bar is drawn: until then, selmon's click arrays may still
	 * hold clients freed since its last draw */
	if (drawn)
		debugstate();
#else
	(void)drawn;
#endif
}

void
focus(Client *c)
{
	/* any listed client can be focused, which shows its group (followsel);
	 * otherwise the most recently focused one shown */
	if (!c || !islisted(c)) {
		for (c = selmon->stack; c && !isvisible(c); c = c->snext);
	}

	if (selmon->sel && selmon->sel != c)
		unfocus(selmon->sel, 0);
	if (c) {
		Monitor *m = c->mon;
		if (m != selmon)
			selmon = m;
		if (c->isurgent)
			seturgent(c, 0);
		detachstack(c);
		attachstack(c);
		grabbuttons(c, 1);
		XSetWindowBorder(dpy, c->win, scheme[SCHEME_INDEX(m)][ColBorder].pixel);
		setfocus(c);
	} else {
		XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
		XDeleteProperty(dpy, root, netatom[NetActiveWindow]);
	}
	selmon->sel = c;
	if (followsel(selmon))
		arrange(selmon);
	markbar(NULL);
}

/* there are some broken focus acquiring clients needing extra handling */
void
focusin(XEvent *e)
{
	XFocusChangeEvent *ev = &e->xfocus;

	if (selmon->sel && ev->window != selmon->sel->win)
		setfocus(selmon->sel);
}

void
focusmon(const Arg *arg)
{
	Monitor *m;

	if (!arg || !mons->next)
		return;
	if ((m = dirtomon(arg->i)) == selmon)
		return;
	unfocus(selmon->sel, 0);
	selmon = m;
	focus(NULL);
}

void
focusstack(const Arg *arg)
{
	Client *c = NULL, *i;

	if (!arg || !selmon->sel || (selmon->sel->isfullscreen && LOCKFULLSCREEN))
		return;
	if (arg->i > 0) {
		for (c = selmon->sel->next; c && !islisted(c); c = c->next);
		if (!c)
			for (c = selmon->clients; c && !islisted(c); c = c->next);
	} else {
		for (i = selmon->clients; i != selmon->sel; i = i->next)
			if (islisted(i))
				c = i;
		if (!c)
			for (; i; i = i->next)
				if (islisted(i))
					c = i;
	}
	if (c) {
		focus(c);
		restack(selmon);
	}
}

/* curgrp follows the selected client: focusing a client of another group
 * (only possible with every client listed) shows that group, so new windows
 * join the group of the window at hand. returns whether curgrp changed */
int
followsel(Monitor *m)
{
	if (!m->sel || m->sel->group == m->curgrp)
		return 0;
	setcurgrp(m, m->sel->group);
	return 1;
}

Atom
getatomprop(Client *c, Atom prop)
{
	int format;
	unsigned long nitems, dl;
	unsigned char *p = NULL;
	Atom da, atom = None;

	if (XGetWindowProperty(dpy, c->win, prop, 0L, sizeof atom, False, XA_ATOM,
		&da, &format, &nitems, &dl, &p) == Success && p) {
		if (nitems > 0 && format == 32)
			atom = *(long *)p;
		XFree(p);
	}
	return atom;
}

Class *
getclass(const char *class)
{
	const char *name = class;
	for (size_t i = 0; i < LENGTH(crules); i++) {
		if (strcmp(class, crules[i].class) == 0) {
			name = strlen(crules[i].rename) ? crules[i].rename : class;
			break;
		}
	}

	Class *cls = classes;
	for (; cls; cls = cls->next) {
		if (strcmp(cls->name, name) == 0)
			return cls;
	}

	cls = ecalloc(1, sizeof(Class));
	Class **cpp = &classes;
	for (; *cpp; cpp = &(*cpp)->next);
	*cpp = cls;

	snprintf(cls->name, sizeof(cls->name), "%s", name);

	return cls;
}

int
getrootptr(int *x, int *y)
{
	int di;
	uint dui;
	Window dummy;

	return XQueryPointer(dpy, root, &dummy, &dummy, x, y, &di, &di, &dui);
}

long
getstate(Window w)
{
	int format;
	long result = -1;
	unsigned char *p = NULL;
	unsigned long n, extra;
	Atom real;

	if (XGetWindowProperty(dpy, w, wmatom[WMState], 0L, 2L, False, wmatom[WMState],
		&real, &format, &n, &extra, &p) != Success)
		return -1;
	if (n != 0 && format == 32)
		result = *(long *)p;
	XFree(p);
	return result;
}

int
gettextprop(Window w, Atom atom, char *text, uint size)
{
	char **list = NULL;
	int n;
	XTextProperty name;

	if (!text || size == 0)
		return 0;
	text[0] = '\0';
	if (!XGetTextProperty(dpy, w, &name, atom) || !name.nitems)
		return 0;
	if (name.encoding == XA_STRING) {
		snprintf(text, size, "%s", (char *)name.value);
	} else if (XmbTextPropertyToTextList(dpy, &name, &list, &n) >= Success) {
		if (n > 0 && *list)
			snprintf(text, size, "%s", *list);
		XFreeStringList(list);
	}
	XFree(name.value);
	return 1;
}

void
grabbuttons(Client *c, int focused)
{
	updatenumlockmask();
	{
		uint i, j;
		uint modifiers[] = { 0, LockMask, numlockmask, numlockmask|LockMask };
		XUngrabButton(dpy, AnyButton, AnyModifier, c->win);
		if (!focused)
			XGrabButton(dpy, AnyButton, AnyModifier, c->win, False,
				BUTTONMASK, GrabModeSync, GrabModeSync, None, None);
		for (i = 0; i < LENGTH(buttons); i++)
			if (buttons[i].click == ClkClientWin)
				for (j = 0; j < LENGTH(modifiers); j++)
					XGrabButton(dpy, buttons[i].button,
						buttons[i].mask | modifiers[j],
						c->win, False, BUTTONMASK,
						GrabModeAsync, GrabModeSync, None, None);
	}
}

void
grabkeys(void)
{
	updatenumlockmask();
	{
		uint i, j, k;
		uint modifiers[] = { 0, LockMask, numlockmask, numlockmask|LockMask };
		int start, end, skip;
		KeySym *syms;

		XUngrabKey(dpy, AnyKey, AnyModifier, root);
		XDisplayKeycodes(dpy, &start, &end);
		syms = XGetKeyboardMapping(dpy, start, end - start + 1, &skip);
		if (!syms)
			return;
		for (k = start; k <= (uint)end; k++)
			for (i = 0; i < LENGTH(keys); i++)
				/* skip modifier codes, we do that ourselves */
				if (keys[i].keysym == syms[(k - start) * skip])
					for (j = 0; j < LENGTH(modifiers); j++)
						XGrabKey(dpy, k,
							 keys[i].mod | modifiers[j],
							 root, True,
							 GrabModeAsync, GrabModeAsync);
		XFree(syms);
	}
}

/* the neighbouring group. the new-group slot isn't one: entering it is
 * left to group_new and the group keys, so the last group is as far as
 * this goes, and from the slot back is the last group */
void
group_adjacent(const Arg *arg)
{
	if (!arg || !arg->i)
		return;

	int idx = grp_index(selmon, selmon->curgrp);
	if ((arg->i < 0 && idx == 0) || (arg->i > 0 && idx + 1 >= grp_count(selmon)))
		return;

	viewgroupat(selmon, idx + (arg->i > 0 ? 1 : -1));
}

/* show the empty new-group slot after the last group, where the next window
 * starts a group of its own; reachable even when every group has a key */
void
group_new(const Arg *arg)
{
	viewgroup(selmon, NULL);
}

/* safety net: re-gather a group split into several runs (grp_normalize).
 * with the list kept consistent there's nothing to do, so doing anything
 * points at a bug, and is logged */
void
group_normalize(const Arg *arg)
{
	int moved = grp_normalize(selmon);

	if (!moved)
		return;
	fprintf(stderr, "dgm: normalize: %d client(s) were out of their group's run\n", moved);
	arrange(selmon);
}

void
group_select(const Arg *arg)
{
	if (!arg)
		return;

	if (arg->i > 0)
		viewgroupat(selmon, arg->i - 1);
	else if (arg->i < 0)
		viewgroupat(selmon, -1);
	else if (selmon->prevgrp)
		viewgroup(selmon, selmon->prevgrp);
}

/* like class_stack: > 0 moves the current group to the front, < 0 to the end */
void
group_stack(const Arg *arg)
{
	if (!arg || !arg->i || !selmon->curgrp)
		return;

	grp_move(selmon, selmon->curgrp, arg->i > 0 ? 0 : INT_MAX);
	arrange(selmon);
}

/* like class_swap: swap the current group with the next (> 0) or previous
 * (< 0) one */
void
group_swap(const Arg *arg)
{
	if (!arg || !arg->i || !selmon->curgrp)
		return;

	int idx = grp_index(selmon, selmon->curgrp);
	if (arg->i < 0 && idx == 0)
		return;

	grp_move(selmon, selmon->curgrp, idx + (arg->i > 0 ? 1 : -1));
	arrange(selmon);
}

/* label for group idx: its groups[] entry, or "(idx)" written into buf past
 * the end of groups[] */
const char *
grouplabel(uint idx, char *buf, size_t size)
{
	if (idx < LENGTH(groups))
		return groups[idx];
	snprintf(buf, size, "(%u)", idx);
	return buf;
}

/* advance a walk over the list by one client: *gidx becomes the index of c's
 * group. start with *gidx = -1, *last = NULL at m->clients */
void
groupstep(Client *c, int *gidx, Group **last)
{
	if (c->group != *last) {
		*last = c->group;
		(*gidx)++;
	}
}

void
incnclient(const Arg *arg)
{
	Group *g;
	if (!arg || !arg->i || !(g = layoutgroup(selmon)))
		return;

	/* moves g's boundary with the next group, one client per step; no
	 * client moves in the list (see grp_resize) */
	for (int i = 0; i < abs(arg->i); i++)
		grp_resize(selmon, g, arg->i);

	/* shrinking the group can push the selected client out of it */
	if (selmon->sel && !isvisible(selmon->sel))
		focus(NULL);
	arrange(selmon);
}

#ifdef XINERAMA
static int
isuniquegeom(XineramaScreenInfo *unique, size_t n, XineramaScreenInfo *info)
{
	while (n--)
		if (unique[n].x_org == info->x_org && unique[n].y_org == info->y_org
		&& unique[n].width == info->width && unique[n].height == info->height)
			return 0;
	return 1;
}
#endif /* XINERAMA */

void
keypress(XEvent *e)
{
	uint i;
	KeySym keysym;
	XKeyEvent *ev;

	ev = &e->xkey;
	keysym = XKeycodeToKeysym(dpy, (KeyCode)ev->keycode, 0);
	for (i = 0; i < LENGTH(keys); i++)
		if (keysym == keys[i].keysym
		&& CLEANMASK(keys[i].mod) == CLEANMASK(ev->state)
		&& keys[i].func)
			keys[i].func(&(keys[i].arg));
}

/* c is in the taskbar, and reachable by focusstack, client_select and the
 * moves: every client, or narrowed curgrp's, in the class filter. every
 * client shown is listed */
int
islisted(Client *c)
{
	Monitor *m;

	if (!c || (m = c->mon)->hidden)
		return 0;
	if (m->narrow && c->group != m->curgrp)
		return 0;
	return !m->classview || c->class == m->curcls;
}

/* c is on screen: a member of curgrp, in the class filter */
int
isvisible(Client *c)
{
	return c && c->group && c->group == c->mon->curgrp && islisted(c);
}

void
killclient(const Arg *arg)
{
	if (!selmon->sel)
		return;
	if (!sendevent(selmon->sel, wmatom[WMDelete])) {
		XGrabServer(dpy);
		XSetErrorHandler(xerrordummy);
		XSetCloseDownMode(dpy, DestroyAll);
		XKillClient(dpy, selmon->sel->win);
		XSync(dpy, False);
		XSetErrorHandler(xerror);
		XUngrabServer(dpy);
	}
}

Class *
lastclass(void)
{
	Class *cls = classes;
	for (; cls && cls->next; cls = cls->next);
	return cls;
}

/* the group shown in the bar and edited by setlayout/setmfact/incnclient:
 * curgrp, NULL on the empty new-group slot */
Group *
layoutgroup(Monitor *m)
{
	return m->curgrp;
}

LayoutParams *
layoutparams(Monitor *m)
{
	Group *g = layoutgroup(m);
	return g ? &g->params : NULL;
}

void
manage(Window w, XWindowAttributes *wa)
{
	Client *c, *t = NULL;
	Window trans = None;
	XWindowChanges wc;

	c = ecalloc(1, sizeof(Client));
	c->win = w;
	/* geometry */
	c->x = c->oldx = wa->x;
	c->y = c->oldy = wa->y;
	c->w = c->oldw = wa->width;
	c->h = c->oldh = wa->height;
	c->oldbw = wa->border_width;

	{
		const char *class;
		XClassHint ch = { NULL, NULL };

		XGetClassHint(dpy, c->win, &ch);
		class    = ch.res_class ? ch.res_class : broken;

		c->class = getclass(class);

		if (XGetTransientForHint(dpy, w, &trans) && (t = wintoclient(trans))) {
			c->mon = t->mon;
		} else {
			c->mon = selmon;

			/* the class filter stays on, switching to the new class */
			if (c->mon->classview) {
				if (c->mon->curcls != c->class) {
					c->mon->prevcls = c->mon->curcls;
					c->mon->curcls = c->class;
				}
			}
		}

		if (ch.res_class)
			XFree(ch.res_class);
		if (ch.res_name)
			XFree(ch.res_name);
	}

	Monitor *m = c->mon;
	if (c->x + WIDTH(c) > m->wx + m->ww)
		c->x = m->wx + m->ww - WIDTH(c);
	if (c->y + HEIGHT(c) > m->wy + m->wh)
		c->y = m->wy + m->wh - HEIGHT(c);
	c->x = MAX(c->x, m->wx);
	c->y = MAX(c->y, m->wy);
	c->bw = BORDER_PX;

	wc.border_width = c->bw;
	updatetitle(c);
	XConfigureWindow(dpy, w, CWBorderWidth, &wc);
	XSetWindowBorder(dpy, w, scheme[SchemeNormal][ColBorder].pixel);
	configure(c); /* propagates border_width, if size doesn't change */
	updatewindowtype(c);
	updatesizehints(c);
	updatewmhints(c);
	XSelectInput(dpy, w, EnterWindowMask|FocusChangeMask|PropertyChangeMask|StructureNotifyMask);
	grabbuttons(c, 0);
	if (!c->isfloating)
		c->isfloating = c->oldstate = trans != None || c->isfixed;
	if (c->isfloating)
		XRaiseWindow(dpy, c->win);
	m->hidden = 0; /* a new window should never open invisible */
	if (front_pid && winpid(c->win) == front_pid) {
		front_pid = 0;
		grp_attach_front(m, c, &default_lt_params);
		setcurgrp(m, c->group);
	} else if (t) {
		c->istransient = 1;
		grp_attach_after(c, t);
	} else {
		attach(c);
	}
	attachstack(c);
	XChangeProperty(dpy, root, netatom[NetClientList], XA_WINDOW, 32, PropModeAppend,
		(unsigned char *) &(c->win), 1);
	XMoveResizeWindow(dpy, c->win, c->x + 2 * sw, c->y, c->w, c->h); /* some windows require this */
	setclientstate(c, NormalState);

	/* a window landing out of view, like a dialog of a window in a group
	 * that isn't shown, is marked urgent so the bar's urgent list shows it,
	 * and isn't selected: that would take curgrp along (followsel) */
	if (isvisible(c)) {
		if (m == selmon)
			unfocus(m->sel, 0);
		m->sel = c;
	}

	arrange(m);
	XMapWindow(dpy, c->win);
	if (!isvisible(c))
		seturgent(c, 1);
	focus(NULL);
}

void
mappingnotify(XEvent *e)
{
	XMappingEvent *ev = &e->xmapping;

	XRefreshKeyboardMapping(ev);
	if (ev->request == MappingKeyboard)
		grabkeys();
}

void
maprequest(XEvent *e)
{
	static XWindowAttributes wa;
	XMapRequestEvent *ev = &e->xmaprequest;

	if (!XGetWindowAttributes(dpy, ev->window, &wa) || wa.override_redirect)
		return;
	if (!wintoclient(ev->window))
		manage(ev->window, &wa);
}

/* bars are drawn once the event queue is empty (see run), so a burst of
 * events changing a bar several times costs one redraw. mark m's bar for
 * that, or with m NULL every monitor's */
void
markbar(Monitor *m)
{
	if (m) {
		m->bardirty = 1;
		return;
	}
	for (m = mons; m; m = m->next)
		m->bardirty = 1;
}

void
monocle(Monitor *m)
{
	uint n = 0;
	Client *c;

	for (c = m->clients; c; c = c->next)
		if (isvisible(c))
			n++;
	if (n > 0) /* override layout symbol */
		snprintf(m->ltsymbol, sizeof m->ltsymbol, "[%d]", n);
	for (c = nexttiled(m->clients); c; c = nexttiled(c->next))
		resize(c, m->wx, m->wy, m->ww - 2 * c->bw, m->wh - 2 * c->bw, 0);
}

void
motionnotify(XEvent *e)
{
	static Monitor *mon = NULL;
	Monitor *m;
	XMotionEvent *ev = &e->xmotion;

	if (ev->window != root)
		return;
	if ((m = recttomon(ev->x_root, ev->y_root, 1, 1)) != mon && mon) {
		unfocus(selmon->sel, 1);
		selmon = m;
		focus(NULL);
	}
	mon = m;
}

void
movemouse(const Arg *arg)
{
	int x, y, ocx, ocy, nx, ny;
	Client *c;
	Monitor *m;
	XEvent ev;
	Time lasttime = 0;

	if (!(c = selmon->sel))
		return;
	if (c->isfullscreen) /* no support moving fullscreen windows by mouse */
		return;
	restack(selmon);
	ocx = c->x;
	ocy = c->y;
	if (XGrabPointer(dpy, root, False, MOUSEMASK, GrabModeAsync, GrabModeAsync,
		None, cursor[CurMove]->cursor, CurrentTime) != GrabSuccess)
		return;
	if (!getrootptr(&x, &y))
		return;
	do {
		XMaskEvent(dpy, MOUSEMASK|ExposureMask|SubstructureRedirectMask, &ev);
		switch(ev.type) {
		case ConfigureRequest:
		case Expose:
		case MapRequest:
			handler[ev.type](&ev);
			break;
		case MotionNotify:
			if ((ev.xmotion.time - lasttime) <= (1000 / REFRESH_RATE))
				continue;
			lasttime = ev.xmotion.time;

			nx = ocx + (ev.xmotion.x - x);
			ny = ocy + (ev.xmotion.y - y);
			if (abs(selmon->wx - nx) < SNAP_PX)
				nx = selmon->wx;
			else if (abs((selmon->wx + selmon->ww) - (nx + WIDTH(c))) < SNAP_PX)
				nx = selmon->wx + selmon->ww - WIDTH(c);
			if (abs(selmon->wy - ny) < SNAP_PX)
				ny = selmon->wy;
			else if (abs((selmon->wy + selmon->wh) - (ny + HEIGHT(c))) < SNAP_PX)
				ny = selmon->wy + selmon->wh - HEIGHT(c);

			const Layout *lt = curlayout(selmon);
			if (!c->isfloating && lt && lt->arrange
			&& (abs(nx - c->x) > SNAP_PX || abs(ny - c->y) > SNAP_PX))
				togglefloating(NULL);
			if (!lt || !lt->arrange || c->isfloating)
				resize(c, nx, ny, c->w, c->h, 1);
			break;
		}
		/* run() won't draw before the release: the handlers above and a
		 * window turning floating mid-drag may have marked bars */
		flushbars();
	} while (ev.type != ButtonRelease);
	XUngrabPointer(dpy, CurrentTime);
	if ((m = recttomon(c->x, c->y, c->w, c->h)) != selmon) {
		sendmon(c, m);
		selmon = m;
		focus(NULL);
	}
}

Client *
nexttiled(Client *c)
{
	for (; c && (c->isfloating || !isvisible(c)); c = c->next);
	return c;
}

void
propertynotify(XEvent *e)
{
	Client *c;
	Window trans;
	XPropertyEvent *ev = &e->xproperty;

	if ((ev->window == root) && (ev->atom == XA_WM_NAME))
		updatestatus();
	else if (ev->state == PropertyDelete)
		return; /* ignore */
	else if ((c = wintoclient(ev->window))) {
		Monitor *m = c->mon;

		switch(ev->atom) {
		default: break;
		case XA_WM_TRANSIENT_FOR:
			if (!c->isfloating && (XGetTransientForHint(dpy, c->win, &trans)) &&
				(c->isfloating = (wintoclient(trans)) != NULL))
				arrange(m);
			break;
		case XA_WM_NORMAL_HINTS:
			c->hintsvalid = 0;
			break;
		case XA_WM_HINTS:
			updatewmhints(c);
			markbar(NULL);
			break;
		}
		if (ev->atom == XA_WM_NAME || ev->atom == netatom[NetWMName]) {
			updatetitle(c);
			if (islisted(c))
				markbar(m);
		}
		if (ev->atom == netatom[NetWMWindowType])
			updatewindowtype(c);
	}
}

void
quit(const Arg *arg)
{
	for (Monitor *m = mons; m; m = m->next) {
		if (m->clients)
			return;
	}

	return_code = EXIT_SUCCESS;
	running = 0;
}

Monitor *
recttomon(int x, int y, int w, int h)
{
	Monitor *m, *r = selmon;
	int a, area = 0;

	for (m = mons; m; m = m->next)
		if ((a = INTERSECT(x, y, w, h, m)) > area) {
			area = a;
			r = m;
		}
	return r;
}

void
releaseclass(Client *c)
{
	Class *cls = c->class;
	for (Monitor *m = mons; m; m = m->next) {
		for (Client *c2 = m->clients; c2; c2 = c2->next) {
			if (c2 != c && c2->class == cls)
				return;
		}
	}

	/* detach first so `classes` below can't fall back to cls itself */
	detachclass(cls);

	for (Monitor *m = mons; m; m = m->next) {
		if (m->prevcls == cls)
			m->prevcls = NULL;
		if (m->curcls != cls)
			continue;

		/* fall back to the previous class, else the first one left, else
		 * turn the class filter off since there's no class to filter by */
		m->curcls = m->prevcls ? m->prevcls : classes;
		m->prevcls = NULL;
		if (!m->curcls)
			m->classview = 0;

		/* c's own monitor is refocused and arranged by unmanage(); others
		 * only need their windows shown for the new class. no focus()
		 * here: it acts on selmon and c is still linked at this point */
		if (m != c->mon && m->classview)
			arrange(m);
	}

	free(cls);
}

void
reload(const Arg *arg)
{
	return_code = EXIT_RELOAD;
	running = 0;
}

void
resize(Client *c, int x, int y, int w, int h, int interact)
{
	if (applysizehints(c, &x, &y, &w, &h, interact))
		resizeclient(c, x, y, w, h);
}

void
resizeclient(Client *c, int x, int y, int w, int h)
{
	XWindowChanges wc;

	c->oldx = c->x; c->x = wc.x = x;
	c->oldy = c->y; c->y = wc.y = y;
	c->oldw = c->w; c->w = wc.width = w;
	c->oldh = c->h; c->h = wc.height = h;
	wc.border_width = c->bw;
	XConfigureWindow(dpy, c->win, CWX|CWY|CWWidth|CWHeight|CWBorderWidth, &wc);
	configure(c);
	XSync(dpy, False);
}

void
resizemouse(const Arg *arg)
{
	int ocx, ocy, nw, nh;
	Client *c;
	Monitor *m;
	XEvent ev;
	Time lasttime = 0;

	if (!(c = selmon->sel))
		return;
	if (c->isfullscreen) /* no support resizing fullscreen windows by mouse */
		return;
	restack(selmon);
	ocx = c->x;
	ocy = c->y;
	if (XGrabPointer(dpy, root, False, MOUSEMASK, GrabModeAsync, GrabModeAsync,
		None, cursor[CurResize]->cursor, CurrentTime) != GrabSuccess)
		return;
	XWarpPointer(dpy, None, c->win, 0, 0, 0, 0, c->w + c->bw - 1, c->h + c->bw - 1);

	m = c->mon;
	do {
		XMaskEvent(dpy, MOUSEMASK|ExposureMask|SubstructureRedirectMask, &ev);
		switch(ev.type) {
		case ConfigureRequest:
		case Expose:
		case MapRequest:
			handler[ev.type](&ev);
			break;
		case MotionNotify:
			if ((ev.xmotion.time - lasttime) <= (1000 / REFRESH_RATE))
				continue;
			lasttime = ev.xmotion.time;

			nw = MAX(ev.xmotion.x - ocx - 2 * c->bw + 1, 1);
			nh = MAX(ev.xmotion.y - ocy - 2 * c->bw + 1, 1);

			const Layout *lt = curlayout(selmon);

			if (m->wx + nw >= selmon->wx && m->wx + nw <= selmon->wx + selmon->ww
			&& m->wy + nh >= selmon->wy && m->wy + nh <= selmon->wy + selmon->wh)
			{
				if (!c->isfloating && lt && lt->arrange
				&& (abs(nw - c->w) > SNAP_PX || abs(nh - c->h) > SNAP_PX))
					togglefloating(NULL);
			}
			if (!lt || !lt->arrange || c->isfloating)
				resize(c, c->x, c->y, nw, nh, 1);
			break;
		}
		/* run() won't draw before the release: the handlers above and a
		 * window turning floating mid-drag may have marked bars */
		flushbars();
	} while (ev.type != ButtonRelease);

	XWarpPointer(dpy, None, c->win, 0, 0, 0, 0, c->w + c->bw - 1, c->h + c->bw - 1);
	XUngrabPointer(dpy, CurrentTime);
	while (XCheckMaskEvent(dpy, EnterWindowMask, &ev));
	if ((m = recttomon(c->x, c->y, c->w, c->h)) != selmon) {
		sendmon(c, m);
		selmon = m;
		focus(NULL);
	}
}

void
restack(Monitor *m)
{
	Client *c;
	XEvent ev;
	XWindowChanges wc;

	markbar(m);
	if (!m->sel)
		return;

	const Layout *lt = curlayout(m);
	if (m->sel->isfloating || !lt || !lt->arrange)
		XRaiseWindow(dpy, m->sel->win);
	if (lt && lt->arrange) {
		wc.stack_mode = Below;
		wc.sibling = m->barwin;
		for (c = m->stack; c; c = c->snext)
			if (!c->isfloating && isvisible(c)) {
				XConfigureWindow(dpy, c->win, CWSibling|CWStackMode, &wc);
				wc.sibling = c->win;
			}
	}
	XSync(dpy, False);
	while (XCheckMaskEvent(dpy, EnterWindowMask, &ev));
}

void
run(void)
{
	XEvent ev;
	/* main event loop */
	XSync(dpy, False);
	while (running) {
		/* draw marked bars only once there's nothing left to handle */
		if (!XPending(dpy))
			flushbars();
		if (XNextEvent(dpy, &ev))
			break;
		if (handler[ev.type])
			handler[ev.type](&ev); /* call handler */
	}
}

void
scan(void)
{
	uint i, num;
	Window d1, d2, *wins = NULL;
	XWindowAttributes wa;

	if (XQueryTree(dpy, root, &d1, &d2, &wins, &num)) {
		for (i = 0; i < num; i++) {
			if (!XGetWindowAttributes(dpy, wins[i], &wa)
			|| wa.override_redirect || XGetTransientForHint(dpy, wins[i], &d1))
				continue;
			if (wa.map_state == IsViewable || getstate(wins[i]) == IconicState)
				manage(wins[i], &wa);
		}
		for (i = 0; i < num; i++) { /* now the transients */
			if (!XGetWindowAttributes(dpy, wins[i], &wa))
				continue;
			if (XGetTransientForHint(dpy, wins[i], &d1)
			&& (wa.map_state == IsViewable || getstate(wins[i]) == IconicState))
				manage(wins[i], &wa);
		}
		if (wins)
			XFree(wins);
	}
}

int
sendevent(Client *c, Atom proto)
{
	int n;
	Atom *protocols;
	int exists = 0;
	XEvent ev;

	if (XGetWMProtocols(dpy, c->win, &protocols, &n)) {
		while (!exists && n--)
			exists = protocols[n] == proto;
		XFree(protocols);
	}
	if (exists) {
		ev.type = ClientMessage;
		ev.xclient.window = c->win;
		ev.xclient.message_type = wmatom[WMProtocols];
		ev.xclient.format = 32;
		ev.xclient.data.l[0] = proto;
		ev.xclient.data.l[1] = CurrentTime;
		XSendEvent(dpy, c->win, False, NoEventMask, &ev);
	}
	return exists;
}

void
sendmon(Client *c, Monitor *m)
{
	if (c->mon == m)
		return;

	unfocus(c, 1);
	grp_leave(c->mon, c);
	detachstack(c);
	c->mon = m;
	attach(c);
	attachstack(c);
	if (c->isfullscreen)
		resizeclient(c, m->mx, m->my, m->mw, m->mh);
	focus(NULL);
	arrange(NULL);
}

void
setclientstate(Client *c, long state)
{
	long data[] = { state, None };

	XChangeProperty(dpy, c->win, wmatom[WMState], wmatom[WMState], 32,
		PropModeReplace, (unsigned char *)data, 2);
}

/* switch curgrp to g (NULL: the new-group slot), the group left becoming
 * the previous one: every change of curgrp does that */
void
setcurgrp(Monitor *m, Group *g)
{
	if (g == m->curgrp)
		return;
	m->prevgrp = m->curgrp;
	m->curgrp = g;
}

void
setfocus(Client *c)
{
	if (!c->neverfocus)
		XSetInputFocus(dpy, c->win, RevertToPointerRoot, CurrentTime);
	XChangeProperty(dpy, root, netatom[NetActiveWindow], XA_WINDOW, 32,
		PropModeReplace, (unsigned char *)&c->win, 1);
	sendevent(c, wmatom[WMTakeFocus]);
}

void
setfullscreen(Client *c, int fullscreen)
{
	Monitor *m = c->mon;

	if (fullscreen && !c->isfullscreen) {
		XChangeProperty(dpy, c->win, netatom[NetWMState], XA_ATOM, 32,
			PropModeReplace, (unsigned char*)&netatom[NetWMFullscreen], 1);
		c->isfullscreen = 1;
		c->oldstate = c->isfloating;
		c->oldbw = c->bw;
		c->bw = 0;
		c->isfloating = 1;
		resizeclient(c, m->mx, m->my, m->mw, m->mh);
		XRaiseWindow(dpy, c->win);
	} else if (!fullscreen && c->isfullscreen){
		XChangeProperty(dpy, c->win, netatom[NetWMState], XA_ATOM, 32,
			PropModeReplace, (unsigned char*)0, 0);
		c->isfullscreen = 0;
		c->isfloating = c->oldstate;
		c->bw = c->oldbw;
		c->x = c->oldx;
		c->y = c->oldy;
		c->w = c->oldw;
		c->h = c->oldh;
		resizeclient(c, c->x, c->y, c->w, c->h);
		arrange(m);
	}
}

void
setlayout(const Arg *arg)
{
	LayoutParams *p;
	if (!arg || !(p = layoutparams(selmon)))
		return;

	const int i = arg->i;
	if (i < 0 || (uint)i >= LENGTH(layouts) || (uint)i == p->lt_idx)
		return;

	p->lt_idx = i;
	arrange(selmon);
}

/* arg > 1.0 will set mfact absolutely */
void
setmfact(const Arg *arg)
{
	LayoutParams *p;
	if (!arg || !(p = layoutparams(selmon)))
		return;

	float f = arg->f < 1.0 ? arg->f + p->mfact : arg->f - 1.0;
	if (f < 0.10 || f > 0.90)
		return;
	p->mfact = f;
	arrange(selmon);
}

void
setup(void)
{
	size_t i;
	XSetWindowAttributes wa;
	Atom utf8string;
	struct sigaction sa;

	/* do not transform children into zombies when they terminate */
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_NOCLDSTOP | SA_NOCLDWAIT | SA_RESTART;
	sa.sa_handler = SIG_IGN;
	sigaction(SIGCHLD, &sa, NULL);

	/* clean up any zombies (inherited from .xinitrc etc) immediately */
	while (waitpid(-1, NULL, WNOHANG) > 0);

	/* init screen */
	screen = DefaultScreen(dpy);
	sw = DisplayWidth(dpy, screen);
	sh = DisplayHeight(dpy, screen);
	root = RootWindow(dpy, screen);
	drw = drw_create(dpy, screen, root, sw, sh);
	if (!drw_fontset_create(drw, fonts, LENGTH(fonts)))
		die("no fonts could be loaded.");

	lrpad = drw->fonts->h;
	bh = drw->fonts->h + 2;

	updategeom();
	/* init atoms */
	utf8string = XInternAtom(dpy, "UTF8_STRING", False);
	wmatom[WMProtocols] = XInternAtom(dpy, "WM_PROTOCOLS", False);
	wmatom[WMDelete] = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
	wmatom[WMState] = XInternAtom(dpy, "WM_STATE", False);
	wmatom[WMTakeFocus] = XInternAtom(dpy, "WM_TAKE_FOCUS", False);
	netatom[NetActiveWindow] = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
	netatom[NetSupported] = XInternAtom(dpy, "_NET_SUPPORTED", False);
	netatom[NetWMName] = XInternAtom(dpy, "_NET_WM_NAME", False);
	netatom[NetWMState] = XInternAtom(dpy, "_NET_WM_STATE", False);
	netatom[NetWMCheck] = XInternAtom(dpy, "_NET_SUPPORTING_WM_CHECK", False);
	netatom[NetWMFullscreen] = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
	netatom[NetWMWindowType] = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
	netatom[NetWMWindowTypeDialog] = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DIALOG", False);
	netatom[NetClientList] = XInternAtom(dpy, "_NET_CLIENT_LIST", False);
	netatom[NetWMPid] = XInternAtom(dpy, "_NET_WM_PID", False);
	/* init cursors */
	cursor[CurNormal] = drw_cur_create(drw, XC_left_ptr);
	cursor[CurResize] = drw_cur_create(drw, XC_sizing);
	cursor[CurMove] = drw_cur_create(drw, XC_fleur);
	/* init appearance */
	scheme = ecalloc(LENGTH(colors), sizeof(Clr *));
	for (i = 0; i < LENGTH(colors); i++)
		scheme[i] = drw_scm_create(drw, colors[i], 3);
	/* init bars */
	updatebars();
	updatestatus();
	/* supporting window for NetWMCheck */
	wmcheckwin = XCreateSimpleWindow(dpy, root, 0, 0, 1, 1, 0, 0, 0);
	XChangeProperty(dpy, wmcheckwin, netatom[NetWMCheck], XA_WINDOW, 32,
		PropModeReplace, (unsigned char *) &wmcheckwin, 1);
	XChangeProperty(dpy, wmcheckwin, netatom[NetWMName], utf8string, 8,
		PropModeReplace, (unsigned char *) "dgm", 3);
	XChangeProperty(dpy, root, netatom[NetWMCheck], XA_WINDOW, 32,
		PropModeReplace, (unsigned char *) &wmcheckwin, 1);
	/* EWMH support per view */
	XChangeProperty(dpy, root, netatom[NetSupported], XA_ATOM, 32,
		PropModeReplace, (unsigned char *) netatom, NetLast);
	XDeleteProperty(dpy, root, netatom[NetClientList]);
	/* select events */
	wa.cursor = cursor[CurNormal]->cursor;
	wa.event_mask = SubstructureRedirectMask|SubstructureNotifyMask
		|ButtonPressMask|PointerMotionMask|EnterWindowMask
		|LeaveWindowMask|StructureNotifyMask|PropertyChangeMask;
	XChangeWindowAttributes(dpy, root, CWEventMask|CWCursor, &wa);
	XSelectInput(dpy, root, wa.event_mask);
	grabkeys();
	focus(NULL);
}

void
seturgent(Client *c, int urg)
{
	XWMHints *wmh;

	c->isurgent = urg;
	if (!(wmh = XGetWMHints(dpy, c->win)))
		return;
	wmh->flags = urg ? (wmh->flags | XUrgencyHint) : (wmh->flags & ~XUrgencyHint);
	XSetWMHints(dpy, c->win, wmh);
	XFree(wmh);
}

/* the jump to an urgent client: its group, with it focused (which also
 * clears its urgency). with the class filter on, it switches to c's class.
 * c is always on selmon: it comes from selmon's bar or stack */
void
showclient(Client *c)
{
	if (!c)
		return;

	if (selmon->classview && c->class != selmon->curcls) {
		selmon->prevcls = selmon->curcls;
		selmon->curcls = c->class;
	}
	viewgroup(selmon, c->group);
	focus(c);
	restack(selmon);
}

void
showhide(Client *c)
{
	if (!c)
		return;

	const Layout *lt = curlayout(c->mon);
	if (isvisible(c)) {
		/* show clients top down */
		XMoveWindow(dpy, c->win, c->x, c->y);
		if ((!lt || !lt->arrange || c->isfloating) && !c->isfullscreen)
			resize(c, c->x, c->y, c->w, c->h, 0);
		showhide(c->snext);
	} else {
		/* hide clients bottom up */
		showhide(c->snext);
		XMoveWindow(dpy, c->win, WIDTH(c) * -2, c->y);
	}
}

void
spawn(const Arg *arg)
{
	spawnpid(arg);
}

/* returns the child's pid, which is also the spawned program's (exec, no
 * extra fork), or -1 */
pid_t
spawnpid(const Arg *arg)
{
	struct sigaction sa;
	pid_t pid;

	if (arg->v == dmenucmd)
		snprintf(dmenumon, sizeof dmenumon, "%d", selmon->num);
	if ((pid = fork()) == -1) {
		fprintf(stderr, "dgm: fork failed: %s\n", strerror(errno));
		return -1;
	}
	if (pid == 0) {
		if (dpy)
			close(ConnectionNumber(dpy));
		setsid();

		sigemptyset(&sa.sa_mask);
		sa.sa_flags = 0;
		sa.sa_handler = SIG_DFL;
		sigaction(SIGCHLD, &sa, NULL);

		execvp(((char **)arg->v)[0], (char **)arg->v);
		die("dgm: execvp '%s' failed:", ((char **)arg->v)[0]);
	}
	return pid;
}

void
tile(Monitor *m, int reverse)
{
	int i, n, h, mw, mx, sx, my, sy;
	Client *c;

	for (n = 0, c = nexttiled(m->clients); c; c = nexttiled(c->next), n++);
	if (n == 0)
		return;

	LayoutParams *p = layoutparams(m);
	if (n > 1) {
		mw = m->ww * p->mfact;
		mx = reverse ? m->ww - mw : 0;
		sx = reverse ? 0 : mw;
	} else {
		mw = m->ww;
		mx = sx = 0;
	}

	for (i = my = sy = 0, c = nexttiled(m->clients); c; c = nexttiled(c->next), i++)
		if (i < 1) {
			h = (m->wh - my) / (MIN(n, 1) - i);
			resize(c, m->wx + mx, m->wy + my, mw - (2*c->bw), h - (2*c->bw), 0);
			if (my + HEIGHT(c) < m->wh)
				my += HEIGHT(c);
		} else {
			h = (m->wh - sy) / (n - i);
			resize(c, m->wx + sx, m->wy + sy, m->ww - mw - (2*c->bw), h - (2*c->bw), 0);
			if (sy + HEIGHT(c) < m->wh)
				sy += HEIGHT(c);
		}
}

void
tile_l(Monitor *m)
{
	tile(m, 0);
}

void
tile_r(Monitor *m)
{
	tile(m, 1);
}

/* turn the class filter on for the focused window's class, or off again,
 * independently of narrow. the focused window and its group stay */
void
toggle_class(const Arg *arg)
{
	if (selmon->classview)
		class_off(arg);
	else if (selmon->sel)
		viewclass(selmon->sel->class);
}

void
toggle_desktop(const Arg *arg)
{
	selmon->hidden = !selmon->hidden;

	focus(NULL);
	arrange(selmon);
}

/* narrow the taskbar to the current group, or back to every client listed
 * (view_all). what is shown stays the same; the class filter is left alone,
 * see toggle_class */
void
toggle_narrow(const Arg *arg)
{
	if (selmon->narrow) {
		view_all(arg);
		return;
	}
	selmon->narrow = 1;
	selmon->hidden = 0;

	focus(selmon->sel);
	arrange(selmon);
}

void
togglebar(const Arg *arg)
{
	selmon->showbar = !selmon->showbar;
	updatebarpos(selmon);
	XMoveResizeWindow(dpy, selmon->barwin, selmon->wx, selmon->by, selmon->ww, bh);
	arrange(selmon);
}

void
togglefloating(const Arg *arg)
{
	Client *sel = selmon->sel;

	if (!sel)
		return;
	if (sel->isfullscreen) /* no support for fullscreen windows */
		return;
	sel->isfloating = !sel->isfloating || sel->isfixed;
	if (sel->isfloating)
		resize(sel, sel->x, sel->y, sel->w, sel->h, 0);
	arrange(selmon);
}

void
unfocus(Client *c, int setfocus)
{
	if (!c)
		return;
	grabbuttons(c, 0);
	XSetWindowBorder(dpy, c->win, scheme[SchemeNormal][ColBorder].pixel);
	if (setfocus) {
		XSetInputFocus(dpy, root, RevertToPointerRoot, CurrentTime);
		XDeleteProperty(dpy, root, netatom[NetActiveWindow]);
	}
}

void
unmanage(Client *c, int destroyed)
{
	Monitor *m = c->mon;
	XWindowChanges wc;

	releaseclass(c);

	grp_leave(m, c);
	detachstack(c);
	if (!destroyed) {
		wc.border_width = c->oldbw;
		XGrabServer(dpy); /* avoid race conditions */
		XSetErrorHandler(xerrordummy);
		XSelectInput(dpy, c->win, NoEventMask);
		XConfigureWindow(dpy, c->win, CWBorderWidth, &wc); /* restore border */
		XUngrabButton(dpy, AnyButton, AnyModifier, c->win);
		setclientstate(c, WithdrawnState);
		XSync(dpy, False);
		XSetErrorHandler(xerror);
		XUngrabServer(dpy);
	}
	free(c);

	focus(NULL);
	updateclientlist();
	arrange(m);
}

void
unmapnotify(XEvent *e)
{
	Client *c;
	XUnmapEvent *ev = &e->xunmap;

	if ((c = wintoclient(ev->window))) {
		if (ev->send_event)
			setclientstate(c, WithdrawnState);
		else
			unmanage(c, 0);
	}
}

void
updatebarpos(Monitor *m)
{
	m->wy = m->my;
	m->wh = m->mh;

	if (m->showbar) {
		m->wh -= bh;
		m->by = m->topbar ? m->wy : m->wy + m->wh;
		m->wy = m->topbar ? m->wy + bh : m->wy;
	} else
		m->by = -bh;
}

void
updatebars(void)
{
	Monitor *m;
	XSetWindowAttributes wa = {
		.override_redirect = True,
		.background_pixmap = ParentRelative,
		.event_mask = ButtonPressMask|ExposureMask
	};
	XClassHint ch = {"dgm", "dgm"};
	for (m = mons; m; m = m->next) {
		if (m->barwin)
			continue;
		m->barwin = XCreateWindow(dpy, root, m->wx, m->by, m->ww, bh, 0, DefaultDepth(dpy, screen),
				CopyFromParent, DefaultVisual(dpy, screen),
				CWOverrideRedirect|CWBackPixmap|CWEventMask, &wa);
		XDefineCursor(dpy, m->barwin, cursor[CurNormal]->cursor);
		XMapRaised(dpy, m->barwin);
		XSetClassHint(dpy, m->barwin, &ch);
	}
}

void
updateclientlist(void)
{
	Client *c;
	Monitor *m;

	XDeleteProperty(dpy, root, netatom[NetClientList]);
	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next)
			XChangeProperty(dpy, root, netatom[NetClientList],
				XA_WINDOW, 32, PropModeAppend,
				(unsigned char *) &(c->win), 1);
}

int
updategeom(void)
{
	int dirty = 0;

#ifdef XINERAMA
	if (XineramaIsActive(dpy)) {
		int i, j, n, nn;
		Client *c;
		Monitor *m;
		XineramaScreenInfo *info = XineramaQueryScreens(dpy, &nn);
		XineramaScreenInfo *unique = NULL;

		for (n = 0, m = mons; m; m = m->next, n++);
		/* only consider unique geometries as separate screens */
		unique = ecalloc(nn, sizeof(XineramaScreenInfo));
		for (i = 0, j = 0; i < nn; i++)
			if (isuniquegeom(unique, j, &info[i]))
				memcpy(&unique[j++], &info[i], sizeof(XineramaScreenInfo));
		XFree(info);
		nn = j;

		/* new monitors if nn > n */
		for (i = n; i < nn; i++) {
			for (m = mons; m && m->next; m = m->next);
			if (m)
				m->next = createmon();
			else
				mons = createmon();
		}
		for (i = 0, m = mons; i < nn && m; m = m->next, i++)
			if (i >= n
			|| unique[i].x_org != m->mx || unique[i].y_org != m->my
			|| unique[i].width != m->mw || unique[i].height != m->mh)
			{
				dirty = 1;
				m->num = i;
				m->mx = m->wx = unique[i].x_org;
				m->my = m->wy = unique[i].y_org;
				m->mw = m->ww = unique[i].width;
				m->mh = m->wh = unique[i].height;
				updatebarpos(m);
			}
		/* removed monitors if n > nn */
		for (i = nn; i < n; i++) {
			for (m = mons; m && m->next; m = m->next);
			/* append the clients in order, groups and all: their Group
			 * objects stay valid on the first monitor as they are */
			Client **tail;
			for (tail = &mons->clients; *tail; tail = &(*tail)->next);
			*tail = m->clients;
			for (c = m->clients; c; c = c->next) {
				dirty = 1;
				detachstack(c);
				c->mon = mons;
				attachstack(c);
			}
			m->clients = NULL;
			if (m == selmon)
				selmon = mons;
			cleanupmon(m);
		}
		free(unique);
	} else
#endif /* XINERAMA */
	{ /* default monitor setup */
		if (!mons)
			mons = createmon();
		if (mons->mw != sw || mons->mh != sh) {
			dirty = 1;
			mons->mw = mons->ww = sw;
			mons->mh = mons->wh = sh;
			updatebarpos(mons);
		}
	}
	if (dirty) {
		selmon = mons;
		selmon = wintomon(root);
	}
	return dirty;
}

void
updatenumlockmask(void)
{
	uint i, j;
	XModifierKeymap *modmap;

	numlockmask = 0;
	if (!(modmap = XGetModifierMapping(dpy)))
		return;
	for (i = 0; i < 8; i++)
		for (j = 0; j < (uint)modmap->max_keypermod; j++)
			if (modmap->modifiermap[i * modmap->max_keypermod + j]
				== XKeysymToKeycode(dpy, XK_Num_Lock))
				numlockmask = (1 << i);
	XFreeModifiermap(modmap);
}

void
updatesizehints(Client *c)
{
	long msize;
	XSizeHints size;

	if (!XGetWMNormalHints(dpy, c->win, &size, &msize))
		/* size is uninitialized, ensure that size.flags aren't used */
		size.flags = PSize;
	if (size.flags & PBaseSize) {
		c->basew = MAX(0, size.base_width);
		c->baseh = MAX(0, size.base_height);
	} else if (size.flags & PMinSize) {
		c->basew = MAX(0, size.min_width);
		c->baseh = MAX(0, size.min_height);
	} else
		c->basew = c->baseh = 0;
	if (size.flags & PResizeInc) {
		c->incw = MAX(0, size.width_inc);
		c->inch = MAX(0, size.height_inc);
	} else
		c->incw = c->inch = 0;
	if (size.flags & PMaxSize) {
		c->maxw = MAX(0, size.max_width);
		c->maxh = MAX(0, size.max_height);
	} else
		c->maxw = c->maxh = 0;
	if (size.flags & PMinSize) {
		c->minw = MAX(0, size.min_width);
		c->minh = MAX(0, size.min_height);
	} else if (size.flags & PBaseSize) {
		c->minw = MAX(0, size.base_width);
		c->minh = MAX(0, size.base_height);
	} else
		c->minw = c->minh = 0;
	if ((size.flags & PAspect) && size.min_aspect.x > 0 && size.max_aspect.y > 0) {
		c->mina = (float)size.min_aspect.y / size.min_aspect.x;
		c->maxa = (float)size.max_aspect.x / size.max_aspect.y;
	} else
		c->maxa = c->mina = 0.0;
	c->isfixed = (c->maxw && c->maxh && c->maxw == c->minw && c->maxh == c->minh);
	c->hintsvalid = 1;
}

void
updatestatus(void)
{
	if (!gettextprop(root, XA_WM_NAME, stext, sizeof(stext)))
		strcpy(stext, "");
	markbar(selmon);
}

void
updatetitle(Client *c)
{
	if (!gettextprop(c->win, netatom[NetWMName], c->name, sizeof c->name))
		gettextprop(c->win, XA_WM_NAME, c->name, sizeof c->name);
	if (c->name[0] == '\0') /* hack to mark broken clients */
		strcpy(c->name, broken);
}

void
updatewindowtype(Client *c)
{
	Atom state = getatomprop(c, netatom[NetWMState]);
	Atom wtype = getatomprop(c, netatom[NetWMWindowType]);

	if (state == netatom[NetWMFullscreen])
		setfullscreen(c, 1);
	if (wtype == netatom[NetWMWindowTypeDialog])
		c->isfloating = 1;
}

void
updatewmhints(Client *c)
{
	XWMHints *wmh;

	if ((wmh = XGetWMHints(dpy, c->win))) {
		if (c == selmon->sel && wmh->flags & XUrgencyHint) {
			wmh->flags &= ~XUrgencyHint;
			XSetWMHints(dpy, c->win, wmh);
		} else
			c->isurgent = (wmh->flags & XUrgencyHint) ? 1 : 0;
		if (wmh->flags & InputHint)
			c->neverfocus = !wmh->input;
		else
			c->neverfocus = 0;
		XFree(wmh);
	}
}

/* list every client again: narrow and hidden off. the class filter is
 * separate and stays as it is (class_off, toggle_class) */
void
view_all(const Arg *arg)
{
	selmon->narrow = 0;
	selmon->hidden = 0;

	focus(selmon->sel);
	arrange(selmon);
}

/* view_all and spawn arg->v; its window starts a group at the head of the
 * client list, which is shown (with the class filter on, it switches to the
 * window's class, as for any new window). it's recognized by _NET_WM_PID, so a program
 * that doesn't set it (or forks before mapping) just attaches as usual */
void
view_all_spawn(const Arg *arg)
{
	pid_t pid;

	view_all(arg);
	pid = spawnpid(arg);
	front_pid = pid > 0 ? pid : 0;
}

/* turn the class filter on for cls, focusing its most recently focused
 * listed client, whose group is then shown */
void
viewclass(Class *cls)
{
	Client *c;

	if (!cls) {
		return;
	} else if (cls == selmon->curcls) {
		if (selmon->classview && !selmon->hidden)
			return;
	} else {
		selmon->prevcls = selmon->curcls;
		selmon->curcls = cls;
	}

	selmon->classview = 1;
	selmon->hidden = 0;

	for (c = selmon->stack; c && !islisted(c); c = c->snext);
	focus(c);
	arrange(selmon);
}

/* show group g (NULL: the empty new-group slot), focusing its most recently
 * focused client shown. the filters stay as they are. no early return when
 * g is already shown: callers may have reordered the list */
void
viewgroup(Monitor *m, Group *g)
{
	setcurgrp(m, g);
	m->hidden = 0;

	focus(NULL);
	arrange(m);
}

/* show the group at idx: -1 is the last group, past the end the new slot */
void
viewgroupat(Monitor *m, int idx)
{
	if (idx < 0)
		idx = MAX(grp_count(m) - 1, 0);
	viewgroup(m, grp_at(m, idx));
}

pid_t
winpid(Window w)
{
	int format;
	unsigned long n, extra;
	unsigned char *p = NULL;
	Atom type;
	pid_t pid = 0;

	if (XGetWindowProperty(dpy, w, netatom[NetWMPid], 0L, 1L, False, XA_CARDINAL,
		&type, &format, &n, &extra, &p) == Success && p) {
		if (n > 0 && format == 32)
			pid = *(long *)p;
		XFree(p);
	}
	return pid;
}

Client *
wintoclient(Window w)
{
	Client *c;
	Monitor *m;

	for (m = mons; m; m = m->next)
		for (c = m->clients; c; c = c->next)
			if (c->win == w)
				return c;
	return NULL;
}

Monitor *
wintomon(Window w)
{
	int x, y;
	Client *c;
	Monitor *m;

	if (w == root && getrootptr(&x, &y))
		return recttomon(x, y, 1, 1);
	for (m = mons; m; m = m->next)
		if (w == m->barwin)
			return m;
	if ((c = wintoclient(w)))
		return c->mon;
	return selmon;
}

/* There's no way to check accesses to destroyed windows, thus those cases are
 * ignored (especially on UnmapNotify's). Other types of errors call Xlibs
 * default error handler, which may call exit. */
int
xerror(Display *dpy, XErrorEvent *ee)
{
	if (ee->error_code == BadWindow
	|| (ee->request_code == X_SetInputFocus && ee->error_code == BadMatch)
	|| (ee->request_code == X_PolyText8 && ee->error_code == BadDrawable)
	|| (ee->request_code == X_PolyFillRectangle && ee->error_code == BadDrawable)
	|| (ee->request_code == X_PolySegment && ee->error_code == BadDrawable)
	|| (ee->request_code == X_ConfigureWindow && ee->error_code == BadMatch)
	|| (ee->request_code == X_GrabButton && ee->error_code == BadAccess)
	|| (ee->request_code == X_GrabKey && ee->error_code == BadAccess)
	|| (ee->request_code == X_CopyArea && ee->error_code == BadDrawable))
		return 0;
	fprintf(stderr, "dgm: fatal error: request code=%d, error code=%d\n",
		ee->request_code, ee->error_code);
	return xerrorxlib(dpy, ee); /* may call exit */
}

int
xerrordummy(Display *dpy, XErrorEvent *ee)
{
	return 0;
}

/* Startup Error handler to check if another window manager
 * is already running. */
int
xerrorstart(Display *dpy, XErrorEvent *ee)
{
	die("dgm: another window manager is already running");
	return -1;
}

int
main(int argc, char *argv[])
{
	if (argc == 2 && !strcmp("-v", argv[1]))
		die("dgm-"VERSION);
	else if (argc != 1)
		die("usage: dgm [-v]");
	if (!setlocale(LC_CTYPE, "") || !XSupportsLocale())
		fputs("warning: no locale support\n", stderr);
	if (!(dpy = XOpenDisplay(NULL)))
		die("dgm: cannot open display");
	checkotherwm();
	setup();
#ifdef __OpenBSD__
	if (pledge("stdio rpath proc exec", NULL) == -1)
		die("pledge");
#endif /* __OpenBSD__ */
	scan();
	run();
	cleanup();
	XCloseDisplay(dpy);

	return return_code;
}
