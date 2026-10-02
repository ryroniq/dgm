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
	/* the view's colors: SchemeGroup by default, SchemeClass with the class
	 * filter on (the current group's label, the selection, the border) */
	[SchemeClass]     = { col_emerald,  col_black2,   col_bdr2 },
	[SchemeGroup]     = { col_blue,     col_black2,   col_bdr3 },
	[SchemeClntLbl]   = { col_white1,   col_black3,   col_bdr0 },
	[SchemeUrgent]    = { col_purple,   col_black2,   col_bdr0 },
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
	"Q", "W", "E", "R", "T",
	"A", "S", "D", "F", "G",
	"Z", "X", "C", "V", "B", "N", "M",
};

/* key definitions */
#define MODKEY Mod4Mask
#define CCKEYS(KEY,IDX) \
	{ MODKEY,                     KEY,   client_select,        {.i = IDX} }, \
	{ MODKEY|ShiftMask,           KEY,   class_select,         {.i = IDX} },
#define GROUPKEYS(KEY,IDX) \
	{ MODKEY,                     KEY,   group_select,         {.i = IDX} }, \
	{ MODKEY|ShiftMask,           KEY,   client_move_group,    {.i = IDX} },

/* commands */
static char dmenumon[2] = "0"; /* component of dmenucmd, manipulated in spawn() */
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
static const char *pavucmd[]  = { "pavucontrol", NULL };

static const Key keys[] = {
	/* modifier                       key       function              argument */
	{ MODKEY|ShiftMask,         XK_Delete,      reload,               {0} },
	{ MODKEY|ShiftMask,         XK_Escape,      quit,                 {0} },
	{ MODKEY|ShiftMask,      XK_BackSpace,      killclient,           {0} },
	{ MODKEY,                        XK_p,      spawn,                {.v = dmenucmd} },
	{ MODKEY|ShiftMask,              XK_p,      spawn,                {.v = pavucmd} },
	{ MODKEY|ShiftMask,         XK_Return,      spawn,                {.v = termcmd} },
	{ MODKEY,                   XK_Return,      client_select,        {.i =  0} },
	{ MODKEY,                      XK_Tab,      dwim_select,          {.i =  0} },
	{ MODKEY,                    XK_space,      togglefloating,       {0} },
	{ MODKEY,                    XK_slash,      togglebar,            {0} },
	{ MODKEY,                XK_backslash,      toggle_narrow,        {0} },
	{ MODKEY,                    XK_minus,      client_split,         {0} },
	{ MODKEY,                    XK_equal,      group_new,            {0} },
	{ MODKEY|ShiftMask,          XK_equal,      client_move_group,    {.i = INT_MAX} }, /* to a new group */
	{ MODKEY|ShiftMask,          XK_minus,      group_normalize,      {0} },
	{ MODKEY|ShiftMask,      XK_backslash,      toggle_desktop,       {0} },
	{ MODKEY,                    XK_comma,      clear_status_text,    {0} },
	{ MODKEY,                   XK_period,      client_select_urg,    {0} },
	{ MODKEY,                    XK_grave,      banish_pointer,       {0} },
	{ MODKEY,               XK_apostrophe,      setlayout,            {.i =  0} },
	{ MODKEY,              XK_bracketleft,      setlayout,            {.i =  1} },
	{ MODKEY,             XK_bracketright,      setlayout,            {.i =  2} },
	{ MODKEY,                XK_semicolon,      setlayout,            {.i =  3} },
	{ MODKEY,                        XK_y,      dwim_select,          {.i =  1} },
	{ MODKEY,                        XK_o,      dwim_select,          {.i = -1} },
	{ MODKEY|ShiftMask,              XK_y,      dwim_stack,           {.i =  1} },
	{ MODKEY|ShiftMask,              XK_o,      dwim_stack,           {.i = -1} },
	{ MODKEY,                        XK_u,      dwim_adjacent,        {.i = -1} },
	{ MODKEY,                        XK_i,      dwim_adjacent,        {.i =  1} },
	{ MODKEY|ShiftMask,              XK_u,      dwim_swap,            {.i = -1} },
	{ MODKEY|ShiftMask,              XK_i,      dwim_swap,            {.i =  1} },
	{ MODKEY,                        XK_j,      focusstack,           {.i =  1} },
	{ MODKEY,                        XK_k,      focusstack,           {.i = -1} },
	{ MODKEY|ShiftMask,              XK_j,      client_swap,          {.i =  1} },
	{ MODKEY|ShiftMask,              XK_k,      client_swap,          {.i = -1} },
	{ MODKEY|ControlMask,            XK_j,      incnclient,           {.i = -1} },
	{ MODKEY|ControlMask,            XK_k,      incnclient,           {.i =  1} },
	{ MODKEY,                        XK_h,      client_select,        {.i =  1} },
	{ MODKEY,                        XK_l,      client_select,        {.i = -1} },
	{ MODKEY|ShiftMask,              XK_h,      client_stack,         {.i = -1} },
	{ MODKEY|ShiftMask,              XK_l,      client_stack,         {.i =  1} },
	{ MODKEY|ControlMask,            XK_h,      setmfact,             {.f = -0.05} },
	{ MODKEY|ControlMask,            XK_l,      setmfact,             {.f =  0.05} },
	{ MODKEY|Mod1Mask,               XK_h,      setmfact,             {.f = -0.01} },
	{ MODKEY|Mod1Mask,               XK_l,      setmfact,             {.f =  0.01} },
	{ MODKEY,                     XK_Home,      focusmon,             {.i = -1} },
	{ MODKEY,                      XK_End,      focusmon,             {.i =  1} },
	{ MODKEY|ShiftMask,           XK_Home,      client_move_mon,      {.i = -1} },
	{ MODKEY|ShiftMask,            XK_End,      client_move_mon,      {.i =  1} },
	CCKEYS(                          XK_1,      1)
	CCKEYS(                          XK_2,      2)
	CCKEYS(                          XK_3,      3)
	CCKEYS(                          XK_4,      4)
	CCKEYS(                          XK_5,      5)
	CCKEYS(                          XK_6,      6)
	CCKEYS(                          XK_7,      7)
	CCKEYS(                          XK_8,      8)
	CCKEYS(                          XK_9,      9)
	CCKEYS(                          XK_0,     10)
	GROUPKEYS(                       XK_q,      1)
	GROUPKEYS(                       XK_w,      2)
	GROUPKEYS(                       XK_e,      3)
	GROUPKEYS(                       XK_r,      4)
	GROUPKEYS(                       XK_t,      5)
	GROUPKEYS(                       XK_a,      6)
	GROUPKEYS(                       XK_s,      7)
	GROUPKEYS(                       XK_d,      8)
	GROUPKEYS(                       XK_f,      9)
	GROUPKEYS(                       XK_g,     10)
	GROUPKEYS(                       XK_z,     11)
	GROUPKEYS(                       XK_x,     12)
	GROUPKEYS(                       XK_c,     13)
	GROUPKEYS(                       XK_v,     14)
	GROUPKEYS(                       XK_b,     15)
	GROUPKEYS(                       XK_n,     16)
	GROUPKEYS(                       XK_m,     17)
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
	{ ClkClass,          0,           Button3,    view_all,             {0} },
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
