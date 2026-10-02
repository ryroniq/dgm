/* See LICENSE file for copyright and license details.
 *
 * Test client for the headless tests: maps one window titled NAME, of class
 * $MKWIN_CLASS or else NAME, optionally transient for the window id
 * TRANSIENT_FOR, prints its window id and waits to be killed.
 *
 *	[MKWIN_CLASS=CLASS] mkwin NAME [TRANSIENT_FOR]
 */
#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

int
main(int argc, char *argv[])
{
	Display *dpy;
	Window w;
	XEvent ev;
	XClassHint ch;
	char *class;

	if (argc < 2 || !(dpy = XOpenDisplay(NULL)))
		return 1;
	w = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, 300, 200, 0, 0, 0x336699);
	class = getenv("MKWIN_CLASS");
	ch.res_name = ch.res_class = class && *class ? class : argv[1];
	XSetClassHint(dpy, w, &ch);
	XStoreName(dpy, w, argv[1]);
	if (argc > 2)
		XSetTransientForHint(dpy, w, strtoul(argv[2], NULL, 0));
	XMapWindow(dpy, w);
	XSync(dpy, False);
	printf("0x%lx\n", w);
	fflush(stdout);
	for (;;)
		XNextEvent(dpy, &ev);
}
