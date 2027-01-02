/* Mono Super editor for Win32 and X11. SPDX-License-Identifier: GPL-3.0-only */
enum { C_TITLE, C_KNOB, C_TAB, C_SLIDER, C_SWITCH, C_KEYS, C_PAD, C_CLEAR, C_COPY, C_PASTE, C_LEN, C_SPEED, C_PAGE, C_PCOPY, C_PPASTE, C_PLOCKS, C_REC, C_ERASE, C_SETUP, C_CLOSE, C_MENU, C_KEEP, C_PATTERN, C_GRID, C_GCOPY, C_GPASTE, C_PCHANGE, C_LANE, C_TRACK, C_MACHINE, C_LANES,
       C_STRIP, C_OSW, C_OBOX, C_OKNOB, C_WIN, C_KIT, C_ARP, C_METER,   /* Mono Super's six tracks and its own parameters (0.16.0) */
       C_RHYTHM,   /* the arpeggiator's rhythm and offset track (0.17.0) */
       C_FADER,    /* the LEVEL slider on each track strip */
       C_GCLEAR,   /* CLEAR PATTERN beside the grid's CPY and PST (0.23.0) */
       C_GKIT,     /* kit linked to the framed pattern */
       C_MAX = 420 };
/* The band has two mutually exclusive sets of controls. Each keeps its own hit boxes. */
enum { S_TRACKS = -2, S_POLY = -1 };
/* Controls of the setup windows have these sections: KIT ASSIGN's KEY VEL and KEY TRK tabs, and the patterns' grid. */
enum { S_VEL = 5, S_KEY = 6, S_PAT = 7, S_JOY, S_MULTI, S_TRIG, S_ARP, S_TRN };
/* The windows by number, _setup: a control's section less S_VEL. The last five are Mono Super's: KIT ASSIGN's joystick, MULTI
 * TRIG, KIT > TRIG, a track's arpeggiator and the pattern's TRANSPOSE. */
enum { W_VEL, W_KEY, W_PAT, W_JOY, W_MULTI, W_TRIG, W_ARP, W_TRN, W_COUNT };
static const double kStepW = 24, kLaneH2 = 144, kSemi = 2;   /* the rhythm and offset track in ARP's window: a step's width, the offsets' lane, points a semitone */
static const double kBandY = 440, kBandH = 104, kStrip = 188;   /* the six tracks' band under the pads: a cell a track, 182 wide, then the unit's own */
static const double kPolyRow = 28, kPolyGap = 4;
static const char *const kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const double kCellW = 28, kCellH = 22;   /* the grid's cells */
static const double kPadY = 324, kLaneY = 281, kLaneH = 14;   /* the pads, and the AMP, FILT and LFO lanes over them */
static const double kDial = 22;   /* a knob's dial, up and down from its centre: the ring of 17, a lock's ring 4 out, 2 wide */
static const Rect kVersion = {{16, 1}, {228, 12}}, kMenuBox = {{16, 17}, {32, 24}};
static const Rect kMachineBox = {{54, 17}, {170, 24}};   /* room at right for the SYN lock count */
static const struct { const char *text; double x, y; } kNames[5] = {{"MIDI TRIGS", 936, 278}, {"LOCKS", 1136, 278}, {"SCALE", 936, 330}, {"LANES", 936, 382}, {"SWING", 1136, 382}};
static void patternName(int k, char t[4]) { snprintf(t, 4, "%c%02u", 'A' + k / 16, (unsigned)k % 16 + 1); }
typedef struct { int kind, id, section; Rect r; const char *label; } Ctl;

static const char *const kSection[4] = {NULL, "AMP", "FILT", "EFX"};   /* the first section is titled with the machine */
static const char *const kSpeed[6] = {"1X", "2X", "3/4X", "3/2X", "1/2X", "1/4X"};
static const char *const kPadKey[16] = {"1", "2", "3", "4", "5", "6", "7", "8", "Q", "W", "E", "R", "T", "Y", "U", "I"};
/* Physical keys, so Shift and non-Latin layouts do not change them. */
enum { K_REC = 16, K_ERASE, K_CLEAR, K_COUNT };   /* after the trigs: A, S and D, the row under them */
static const double kTapSeconds = 0.25;   /* shorter is a tap (toggles the trig), longer only shows the step */
static const double kNoteFade = 0.7;      /* seconds a MIDI note's line takes to fade */
static const double kScrollPause = 0.25;  /* a wheel idle this long has finished its scroll */
static const double kScrollLift = 0.05;   /* fingers lifted this long ago, the scroll does not glide on */
static const double kDragSpan = 200;      /* points of drag that sweep a dial's whole range */
static const double kScrollSpan = 1000;   /* points of scroll that sweep a whole range (400 before 0.5.1) */
static const double kPressFlash = 0.15;   /* seconds CPY or PST stays lit after a click */
static const double kResizePause = 0.5;   /* seconds after which a resize has settled */
static const double kSettingsPause = 0.5; /* seconds between looks at the settings file */
enum { BG = 0x141518, PANEL = 0x1d1f24, LINE = 0x31343c, LABEL = 0xd5d8df, MUTED = 0x858a96, VALUE = 0xeef1f6,
                  LOCK = 0xffb020, MOD = 0xb18cff, TRIG = 0xff453a, TRIGLESS = 0x32d74b, NOTE_OFF = 0xffd60a, NOTE = 0x4cc9ff, DARK = 0x101114,
                  ROUTE = 0xff94c7, FAST = 0xff5fa2, PLUME = 0x8fd3ff };   /* an LFO too quick for its graph's dot to follow; the dot's plume */
#include "dialog.h"
static const double kListRow = 18, kResetTrackWidth = 94;
/* The pin's handle in an LFO tab's top-left corner, and where PTCH, which has no knob, can be
 * dropped: beside the tabs, there only during a drag. */
/* An LFO's SPD: the cycle beside it can be typed, and then it sets MULT too. */
static bool isSpeed(int ident) { return ident >= P_LFO && ident < P_LEVEL && (ident - P_LFO) % 8 == 5; }
static Rect pinRect(int l) { return rect(977 + 76 * l, 16, 13, 14); }
static Rect routeRect(int l) { return rect(976 + 76 * l, 1, 76, 14); }
static const Rect routeDetail = {{490, 1}, {470, 14}};
static Rect pitchRect(void) { return rect(912, 19, 56, 22); }


static const int kKeyCode[K_COUNT] = {'1','2','3','4','5','6','7','8','Q','W','E','R','T','Y','U','I','A','S','D'};
enum { kSpace = ' ', kSlash = '/' };

typedef struct View {
   const clap_plugin_t *p;
   const clap_plugin_params_t *params;
   MtUi *ui;
   clap_param_info_t info[NPARAM];
   Ctl c[C_MAX];
   int n, tab;
   uint64_t sig[C_MAX];
   bool keys, tookSpace;
   bool focus;         /* the window had the keys when last drawn */
   unsigned heldMouse, heldKey, heldLatch, edited, downShift;   /* step masks; downShift: pressed with Shift */
   uint32_t keySeen;                    /* the host notes seen (MtUi.keys_count) */
   int erasing;        /* what holds ERASE: 1 the mouse, 2 its key */
   int recBy;          /* what pressed REC last and is still down, as above, or 0 */
   double recAt;
   double downAt[16], noteAt[UI_STEPS];
   uint32_t noteSeen[UI_STEPS];
   int page;           /* the page the pads show */
   int laneSet;        /* what the lanes over the pads are: 0 the AMP, FILT and LFO trigs, 1 the track's slide and swing tracks (Mono Super) */
   bool pageSel;       /* it is selected, by a right-click: its CPY and PST are shown */
   int setup;          /* the setup window open: 0 VEL, 1 KEY, 2 the patterns' grid, -1 none */
   int grid, cursor, gridHover;   /* the grid: its control, the pattern CPY and PST act on, the one under the pointer or -1 */
   uint64_t has[2];    /* the patterns with something, as last looked at, */
   double hasAt;   /* and when to look again */
   int hover;          /* the control whose value (or the menu button) is under the mouse, or -1 */
   MtLfoRoute routes[3];
   MtLfoSpan motion[UI_LOCKS];
   Point routePoint;
   unsigned routeHot;
   unsigned recall;    /* ignore an open file or link panel after a state restore */
   int list, listId, listNow, listRow;   /* a list open on control list, for parameter listId: the value shown, the line under the pointer, */
   uint64_t listSteps; /* or the locks of these steps, held when it opened, */
   Rect listBox;     /* where it is */
   int fieldCtl, fieldId;
   uint64_t fieldSteps;   /* or the locks of these steps, held when it opened */
   double lenValue;    /* LEN's drag or scroll, between whole steps */
   int dragCtl, dragId;
   const clap_plugin_t *dragTarget, *scrollTarget;   /* the strip being mixed can be a different track */
   bool dragMoved, dragGesture, dragRec, scrollIsLock, scrollRec, scrollDead, scrollTouch, scrollFlip;
   int recValue;                        /* what a knob turned while recording locked last */
   unsigned dragHeld, scrollHeld;      /* the trigs held when this twist began */
   int flashCtl;
   double flashAt, scrollLast;
   double dragValue;
   Point dragLast;
   int scrollId;
   int8_t rnd[3][8];   /* RND's steps as drawn: frozen while the LFO is too fast to follow */
   double fast[3];     /* how fast each LFO graph shows its LFO, eased (lfoHz) */
   LfoGate gate[3][UI_VOICES];
   int traces[3];   /* one per held voice with INTL on, zero for the ordinary graph */
   int lfoMode[3];
   int32_t seenPos[3];
   double movedAt[3], lfoTick;
   double scrollValue, switchTravel;   /* finger motion since the last ON/OFF stop */
   double scrollUntil;
   double resizedAt;   /* when the host last resized it, until the size has settled; else 0 */
   double settingsAt;  /* when to look at the settings file again */
   int pin;            /* the LFO whose pin is on its way to a knob, or -1 */
   bool pinLoose;      /* by a right-click: no button is down, and a press on a knob drops it */
   bool pinPressed;    /* such a press dropped it: the second press of a double-click is not one */
   int pinPage, pinDest;   /* where it points now; page -1: nowhere, so as it was */
   int pinOver;        /* the knob under it */
   Point pinAt;
   int track;          /* SUPER: the track this editor is of, else -1 */
   int ownDrag;        /* the control of SUPER's own parameter being dragged, or -1 */
   bool ownMoved;      /* it moved: its gesture is open */
   double ownValue;    /* the drag's, between whole steps */
   Point ownLast;
   uint64_t envSeen;   /* the two envelopes in MULTI TRIG */
   int winSeen;        /* what an open window's headings were drawn by (JOY: its two MIRR) */
   bool listPress;     /* the press that opened the list is still down: let go on a line, it picks it, as a menu */
   bool listResetTrack;   /* pointer over a machine's RESET TRACK button */
   Rect listFrom;    /* what was pressed to open it: let go there, the list stays open, for a click on a line */
   Point listAt;     /* and where: let go without a move, it stays open too, though a line may lie under the pointer (an LFO's list opens over its value) */
   int arpPage, arpAt, arpHover;   /* page being edited, step playing, step under the pointer */
   int rhythmPattern;   /* pattern where a drag, scroll or text entry started */
   int rhythmScroll;    /* step collecting trackpad motion, or -1 */
   double rhythmDelta;
   bool rhythmChanged;
   bool rhythmDrag;
   int rhythmLast, rhythmValue;   /* previous step and offset, to fill gaps in a fast stroke */
   int trackingId, trackingStart;
   double trackingY;
   bool trackingMoved;
   int laneDrag;       /* the lane a press paints, or -1; laneOn what it paints, lanePad the cell it was last on */
   bool laneOn;
   int lanePad;
   int ownScroll;      /* the own parameter a scroll turns, or -1: one gesture, ended in tick */
   bool ownScrolled;
   double ownScrollValue;
   double ownScrollUntil;
   double meter[SU_TRACKS][2];   /* each track's meter, 0 to 1 over 54 dB, falling 24 dB a second */
   double meterAt;
   bool bandPoly;
   uint64_t polyNotes;   /* held notes and count come from one buffer */

   Canvas *canvas;
   Platform *platform;
#ifdef _WIN32
   unsigned animate;
   bool deferMotion;
#endif
#ifdef MT_DIAGNOSTICS
   MtDiagnostics *diag;
#endif
   Panel panel;
   uint32_t width, height, proposalW, proposalH;
   int edge;
   double proposedAt;
   bool visible, focused, dirty, field, fieldInitial, selected, invalid;
   char typed[CLAP_NAME_SIZE], initial[CLAP_NAME_SIZE];
   Rect fieldBox;
} View;
#ifdef _WIN32
/* Combine adjacent tabs and page buttons whose outlines can overlap at
 * fractional scale. Each meter and each pad has its own area. */
enum { MOTION_COUNT = 2 + SU_TRACKS + UI_PAGE };
_Static_assert(MOTION_COUNT <= 32, "animation mask");
static int motionPart(const Ctl *c) {
   if (c->kind == C_TAB) return 0;
   if (c->kind == C_PAGE) return 1;
   if (c->kind == C_METER) return 2+c->id;
   if (c->kind == C_PAD) return 2+SU_TRACKS+c->id;
   return -1;
}
#endif
