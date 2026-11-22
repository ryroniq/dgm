/* See LICENSE file for copyright and license details. */

/* constants */
#define EXIT_RELOAD       1
#define RESIZEHINTS       0     /* 1 means respect size hints in tiled resizals */
#define LOCKFULLSCREEN    1     /* 1 will force focus on the fullscreen window */
#define REFRESH_RATE      120    /* refresh rate (per second) for client move/resize */
#define BORDER_PX         1     /* border pixel of windows */
#define SNAP_PX           16    /* snap pixel */
#define TOPBAR            1     /* 0 means bottom bar */
#define SHOWBAR           1
#define BAR_CLASS_MAX     5
#define BAR_CLIENT_MAX    10
#define BAR_CLIENT_WIDTH  150
#define BAR_URGENT_MAX    3
#define BAR_URGENT_WIDTH  100
#define BAR_STATUS_LENGTH 100
#define BAR_STATUS_WIDTH  100

/* appearance */
static const char *fonts[]          = { "sans-serif:size=11" };
static const char dmenufont[]       = "sans-serif:size=15";

static const char col_white1[]      = "#ffffff";
static const char col_white2[]      = "#eeeeee";
static const char col_black1[]      = "#000000";
static const char col_black2[]      = "#191919";
static const char col_black3[]      = "#2a2a2a";
static const char col_bdr0[]        = "#242424";
static const char col_bdr2[]        = "#00c2ae";
static const char col_bdr3[]        = "#0090ff";
static const char col_red[]         = "#f32f7c";
static const char col_green[]       = "#afff00";
static const char col_blue[]        = "#00bbff";
static const char col_yellow[]      = "#ffff00";
static const char col_emerald[]     = "#00f2ae";
static const char col_purple[]      = "#be2df1";
static const char col_dmenu_selbg[] = "#0077cc";

static const char *colors[][3]      = {
	/*                   fg            bg            border   */
	[SchemeNormal]    = { col_white2,   col_black2,   col_bdr0 },
	/* SchemeGroup colors the current group's label, the selected title and the
	 * taskbar arrows; the focused border is SchemeGroup's, or SchemeClass's with
	 * the class filter on. the class list is always SchemeClass */
	[SchemeClass]     = { col_emerald,  col_black2,   col_bdr2 },
	[SchemeGroup]     = { col_blue,     col_black2,   col_bdr3 },
	[SchemeClntLbl]   = { col_white1,   col_black3,   col_bdr0 },
	[SchemeUrgent]    = { col_purple,   col_white1,   col_bdr0 },
	[SchemeTransient] = { col_red,      col_black2,   col_bdr0 },
	[SchemeStatus]    = { col_white2,   col_black2,   col_bdr0 },
	[SchemeLayout]    = { col_green,    col_black2,   col_bdr0 },
	[SchemeNclient]   = { col_red,      col_black2,   col_bdr0 },
	[SchemeMfact]     = { col_yellow,   col_black2,   col_bdr0 },
};

/* `rename` merges `class` into that name's Class bucket (shared bar entry)
 * -- it's not just a display label, see ClassRule. */
static const ClassRule crules[] = {
	/* class                        rename     */
	{ "st-256color",                "st",       },
	{ "firefox",                    "Firefox",  },
	{ "Brave-browser",              "Brave",    },
	{ "install4j-jclient-Launcher", "Java",     },
};

/* params of new groups (see grp_attach)        mfact  lt_idx */
static const LayoutParams default_lt_params = { 0.5,   1 };

/* layouts */
static const Layout layouts[] = {
	/* growmax caps how far a group grows by itself as windows open in it (0:
	 * never); past it a new window starts its own group. incnclient ignores it */
	/* symbol     arrange     growmax */
	{ "[M]",      monocle,    8 },
	{ "[]=",      tile_l,     4 },
	{ "=[]",      tile_r,     4 },
	{ "><>",      NULL,       6 },
};

/* client labels */
static const char *clabels[] = {
	"1", "2", "3", "4", "5", "6", "7", "8", "9", "10",
};

/* group labels, indexed by group position (see GROUPKEYS) */
static const char *groups[] = {
	"K", "L", "D", "C", "V",
	"N", "R", "S", "T", "G",
	";", "X", "M", "W", "Z",
};

/* key definitions */
#define MODKEY Mod4Mask
#define CLIENTKEYS(KEY,IDX) \
	{ MODKEY,                     KEY,   client_select,        {.i = IDX} },
#define CLASSKEYS(KEY,IDX) \
	{ MODKEY,                     KEY,   class_select,         {.i = IDX} },
#define GROUPKEYS(KEY,IDX) \
	{ MODKEY,                     KEY,   group_select,         {.i = IDX} }, \
	{ MODKEY|ShiftMask,           KEY,   client_move_group,    {.i = IDX} },

/* commands */
static char dmenumon[8] = "0"; /* component of dmenucmd, manipulated in spawn() */
static const char *dmenucmd[] = {
	"mydmenu",
	"-m",   dmenumon,
	"-fn",  dmenufont,
	"-nb",  col_black2,
	"-nf",  col_white1,
	"-sb",  col_dmenu_selbg,
	"-sf",  col_white2,
	NULL,
};
static const char *termcmd[]  = { "st", NULL };

static const Key keys[] = {
	/* modifier                       key       function              argument */
	{ MODKEY|ShiftMask,         XK_Delete,      reload,               {0} },
	{ MODKEY|ShiftMask,         XK_Escape,      quit,                 {0} },
	{ MODKEY|ShiftMask,      XK_BackSpace,      killclient,           {0} },
	{ MODKEY,                        XK_i,      spawn,                {.v = dmenucmd} },
	{ MODKEY|ShiftMask,              XK_i,      spawn,                {.v = termcmd} },
	{ MODKEY|ShiftMask,         XK_Return,      spawn,                {.v = termcmd} },
	{ MODKEY,                   XK_Return,      client_select,        {.i =  0} },
	{ MODKEY,                      XK_Tab,      dwim_select,          {.i =  0} },
	{ MODKEY,                    XK_space,      togglefloating,       {0} },
	{ MODKEY,               XK_apostrophe,      toggle_narrow,        {0} },
	{ MODKEY|ShiftMask,     XK_apostrophe,      toggle_desktop,       {0} },
	{ MODKEY|ControlMask,   XK_apostrophe,      toggle_class,         {0} },
	{ MODKEY,                    XK_slash,      togglebar,            {0} },
	{ MODKEY,                    XK_comma,      clear_status_text,    {0} },
	{ MODKEY,                   XK_period,      client_select_urg,    {0} },
	{ MODKEY,                    XK_grave,      banish_pointer,       {0} },
	{ MODKEY,                        XK_j,      group_new,            {0} },
	{ MODKEY|ShiftMask,              XK_j,      client_move_group,    {.i = INT_MAX} }, /* to a new group */
	{ MODKEY,                        XK_b,      client_split,         {0} },
	{ MODKEY|ShiftMask,              XK_b,      group_normalize,      {0} },
	{ MODKEY,                        XK_p,      setlayout,            {.i =  0} },
	{ MODKEY,              XK_bracketleft,      setlayout,            {.i =  1} },
	{ MODKEY,             XK_bracketright,      setlayout,            {.i =  2} },
	{ MODKEY,                XK_backslash,      setlayout,            {.i =  3} },
	{ MODKEY,                        XK_q,      dwim_select,          {.i =  1} },
	{ MODKEY,                        XK_u,      dwim_select,          {.i = -1} },
	{ MODKEY|ShiftMask,              XK_q,      dwim_stack,           {.i =  1} },
	{ MODKEY|ShiftMask,              XK_u,      dwim_stack,           {.i = -1} },
	{ MODKEY,                        XK_f,      dwim_adjacent,        {.i = -1} },
	{ MODKEY,                        XK_o,      dwim_adjacent,        {.i =  1} },
	{ MODKEY|ShiftMask,              XK_f,      dwim_swap,            {.i = -1} },
	{ MODKEY|ShiftMask,              XK_o,      dwim_swap,            {.i =  1} },
	{ MODKEY,                        XK_h,      focusstack,           {.i =  1} },
	{ MODKEY,                        XK_a,      focusstack,           {.i = -1} },
	{ MODKEY|ShiftMask,              XK_h,      client_swap,          {.i =  1} },
	{ MODKEY|ShiftMask,              XK_a,      client_swap,          {.i = -1} },
	{ MODKEY|ControlMask,            XK_h,      incnclient,           {.i = -1} },
	{ MODKEY|ControlMask,            XK_a,      incnclient,           {.i =  1} },
	{ MODKEY,                        XK_y,      client_select,        {.i =  1} },
	{ MODKEY,                        XK_e,      client_select,        {.i = -1} },
	{ MODKEY|ShiftMask,              XK_y,      client_stack,         {.i = -1} },
	{ MODKEY|ShiftMask,              XK_e,      client_stack,         {.i =  1} },
	{ MODKEY|ControlMask,            XK_y,      setmfact,             {.f = -0.05} },
	{ MODKEY|ControlMask,            XK_e,      setmfact,             {.f =  0.05} },
	{ MODKEY|Mod1Mask,               XK_y,      setmfact,             {.f = -0.01} },
	{ MODKEY|Mod1Mask,               XK_e,      setmfact,             {.f =  0.01} },
	{ MODKEY,                    XK_minus,      focusmon,             {.i = -1} },
	{ MODKEY,                    XK_equal,      focusmon,             {.i =  1} },
	{ MODKEY|ShiftMask,          XK_minus,      client_move_mon,      {.i = -1} },
	{ MODKEY|ShiftMask,          XK_equal,      client_move_mon,      {.i =  1} },
	CLIENTKEYS(                      XK_1,      1)
	CLIENTKEYS(                      XK_2,      2)
	CLIENTKEYS(                      XK_3,      3)
	CLIENTKEYS(                      XK_4,      4)
	CLIENTKEYS(                      XK_5,      5)
	CLIENTKEYS(                      XK_6,      6)
	CLIENTKEYS(                      XK_7,      7)
	CLIENTKEYS(                      XK_8,      8)
	CLIENTKEYS(                      XK_9,      9)
	CLIENTKEYS(                      XK_0,     10)
	CLASSKEYS(                      XK_F1,      1)
	CLASSKEYS(                      XK_F2,      2)
	CLASSKEYS(                      XK_F3,      3)
	CLASSKEYS(                      XK_F4,      4)
	CLASSKEYS(                      XK_F5,      5)
	CLASSKEYS(                      XK_F6,      6)
	CLASSKEYS(                      XK_F7,      7)
	CLASSKEYS(                      XK_F8,      8)
	CLASSKEYS(                      XK_F9,      9)
	CLASSKEYS(                     XK_F10,     10)
	CLASSKEYS(                     XK_F11,     11)
	CLASSKEYS(                     XK_F12,     12)
	GROUPKEYS(                       XK_k,      1)
	GROUPKEYS(                       XK_l,      2)
	GROUPKEYS(                       XK_d,      3)
	GROUPKEYS(                       XK_c,      4)
	GROUPKEYS(                       XK_v,      5)
	GROUPKEYS(                       XK_n,      6)
	GROUPKEYS(                       XK_r,      7)
	GROUPKEYS(                       XK_s,      8)
	GROUPKEYS(                       XK_t,      9)
	GROUPKEYS(                       XK_g,     10)
	GROUPKEYS(               XK_semicolon,     11)
	GROUPKEYS(                       XK_x,     12)
	GROUPKEYS(                       XK_m,     13)
	GROUPKEYS(                       XK_w,     14)
	GROUPKEYS(                       XK_z,     15)
};

/* button definitions */
/* click can be ClkClass, ClkGroup, ClkLayout, ClkLayoutParam, ClkClientList, ClkClientWin, or ClkRootWin.
 * ClkGroup is a group label: narrowed the current group's, after the classes,
 * else one in the taskbar (where the wheel acts as on the tasks, ClkClientList:
 * the labels move as groups change). the click goes to that group first; a
 * left click (on the current one: toggle_narrow) is handled by buttonpress
 * itself. a middle click on a task also goes to the task's group first */
static const Button buttons[] = {
	/* click             event mask   button      function              argument */
	{ ClkClass,          0,           Button4,    class_adjacent,       {.i = -1} },
	{ ClkClass,          0,           Button5,    class_adjacent,       {.i =  1} },
	{ ClkClass,          0,           Button2,    view_all_spawn,       {.v = termcmd } },
	{ ClkClass,          0,           Button3,    class_off,            {0} },
	{ ClkGroup,          0,           Button2,    spawn,                {.v = termcmd } },
	{ ClkGroup,          0,           Button3,    view_all,             {0} },
	{ ClkGroup,          0,           Button4,    group_adjacent,       {.i = -1} },
	{ ClkGroup,          0,           Button5,    group_adjacent,       {.i =  1} },
	{ ClkLayout,         0,           Button1,    setlayout,            {.i =  1} },
	{ ClkLayout,         0,           Button2,    setlayout,            {.i =  0} },
	{ ClkLayout,         0,           Button3,    setlayout,            {.i =  2} },
	{ ClkLayoutParam,    0,           Button1,    incnclient,           {.i =  1} },
	{ ClkLayoutParam,    0,           Button3,    incnclient,           {.i = -1 } },
	{ ClkLayoutParam,    0,           Button4,    setmfact,             {.f =  0.01} },
	{ ClkLayoutParam,    0,           Button5,    setmfact,             {.f = -0.01} },
	{ ClkClientList,     0,           Button1,    client_select,        {0} },
	{ ClkClientList,     0,           Button2,    spawn,                {.v = termcmd } },
	{ ClkClientList,     0,           Button4,    focusstack,           {.i = -1} },
	{ ClkClientList,     0,           Button5,    focusstack,           {.i =  1} },
	{ ClkClientWin,      MODKEY,      Button1,    movemouse,            {0} },
	{ ClkClientWin,      MODKEY,      Button2,    togglefloating,       {0} },
	{ ClkClientWin,      MODKEY,      Button3,    resizemouse,          {0} },
};
