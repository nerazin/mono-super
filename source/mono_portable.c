/* Embedded Mono Super editor for Win32 and X11. The host UI thread owns
 * the view and all edits. SPDX-License-Identifier: GPL-3.0-only */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <time.h>
#include "mono_track_ui.h"
#include "mono_version.h"
#include "mono_diagnostics.h"
#include "mono_lfo_graph.h"
#ifndef MT_COMMIT
#define MT_COMMIT "unknown"
#endif
#include "editor/drawing.h"
enum { KEY_SHIFT = 1, KEY_CTRL = 2, KEY_ALT = 4, KEY_SUPER = 8 };
enum { UI_LEFT = 256, UI_RIGHT, UI_UP, UI_DOWN, UI_HOME, UI_END, UI_DELETE, UI_NEXT, UI_PREV };
enum { PHASE_NONE, PHASE_BEGAN = 1, PHASE_CHANGED = 2, PHASE_STATIONARY = 4, PHASE_MAYBEGIN = 8, PHASE_ENDED = 16, PHASE_CANCELLED = 32 };
typedef struct {
   Point pos;
   int clickCount, keyCode;
   unsigned modifierFlags, phase, momentumPhase;
   double scrollingDeltaY;
   bool isARepeat, hasPreciseScrollingDeltas, directionInvertedFromDevice;
} UiEvent;
static double seconds(void);
static uint32_t defaultWidth = MT_GUI_W;
static void followSettings(void);
#include "editor/files.h"
#include "editor/view.h"
#include "editor/graphics.h"
#include "editor/methods.h"
static void ui_openKit(View *view, const Ctl *c);
static void ui_openKitLink(View *view, const Ctl *c);
static void ui_openTrackMenu(View *view, const Ctl *c, Point pt);
static void ui_openMenu(View *view, const Ctl *c);
static void ui_openBend(View *view, Point pt);
static FilePicker *pickerStart(View *v, const char *title, const char *saveAs);
static int pickerPoll(View *v, FilePicker *picker, char *path);
static void pickerDismiss(FilePicker *picker);
static void ui_closePanel(View *view);
static void ui_refreshPanel(View *view);
#include "editor/layout.h"
#include "editor/panel.h"
#include "editor/controls.h"
#include "editor/refresh.h"
#include "editor/input.h"
#include "editor/report.h"
#include "editor/menus.h"
#include "editor/banks.h"
#include "editor/actions.h"
#include "editor/events.h"
#ifdef _WIN32
#include "editor/win32.h"
#else
#include "editor/x11.h"
#endif
