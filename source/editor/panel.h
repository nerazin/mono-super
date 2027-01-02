/* Mono Super editor for Win32 and X11. SPDX-License-Identifier: GPL-3.0-only */
static unsigned ui_held(View *view) { return view->heldMouse | view->heldKey | view->heldLatch; }
static int ui_stepOf(View *view, int pad) { return UI_PAGE * view->page + pad; }
/* The pattern shown: the one playing. Each edit takes it once, as the playing one may change meanwhile. */
static MtPattern * ui_pat(View *view) { return &view->ui->pat[atomic_load_explicit(&view->ui->cur, memory_order_relaxed)]; }
static int ui_length(View *view) { return atomic_load_explicit(&ui_pat(view)->length, memory_order_relaxed); }
static int ui_lastPage(View *view) { return (ui_length(view) - 1) / UI_PAGE; }
static int ui_playing(View *view) { return atomic_load_explicit(&view->ui->step, memory_order_relaxed); }
static int ui_paramOf(View *view, const Ctl *c) {
   if (c->kind == C_FADER) return P_LEVEL;
   return c->kind == C_KNOB && c->section == 4 ? P_LFO + view->tab * 8 + c->id : c->id;
}
static const clap_plugin_t * ui_targetOf(View *view, const Ctl *c) { return c->kind == C_FADER || c->kind == C_METER ? mt_ui_channel(view->p, c->id) : view->p; }
static double ui_levelOf(View *view, const Ctl *c) {
   double v = 0;
   const clap_plugin_t *target = ui_targetOf(view,c);
   if (view->scrollId == P_LEVEL && view->scrollTarget == target) return view->scrollValue;
   view->params->get_value(target,P_LEVEL,&v);
   return v;
}
static double ui_base(View *view, int ident) { double v = 0; view->params->get_value(view->p, (clap_id)ident, &v); return v; }
/* A setup window, over the LFO page, its right edge by the track column. */
static Rect ui_setupRect(int w) {
   static const double width[W_COUNT] = {178, 254, 484, 696, 300, 348, 686, 330};   /* the grid covers EFX too, the joystick's and the arpeggiator's FILT */
   return rect(1214 - width[w], 12, width[w], 254);
}   /* over the tabs too, and down to the panels' bottom */
/* Whether a control is on screen: a setup window's only while it is open. */
static bool ui_visible(View *view, const Ctl *c) {
   if (c->section == S_TRACKS) return !view->bandPoly;
   if (c->section == S_POLY) return view->bandPoly;
   return c->section < S_VEL || c->section - S_VEL == view->setup;
}
static int ui_lockAt(View *view, int step, int ident) { return atomic_load_explicit(&ui_pat(view)->lock[step][ident], memory_order_relaxed); }
/* The first held step's lock on this parameter, or -1. */
static int ui_heldLock(View *view, int ident) {
   const unsigned h = ui_held(view);
   if (ident >= UI_LOCKS) return -1;
   for (int t = 0; t < UI_PAGE; ++t)
      if (h >> t & 1) { const int v = ui_lockAt(view, ui_stepOf(view, t), ident); if (v >= 0) return v; }
   return -1;
}
static int ui_activeLock(View *view, int ident) { return ident < UI_LOCKS ? atomic_load_explicit(&view->ui->active[ident], memory_order_relaxed) : -1; }
static bool ui_armed(View *view) { return atomic_load_explicit(&view->ui->rec, memory_order_relaxed); }
static bool ui_recording(View *view) { return ui_armed(view) && ui_playing(view) >= 0; }
/* Where a knob starts from while recording: what sounds, without the modulation. */
static double ui_sounding(View *view, int ident) {
   const int live = atomic_load_explicit(&view->ui->live[ident], memory_order_relaxed), a = live >= 0 ? live : ui_activeLock(view, ident);
   return a >= 0 ? a : ui_base(view, ident);
}
/* A knob dragged, or scrolled while recording, which is the same. */
static bool ui_turning(View *view, int ident) { return (ident == view->dragId && view->dragTarget == view->p) || (view->scrollRec && ident == view->scrollId); }
static double ui_mod(View *view, int ident) { return ident <= P_LEVEL ? atomic_load_explicit(&view->ui->mod[ident], memory_order_relaxed) : 0; }
/* Needle: the base, or while a step is held, what that step locks. A drag owns only this value. */
static double ui_shown(View *view, int ident) {
   if (ui_turning(view, ident)) return ui_clampTo(view, ident, ident == view->dragId ? view->dragValue : view->scrollValue);   /* the float is only the drag's memory: a stepped knob shows its step */
   const int lock = ui_heldLock(view, ident);
   if (lock >= 0) return lock;
   if (view->scrollId == ident && view->scrollTarget == view->p && !view->scrollIsLock)
      return ui_clampTo(view,ident,view->scrollValue);
   return ui_base(view,ident);
}
static double ui_clampTo(View *view, int ident, double v) {
   const clap_param_info_t *i = &view->info[ident];
   v = fmin(fmax(v, i->min_value), i->max_value);
   return i->flags & CLAP_PARAM_IS_STEPPED ? round(v) : v;
}
/* What sounds: a sounding lock replaces the base; the host's modulation adds to either. */
static double ui_effective(View *view, int ident, double b) {
   const int active = ui_held(view) ? -1 : ui_activeLock(view, ident);
   const double base = active >= 0 ? active : b, mod = ui_mod(view, ident);
   if (ident < P_LEVEL && mod) return mt_ui_mod_value(ident, base, mod);
   return ui_clampTo(view, ident, base + mod);
}
static double ui_fraction(View *view, int ident, double v) {
   const clap_param_info_t *i = &view->info[ident];
   /* Snap after applying modulation, including a raw base from a kit or lock. */
   v = mt_ui_snap(view->p, ident, v);
   return i->max_value > i->min_value ? (v - i->min_value) / (i->max_value - i->min_value) : 0;
}
/* A step's trig byte, as the unit's: AMP 1, FILT 2, LFO 4, NOTE OFF 8, trigless 0x40. */
static unsigned ui_bits(View *view, int step) {
   static const unsigned bit[UI_MASKS] = {1, 2, 4, 8, 0x40};
   unsigned b = 0;
   for (int m = 0; m < UI_MASKS; ++m) if (atomic_load_explicit(&ui_pat(view)->mask[m], memory_order_relaxed) >> step & 1) b |= bit[m];
   return b;
}
static uint8_t ui_trigPitch(View *view) { return atomic_load_explicit(&view->ui->trig_pitch, memory_order_relaxed); }
static unsigned ui_stepPages(View *view, int step) {
   unsigned pages = 0;
   for (int id = 0; id < UI_LOCKS; ++id)
      if (ui_lockAt(view, step, id) >= 0) pages |= 1u << (id >> 3);
   return pages;
}
static int ui_heldLocksInSection(View *view, int section, int l) {
   int n = 0;
   const int first = section < 4 ? section * 8 : P_LFO + l * 8;
   for (int k = 0; k < 8; ++k)
      if (ui_heldLock(view, first + k) >= 0) ++n;
   return n;
}

/* ---- drawing -------------------------------------------------------------------- */

static void ui_drawAll(View *view) {
   Canvas *g = view->canvas;
   setInk(view->canvas, C(BG, 1));
   paintRect(view->canvas, rect(0, 0, MT_GUI_W, MT_GUI_H));
#ifndef _WIN32
   if (ui_focused(view)) strokeRound(view->canvas, rect(0, 0, MT_GUI_W, MT_GUI_H), 0, 1, C(VALUE, 0.45));
#endif
   for (int s = 0; s < 5; ++s) {
      const Rect r = rect(16 + 240 * s, 44, 228, 222);
      fillRound(view->canvas, r, 6, C(PANEL, 1));
      strokeRound(view->canvas, r, 6, 1, C(LINE, 1));
   }
   for (int k = 0; k < (view->track >= 0 ? 5 : 3); ++k)   /* the names over groups of buttons; LANES and SWING are Mono Super's */
      drawText(view->canvas, kNames[k].text, rect(kNames[k].x, kNames[k].y, 188, 14), 10, MEDIUM, C(MUTED, 1), LEFT);
   char about[64];
#ifdef MT_DIAGNOSTICS
   snprintf(about, sizeof about, MT_NAME " %s build %d", MT_VERSION, MT_BUILD);
#else
   snprintf(about, sizeof about, MT_NAME " %s (%s)", view->p->desc->version, MT_COMMIT);
#endif
   drawText(view->canvas, about, kVersion, 9, REGULAR, C(MUTED, 0.55), LEFT);
   if (view->track >= 0) ui_drawBand(view);
   for (int i = 0; i < view->n; ++i)
      if (view->c[i].section < S_VEL && ui_visible(view, &view->c[i])) ui_drawCtl(view, i, g);
   ui_drawRoutes(view);
   if (view->pin >= 0) ui_drawPin(view, g);
   if (view->setup >= 0) ui_drawWindow(view, g);
   ui_drawList(view);   /* last: a list may open from a window */
}
static int polyPitch(uint64_t notes, int t) { return (int)((notes >> (8 * t)) & 255) - 1; }
static void ui_drawPolyRow(View *view) {
   const Rect r = rect(16, kBandY, kStrip * SU_TRACKS - 6, kPolyRow);

   fillRound(view->canvas, r, 6, C(PANEL, 1));
   strokeRound(view->canvas, r, 6, 1, C(LINE, 1));
   const int m = mt_ui_own(view->p, SU_PER * view->track + SU_MACHINE);
   const double y = midY(r);
   char text[24];
   snprintf(text, sizeof text, "T%d", view->track + 1);
   drawText(view->canvas, text, rect(27, y - 7, 23, 14), 11, SEMI, C(LABEL, 1), LEFT);
   drawIcon(view->canvas, m, point(51, y - 8), C(LABEL, 1));
   drawText(view->canvas, mt_ui_machine_name(m), rect(84, y - 7, 96, 14), 12, SEMI, C(VALUE, 1), LEFT);
   drawText(view->canvas, "OUT", rect(347, y - 6, 26, 12), 10, MEDIUM, C(MUTED, 1), LEFT);
   drawText(view->canvas, "IN", rect(570, y - 6, 20, 12), 10, MEDIUM, C(MUTED, 1), LEFT);
   drawText(view->canvas, "LV", rect(733, y - 6, 20, 12), 10, MEDIUM, C(MUTED, 1), LEFT);
   int held = 0;
   for (int t = 0; t < SU_TRACKS; ++t) held += polyPitch(view->polyNotes, t) >= 0;
   snprintf(text, sizeof text, "%d / %d", held, SU_TRACKS);
   drawText(view->canvas, text, rect(1030, y - 7, 60, 14), 12, SEMI, C(NOTE, 1), RIGHT);
   drawText(view->canvas, "HELD", rect(1096, y - 6, 31, 12), 10, SEMI, C(LABEL, 0.8), RIGHT);
}
static void ui_drawVoice(View *view, int t, Rect r) {
   const int pitch = polyPitch(view->polyNotes, t);
   char text[16];
   snprintf(text, sizeof text, "VOICE %d", t + 1);
   drawText(view->canvas, text, rect(r.origin.x, r.origin.y + 23, r.size.width, 12), 9.5, MEDIUM,
            pitch < 0 ? C(LABEL, 0.7) : C(NOTE, 1), CENTER);
   if (pitch < 0) strcpy(text, "—");
   else snprintf(text, sizeof text, "%s%d", kNotes[pitch % 12], pitch / 12 - 1);
   drawText(view->canvas, text, rect(r.origin.x, r.origin.y + 34, r.size.width, 21), 17, SEMI,
            pitch < 0 ? C(MUTED, 0.65) : C(NOTE, 1), CENTER);
}
/* The six tracks' cells, the unit's own beside them, and the names of what stands in them. */
static void ui_drawBand(View *view) {
   if (view->bandPoly) ui_drawPolyRow(view);
   for (int t = 0; t <= SU_TRACKS; ++t) {
      const bool voice = view->bandPoly && t < SU_TRACKS;
      const double inset = voice ? kPolyRow + kPolyGap : 0;
      const Rect r = rect(16 + kStrip * t, kBandY + inset, t < SU_TRACKS ? 182 : 208, kBandH - inset);

      fillRound(view->canvas, r, 6, C(PANEL, 1));
      strokeRound(view->canvas, r, 6, t == view->track ? 1.5 : 1, t == view->track ? C(VALUE, 0.85) : C(LINE, 1));   /* the track this editor is of */
      if (voice) ui_drawVoice(view, t, r);
      else if (t < SU_TRACKS) {
         drawText(view->canvas, "OUT", rect(r.origin.x + 10, r.origin.y + 31, 28, 12), 9, MEDIUM, C(MUTED, 1), LEFT);
         drawText(view->canvas, "IN", rect(r.origin.x + 10, r.origin.y + 52, 28, 12), 9, MEDIUM, C(MUTED, 1), LEFT);
         drawText(view->canvas, "LV", rect(r.origin.x + 10, r.origin.y + 72, 24, 12), 9, MEDIUM, C(MUTED, 1), LEFT);
      } else {
         static const char *const name[4] = {"ROUTING", "PATTERNS", "POLY", "AUTO CH"};
         for (int k = 0; k < 4; ++k)
            drawText(view->canvas, name[k], rect(r.origin.x + 10, r.origin.y + 10 + 24 * k, 72, 12), 9, MEDIUM, C(MUTED, 1), LEFT);
      }
   }
}
/* The open window: its frame, its name, what its columns are, then its controls. */
static void ui_drawWindow(View *view, Canvas *g) {
   static const char *const title[W_COUNT] = {"VEL SETUP", "KEY SETUP", "PATTERN", "JOYSTICK ASSIGN", "MULTI TRIG", "TRIG SETUP", "ARPEGGIATOR", "TRANSPOSE"};
   const Rect w = ui_setupRect(view->setup);

   fillRound(view->canvas, shiftRect(inset(w, -2, -2), 0, 3), 10, C(DARK, 0.7));   /* a shadow, so the window reads as on top */
   fillRound(view->canvas, w, 8, C(PANEL, 1));
   strokeRound(view->canvas, w, 8, 1, C(MUTED, 1));
   char name[48];
   if (view->setup == W_JOY || view->setup == W_ARP) snprintf(name, sizeof name, "%s  \u00b7  TRACK %d", title[view->setup], view->track + 1);   /* this track's alone */
   else snprintf(name, sizeof name, "%s", title[view->setup]);
   drawText(view->canvas, name, rect(w.origin.x + 12, w.origin.y + 8, 230, 15), 11, SEMI, C(LABEL, 1), LEFT);
   setInk(view->canvas, C(LINE, 1));
   paintRect(view->canvas, rect(w.origin.x + 1, w.origin.y + 29, w.size.width - 2, 1));
   if (view->setup == W_PAT) drawText(view->canvas, "CHANGE", rect(maxX(w) - 172, maxY(w) - 27, 60, 14), 10, MEDIUM, C(MUTED, 1), RIGHT);
   if (view->setup == W_PAT && view->track >= 0) ui_drawPatternLink(view, w);
   ui_drawHeadings(view, w);
   for (int i = 0; i < view->n; ++i)
      if (view->c[i].section == S_VEL + view->setup) ui_drawCtl(view, i, g);
}
static void ui_head(View *view, const char *t, Rect r) { drawText(view->canvas, t, r, 10, MEDIUM, C(MUTED, 1), CENTER); }
/* A row's track in the windows that have the six down: the one this editor is of is lit. */
static void ui_drawRows(View *view, Rect w) {
   for (int t = 0; t < SU_TRACKS; ++t) {
      const Rect chip = rect(w.origin.x + 12, w.origin.y + 56 + 32 * t, 18, 18);
      const char n[2] = {(char)('1' + t), 0};
      if (t == view->track) fillRound(view->canvas, chip, 4, C(VALUE, 1)); else strokeRound(view->canvas, chip, 4, 1, C(MUTED, 0.6));
      drawText(view->canvas, n, rect(chip.origin.x, chip.origin.y + 2, 18, 14), 11, BOLD, t == view->track ? C(DARK, 1) : C(LABEL, 0.8), CENTER);
   }
}
static void ui_drawHeadings(View *view, Rect w) {
   const double x = w.origin.x, y = w.origin.y;
   switch (view->setup) {
   case W_JOY: {   /* the stick's four ways; with MIRR, left is right's and down is up's, the other way round */
      static const char *const way[4] = {"JOY R", "JOY L", "JOY U", "JOY D"}, *const same[2] = {"JOY L = R", "JOY D = U"};
      for (int s = 0; s < 4; ++s) {
         const bool off = (s & 1) && mt_ui_own(view->p, SU_JOY + SU_JOY_PER * view->track + SU_JOY_MIRR + s / 2);
         drawText(view->canvas, off ? same[s / 2] : way[s], rect(x + 12 + 170 * s, y + 35, 162, 12), 10, SEMI, C(off ? MUTED : LABEL, off ? 0.6 : 0.9), CENTER);
         if (s) { setInk(view->canvas, C(LINE, 1)); paintRect(view->canvas, rect(x + 8 + 170 * s, y + 36, 1, 210)); }
      }
      break;
   }
   case W_MULTI: {
      const uint64_t env = mt_ui_env(view->p);
      const uint32_t first = (uint32_t)env, second = (uint32_t)(env >> 32);
      const bool split = first != second;
      ui_head(view, split ? "MULTI ENV  ·  1–3" : "MULTI ENV", rect(x + 12, y + 36, 219, 12));
      if (split) {
         /* The knobs show track 1. Moving one also sets that field on
          * track 4. Show the other envelope while any fields differ. */
         fillRound(view->canvas, rect(x + 12, y + 154, 216, 18), 4, C(LINE, 0.6));
         drawText(view->canvas, "4–6", rect(x + 17, y + 157, 26, 13), 10, SEMI, C(LABEL, 1), CENTER);
         for (int i = 0; i < 4; ++i) {
            const unsigned v = (second >> (8*i)) & 127;
            const bool different = v != ((first >> (8*i)) & 127);
            char text[8];
            snprintf(text, sizeof text, "%c %u", "ADSR"[i], v);
            drawText(view->canvas, text, rect(x + 45 + 45*i, y + 157, 45, 13), 10, MEDIUM, C(different ? VALUE : MUTED, 1), CENTER);
         }
      }
      ui_head(view, "SPLIT", rect(x + 232, y + 36, 54, 12));
      setInk(view->canvas, C(LINE, 1));
      paintRect(view->canvas, rect(x + 229, y + 40, 1, 120));
      break;
   }
   case W_TRIG:
      ui_head(view, "TRIG POS", rect(x + 40, y + 37, 64, 12));
      ui_head(view, "PORTAMENTO", rect(x + 112, y + 37, 100, 12));
      ui_head(view, "LEGATO", rect(x + 222, y + 37, 116, 12));
      ui_drawRows(view, w);
      break;
   case W_ARP: {
      drawText(view->canvas, "TRIG", rect(x + 12, y + 213, 44, 12), 10, MEDIUM, C(MUTED, 1), LEFT);
      drawText(view->canvas, "RHYTHM AND OFFSET TRACK", rect(x + 290, y + 36, 250, 12), 10, MEDIUM, C(MUTED, 1), LEFT);
      char detail[32];
      if (view->arpAt >= 0) {
         snprintf(detail, sizeof detail, "STEP %02d / %02d", view->arpAt + 1, mt_ui_arp_length(view->p));
         drawText(view->canvas, detail, rect(x + 524, y + 8, 124, 15), 11, SEMI, C(NOTE, 1), RIGHT);
      }
      if (view->field && view->c[view->fieldCtl].kind == C_RHYTHM) {
         snprintf(detail, sizeof detail, "%02d  −64 … +63 st", view->fieldId + 1);
         drawText(view->canvas, detail, rect(x + 556, y + 36, 118, 12), 10, MEDIUM, C(VALUE, 1), RIGHT);
      } else if (view->arpHover >= 0 && !view->field) {
         const int v = mt_ui_arp_step(view->p, mt_ui_arp_pattern(view->p), view->arpHover);
         if (v < 0) snprintf(detail, sizeof detail, "%02d  REST", view->arpHover + 1);
         else snprintf(detail, sizeof detail, v == 64 ? "%02d  %d st" : "%02d  %+d st", view->arpHover + 1, v - 64);
         drawText(view->canvas, detail, rect(x + 556, y + 36, 118, 12), 10, MEDIUM, C(VALUE, 1), RIGHT);
      }
      setInk(view->canvas, C(LINE, 1));
      paintRect(view->canvas, rect(x + 254, y + 36, 1, 210));
      for (int st = -24; st <= 24; st += 12) {   /* the lane's octaves */
         char t[8];
         snprintf(t, sizeof t, st ? "%+d" : "0", st);
         drawText(view->canvas, t, rect(x + 258, y + 52 + kLaneH2 / 2 + (mt_ui_expanded(view->p) ? 9 : 0) - kSemi * st - 6, 28, 12), 9, REGULAR, C(MUTED, 0.8), RIGHT);
      }
      break;
   }
   case W_TRN:
      ui_head(view, "TRANSPOSE", rect(x + 40, y + 37, 76, 12));
      ui_head(view, "SCALE", rect(x + 124, y + 37, 60, 12));
      ui_head(view, "KEY", rect(x + 192, y + 37, 52, 12));
      setInk(view->canvas, C(LINE, 1));
      paintRect(view->canvas, rect(x + 253, y + 40, 1, 200));
      ui_drawRows(view, w);
      break;
   }
}
static void ui_drawCtl(View *view, int i, Canvas *g) {
   const Ctl *c = &view->c[i];
#ifdef _WIN32
   if (view->deferMotion && motionPart(c) >= 0) return;
#endif
   {
      switch (c->kind) {
      case C_TITLE: case C_MACHINE: ui_drawTitle(view, c); break;
      case C_TRACK: ui_drawTrackButton(view, c); break;
      case C_KNOB: ui_drawKnob(view, c, g); break;
      case C_TAB: ui_drawTab(view, c); break;
      case C_SLIDER: ui_drawSlider(view, c); break;
      case C_SWITCH: case C_KEYS: ui_drawSwitch(view, c); break;
      case C_KEEP: ui_drawKeep(view, c); break;
      case C_PAD: ui_drawPad(view, c); break;
      case C_CLEAR: ui_drawClear(view, c); break;
      case C_COPY: case C_PASTE: case C_PCOPY: case C_PPASTE: case C_PLOCKS: case C_GCOPY: case C_GPASTE: case C_GCLEAR: ui_drawCopyButton(view, c, i); break;
      case C_PATTERN: ui_drawPatternButton(view, c); break;
      case C_GRID: ui_drawGrid(view, c); break;
      case C_GKIT: ui_drawKitLink(view, c); break;
      case C_PCHANGE: ui_drawChange(view, c); break;
      case C_LANE: ui_drawLane(view, c); break;
      case C_LEN: case C_SPEED: case C_PAGE: ui_drawScale(view, c); break;
      case C_REC: case C_ERASE: ui_drawRec(view, c); break;
      case C_LANES: {   /* two: the one the lanes are is lit */
         const bool on = view->laneSet == c->id;
         if (on) fillRound(view->canvas, c->r, 4, C(VALUE, 1)); else strokeRound(view->canvas, c->r, 4, 1, C(MUTED, 0.8));
         drawText(view->canvas, c->label, rect(c->r.origin.x, midY(c->r) - 6.5, c->r.size.width, 13), 9.5, SEMI, on ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
         break;
      }
      case C_STRIP: ui_drawStrip(view, c); break;
      case C_FADER: ui_drawFader(view, c); break;
      case C_OSW: ui_drawOwnSwitch(view, c); break;
      case C_OBOX: ui_drawOwnBox(view, c, i); break;
      case C_OKNOB: ui_drawOwnKnob(view, c, g); break;
      case C_WIN: ui_drawWinButton(view, c); break;
      case C_KIT: ui_drawKit(view, c); break;
      case C_ARP: ui_drawArp(view, c); break;
      case C_METER: ui_drawMeter(view, c); break;
      case C_RHYTHM: ui_drawRhythm(view, c); break;
      case C_SETUP: ui_drawSetupButton(view, c); break;
      case C_MENU: ui_drawMenuButton(view, c); break;
      case C_CLOSE:
         drawText(view->canvas, "\u00d7", rect(c->r.origin.x, c->r.origin.y + 1, c->r.size.width, 18), 15, REGULAR, C(MUTED, 1), CENTER);
         break;
      }
   }
}
/* ---- Mono Super's own parameters: a switch, a box with a value, a dial; the six tracks' cells ----------------------- */

/* A transpose and a row's ADD have 64 for none. */
static bool ownSigned(int k) {
   const int j = k >= SU_JOY && k < SU_SWING ? (k - SU_JOY) % SU_JOY_PER : -1;
   return (k >= SU_TR && k < SU_TR_SCALE) || (j >= 0 && j < SU_JOY_MIRR && j % 3 == 2);
}
/* What does nothing as things are: the input of a track whose machine makes its own sound; JOY L's and JOY D's rows while
 * MIRR gives them JOY R's and JOY U's. */
static bool ui_ownOff(View *view, int k) {
   if (k < SU_ROUTING) {
      if (k % SU_PER != SU_INPUT) return false;
      const int m = mt_ui_own(view->p, k - SU_INPUT + SU_MACHINE);
      return m < 8 || m > 14;   /* FX THRU to FX FLANGER hear something */
   }
   if (k >= SU_JOY && k < SU_SWING) {
      const int j = (k - SU_JOY) % SU_JOY_PER;
      return j < SU_JOY_MIRR && (j / 6 & 1) && mt_ui_own(view->p, k - j + SU_JOY_MIRR + j / 12) != 0;
   }
   return false;
}
static void ui_ownText(View *view, int k, char *t) { mt_ui_own_text(view->p, k, mt_ui_own(view->p, k), t, CLAP_NAME_SIZE); }
/* The other boxes open a list or switch between two choices on the first click. */
static bool ownField(const Ctl *c) {
   return c->kind == C_OKNOB || (c->kind == C_OBOX && (c->id == SU_SWING || (c->id >= SU_TR_TRACK && c->id < SU_TR_SCALE)));
}
static void ui_drawOwnSwitch(View *view, const Ctl *c) {
   const bool on = mt_ui_own(view->p, c->id) != 0, mute = c->id >= SU_MUTE && c->id < SU_MUTE + SU_TRACKS;
   if (on) fillRound(view->canvas, c->r, 4, C(mute ? LOCK : VALUE, 1));   /* amber for a muted sequencer */
   else strokeRound(view->canvas, c->r, 4, 1, C(MUTED, mute ? 0.5 : 0.8));
   drawText(view->canvas, c->label, rect(c->r.origin.x, midY(c->r) - 6.5, c->r.size.width, 13), 9.5, SEMI,
            on ? C(DARK, 1) : C(LABEL, mute ? 0.55 : 0.85), CENTER);
}
/* A value in a box: a list's entry (a press opens the list, as a menu), one of two (a click takes the other), or a number (dragged). */
static void ui_drawOwnBox(View *view, const Ctl *c, int i) {
   const int k = c->id;
   const bool off = ui_ownOff(view, k), open = view->list == i || view->ownDrag == i, lit = k == SU_POLY && mt_ui_own(view->p, k);   /* POLY on changes what all six do */
   if (c->label) drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y - 15, c->r.size.width, 12), 10, MEDIUM, C(MUTED, 1), LEFT);
   if (view->fieldCtl == i) return;
   if (lit) fillRound(view->canvas, c->r, 4, C(VALUE, 1));
   else strokeRound(view->canvas, c->r, 4, 1, off ? C(LINE, 1) : C(open ? VALUE : MUTED, open ? 1 : 0.8));
   if (view->hover == i) fillRound(view->canvas, ui_valueBox(view, c), 3, C(MUTED, 0.3));
   char t[CLAP_NAME_SIZE] = "\u2014";
   if (!off) ui_ownText(view, k, t);
   drawText(view->canvas, t, rect(c->r.origin.x, midY(c->r) - 7, c->r.size.width, 14), 10.5, SEMI,
            off ? C(MUTED, 0.5) : lit ? C(DARK, 1) : view->hover == i ? C(VALUE, 1) : C(LABEL, 0.9), CENTER);
}
/* A setup dial has no locks or host modulation. */
static void ui_drawOwnKnob(View *view, const Ctl *c, Canvas *g) {
   const int k = c->id, hi = mt_ui_own_hi(view->p, k);
   const Point o = point(midX(c->r), c->r.origin.y + 50);
   const double r = 17, f = hi ? (double)mt_ui_own(view->p, k) / hi : 0, origin = ownSigned(k) && hi ? 64.0 / hi : 0, a = knobAngle(f);
   setAlpha(g, ui_ownOff(view, k) ? 0.3 : 1);
   drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 14), 10, SEMI, C(LABEL, 1), CENTER);
   arc(g, o, r, 0, 1, 3, C(LINE, 1));
   arc(g, o, r, origin, f, 3, C(VALUE, 1));
   setInk(g, C(VALUE, 1));
   setWidth(g, 2.2);

   startPath(g);
   moveTo(g, o.x + 5 * cos(a), o.y + 5 * sin(a));
   lineTo(g, o.x + (r - 3) * cos(a), o.y + (r - 3) * sin(a));
   strokePath(g);
   if (view->fieldCtl == c - view->c) { setAlpha(g, 1); return; }
   char t[CLAP_NAME_SIZE];
   ui_ownText(view, k, t);
   char *unit = strstr(t, " (");
   if (unit) { *unit = 0; unit += 2; unit[strlen(unit) - 1] = 0; }
   const bool hot = view->hover == c - view->c && !ui_ownOff(view, k);
   if (hot) fillRound(view->canvas, ui_valueBox(view, c), 3, C(MUTED, 0.3));
   Ink color = C(hot || view->ownDrag == c - view->c ? VALUE : MUTED, 1);
   drawText(view->canvas, t, rect(c->r.origin.x - 3, c->r.origin.y + (mt_ui_precise_hidden() ? 80 : 73), c->r.size.width + 6, 14), 10, REGULAR, color, CENTER);
   if (unit) drawText(view->canvas, unit, rect(c->r.origin.x, c->r.origin.y + 86, c->r.size.width, 12), 8.5, REGULAR, color, CENTER);
   setAlpha(g, 1);
}
/* A track's cell: its number, lit for the track this editor is of, and its machine. A press brings that track's editor. */
static void ui_drawStrip(View *view, const Ctl *c) {
   const int t = c->id, m = mt_ui_own(view->p, SU_PER * t + SU_MACHINE);
   const bool on = t == view->track, muted = mt_ui_own(view->p, SU_MUTE + t) != 0;
   const double x = c->r.origin.x - 2, y = midY(c->r) - 17;
   const Rect chip = rect(x + 8, y + 8, 18, 18);
   const char n[2] = {(char)('1' + t), 0};
   const char *name = mt_ui_machine_name(m);
   Ink color = C(LABEL, view->bandPoly ? (on ? 1 : 0.65) : muted ? 0.35 : on ? 1 : 0.8);
   if (on) fillRound(view->canvas, chip, 4, C(VALUE, 1)); else strokeRound(view->canvas, chip, 4, 1, C(MUTED, 0.8));
   drawText(view->canvas, n, rect(chip.origin.x, chip.origin.y + 2, 18, 14), 11, BOLD, on ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
   drawIcon(view->canvas, m, point(x + 33, y + 9), color);
   drawText(view->canvas, name ? name : "", rect(x + 65, y + 10, 76, 14), 11, SEMI, color, LEFT);
}
/* ARP in a track's cell: bright while its arpeggiator is on; a press opens that track's ARP window. */
static void ui_drawArp(View *view, const Ctl *c) {
   const bool on = mt_ui_own(view->p, SU_ARP + SU_ARP_PER * c->id + A_MODE) != 0, open = view->setup == W_ARP && c->id == view->track;
   if (open) fillRound(view->canvas, c->r, 4, C(VALUE, 1)); else strokeRound(view->canvas, c->r, 4, 1, C(on ? VALUE : MUTED, on ? 0.9 : 0.5));
   drawText(view->canvas, c->label, rect(c->r.origin.x, midY(c->r) - 6.5, c->r.size.width, 13), 9.5, SEMI,
            open ? C(DARK, 1) : on ? C(VALUE, 1) : C(LABEL, 0.5), CENTER);
}
/* Use the track's own LEVEL. The white thumb stays on the kit value, the
 * violet line follows the host, and the number shows what a drag edits. */
static Rect faderRail(const Ctl *c) {
   const double db = c->section == S_POLY && !mt_ui_precise_hidden() ? 54 : 0;
   return rect(c->r.origin.x + 4, midY(c->r) - 3, c->r.size.width - 44 - db, 5);
}
/* The precise LV readout belongs to the source in POLY, beside the shared fader. */
static void ui_drawGain(View *view, const Ctl *c, double level) {
   char text[CLAP_NAME_SIZE];
   mt_ui_text(ui_targetOf(view, c), P_LEVEL, level, 0, text, sizeof text);
   char *unit = strstr(text, " (");
   if (unit) {
      unit += 2;
      unit[strlen(unit) - 1] = 0;
      drawText(view->canvas, unit, rect(maxX(c->r) - 50, midY(c->r) - 6, 50, 12), 8.5, REGULAR, C(MUTED, 1), RIGHT);
   }
}
static void ui_drawFader(View *view, const Ctl *c) {
   const bool hot = view->hover == c - view->c, dragging = view->dragCtl == c - view->c;
   const double base = ui_levelOf(view, c);
   const double eff = ui_clampTo(view, P_LEVEL, base + mt_ui_level_mod(ui_targetOf(view, c)));
   const Rect rail = faderRail(c);
   const double x = rail.origin.x + rail.size.width * ui_fraction(view, P_LEVEL, base);
   const double end = rail.origin.x + rail.size.width * ui_fraction(view, P_LEVEL, eff);
   fillRound(view->canvas, rail, 2.5, C(LINE, 1));
   if (x > rail.origin.x) fillRound(view->canvas, rect(rail.origin.x, rail.origin.y, x - rail.origin.x, 5), 2.5, C(VALUE, 0.75));
   fillRound(view->canvas, rect(x - 2.5, midY(rail) - 6, 5, 12), 1.5, C(VALUE, 1));
   if (fabs(end - x) > 0.3) fillRound(view->canvas, rect(fmin(x, end), midY(c->r) + 6, fabs(end - x), 2), 1, C(MOD, 1));
   Rect box = ui_valueBox(view, c);
   if (hot) fillRound(view->canvas, box, 3, C(MUTED, 0.3));
   if (c->section == S_POLY && !mt_ui_precise_hidden()) {
      ui_drawGain(view, c, dragging ? base : eff);
      box.size.width -= 54;
   }
   char text[16];
   snprintf(text, sizeof text, "%.1f", dragging ? base : eff);
   drawText(view->canvas, text, inset(box, 2, 1), 10, REGULAR, C(hot || dragging ? VALUE : LABEL, 1), RIGHT);
}
/* Stereo meters are green for tracks and blue for voices. Both turn amber at −6 dB and red at full scale. */
static double ui_stripLevel(View *view, const Ctl *c) {
   const double base = ui_levelOf(view, c);
   if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_FADER && view->c[view->dragCtl].id == c->id) return base;
   return ui_clampTo(view, P_LEVEL, base + mt_ui_level_mod(ui_targetOf(view, c)));
}
static void ui_drawMeter(View *view, const Ctl *c) {
   double width = c->r.size.width;
   if (!view->bandPoly && !mt_ui_precise_hidden()) {
      ui_drawGain(view, c, ui_stripLevel(view, c));
      width -= 54;
   }
   for (int ch = 0; ch < 2; ++ch) {
      const Rect bar = rect(c->r.origin.x, c->r.origin.y + 6 * ch, width, 4);
      const double f = view->meter[c->id][ch];
      fillRound(view->canvas, bar, 2, C(DARK, 1));
      if (f > 0.004) fillRound(view->canvas, rect(bar.origin.x, bar.origin.y, fmax(4, bar.size.width *f), 4), 2, C(f >= 0.999 ? TRIG : f > 0.889 ? LOCK : view->bandPoly ? NOTE : TRIGLESS, 0.9));
   }
}
/* POLY can change from the host in the middle of a gesture. Finish it against the
 * original track and remove any field or list whose control is about to disappear. */
static void ui_followBand(View *view) {
   const bool poly = mt_ui_own(view->p, SU_POLY) != 0;
   const uint64_t notes = poly ? atomic_load_explicit(&view->ui->poly_notes, memory_order_relaxed) : 0;
   if (poly == view->bandPoly && notes == view->polyNotes) return;
   const bool change = poly != view->bandPoly;
   view->bandPoly = poly;
   view->polyNotes = notes;
   if (change) {
      if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_FADER) ui_endDrag(view);
      if (view->scrollId == P_LEVEL) ui_endScroll(view);
      if (view->list >= 0 && view->c[view->list].section < 0) ui_closeList(view);
      if (view->hover >= 0 && view->c[view->hover].section < 0) ui_setHover(view, -1);
      if (view->field && view->c[view->fieldCtl].kind == C_FADER) ui_closeField(view, 0);
   }
   view->dirty = true;
}
/* The tracks' levels since the last look, each falling 24 dB a second from its last peak. */
static void ui_followMeters(View *view) {
   if (view->track < 0) return;
   float peak[SU_TRACKS][2];
   const double now = seconds();
   const double fall = view->meterAt ? (now - view->meterAt) * 24 / 54 : 0;
   view->meterAt = now;
   mt_ui_meter(view->p, peak);
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int ch = 0; ch < 2; ++ch) {
         const double at = peak[t][ch] > 0 ? fmin(fmax((20 * log10(peak[t][ch]) + 54) / 54, 0), 1) : 0;
         view->meter[t][ch] = fmax(at, view->meter[t][ch] - fall);
      }
}
/* The arpeggiator's rhythm and offset track: a step that plays has a bar from the lane's middle to its offset in semitones
 * and a lit cell under it; one that rests has neither. The steps past LEN are dim: the track turns back before them. */
static int ui_rhythmStep(View *view, Point pt, const Ctl *c) { const int i = (int)floor((pt.x - c->r.origin.x) / kStepW); return (i < 0 ? 0 : i > 15 ? 15 : i) + (mt_ui_expanded(view->p) ? view->arpPage * 16 : 0); }
static int ui_rhythmHit(View *view, Point pt, const Ctl *c) {
   return mt_ui_expanded(view->p) && pt.y < c->r.origin.y + 18 ? -1 : ui_rhythmStep(view, pt, c);
}
static void ui_drawRhythm(View *view, const Ctl *c) {
   const bool wide = mt_ui_expanded(view->p);
   const int first = wide ? view->arpPage * 16 : 0, len = mt_ui_arp_length(view->p);
   const int pattern = mt_ui_arp_pattern(view->p);
   const double x = c->r.origin.x, y = c->r.origin.y + (wide ? 18 : 0);
   const double height = kLaneH2 - (wide ? 18 : 0), mid = y + height / 2;
   if (wide) for (int j = 0; j < 4; ++j) {
      Rect tab = rect(x + 4 * kStepW * j + 1, c->r.origin.y, 4 * kStepW - 2, 16);
      char range[16];
      snprintf(range, sizeof range, "%d–%d", 16*j+1, 16*j+16);
      fillRound(view->canvas, tab, 3, j == view->arpPage ? C(VALUE, 1) : C(DARK, 0.6));
      drawText(view->canvas, range, tab, 10, MEDIUM, j == view->arpPage ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
      if (view->arpAt >= 0 && view->arpAt / 16 == j) {   /* playback never takes the page away from an edit */
         const Rect dot = rect(tab.origin.x + 7, midY(tab) - 2.5, 5, 5);
         fillRound(view->canvas, dot, 2.5, C(NOTE, 1));
         if (j == view->arpPage) fillRound(view->canvas, dot, 2.5, C(DARK, 0.32));
      }
   }
   fillRound(view->canvas, rect(x, y, c->r.size.width, height), 4, C(DARK, 0.6));
   setInk(view->canvas, C(LINE, 0.7));
   for (int st = -24; st <= 24; st += 12) paintRect(view->canvas, rect(x, mid - kSemi * st, c->r.size.width, st ? 0.5 : 1));
   for (int i = 0; i < 16; ++i) {
      const int step = first + i, v = mt_ui_arp_step(view->p, pattern, step);
      const bool now = step == view->arpAt, editing = view->fieldCtl == c - view->c;
      const bool hot = editing ? step == view->fieldId : step == view->arpHover && !view->field;
      const double cx = x + kStepW * i, a = first + i < len ? 1 : 0.3;
      const Rect cell = rect(cx + 2, y + height + 6, kStepW - 4, 18);
      char t[8] = "\u2013";
      if (i && i % 4 == 0) { setInk(view->canvas, C(LINE, 0.7)); paintRect(view->canvas, rect(cx - 0.5, y, 1, height)); }   /* the beats */
      if (now || hot) {
         fillRound(view->canvas, rect(cx, y, kStepW, height), 2, now ? C(NOTE, 0.16) : C(VALUE, 0.08));
         if (now) fillRound(view->canvas, rect(cx + 2, y, kStepW - 4, 2), 1, C(NOTE, 1));
      }
      if (v >= 0) {
         const double top = fmin(fmax(mid - kSemi * (v - 64), y + 1), y + height - 1);   /* past three octaves the bar stops at the lane's edge: the number says the rest */
         fillRound(view->canvas, rect(cx + 5, fmin(top, mid) - 1, kStepW - 10, fabs(top - mid) + 2), 2, now ? C(NOTE, 1) : C(VALUE, 0.9 * a));
         fillRound(view->canvas, cell, 3, C(now ? NOTE : VALUE, a));
         snprintf(t, sizeof t, v == 64 ? "0" : "%+d", v - 64);
      } else strokeRound(view->canvas, cell, 3, now ? 1.5 : 1, now ? C(NOTE, 1) : C(MUTED, 0.6 * a));
      if (editing && abs(step - view->fieldId) <= 1) continue;   /* room for the field, including the optional " st" */
      if (hot) fillRound(view->canvas, rect(cx + 1, y + height + 27, kStepW - 2, 14), 3, C(MUTED, 0.3));
      drawText(view->canvas, t, rect(cx - 3, y + height + 28, kStepW + 6, 12), 9, now ? BOLD : REGULAR,
               now ? C(NOTE, 1) : hot ? C(VALUE, 1) : C(v >= 0 ? LABEL : MUTED, 0.85 * a), CENTER);
   }
}
/* The offset at a point of the lane, in the step under it: drawn as the pointer goes. */
static void ui_drawOffset(View *view, Point pt, const Ctl *c) {
   const int st = (int)lround((c->r.origin.y + kLaneH2 / 2 + (mt_ui_expanded(view->p) ? 9 : 0) - pt.y) / kSemi);
   const int step = ui_rhythmStep(view, pt, c), value = 64 + (st < -64 ? -64 : st > 63 ? 63 : st);
   const int distance = abs(step - view->rhythmLast), dir = step > view->rhythmLast ? 1 : -1;
   for (int i = 1; i < distance; ++i) {
      const int v = (int)lround(view->rhythmValue + (value - view->rhythmValue) * (double)i / distance);
      mt_ui_arp_step_set(view->p, view->rhythmPattern, view->rhythmLast + dir * i, v);
   }
   mt_ui_arp_step_set(view->p, view->rhythmPattern, step, value);
   view->arpHover = view->rhythmLast = step;
   view->rhythmValue = value;
}
/* A button that opens a window, lit while it is open. */
static void ui_drawWinButton(View *view, const Ctl *c) {
   const bool open = view->setup == c->id;
   if (open) fillRound(view->canvas, c->r, 4, C(VALUE, 1)); else strokeRound(view->canvas, c->r, 4, 1, C(MUTED, 0.8));
   drawText(view->canvas, c->label, rect(c->r.origin.x, midY(c->r) - 6.5, c->r.size.width, 13), 9.5, SEMI, open ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
}
/* KIT: the number of the kit being played; a press opens the menu of the unit's memory. */
static void ui_drawKit(View *view, const Ctl *c) {
   const Rect box = ui_boxOf(c);
   char t[16];
   snprintf(t, sizeof t, "%d", mt_ui_kit(view->p) + 1);
   drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y, c->r.size.width, 14), 10, MEDIUM, C(MUTED, 1), LEFT);
   strokeRound(view->canvas, box, 5, 1, C(MUTED, 0.8));
   drawText(view->canvas, t, rect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, SEMI, C(LABEL, 0.85), CENTER);
   drawText(view->canvas, "\u25be", rect(maxX(box) - 20, box.origin.y + 3, 14, 18), 12, REGULAR, C(MUTED, 1), CENTER);
}
static void ui_openOwnList(View *view, int i) {
   const Ctl *c = &view->c[i];
   const int k = c->id, n = mt_ui_own_hi(view->p, k) + 1;
   size_t longest = 0;
   for (int v = 0; v < n; ++v) {
      char t[CLAP_NAME_SIZE];
      mt_ui_own_text(view->p, k, v, t, sizeof t);
      if (strlen(t) > longest) longest = strlen(t);
   }
   const double w = fmax(c->r.size.width, 7 * longest + 30), h = n * kListRow;
   double y = maxY(c->r) + 5;
   if (y + h > MT_GUI_H - 4) y = minY(c->r) - 5 - h;
   view->list = i;
   view->listId = -2 - k;
   view->listSteps = 0;
   view->listNow = view->listRow = mt_ui_own(view->p, k);
   ui_endScroll(view);
   view->listBox = rect(fmin(fmax(midX(c->r) - w / 2, 4), MT_GUI_W - 4 - w), fmax(y, 4), w, h);
   view->listFrom = c->r;
   ui_setHover(view, -1);
   view->dirty = true;
}
static void ui_endOwnScroll(View *view) {
   if (view->ownScroll >= 0 && view->ownScrolled) mt_ui_own_end(view->p, view->ownScroll);
   view->ownScroll = -1;
}
/* A drag or a scroll of an own parameter is over, whatever ended it. */
static void ui_endOwn(View *view) {
   ui_endOwnScroll(view);
   if (view->ownDrag >= 0 && view->ownMoved) mt_ui_own_end(view->p, view->c[view->ownDrag].id);
   view->ownDrag = -1;
}
/* SUPER's six tracks under TRACK: the one this editor is of is lit; another's button brings its editor. */
static void ui_drawTrackButton(View *view, const Ctl *c) {
   const bool on = c->id == view->track;
   const Rect box = ui_boxOf(c);
   if (c->id == 0) drawText(view->canvas, "TRACK", rect(c->r.origin.x, c->r.origin.y, 128, 14), 10, MEDIUM, C(MUTED, 1), LEFT);
   if (on) fillRound(view->canvas, box, 5, C(VALUE, 1));
   else strokeRound(view->canvas, box, 5, 1, C(MUTED, 0.8));
   drawText(view->canvas, c->label, rect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, SEMI, on ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
}
/* VEL and KEY under ASSIGN: a button that opens its setup window, lit while it is open. */
static void ui_drawSetupButton(View *view, const Ctl *c) {
   const bool open = view->setup == c->id;
   const Rect box = ui_boxOf(c);
   if (c->id == (view->track >= 0 ? W_JOY : W_VEL)) drawText(view->canvas, "ASSIGN", rect(c->r.origin.x, c->r.origin.y, 128, 14), 10, MEDIUM, C(MUTED, 1), LEFT);   /* the first names them all */
   if (open) fillRound(view->canvas, box, 5, C(VALUE, 1));
   else strokeRound(view->canvas, box, 5, 1, C(MUTED, 0.8));
   drawText(view->canvas, c->label, rect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, SEMI,
            open ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
}
/* ---- the patterns ----------------------------------------------------------- */

static int ui_patNow(View *view) { return atomic_load_explicit(&view->ui->cur, memory_order_relaxed); }
static int ui_patNext(View *view) { return atomic_load_explicit(&view->ui->next, memory_order_relaxed); }
/* PATTERN: the one playing, and the one waiting for its end; lit while the grid is open. */
static void ui_drawPatternButton(View *view, const Ctl *c) {
   const bool open = view->setup == 2;
   const Rect box = ui_boxOf(c);
   drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y, c->r.size.width, 14), 10, MEDIUM, C(MUTED, 1), LEFT);
   if (open) fillRound(view->canvas, box, 5, C(VALUE, 1));
   else strokeRound(view->canvas, box, 5, 1, C(MUTED, 0.8));
   char now[4], next[4], t[16];
   patternName(ui_patNow(view), now);
   patternName(ui_patNext(view), next);
   if (ui_patNext(view) != ui_patNow(view)) snprintf(t, sizeof t, "%s \u2192 %s", now, next);
   else snprintf(t, sizeof t, "%s", now);
   drawText(view->canvas, t, rect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, SEMI, open ? C(DARK, 1) : C(LABEL, 0.85), CENTER);
}
static bool ui_has(View *view, int k) { return view->has[k >> 6] >> (k & 63) & 1; }
/* Which patterns have something: looked at while the grid is open, four times a second, the scan being 128 patterns long. */
static void ui_followPatterns(View *view) {
   if (view->setup != 2 || seconds() < view->hasAt) return;
   view->hasAt = seconds() + 0.25;
   view->has[0] = view->has[1] = 0;
   const bool all = view->track >= 0 && mt_ui_own(view->p, SU_PAT_LINK);
   for (int k = 0; k < UI_PATTERNS; ++k)
      if (all ? mt_ui_pattern_content(view->p, k) : mt_ui_pattern_has(view->p, k)) view->has[k >> 6] |= 1ull << (k & 63);
}
static Rect ui_cellRect(View *view, int k) { const Rect r = view->c[view->grid].r; return rect(r.origin.x + 22 + k % 16 * kCellW, r.origin.y + k / 16 * kCellH, kCellW, kCellH); }
/* The pad whose lane cell is at this point, or -1 between them. */
static int ui_laneAt(Point pt) {
   for (int i = 0; i < UI_PAGE; ++i) {
      const double cx = i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8);
      if (pt.x >= cx - 21 && pt.x < cx + 21) return i;
   }
   return -1;
}
/* A lane: the step's AMP, FILT or LFO trig alone, red as the unit's LED in that TRIG SELECT; its name between the two halves. */
static void ui_drawLane(View *view, const Ctl *c) {
   if (view->laneSet && c->id == 2) return;   /* two tracks: slide, swing */
   drawText(view->canvas, view->laneSet ? c->id ? "SWG" : "SLD" : c->label, rect(445, c->r.origin.y + 1, 36, 11), 9, MEDIUM, C(MUTED, 1), CENTER);
   const uint64_t m = view->laneSet ? mt_ui_track_mask(view->p, c->id) : atomic_load_explicit(&ui_pat(view)->mask[c->id], memory_order_relaxed);
   for (int i = 0; i < UI_PAGE; ++i) {
      const int t = ui_stepOf(view, i);
      const double cx = i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8), a = t >= ui_length(view) ? 0.3 : 1;
      const Rect cell = rect(cx - 21, c->r.origin.y, 42, c->r.size.height);
      if (m >> t & 1) fillRound(view->canvas, cell, 2, C(TRIG, a));
      else strokeRound(view->canvas, inset(cell, 0.5, 0.5), 2, 1, C(LINE, a));
   }
}
/* Pad k's step on lane `which` set on or off; a trig set either way takes its step's NOTE OFF away, as a click always did. */
static void ui_setLane(View *view, int which, int k, bool on) {
   const int t = ui_stepOf(view, k);
   if (view->laneSet) {
      if (which < 2 && (bool)(mt_ui_track_mask(view->p, which) >> t & 1) != on) mt_ui_track_toggle(view->p, which, t);
      return;
   }
   MtPattern *q = ui_pat(view);
   const uint64_t was = on ? atomic_fetch_or_explicit(&q->mask[which], 1ull << t, memory_order_relaxed)
                           : atomic_fetch_and_explicit(&q->mask[which], ~(1ull << t), memory_order_relaxed);
   if ((bool)(was >> t & 1) == on) return;
   atomic_fetch_and_explicit(&q->mask[UI_OFF], ~(1ull << t), memory_order_relaxed);
   static const char *const names[3] = {"AMP Trig", "FILT Trig", "LFO Trig"};
   mt_ui_pattern_changed(view->p, names[which]);
}
/* As FL Studio's step sequencer: a left press switches its cell, a right press clears it, and the drag gives every cell it
 * crosses on that lane the same state, as one undo step. */
static void ui_pressLane(View *view, const Ctl *c, Point pt, bool right) {
   const int pad = ui_laneAt(pt);
   if (pad < 0 || (view->laneSet && c->id == 2)) return;
   const uint64_t m = view->laneSet ? mt_ui_track_mask(view->p, c->id) : atomic_load_explicit(&ui_pat(view)->mask[c->id], memory_order_relaxed);
   mt_ui_change_begin(view->p);   /* ended by mouseUp or rightMouseUp */
   view->laneDrag = c->id;
   view->laneOn = !right && !(m >> ui_stepOf(view, pad) & 1);
   view->lanePad = pad;
   ui_setLane(view, c->id, pad, view->laneOn);
}
static void ui_paintLane(View *view, Point pt) {
   int pad = ui_laneAt(pt);
   if (pad < 0) pad = pt.x < 43 ? 0 : pt.x > 883 ? UI_PAGE - 1 : -1;   /* past either end it crossed the last cell; between two, none yet */
   if (pad < 0) return;
   for (int k = MIN(pad, view->lanePad); k <= MAX(pad, view->lanePad); ++k) ui_setLane(view, view->laneDrag, k, view->laneOn);   /* a fast drag skips cells */
   view->lanePad = pad;
   ui_tick(view);
}
static void ui_endLane(View *view) {
   if (view->laneDrag < 0) return;
   view->laneDrag = -1;
   mt_ui_change_end(view->p);
}
static int ui_cellAt(View *view, Point pt) {
   const Rect r = view->c[view->grid].r;
   if (view->setup != 2 || !contains(pt, r) || pt.x < r.origin.x + 22) return -1;
   return 16 * (int)((pt.y - r.origin.y) / kCellH) + (int)((pt.x - r.origin.x - 22) / kCellW);
}
/* Each cell: lit, the one playing; filled, one with something; outlined in pulses, the one waiting; in blue, the one CPY and PST
 * act on. */
static void ui_drawGrid(View *view, const Ctl *c) {
   const int now = ui_patNow(view), next = ui_patNext(view);
   for (int row = 0; row < 8; ++row) {
      const char bank[2] = {(char)('A' + row), 0};
      drawText(view->canvas, bank, rect(c->r.origin.x, c->r.origin.y + row * kCellH + 4, 16, 14), 11, SEMI, C(MUTED, 1), CENTER);
   }
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const Rect cell = inset(ui_cellRect(view, k), 2, 2);
      const bool has = ui_has(view, k);
      if (k == now) fillRound(view->canvas, cell, 4, C(VALUE, 1));
      else if (has) fillRound(view->canvas, cell, 4, C(MUTED, 0.45));
      else strokeRound(view->canvas, cell, 4, 1, C(LINE, 1));
      if (k == next && next != now) strokeRound(view->canvas, inset(cell, -1, -1), 5, 2, C(VALUE, ui_pulse()));
      if (k == view->cursor) strokeRound(view->canvas, inset(cell, -1.5, -1.5), 5, 1.5, C(PLUME, 1));
      else if (k == view->gridHover && k != now) strokeRound(view->canvas, cell, 4, 1, C(LABEL, 0.7));
      const int kit = mt_ui_pattern_kit(view->p, k);
      if (kit >= 0) {
         const bool saved = mt_ui_kit_info(view->p, kit, NULL);
         fillRound(view->canvas, rect(maxX(cell)-5, minY(cell)+2, 3, 3), 1.5, C(saved ? (k == now ? DARK : NOTE) : LOCK, 1));
      }
      char num[3];
      snprintf(num, sizeof num, "%d", k % 16 + 1);
      drawText(view->canvas, num, rect(cell.origin.x, cell.origin.y + 3, cell.size.width, 12), 9, SEMI,
               k == now ? C(DARK, 1) : has ? C(LABEL, 1) : C(MUTED, 0.7), CENTER);
   }
}
/* The header can follow a hover. The footer and every action always name
 * the framed pattern, even when playback advances while a menu is open. */
static void ui_drawPatternLink(View *view, Rect w) {
   const int k = view->gridHover < 0 ? view->cursor : view->gridHover, kit = mt_ui_pattern_kit(view->p, k);
   char name[MT_KIT_NAME + 1], code[4], text[64];
   patternName(k, code);
   const bool saved = mt_ui_kit_info(view->p, kit, name);
   if (!mt_ui_own(view->p, SU_PAT_LINK))
      drawText(view->canvas, "TRK 1 RECALLS KIT", rect(w.origin.x + 82, w.origin.y + 8, 118, 15), 10, MEDIUM, C(MUTED, 1), LEFT);
   if (kit < 0) snprintf(text, sizeof text, "%s   KEEP CURRENT KIT", code);
   else snprintf(text, sizeof text, "%s   KIT %02d   %s", code, kit + 1, saved ? name : "MISSING");
   drawText(view->canvas, text, rect(w.origin.x + 203, w.origin.y + 8, 234, 15), 11, SEMI,
            C(kit < 0 ? MUTED : saved ? NOTE : LOCK, 1), RIGHT);
}
static void ui_drawKitLink(View *view, const Ctl *c) {
   const int kit = mt_ui_pattern_kit(view->p, view->cursor);
   const unsigned color = kit >= 0 && !mt_ui_kit_info(view->p, kit, NULL) ? LOCK : PLUME;
   char code[4], text[32];
   patternName(view->cursor, code);
   if (kit < 0) snprintf(text, sizeof text, "%s  KIT  —", code);
   else snprintf(text, sizeof text, "%s  KIT  %02d", code, kit + 1);
   fillRound(view->canvas, c->r, 4, C(color, 0.09));
   strokeRound(view->canvas, c->r, 4, 1, C(color, 0.7));
   drawText(view->canvas, text, rect(minX(c->r)+6, minY(c->r)+4, 106, 14), 10, SEMI, C(color, 1), CENTER);
   drawText(view->canvas, "▾", rect(maxX(c->r)-22, minY(c->r)+2, 16, 16), 12, MEDIUM, C(color, 1), CENTER);
}
static void ui_moveCursor(View *view, int k) {
   if (k < 0 || k >= UI_PATTERNS || k == view->cursor) return;
   view->cursor = k;
   if (view->track >= 0) *mt_ui_grid_cursor(view->p) = k;
   ui_tick(view);
}
/* BANK and NUMBER set: stopped it plays at once, else as PATTERN CHANGE says. The frame goes there too, so CPY copies what was picked.
 * The grid stays open, so the next can be tried at once. Only what differs is set: within a bank no other pattern is asked for
 * on the way. shortcut: across banks the audio thread may see the new bank with the old number for one block; set both at once
 * if that is ever heard. */
static void ui_pickPattern(View *view, int k) {
   ui_moveCursor(view, k);
   if (ui_base(view, P_BANK) != k / 16) mt_ui_grid_set(view->p, P_BANK, k / 16);
   if (ui_base(view, P_NUMBER) != k % 16) mt_ui_grid_set(view->p, P_NUMBER, k % 16);
}
static void ui_drawChange(View *view, const Ctl *c) {
   const bool on = (ui_base(view, P_PAT_NOW) >= 0.5) == (c->id == 1);
   if (on) fillRound(view->canvas, c->r, 3, C(VALUE, 1));
   else strokeRound(view->canvas, c->r, 3, 1, C(LABEL, 0.9));
   drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y + c->r.size.height / 2 - 6, c->r.size.width, 13), 9, SEMI,
            on ? C(DARK, 1) : C(LABEL, 1), CENTER);
}

static void ui_drawTitle(View *view, const Ctl *c) {
   const int n = ui_held(view) ? ui_heldLocksInSection(view, c->section, 0) : 0;
   Ink color = n ? C(LOCK, 1) : C(LABEL, 1);
   Rect text = rect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 22);
   double chip = midX(c->r) + 34;
   if (c->section == 0) {   /* centre the icon and name in the space before the chevron */
      const double w = 9.3 * strlen(c->label), x = round(midX(kMachineBox) - 10 - (35 + w) / 2);
      drawIcon(view->canvas, mt_ui_machine(view->p), point(x, midY(kMachineBox) - 8), color);
      text = rect(x + 35, midY(kMachineBox) - 10, w + 8, 22);
      chip = maxX(kMachineBox) + 4;
   }
   drawText(view->canvas, c->label, text, 15, SEMI, color, c->section ? CENTER : LEFT);
   if (c->kind == C_MACHINE) {   /* a button: outlined, with the mark of a list */
      const Rect box = ui_boxOf(c);
      strokeRound(view->canvas, box, 5, 1, C(MUTED, view->list >= 0 && view->c[view->list].kind == C_MACHINE ? 1 : 0.8));
      drawText(view->canvas, "\u25be", rect(maxX(box) - 20, midY(box) - 9, 14, 18), 12, REGULAR, C(MUTED, 1), CENTER);
   }
   if (n) ui_drawChip(view, n, point(chip, c->section ? c->r.origin.y + 7 : midY(kMachineBox) - 7));
}
static void ui_drawChip(View *view, int n, Point o) {
   char t[16];
   snprintf(t, sizeof t, "%d", n);
   const Rect r = rect(o.x, o.y, 16, 15);
   fillRound(view->canvas, r, 4, C(LOCK, 1));
   drawText(view->canvas, t, rect(o.x, o.y + 1, 16, 13), 10, BOLD, C(DARK, 1), CENTER);
}
static unsigned ui_sources(View *view, int ident) {
   return ident < P_LEVEL ? mt_lfo_sources(view->routes, ident / 8 + 1, ident % 8) : 0;
}
/* A held step takes precedence over playback, just as on the knobs. Recheck
 * the pointer even at rest: the active tab or a playing lock may have changed. */
static unsigned ui_routeUnderMouse(View *view) {
   if (view->pin >= 0) return 1u << view->pin;
   if (view->setup >= 0 || view->list >= 0 || view->field) return 0;
   /* The entire knob, including the badge and name, responds to hover.
    * Only the dial itself can start a turn. */
   for (int i = 0; i < view->n; ++i) {
      const Ctl *c = &view->c[i];
      if (c->kind == C_TAB && contains(view->routePoint, unite(routeRect(c->id), c->r))) return 1u << c->id;
      if (c->kind == C_KNOB && c->section <= 4 && contains(view->routePoint, c->r)) return ui_sources(view, ui_paramOf(view, c));
   }
   return 0;
}
static bool ui_routeToKnob(View *view, int ident) {
   return ident < P_LEVEL && mt_lfo_highlight(view->routes, view->routeHot, ident / 8 + 1, ident % 8);
}
static void ui_followRoutes(View *view) {
   bool changed = false;
   for (int l = 0; l < 3; ++l) {
      const int id = P_LFO + 8 * l;
      const bool preview = view->pin == l && view->pinPage >= 0;
      int edit[3] = {preview ? view->pinPage : ui_heldLock(view, id), preview ? view->pinDest : ui_heldLock(view, id + 1), ui_heldLock(view, id + 7)};
      const MtLfoRoute r = mt_ui_lfo_route(view->p, l, preview || ui_held(view) ? edit : NULL);
      if (memcmp(&view->routes[l], &r, sizeof r)) { view->routes[l] = r; changed = true; }
   }
   mt_ui_lfo_spans(view->p, view->routes, view->motion);
   /* A held step may show a different value from the one actually playing. */
   if (ui_held(view)) for (int id = 0; id < UI_LOCKS; ++id)
      if (view->motion[id].sources && ui_heldLock(view, id) != ui_activeLock(view, id)) view->motion[id] = (MtLfoSpan){0};
   const unsigned hot = ui_routeUnderMouse(view);
   if (changed || hot != view->routeHot) {
      view->routeHot = hot;
      view->dirty = true;
      view->dirty = true;
   }
}
static void ui_drawRoutes(View *view) {
   char detail[96] = "";
   for (int l = 0; l < 3; ++l) {
      const MtLfoRoute *r = &view->routes[l];
      const bool hot = (view->routeHot >> l) & 1;
      const Rect label = routeRect(l);
      {
         if (hot) fillRound(view->canvas, inset(label, 1, 0), 4, C(ROUTE, 0.18));
         drawText(view->canvas, r->name, label, 10, SEMI,
                  hot ? C(LABEL, 1) : r->available && r->depth ? C(ROUTE, 1) : C(MUTED, 0.8), CENTER);
         if (!r->available) {
            const double width = 6 * strlen(r->name);
            setInk(view->canvas, C(MUTED, 1));
            paintRect(view->canvas, rect(midX(label) - width / 2, midY(label), width, 1));
         }
      }
      if (hot) {
         const size_t n = strlen(detail);
         snprintf(detail + n, sizeof detail - n, "%sLFO%d  D %d%s", n ? "    " : "", l + 1, r->depth, r->available ? "" : "  INACTIVE");
         if (!(view->routeHot >> (l + 1))) {
            const size_t end = strlen(detail);
            snprintf(detail + end, sizeof detail - end, "   →   %s", r->name);
         }
      }
   }
   if (*detail)
      drawText(view->canvas, detail, routeDetail, 10, SEMI, C(ROUTE, 1), RIGHT);
}
static bool ui_routeToTab(View *view, int l) {
   for (int i = 0; i < 3; ++i)
      if ((view->routeHot >> i & 1) && view->routes[i].page == 5 + l) return true;
   return false;
}
static void ui_drawTab(View *view, const Ctl *c) {
   const bool on = c->id == view->tab;
   const int n = ui_held(view) ? ui_heldLocksInSection(view, 4, c->id) : 0;
   const Rect r = inset(c->r, 1, 0);
   fillRound(view->canvas, r, 5, on ? C(PANEL, 1) : C(BG, 1));
   strokeRound(view->canvas, r, 5, 1, (view->routeHot >> c->id & 1) ? C(ROUTE, 1) : on ? C(MUTED, 1) : C(LINE, 1));
   if (ui_routeToTab(view, c->id)) fillRound(view->canvas, rect(midX(r) - 21, maxY(r) - 1, 42, 2), 1, C(ROUTE, 1));
   drawText(view->canvas, c->label, rect(r.origin.x + 4, r.origin.y + (mt_ui_precise_hidden() ? 6 : 2), 40, 16), 12, SEMI,
            n ? C(LOCK, 1) : on ? C(LABEL, 1) : C(MUTED, 1), CENTER);
   char cycle[32];
   ui_cycle(view, c->id, cycle);
   drawText(view->canvas, cycle, rect(r.origin.x + 1, r.origin.y + 16, 43, 11), 7.5, REGULAR, C(MUTED, 1), CENTER);
   if (n) ui_drawChip(view, n, point(maxX(r) - 22, r.origin.y + 6));   /* a held step's locks take the graph's place */
   else ui_drawLfo(view, c->id, rect(maxX(r) - 31, r.origin.y + 6, 26, 16), on);
   const Rect pin = pinRect(c->id);
   Ink color = C(view->pin == c->id ? PLUME : MUTED, 1);
   strokeRound(view->canvas, rect(pin.origin.x + 1.5, pin.origin.y + 1.5, 7, 7), 3.5, 1, color);
   fillRound(view->canvas, rect(pin.origin.x + 3.5, pin.origin.y + 3.5, 3, 3), 1.5, color);
}

static void ui_drawKnob(View *view, const Ctl *c, Canvas *g) {
   const int ident = ui_paramOf(view, c);
   if (mt_ui_unused(view->p, ident)) {
      setAlpha(g, 0.25);
      arc(g, point(midX(c->r), c->r.origin.y + 50), 17, 0, 1, 3, C(LINE, 1));
      drawText(view->canvas, "-", rect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 14), 10, MEDIUM, C(MUTED, 1), CENTER);
      setAlpha(g, 1);
      return;
   }
   const bool holding = ui_held(view) != 0, lockable = ident < UI_LOCKS;
   const int lock = ui_heldLock(view, ident);
   const bool lit = lock >= 0;
   const int active = holding ? -1 : ui_activeLock(view, ident);
   const double b = ui_shown(view, ident), eff = ui_effective(view, ident, b);
   const Point o = point(midX(c->r), c->r.origin.y + 50);
   const unsigned sources = ui_sources(view, ident);
   const bool routed = lockable && mt_lfo_assigned(view->routes, ident / 8 + 1, ident % 8);
   const MtLfoSpan span = lockable ? view->motion[ident] : (MtLfoSpan){0};
   /* Reserve a lane for each layer even while the gate is closed or a
    * modulation passes through zero. The dial's hit area stays fixed. */
   const double r = routed ? 14 : 17, amber = routed ? 17.6 : 21, violet = routed ? 21.2 : 24;
   const double stop = routed ? 1.65 : 2.5;
   const double fb = ui_fraction(view, ident, b), fe = ui_fraction(view, ident, eff);
   const double origin = mt_ui_bipolar(view->p, ident) ? ui_fraction(view, ident, 64) : 0;

   /* the label: inverted on a locked knob, as the unit's LCD inverts it */
   const char *name = strrchr(view->info[ident].name, ' ');
   name = name ? name + 1 : view->info[ident].name;
   if (mt_ui_extended_knob(view->p, ident)) name = "FB ±";
   const Rect labelBox = rect(c->r.origin.x + 4, c->r.origin.y + 4, c->r.size.width - 8, 16);
   if (lit) fillRound(view->canvas, labelBox, 3, C(LOCK, 1));
   else if (active >= 0) strokeRound(view->canvas, labelBox, 3, 1, C(LOCK, 0.9));
   const double dim = holding && lockable && !lit ? 0.42 : 1;
   drawText(view->canvas, name, rect(labelBox.origin.x, labelBox.origin.y + 1, labelBox.size.width, 14), 10, SEMI,
            lit ? C(DARK, 1) : C(LABEL, dim), CENTER);

   setAlpha(g, dim);
   arc(g, o, r, 0, 1, routed ? 2.5 : 3, C(LINE, 1));
   arc(g, o, r, origin, fb, routed ? 2.5 : 3, lit ? C(LOCK, 1) : C(VALUE, 1));
   if (active >= 0) {
      const double fa = ui_fraction(view, ident, active);
      if (fabs(fa - fb) > 1e-4) arc(g, o, amber, fb, fa, 2, C(LOCK, 1));
      dot(g, o, amber, fa, stop, C(LOCK, 1));
   }
   const double from = active >= 0 ? ui_fraction(view, ident, active) : fb;
   if (fabs(fe - from) > 1e-4 || (routed && ui_mod(view, ident) != 0)) {
      if (fabs(fe - from) > 1e-4) arc(g, o, violet, from, fe, 2, C(MOD, 1));
      dot(g, o, violet, fe, stop, C(MOD, 1));
   }
   if (span.sources) {
      const double a = span.from / 12700.0, b = span.to / 12700.0;
      if (a != b) arc(g, o, 24.8, a, b, 2, C(ROUTE, 1));
      dot(g, o, 24.8, b, 1.75, C(ROUTE, 1));
   }
   if (lit) dot(g, o, 8, ui_fraction(view, ident, ui_base(view, ident)), 2, C(VALUE, 0.5));   /* the stored value, which the lock hides */
   const double a = knobAngle(fb);
   setInk(g, (lit ? C(LOCK, 1) : C(VALUE, 1)));
   setWidth(g, 2.2);

   startPath(g);
   moveTo(g, o.x + 5 * cos(a), o.y + 5 * sin(a));
   lineTo(g, o.x + (r - 3) * cos(a), o.y + (r - 3) * sin(a));
   strokePath(g);
   setAlpha(g, 1);

   if (ui_routeToKnob(view, ident)) strokeRound(view->canvas, inset(c->r, 1, 0), 5, 1, C(ROUTE, 0.9));
   double cx = o.x - 6 * (__builtin_popcount(sources) - 1);
   for (int l = 0; l < 3; ++l) if (sources >> l & 1) {
      Rect badge = rect(cx - 5.5, o.y + 18, 11, 11);
      fillRound(view->canvas, badge, 5.5, C((view->routeHot >> l & 1) ? LABEL : ROUTE, 1));
      drawText(view->canvas, (char[]){'1' + l, 0}, inset(badge, 0, -0.5), 9, BOLD, C(DARK, 1), CENTER);
      cx += 12;
   }

   char text[CLAP_NAME_SIZE];
   ui_valueOf(view, c, text);
   char *ratio = strstr(text, " (");   /* a ratio after the value, as ENS's "+7.02 st (3/2)", goes on a second line */
   if (ratio) *ratio++ = 0;
   const bool hot = c - view->c == view->hover;
   if (hot) fillRound(view->canvas, ui_valueBox(view, c), 3, C(MUTED, 0.3));
   Ink color = lit ? C(LOCK, 1) : hot ? C(VALUE, 1) : C(MUTED, holding && lockable ? 0.6 : 1);
   drawText(view->canvas, text, rect(c->r.origin.x, c->r.origin.y + 80, c->r.size.width, 14), 10, REGULAR, color, CENTER);
   if (ratio && mt_ui_precise(view->p, ident)) {   /* the longest, as "≈1/16T −13%", fills what a redraw of the knob covers */
      ratio[strlen(ratio) - 1] = 0;
      drawText(view->canvas, ratio + 1, rect(c->r.origin.x - 3, c->r.origin.y + 93, c->r.size.width + 6, 13), 8.5, REGULAR, color, CENTER);
   } else if (ratio) drawText(view->canvas, ratio, rect(c->r.origin.x, c->r.origin.y + 93, c->r.size.width, 14), 10, REGULAR, color, CENTER);
}

/* JOY R/L first rows are the pitch bend. At the seven-semitone setting
 * ADD 27, 45 and 54 give exactly 3/7, 5/7 and 6/7 of full travel. These
 * are ordinary kit edits so automation, mirror and SysEx see the result. */
static int ui_shortBend(View *view) {
   const int k = SU_JOY + view->track * SU_JOY_PER;
   if (mt_ui_own(view->p, k) || mt_ui_own(view->p, k+1) != 2) return 0;
   const int add = mt_ui_own(view->p, k+2) - 64;
   return add == 27 || add == 45 || add == 54 ? add/9 : 0;
}
static void ui_pickBend(View *view, int steps) {
   if (view->track < 0 || !mt_ui_expanded(view->p)) return;
   const int dest = steps == 1 ? 0 : steps == 2 ? 1 : steps == 12 ? 3 : 2;
   const int add = dest == 2 ? 9 * steps : 63;
   for (int j = 0; j < 2; ++j) {
      const int value[] = {0, dest, 64 + (j ? -add : add)};
      for (int i = 0; i < 3; ++i) {
         const int k = SU_JOY + view->track * SU_JOY_PER + 6*j+i;
         mt_ui_own_begin(view->p, k);
         mt_ui_own_set(view->p, k, value[i]);
         mt_ui_own_end(view->p, k);
      }
   }
   mt_ui_set(view->p, P_BEND, dest);
   ui_tick(view);
}
static void ui_drawSlider(View *view, const Ctl *c) {
   const int ident = c->id;
   const double b = ui_shown(view, ident), eff = ui_effective(view, ident, b);
   char text[CLAP_NAME_SIZE];
   ui_valueOf(view, c, text);
   char *unit = strstr(text, " (");   /* TRK LV's dB, smaller, before the number */
   if (unit) { *unit = 0; unit += 2; unit[strlen(unit) - 1] = 0; }
   const bool hot = c - view->c == view->hover;
   if (unit) drawText(view->canvas, unit, rect(c->r.origin.x + 40, c->r.origin.y + 1, c->r.size.width - 40 - 37, 13), 8.5, REGULAR, C(hot ? VALUE : MUTED, 1), RIGHT);
   const bool bend = ident == P_BEND && mt_ui_expanded(view->p);
   const int shortBend = bend ? ui_shortBend(view) : 0;
   if (shortBend) snprintf(text, sizeof text, "%d/12", shortBend);
   drawText(view->canvas, bend ? "BEND ▾" : c->label, rect(c->r.origin.x, c->r.origin.y, 68, 14), 10, MEDIUM, C(MUTED, 1), LEFT);
   if (hot) fillRound(view->canvas, ui_valueBox(view, c), 3, C(MUTED, 0.3));
   drawText(view->canvas, text, rect(c->r.origin.x + 44, c->r.origin.y, c->r.size.width - 44, 14), 10, REGULAR, C(hot ? VALUE : LABEL, 1), RIGHT);
   const Rect t = rect(c->r.origin.x, c->r.origin.y + 20, c->r.size.width, 8);
   fillRound(view->canvas, t, 4, C(LINE, 1));
   const double x = t.origin.x + t.size.width * ui_fraction(view, ident, b);
   fillRound(view->canvas, rect(t.origin.x, t.origin.y, x - t.origin.x, t.size.height), 4, C(VALUE, 0.85));
   fillRound(view->canvas, rect(x - 3, t.origin.y - 4, 6, 16), 2, C(VALUE, 1));
   const double xe = t.origin.x + t.size.width * ui_fraction(view, ident, eff);
   if (fabs(xe - x) > 0.3) fillRound(view->canvas, rect(fmin(x, xe), t.origin.y + 12, fabs(xe - x), 2.5), 1, C(MOD, 1));
}

/* The value a knob or slider writes: what sounds, but while it is dragged or a held
 * step locks it, the value it sets. */
static double ui_written(View *view, int ident) {
   const double b = ui_shown(view, ident);
   return ui_turning(view, ident) || ui_heldLock(view, ident) >= 0 ? b : ui_effective(view, ident, b);
}
static void ui_valueOf(View *view, const Ctl *c, char *text) {
   const int ident = ui_paramOf(view, c);
   text[0] = 0;
   const int by = mt_ui_beside(view->p, ident);   /* the host's text has the stored one; here it is as it is written */
   mt_ui_text(view->p, ident, ui_written(view, ident), by < 0 ? 0 : ui_written(view, by), text, CLAP_NAME_SIZE);
}
/* What a knob's text also comes from, SPD's MULT or DEP's DEL: a step's lock, or at -1 or without one the kit's. */
static double ui_beside(View *view, int ident, int step) {
   const int by = mt_ui_beside(view->p, ident), lock = step < 0 || by < 0 ? -1 : ui_lockAt(view, step, by);
   return lock >= 0 ? lock : by < 0 ? 0 : ui_base(view, by);
}
static int ui_multOf(View *view, int ident, int step) { return (int)lrint(ui_beside(view, ident, step)); }   /* a host may leave it between two */
/* An LFO's cycle as its SPD and MULT are written. */
static void ui_cycle(View *view, int l, char *t) {
   mt_ui_cycle(view->p, (int)ui_written(view, P_LFO + 8 * l + 5), (int)ui_written(view, P_LFO + 8 * l + 4), t, 32);
}
/* The value's text, hugged: lit under the mouse. */
static Rect ui_valueBox(View *view, const Ctl *c) {
   /* Keep the same target for +0 and -64 (or 50%). The rest of the button resets. */
   if (c->kind == C_OBOX) return rect(midX(c->r) - 14, midY(c->r) - 8, 28, 16);
   if (c->kind == C_OKNOB) {
      const bool hide = mt_ui_precise_hidden();
      return rect(c->r.origin.x + 1, c->r.origin.y + (hide ? 79 : 73), c->r.size.width - 2, hide ? 16 : 25);
   }
   if (c->kind == C_FADER) {
      const double x = maxX(faderRail(c)) + 5;
      return rect(x, midY(c->r) - 8, maxX(c->r) - x, 16);
   }
   const double cw = 6;
   char t[CLAP_NAME_SIZE];
   ui_valueOf(view, c, t);
   const char *ratio = strstr(t, " (");
   const size_t n = ratio ? (size_t)(ratio - t) : strlen(t);
   size_t m = 0;
   for (const char *k = ratio ? ratio + 2 : ""; *k; ++k) m += (*k & 0xc0) != 0x80;   /* letters, not bytes: SPD's has signs of three */
   const bool small = ratio && mt_ui_precise(view->p, ui_paramOf(view, c));
   const double tw = cw * (c->kind == C_SLIDER ? n : fmax(n, small ? (m - 1) * 0.85 : m));   /* a precise value's line is smaller, without the bracket */
   if (c->kind == C_SLIDER) return rect(maxX(c->r) - tw - 4, c->r.origin.y - 1, tw + 7, 16);
   const double w = fmin(tw + 8, c->r.size.width + 6);   /* no wider than a redraw of the knob */
   return rect(midX(c->r) - w / 2, c->r.origin.y + 79, w, small ? 26 : ratio ? 29 : 16);
}
/* Where the mouse lights the value and a double-click types it: on a knob its whole
 * line, so a value that just got shorter is still under a second click. */
static Rect ui_valueArea(View *view, const Ctl *c) {
   const Rect b = ui_valueBox(view, c);
   return c->kind == C_KNOB || c->kind == C_OKNOB ? rect(c->r.origin.x, b.origin.y, c->r.size.width, b.size.height) : b;
}
static int ui_valueHit(View *view, Point pt) {
   for (int i = 0; i < view->n; ++i) {
      const Ctl *c = &view->c[i];
      const bool own = ownField(c);
      if (!own && c->kind != C_KNOB && c->kind != C_SLIDER && c->kind != C_FADER) continue;
      if (ui_reaches(view, c) && (own || !mt_ui_unused(view->p, ui_paramOf(view, c))) && contains(pt, ui_valueArea(view, c))) return i;
   }
   return -1;
}
static void ui_setHover(View *view, int i) {
   if (view->field) i = -1;
   if (i == view->hover) return;
   if (view->hover >= 0) view->dirty = true;
   if (i >= 0) view->dirty = true;
   view->hover = i;
}
static void ui_hoverAt(View *view, UiEvent e) {
   const Point pt = e.pos;
   view->routePoint = pt;
   const int i = ui_hit(view, pt);
   view->arpHover = i >= 0 && view->c[i].kind == C_RHYTHM && !view->field ? ui_rhythmHit(view, pt, &view->c[i]) : -1;
   ui_setHover(view, i >= 0 && view->c[i].kind == C_MENU ? i : ui_valueHit(view, pt));
}
static void ui_mouseMoved(View *view, UiEvent e) {
   if (view->panel.mode) return;
   view->scrollTouch = false;   /* no finger scrolls while the pointer moves: no hold is left on if its end never came */
   if (view->pinLoose) ui_movePin(view, e.pos);
   else if (view->list >= 0) ui_hoverList(view, e.pos);
   else ui_hoverAt(view, e);
   const int k = ui_cellAt(view, e.pos);
   if (k != view->gridHover) { view->gridHover = k; ui_tick(view); }
}
static void ui_mouseExited(View *view, UiEvent e) {
   (void)e;
   view->routePoint = point(0, 0);
   view->arpHover = -1;
   ui_setHover(view, -1);
   view->gridHover = -1;
   if (!view->pinLoose) return;
   ui_pinTo(view, -1, 0);   /* outside it is over nothing */

   view->dirty = true;
}

/* ---- typing a value ------------------------------------------------------------ */

/* A field over the value, holding its text, selected. While a step is held it types
 * that step's lock, as turning the knob would. */
