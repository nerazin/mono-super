/* Mono Super editor for Win32 and X11. SPDX-License-Identifier: GPL-3.0-only */
static void ui_openOffset(View *view, int i, int step) {
   const Ctl *c = &view->c[i];
   const bool rhythm = c->kind == C_RHYTHM, own = ownField(c), setup = own || rhythm;
   const int ident = rhythm ? step : ui_paramOf(view, c);
   char t[CLAP_NAME_SIZE] = "";
   if (rhythm) {
      const int v = mt_ui_arp_step(view->p, view->rhythmPattern, step);
      if (v >= 0) snprintf(t, sizeof t, v == 64 ? "%d" : "%+d", v - 64);
      view->arpHover = -1;
   } else if (own) ui_ownText(view, ident, t);
   else {
      const double v = c->kind == C_FADER ? ui_levelOf(view, c) : ui_turns(view, ident) ? ui_sounding(view, ident) : ui_shown(view, ident);
      view->params->value_to_text(ui_targetOf(view, c), (clap_id)ident, v, t, sizeof t);
   }
   char *unit = setup || mt_ui_precise(view->p, ident) ? strstr(t, " (") : NULL;
   if (unit) *unit = 0;   /* a precise value typed replaces it, so it has none */
   ui_endScroll(view);
   const unsigned h = ui_held(view);
   view->fieldCtl = i;
   view->fieldId = ident;
   view->fieldSteps = !setup && ident < UI_LOCKS ? ui_heldSteps(view) : 0;
   view->edited |= h;   /* a key let go while typing is no tap */
   const Rect box = rhythm ? rect(c->r.origin.x + (step % 16) * kStepW, c->r.origin.y + kLaneH2 + 26, kStepW, 16) : ui_valueBox(view, c);
   const bool center = setup || c->kind == C_KNOB;
   const double w = rhythm ? 46 : own ? fmax(c->r.size.width, 60) : fmax(box.size.width + 8, center ? c->r.size.width : 64);
   view->fieldInitial = setup || (mt_ui_onoff(view->p, ident) && !view->fieldSteps && !ui_turns(view, ident));
   snprintf(view->typed, sizeof view->typed, "%s", t);
   snprintf(view->initial, sizeof view->initial, "%s", t);
   view->fieldBox = rect(center ? midX(box) - w / 2 : maxX(box) - w, setup ? floor(midY(box) - 8) : box.origin.y, w, 17);
   view->selected = true;
   view->invalid = false;
   view->caret = (unsigned)strlen(t);
   view->field = true;
   ui_setHover(view, -1);
   view->dirty = true;
}
static void ui_openField(View *view, int i) { ui_openOffset(view, i, -1); }
/* ---- picking a value from a list -------------------------------------------- */
static bool ui_listed(View *view, int ident) { return ident >= P_LFO && ident < P_LEVEL && ((ident - P_LFO) % 8 == 2 || (ident - P_LFO) % 8 == 3); }
static void ui_openList(View *view, int i) {
   const Ctl *c = &view->c[i];
   view->list = i;
   view->listId = ui_paramOf(view, c);
   view->listSteps = ui_heldSteps(view);
   view->edited |= ui_held(view);   /* a key let go while choosing is no tap */
   view->listNow = view->listRow = (int)lrint(ui_turns(view, view->listId) ? ui_sounding(view, view->listId) : ui_shown(view, view->listId));
   ui_endScroll(view);
   const int n = (int)view->info[view->listId].max_value + 1;
   const double y = minY(ui_valueBox(view, c)) - view->listNow * kListRow;
   view->listBox = rect(midX(c->r) - 32, fmin(fmax(y, 4), MT_GUI_H - 4 - n *kListRow), 64, n *kListRow);
   view->listFrom = ui_valueArea(view, c);
   ui_setHover(view, -1);
   view->dirty = true;
}
/* SUPER's machines, under the machine's name: view->listId -1. */
static void ui_openMachines(View *view, int i) {
   const Rect b = ui_boxOf(view, &view->c[i]);
   int n = 0;
   while (mt_ui_machine_name(n)) ++n;
   view->list = i;
   view->listId = -1;
   view->listSteps = 0;
   view->listNow = view->listRow = mt_ui_machine(view->p);
   ui_endScroll(view);
   view->listBox = inset(view->c[i].r, 2, 0);   /* the frame lines up with the SYN panel */
   view->listBox.origin.y = fmin(maxY(b) + 6, MT_GUI_H - 4 - n *kListRow);
   view->listBox.size.height = n * kListRow;
   view->listFrom = b;
   ui_setHover(view, -1);
   view->dirty = true;
   view->dirty = true;
}
static void ui_closeList(View *view) {
   if (view->list < 0) return;
   view->dirty = true;
   view->list = -1;
   view->listResetTrack = false;
   view->dirty = true;
}
/* The lit line one up or down, from the value shown when none is; it stops at the ends. */
static void ui_listBy(View *view, int by) {
   const int last = (int)(view->listBox.size.height / kListRow) - 1;
   view->listResetTrack = false;
   view->listRow = view->listRow < 0 ? view->listNow : view->listRow + by < 0 ? 0 : view->listRow + by > last ? last : view->listRow + by;
   view->dirty = true;
}
static int ui_listRowAt(View *view, Point pt) { return contains(pt, view->listBox) ? (int)((pt.y - view->listBox.origin.y) / kListRow) : -1; }
static bool ui_resetTrackAt(View *view, Point pt, int k) {
   return view->listId == -1 && k >= 0 && pt.x >= maxX(view->listBox) - kResetTrackWidth;
}
static void ui_hoverList(View *view, Point pt) {
   const int k = ui_listRowAt(view, pt);
   const bool resetTrack = ui_resetTrackAt(view, pt, k);
   if (k == view->listRow && resetTrack == view->listResetTrack) return;
   view->listRow = k;
   view->listResetTrack = resetTrack;
   view->dirty = true;
}
/* Only a machine offers RESET TRACK. Other lists edit a parameter or its locks as before. */
static void ui_pick(View *view, int k, bool resetTrack) {
   ui_closeList(view);
   if (view->listId <= -2) { mt_ui_own_set(view->p, -2 - view->listId, k); return; }   /* SUPER's own parameter */
   if (view->listId < 0) { mt_ui_set_machine(view->p, k, resetTrack); return; }   /* the host brings the editor of the new machine */
   if (view->listSteps) ui_lock(view, view->listId, view->listSteps, k);
   else if (ui_turns(view, view->listId)) mt_ui_rec_turn(view->p, view->listId, k);
   else mt_ui_set(view->p, view->listId, k);
}
static void ui_drawList(View *view) {
   if (view->list < 0) return;
   const Rect frame = inset(view->listBox, -2, -2);
   fillRound(view->canvas, shiftRect(inset(frame, -2, -2), 0, 3), 8, C(DARK, 0.7));   /* a shadow, so it reads as on top */
   fillRound(view->canvas, frame, 6, C(PANEL, 1));
   strokeRound(view->canvas, frame, 6, 1, C(MUTED, 1));
   for (int k = 0; k * kListRow < view->listBox.size.height; ++k) {
      Rect row = rect(view->listBox.origin.x, view->listBox.origin.y + k * kListRow, view->listBox.size.width, kListRow);
      const bool machine = view->listId == -1, hot = k == view->listRow;
      if (machine) {
         Rect button;
         row.size.width -= kResetTrackWidth;
         button = rect(maxX(row), minY(row), kResetTrackWidth, row.size.height);
         const bool resetTrack = hot && view->listResetTrack;
         fillRound(view->canvas, inset(button, 1, 1), 4, resetTrack ? C(VALUE, 1) : C(LINE, 0.75));
         drawText(view->canvas, hot ? "RESET  Shift+↵" : "RESET TRACK", inset(button, 1, 3), 9, SEMI,
                  resetTrack ? C(DARK, 1) : C(LABEL, hot ? 1 : 0.7), CENTER);
      }
      const bool lit = hot && !view->listResetTrack;
      if (lit) fillRound(view->canvas, inset(row, 1, 1), 4, C(VALUE, 1));
      Ink color = lit ? C(DARK, 1) : C(LABEL, hot || k == view->listNow ? 1 : machine ? 0.85 : 0.7);
      char t[CLAP_NAME_SIZE];
      if (view->listId <= -2) mt_ui_own_text(view->p, -2 - view->listId, k, t, sizeof t);
      else if (view->listId < 0) snprintf(t, sizeof t, "%s", mt_ui_machine_name(k));
      else view->params->value_to_text(view->p, (clap_id)view->listId, k, t, sizeof t);
      const double inset = machine ? 22 : 8;
      drawText(view->canvas, t, rect(row.origin.x + inset, row.origin.y + 2, row.size.width - inset, 14), 11, SEMI, color, machine ? LEFT : CENTER);
      if (k == view->listNow) drawText(view->canvas, "\u2713", rect(row.origin.x + 4, row.origin.y + 2, 12, 14), 10, SEMI, color, LEFT);
   }
}

/* Rhythm offsets are signed whole semitones, stored in a pattern as offset + 64. */
static bool rhythmValue(const char *text, double *value) {
   char *end;
   const long n = strtol(text, &end, 10);
   if (end == text || n < -64 || n > 63) return false;
   while (*end == ' ') ++end;
   if (*end && strcasecmp(end, "st")) return false;
   *value = n + 64;
   return true;
}
/* how: 0 drops the text (Esc); 1 takes it, or beeps and stays open when it reads as no
 * value (Enter, Tab); 2 takes it if it reads (the field left any other way). */
static void ui_closeField(View *view, int how) {
   if (!view->field) return;
   const bool rhythm = view->c[view->fieldCtl].kind == C_RHYTHM, setup = rhythm || ownField(&view->c[view->fieldCtl]);
   const char *input = view->typed;
   if (view->fieldInitial) {
      if (!strcmp(input, view->initial)) how = 0;
      if (setup && (rhythm ? view->rhythmPattern != mt_ui_arp_pattern(view->p) : ui_ownOff(view, view->fieldId))) how = 0;
   }
   double v = 0;
   int spd = 0, mult = 0;
   const int step = view->fieldSteps ? __builtin_ctzll(view->fieldSteps) : -1;
   const char *typed = input;
   const bool cycle = how && !setup && isSpeed(view->fieldId) && mt_ui_cycle_from(view->p, typed, ui_multOf(view, view->fieldId, step), &spd, &mult);
   if (cycle) v = spd;
   const bool ok = cycle || (how && (rhythm ? rhythmValue(input, &v)
                                       : setup ? mt_ui_own_value(view->p, view->fieldId, typed, &v)
                                               : mt_ui_value(view->p, view->fieldId, typed, ui_beside(view, view->fieldId, step), &v)));
   if (how == 1 && !ok) { view->selected = view->invalid = view->dirty = true; return; }
   view->field = false;   /* first: giving up the focus below ends the editing, which calls back here */
   view->fieldInitial = false;
   if (ok && rhythm) {
      mt_ui_arp_step_set(view->p, view->rhythmPattern, view->fieldId, (int)v);
   } else if (ok && setup) {
      if (v != mt_ui_own(view->p, view->fieldId)) mt_ui_own_set(view->p, view->fieldId, (int)lrint(v));
   } else if (ok && view->fieldSteps) {
      const int8_t x = (int8_t)lrint(ui_clampTo(view, view->fieldId, v));
      MtPattern *q = ui_pat(view);
      for (int t = 0; t < UI_STEPS; ++t)
         if (view->fieldSteps >> t & 1) {
            mt_ui_set_lock(view->p, q, t, view->fieldId, x);
            if (cycle && mult != ui_multOf(view, view->fieldId, t)) mt_ui_set_lock(view->p, q, t, view->fieldId - 1, mult);
         }
      ui_changed(view, "Lock", view->fieldId);
   } else if (ok && ui_turns(view, view->fieldId)) {
      if (cycle && mult != (int)lrint(ui_sounding(view, view->fieldId - 1))) mt_ui_rec_turn(view->p, view->fieldId - 1, mult);
      mt_ui_rec_turn(view->p, view->fieldId, v);
   } else if (cycle && mult != ui_multOf(view, view->fieldId, -1)) {   /* two parameters in one undo step, as the pin's drop */
      char name[32];
      snprintf(name, sizeof name, "LFO%d MULT and SPD", (view->fieldId - P_LFO) / 8 + 1);
      mt_ui_try(view->p, view->fieldId - 1, mult);
      mt_ui_try(view->p, view->fieldId, v);
      mt_ui_tried(view->p);
      mt_ui_pattern_changed(view->p, name);
   } else if (ok) mt_ui_set(ui_targetOf(view, &view->c[view->fieldCtl]), view->fieldId, v);
   view->fieldCtl = -1;
   ui_tick(view);
}
static bool ui_switchOn(View *view, const Ctl *c) { return c->kind == C_KEYS ? view->keys : ui_base(view, c->id) >= 0.5; }
/* What a click on a control presses. A button drawn under its name is its box alone: the name is never part of it (the user,
 * 2026-12-03, for every button to come too). The drawing takes its box from here as well. A knob is its dial's rows alone,
 * the ring a lock adds included: its name and its value line never turn it (the user, 2026-12-04, for every knob to come too). */
static bool ui_titled(View *view, const Ctl *c) { return c->kind == C_SETUP || c->kind == C_PATTERN || c->kind == C_KEYS || c->kind == C_TRACK || c->kind == C_KIT || (c->kind == C_SWITCH && c->section != 1); }
static Rect ui_boxOf(View *view, const Ctl *c) {
   if (c->kind == C_MACHINE) return kMachineBox;
   if (c->kind == C_KNOB || c->kind == C_OKNOB) return rect(c->r.origin.x, c->r.origin.y + 50 - kDial, c->r.size.width, 2 * kDial);
   if (!ui_titled(view, c)) return c->r;
   return rect(c->r.origin.x, c->r.origin.y + 17, c->r.size.width - (c->kind == C_KEYS ? 58 : 0), 24);   /* DEFAULT beside KEYBOARD CAPTURE's */
}
static void ui_drawSwitch(View *view, const Ctl *c) {
   const bool on = ui_switchOn(view, c), inRow = !ui_titled(view, c);
   const Rect box = ui_boxOf(view, c);
   if (!inRow) drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y, c->r.size.width, 14), 10, MEDIUM, C(MUTED, 1), LEFT);
   const bool lit = c->kind == C_KEYS ? ui_keysReach(view) : on, waits = on && !lit;   /* KEYBOARD CAPTURE on while the keys go elsewhere: still plainly on */
   if (lit) fillRound(view->canvas, box, 5, C(VALUE, 1));
   else if (waits) { fillRound(view->canvas, box, 5, C(VALUE, 0.35)); strokeRound(view->canvas, box, 5, 1, C(VALUE, 0.7)); }
   else strokeRound(view->canvas, box, 5, 1, C(MUTED, 0.8));
   const char *t = inRow ? c->label : on ? "ON" : "OFF";
   char percent[16];
   if (on && (c->id == P_HPKEY || c->id == P_LPKEY) && mt_ui_expanded(view->p)) {
      snprintf(percent, sizeof percent, "%d%%", mt_ui_tracking(view->p, c->id));
      t = percent;
   }
   Rect title = rect(minX(box), midY(box) - 7.5, box.size.width, 15);
   if (c->kind == C_KEYS) {
      const Rect key = rect(maxX(box) - 22, midY(box) - 7, 16, 14);
      title.size.width = minX(key) - minX(box);
      strokeRound(view->canvas, key, 3, 1, lit ? C(DARK, 0.45) : waits ? C(VALUE, 0.60) : C(MUTED, 0.87));
      drawText(view->canvas, "/", shiftRect(key, 0, 0.5), 10, SEMI,
               lit ? C(DARK, 0.78) : waits ? C(VALUE, 0.85) : C(LABEL, 0.8), CENTER);
   }
   drawText(view->canvas, t, title, 11, SEMI,
            lit ? C(DARK, 1) : waits ? C(VALUE, 1) : C(LABEL, 0.85), CENTER);
}
/* DEFAULT is lit while KEYBOARD CAPTURE is not as this instance's editor opens: a click makes it so, in the instance's state. */
static bool ui_keepable(View *view) { return view->keys != !mt_ui_keys_off(view->p); }
static void ui_drawKeep(View *view, const Ctl *c) {
   const bool can = ui_keepable(view);
   strokeRound(view->canvas, c->r, 5, 1, can ? C(MUTED, 0.8) : C(LINE, 1));
   drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 14), 9, SEMI, can ? C(LABEL, 0.85) : C(MUTED, 0.55), CENTER);
}
/* The window has the keys: Esc is the editor's, and with KEYBOARD CAPTURE its other keys are. */
static bool ui_focused(View *view) { return view->focused; }
static bool ui_keysReach(View *view) { return view->keys && ui_focused(view) && !view->panel.mode; }
/* A button's name and, smaller, its key, which is bright while a press would reach it. */
static void ui_drawName(View *view, const Ctl *c, const char *key, double size, Ink color, Ink kc) {
   const double w = 0.62 * size * strlen(c->label), gap = size / 3, kw = 4.7, x = midX(c->r) - (w + gap + kw) / 2, y = midY(c->r);   /* 0.62: the font's advance */
   drawText(view->canvas, c->label, rect(x, y - 6, w + 2, 13), size, SEMI, color, LEFT);
   drawText(view->canvas, key, rect(x + w + gap, y - 5, kw + 2, 12), 7.5, SEMI, kc, LEFT);
}

static void ui_drawClear(View *view, const Ctl *c) {
   const bool can = ui_canClear(view);
   strokeRound(view->canvas, c->r, 5, 1, can ? C(LOCK, 1) : C(LINE, 1));
   ui_drawName(view, c, "D", 9.5, can ? C(LOCK, 1) : C(MUTED, 0.55), ui_keysReach(view) ? can ? C(LOCK, 1) : C(MUTED, 1) : C(MUTED, 0.4));
}
static bool ui_canClear(View *view) {
   const unsigned h = ui_held(view);
   for (int t = 0; t < UI_PAGE; ++t)
      if ((h >> t & 1) && ui_stepPages(view, ui_stepOf(view, t))) return true;
   return false;
}

/* CPY and PST under a selected trig. A left click only taps the trig, so a selection
 * is a latch, or a key held past a tap. */
static bool ui_padButtonsShown(View *view, int step) {
   return (view->heldLatch >> step & 1) || ((view->heldKey >> step & 1) && seconds() - view->downAt[step] >= kTapSeconds);
}
static bool ui_stepHasContent(View *view, int step) {
   return ui_bits(view, step) || ui_stepPages(view, step);
}
/* The same for a page, above the page buttons: shown while it is selected. */
static bool ui_copyButtonShown(View *view, const Ctl *c) {
   return c->kind == C_COPY || c->kind == C_PASTE ? ui_padButtonsShown(view, c->id) : c->kind == C_GCOPY || c->kind == C_GPASTE || c->kind == C_GCLEAR || view->pageSel;
}
/* An empty step or page has nothing to copy, so it cannot replace what is on the clipboard. */
static bool ui_copyButtonEnabled(View *view, const Ctl *c) {
   switch (c->kind) {
   case C_COPY: return ui_stepHasContent(view, ui_stepOf(view, c->id));
   case C_PASTE: return view->ui->clip_full;
   case C_PCOPY: return !mt_ui_page_empty(view->p, view->page);
   case C_GCOPY: return view->track >= 0 && mt_ui_own(view->p, SU_PAT_LINK) ? mt_ui_pattern_occupied(view->p, view->cursor) : mt_ui_pattern_has(view->p, view->cursor);
   case C_GPASTE: return view->ui->pat_full;
   case C_GCLEAR: return true;   /* at ALL TRACKS the other tracks' part is not this one's to judge */
   default: return view->ui->page_full;
   }
}
static bool ui_flashing(View *view, int index) { return index == view->flashCtl && seconds() - view->flashAt < kPressFlash; }
static void ui_drawCopyButton(View *view, const Ctl *c, int index) {
   if (!ui_copyButtonShown(view, c)) return;
   const bool on = ui_copyButtonEnabled(view, c), lit = on && ui_flashing(view, index);
   if (lit) fillRound(view->canvas, c->r, 3, C(VALUE, 1));
   else strokeRound(view->canvas, c->r, 3, 1, on ? C(LABEL, 0.9) : C(LINE, 1));
   drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y + c->r.size.height / 2 - 6, c->r.size.width, 13), 9, SEMI,
            lit ? C(DARK, 1) : on ? C(LABEL, 1) : C(MUTED, 0.4), CENTER);
}
static void ui_copyStep(View *view, int step) {
   const MtPattern *q = ui_pat(view);
   view->ui->clip_full = 1;
   mt_ui_copy_lists(view->p, q, step, 1, &view->ui->clip_list);
   view->ui->clip_bits = (int)ui_bits(view, step);
   view->ui->clip_pitch = atomic_load_explicit(&q->pitch[step], memory_order_relaxed);
   mt_ui_chord(q, step, view->ui->clip_chord);
   for (int id = 0; id < UI_LOCKS; ++id) view->ui->clip_lock[id] = atomic_load_explicit(&q->lock[step][id], memory_order_relaxed);
}
/* Replaces the step: its trigs, pitch, chord and every lock, as the unit's NOTE COPY. */
static void ui_pasteStep(View *view, int step) {
   MtPattern *q = ui_pat(view);
   mt_ui_paste_lists(view->p, q, step, 1, &view->ui->clip_list);
   for (int id = 0; id < UI_LOCKS; ++id) atomic_store_explicit(&q->lock[step][id], view->ui->clip_lock[id], memory_order_relaxed);
   ui_setBits(view, (unsigned)view->ui->clip_bits, step);
   atomic_store_explicit(&q->pitch[step], (uint8_t)view->ui->clip_pitch, memory_order_relaxed);
   mt_ui_set_chord(q, step, view->ui->clip_chord, UI_CHORD_MAX);
   mt_ui_pattern_changed(view->p, "Paste Step");
}
static void ui_setBits(View *view, unsigned b, int step) {
   static const unsigned bit[UI_MASKS] = {1, 2, 4, 8, 0x40};
   MtPattern *q = ui_pat(view);
   for (int m = 0; m < UI_MASKS; ++m)
      if (b & bit[m]) atomic_fetch_or_explicit(&q->mask[m], 1ull << step, memory_order_relaxed);
      else atomic_fetch_and_explicit(&q->mask[m], ~(1ull << step), memory_order_relaxed);
}

/* The LED above a trig. The whole bar is the unit's LED colour (red trig, green
 * trigless). It also says what the unit cannot: its seven cells are the seven
 * data pages, and a page with a lock on this step burns amber. A step with locks
 * pulses, the unit's rapid flash slowed to stay comfortable to look at. */
static double ui_pulse(View *view) { return 0.72 + 0.28 * sin(2 * M_PI * 2.5 * seconds()); }
static int ui_pulseLevel(View *view) { return (int)lround(ui_pulse(view) * 8); }
static void ui_drawPad(View *view, const Ctl *c) {
   const int step = ui_stepOf(view, c->id);
   const unsigned bits = ui_bits(view, step), pages = ui_stepPages(view, step);
   const bool trig = (bits & 7) == 7;   /* the unit's ALL: red with all three trigs, green with some or none, yellow NOTE OFF */
   const int pitch = bits & 0x47 ? atomic_load_explicit(&ui_pat(view)->pitch[step], memory_order_relaxed) : UI_NO_PITCH;
   const bool held = ui_held(view) >> c->id & 1, latched = view->heldLatch >> c->id & 1;
   const bool playing = ui_playing(view) == step;
   Canvas *g = view->canvas;
   saveAlpha(g);
   if (step >= ui_length(view)) setAlpha(g, 0.3);   /* past the pattern's end: kept, not played */
   const double cx = midX(c->r), top = c->r.origin.y + 8, a = pages ? ui_pulseLevel(view) / 8.0 : 1;
   const unsigned base = bits & 8 ? NOTE_OFF : trig ? TRIG : bits || pages ? TRIGLESS : LINE;
   for (int i = 0; i < 7; ++i) {
      const Rect cell = rect(cx - 21 + i * 6, top, 5, 9);
      const bool locked = pages >> i & 1;
      fillRound(view->canvas, cell, 1.2, locked ? C(LOCK, a) : C(base, base == LINE ? 1 : a));
   }
   if (playing) fillRound(view->canvas, rect(cx - 21, top + 11, 41, 2), 1, C(VALUE, 1));

   const Rect pad = rect(cx - 21, c->r.origin.y + 28, 42, 42);
   setInk(g, held ? C(LOCK, 0.2) : C(PANEL, 1));
   fillOval(g, pad);
   setInk(g, held ? C(LOCK, 1) : playing ? C(VALUE, 1) : C(LINE, 1));
   setWidth(g, held || playing ? 2 : 1);
   circleOutline(g, inset(pad, 1, 1), latched);
   drawText(view->canvas, c->label, rect(pad.origin.x, pad.origin.y + (pitch == UI_NO_PITCH ? 12 : 7), pad.size.width, 18), 14, SEMI,
            held ? C(LOCK, 1) : ui_keysReach(view) ? C(LABEL, 1) : C(MUTED, 1), CENTER);
   if (pitch != UI_NO_PITCH) {   /* the step's note, under its key */
      char t[12];
      const int chord = mt_ui_chord(ui_pat(view), step, NULL);
      snprintf(t, sizeof t, chord ? "%s%d+%d" : "%s%d", kNotes[pitch % 12], pitch / 12 - 1, chord);   /* +2: a chord's two more notes */
      drawText(view->canvas, t, rect(pad.origin.x, pad.origin.y + 24, pad.size.width, 12), chord >= 100 ? 8 : 9, MEDIUM, C(MUTED, 1), CENTER);
   }
   const int note = ui_noteLevel(view, step);
   if (note) fillRound(view->canvas, rect(cx - 21, c->r.origin.y + 75, 42, 3), 1.5, C(NOTE, note / 16.0));
   restoreAlpha(g);
}

/* SCALE: LEN, the speed, and the four pages. A page button shows that page on the pads
 * (filled), is lit while the pattern reaches it, and while the playhead is on that page
 * is outlined white with a tick where it is. A page the pattern does not reach yet extends it. */
static void ui_drawScale(View *view, const Ctl *c) {
   char t[16];
   if (c->kind == C_PAGE) {
      const int play = ui_playing(view);
      const bool shown = c->id == view->page, used = c->id <= ui_lastPage(view), here = play >= 0 && play / UI_PAGE == c->id;
      if (shown) fillRound(view->canvas, c->r, 5, C(view->pageSel ? LOCK : VALUE, 1));
      else strokeRound(view->canvas, c->r, 5, 1, here ? C(VALUE, 0.9) : used ? C(MUTED, 0.8) : C(LINE, 1));
      drawText(view->canvas, c->label, rect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 15), 11, SEMI,
               shown ? C(DARK, 1) : used ? C(LABEL, 0.85) : C(MUTED, 0.5), CENTER);
      if (here)
         fillRound(view->canvas, rect(c->r.origin.x + 3 + (c->r.size.width - 10) * (play % UI_PAGE) / 15.0, maxY(c->r) - 5, 4, 2), 1,
                   shown ? C(DARK, 1) : C(VALUE, 1));
      return;
   }
   if (c->kind == C_LEN) snprintf(t, sizeof t, "LEN %d", ui_length(view));
   else {
      const int speed = atomic_load_explicit(&ui_pat(view)->speed, memory_order_relaxed);
      snprintf(t, sizeof t, "%s", kSpeed[speed > 3 && !mt_ui_expanded(view->p) ? 0 : speed]);
   }
   strokeRound(view->canvas, c->r, 5, 1, C(MUTED, 0.8));
   drawText(view->canvas, t, rect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 15), 11, SEMI, C(LABEL, 0.85), CENTER);
}
static int percent(double width) { return (int)lround(100 * width / MT_GUI_W); }
static bool ui_sizeIsDefault(View *view) { return percent(view->width) == percent(defaultWidth); }   /* to the percent: a host may round the size */
static void ui_drawMenuButton(View *view, const Ctl *c) {
   const bool hot = c - view->c == view->hover;
   fillRound(view->canvas, c->r, 5, C(VALUE, hot ? 0.20 : 0.07));
   strokeRound(view->canvas, c->r, 5, 1, hot ? C(VALUE, 0.9) : C(MUTED, 0.8));

   const double x = midX(c->r) - 4, y = midY(c->r) - 1.5;
   Ink ink = C(VALUE, hot ? 1 : 0.87);
   fillRound(view->canvas, rect(x - 8, y - 5.5, 16, 11), 2, ink);
   fillRound(view->canvas, rect(x - 1, y + 5, 2, 3), 0.5, ink);
   fillRound(view->canvas, rect(x - 4.5, y + 7.25, 9, 1.25), 0.625, ink);

   /* Centre a seven-point Option mark inside the display. */
   const double s = 7.0 / 8.0;

   Canvas *g = view->canvas;
   setInk(g, C(DARK,1));
   setWidth(g,1.25);
   startPath(g);
   moveTo(g,x-4*s,y-2.25*s);
   lineTo(g,x-1.75*s,y-2.25*s);
   lineTo(g,x+1.5*s,y+2.25*s);
   lineTo(g,x+4*s,y+2.25*s);
   moveTo(g,x+s,y-2.25*s);
   lineTo(g,x+4*s,y-2.25*s);
   strokePath(g);
   startPath(g);
   moveTo(g,x+10,y);
   lineTo(g,x+15.5,y);
   lineTo(g,x+12.75,y+4);
   setInk(g, hot ? ink : C(MUTED,1));
   fillPath(g);
}
/* REC is red while armed and flashes while it records, as the unit's LED; ERASE is there only then. */
