/* Mono Super editor for Win32 and X11. SPDX-License-Identifier: GPL-3.0-only */
static void ui_closeEditing(View *view) {
   ui_closePanel(view);
   ui_closeList(view);

   ui_closeField(view, 2);
   ui_endPin(view, false);
   view->heldMouse = view->heldKey = view->heldLatch = 0;
   view->tookSpace = false;
   view->pageSel = false;
   if (view->dragId >= 0) ui_endDrag(view);
   if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_LEN) mt_ui_change_end(view->p);
   view->dragCtl = -1;
   ui_endScroll(view);
   ui_endOwn(view);
   view->listPress = false;
   if (view->trackingId) { view->trackingId = 0; mt_ui_change_end(view->p); }
   if (view->rhythmDrag) { view->rhythmDrag = false; mt_ui_change_end(view->p); }
   ui_endLane(view);
   mt_ui_rec(view->p, false);
   view->erasing = 0;
   ui_sizeSettled(view);
   view->dirty = true;
}
/* A resize is many sizes: the host is told once it has paused, or when the editor closes. */
static void ui_resized(View *view) { view->resizedAt = seconds(); }
static void ui_sizeSettled(View *view) {
   if (view->resizedAt) mt_ui_resized(view->p);
   view->resizedAt = 0;
}
static void ui_endDrag(View *view) {
   if (view->dragGesture) mt_ui_end(view->dragTarget, view->dragId);
   if (view->dragRec) mt_ui_rec_hold(view->p, -1, 0);
   view->dragGesture = view->dragRec = false;
   view->dragCtl = view->dragId = -1;
   mt_ui_change_end(view->p);
}
static void ui_endScroll(View *view) {
   if (view->rhythmChanged) { view->rhythmChanged = false; mt_ui_change_end(view->p); }
   view->rhythmScroll = -1;
   if (view->scrollId >= 0 && !view->scrollIsLock && !view->scrollRec) mt_ui_end(view->scrollTarget, view->scrollId);
   if (view->scrollId >= 0 && view->scrollIsLock) mt_ui_change_end(view->p);
   if (view->scrollId >= 0 && view->scrollRec) mt_ui_rec_hold(view->p, -1, 0);
   view->scrollId = -1;
}
/* A twist belongs to the trigs held when it began, and to the recording. When they change, the rest of it
 * does nothing, so a trackpad's momentum cannot spill from a lock into the kit value,
 * or from the kit value into a lock. One begun before the recording stays the kit's. */
static void ui_checkHolds(View *view) {
   const unsigned h = ui_held(view);
   if (view->dragId >= 0 && (h != view->dragHeld || (view->dragRec && !ui_recording(view)))) ui_endDrag(view);
   if (view->scrollId >= 0 && view->scrollRec && !ui_recording(view)) { ui_endScroll(view); view->scrollDead = true; }
   if (view->pin >= 0 && h != view->dragHeld) ui_endPin(view, true);
   if (h != view->scrollHeld) { ui_endScroll(view); view->scrollDead = true; }
   if (view->list >= 0 && view->listSteps && !h) ui_closeList(view);   /* a list opened for held trigs goes with the last of them */
}
static void ui_startPin(View *view, int l, Point pt, bool loose) {
   ui_endScroll(view);
   ui_setHover(view, -1);
   view->pin = view->ui->pin = l;
   view->pinLoose = loose;
   view->pinPage = -1;
   view->pinAt = pt;
   view->dragHeld = ui_held(view);
   view->edited |= view->dragHeld;   /* a key let go now is no tap */
   view->ui->pin_steps = 0;
   view->ui->pin_pat = atomic_load_explicit(&view->ui->cur, memory_order_relaxed);
   for (int s = 0; s < UI_PAGE; ++s)
      if (view->dragHeld >> s & 1) view->ui->pin_steps |= 1ull << ui_stepOf(view, s);
   for (int k = 0; k < 2; ++k) {
      view->ui->pin_kit[k] = (int)lrint(ui_shown(view, P_LFO + 8 * l + k));
      for (int t = 0; t < UI_STEPS; ++t) view->ui->pin_lock[t][k] = atomic_load_explicit(&view->ui->pat[view->ui->pin_pat].lock[t][P_LFO + 8 * l + k], memory_order_relaxed);
   }
   if (!loose) mt_ui_change_begin(view->p);   /* ended by letGoPin; a loose one may hang for long, and the host's undo must not */

   view->dirty = true;
}
/* Points it at a destination, heard at once: page -1 is none, so as it was. */
static void ui_pinTo(View *view, int page, int dest) {
   if (page == view->pinPage && (page < 0 || dest == view->pinDest)) return;
   view->pinPage = page;
   view->pinDest = dest;
   for (int k = 0; k < 2; ++k) {
      const int ident = P_LFO + 8 * view->pin + k, v = k ? dest : page;
      if (!view->ui->pin_steps) mt_ui_try(view->p, ident, page < 0 ? view->ui->pin_kit[k] : v);
      for (int t = 0; t < UI_STEPS; ++t)
         if (view->ui->pin_steps >> t & 1) atomic_store_explicit(&view->ui->pat[view->ui->pin_pat].lock[t][ident], (int8_t)(page < 0 ? view->ui->pin_lock[t][k] : v), memory_order_relaxed);
   }
}
static void ui_movePin(View *view, Point pt) {
   const int i = ui_hit(view, pt);
   const Ctl *c = i >= 0 ? &view->c[i] : NULL;
   const int ident = c && c->kind == C_KNOB ? ui_paramOf(view, c) : -1;
   view->pinAt = pt;
   view->pinOver = i;
   if (c && c->kind == C_TAB) view->tab = c->id;   /* so it can be dropped on another LFO's knobs */
   if (ident >= 0 && !mt_ui_unused(view->p, ident)) ui_pinTo(view, ident / 8 + 1, ident % 8);   /* PAGE's list is in the knobs' order */
   else if (contains(pt, pitchRect())) ui_pinTo(view, 0, view->ui->pin_kit[0] ? (int)view->info[P_LFO + 1].default_value : view->ui->pin_kit[1]);   /* DEST is the range */
   else ui_pinTo(view, -1, 0);

   view->dirty = true;
   ui_tick(view);
}
/* keep: it was dropped, so what it points at stays, as one undo step. */
static void ui_endPin(View *view, bool keep) {
   if (view->pin < 0) return;
   if (!keep) ui_pinTo(view, -1, 0);
   view->ui->pin = -1;   /* the host saves the state in its undo step */
   bool moved = !view->ui->pin_steps && (view->pinPage != view->ui->pin_kit[0] || view->pinDest != view->ui->pin_kit[1]);
   for (int t = 0; t < UI_STEPS; ++t)
      if (view->ui->pin_steps >> t & 1) moved |= view->pinPage != view->ui->pin_lock[t][0] || view->pinDest != view->ui->pin_lock[t][1];
   if (view->pinPage >= 0 && moved) {
      /* Leave imported positions alone during a pin preview or cancel.
       * Commit only the changed fields when the pin is dropped. */
      for (int t = 0; t < UI_STEPS; ++t) if (view->ui->pin_steps >> t & 1)
         for (int k = 0; k < 2; ++k) {
            const int v = k ? view->pinDest : view->pinPage;
            if (v != view->ui->pin_lock[t][k])
               mt_ui_set_lock(view->p, &view->ui->pat[view->ui->pin_pat], t, P_LFO + 8*view->pin + k, v);
         }
      char name[64];
      snprintf(name, sizeof name, "%sLFO%d to %s", view->ui->pin_steps ? "Lock " : "", view->pin + 1, view->pinPage ? view->info[8 * (view->pinPage - 1) + view->pinDest].name : "PTCH");
      if (!view->ui->pin_steps) mt_ui_tried(view->p);
      mt_ui_pattern_changed(view->p, name);
   }
   ui_letGoPin(view);
}
static void ui_letGoPin(View *view) {
   mt_ui_change_end(view->p);
   view->tab = view->pin;   /* whose DPTH is what to turn next */
   view->pin = view->ui->pin = view->dragCtl = -1;
   view->pinLoose = false;

   view->dirty = true;
}
/* A state loaded meanwhile stays as it is: what a pin would put back is the old one's. */
static void ui_loaded(View *view) {
   ++view->recall;

   ui_closePanel(view);   /* drop any pending name or drag before the editor rebuild */
   ui_closeList(view);
   if (view->rhythmChanged || view->rhythmDrag) mt_ui_change_cancel(view->p);
   view->rhythmChanged = view->rhythmDrag = false;
   view->rhythmScroll = view->arpHover = -1;
   if (!mt_ui_expanded(view->p)) view->arpPage = 0;
   if (view->fieldInitial || (view->field && view->c[view->fieldCtl].kind == C_FADER)) ui_closeField(view, 0);
   if (view->pin >= 0) ui_letGoPin(view);
}
/* A right-click on a pin takes it without a button held. The next one puts it back, anywhere, or takes another pin instead. */
static void ui_rightPin(View *view, Point pt) {
   const int was = view->pin, i = ui_hit(view, pt);
   view->pinAt = pt;   /* for the pointer */
   ui_endPin(view, false);
   if (i >= 0 && view->c[i].kind == C_TAB && view->c[i].id != was && contains(pt, pinRect(view->c[i].id))) {
      ui_closeField(view, 2);
      view->tab = view->c[i].id;
      ui_startPin(view, view->tab, pt, true);
   }
   ui_tick(view);
}
/* A press while it is loose: on a knob it drops it there, elsewhere it does nothing. */
static void ui_pressPin(View *view, UiEvent e, Point pt) {
   if (e.modifierFlags & KEY_CTRL) { ui_rightPin(view, pt); return; }
   ui_movePin(view, pt);
   if (view->pin < 0 || view->pinPage < 0) return;
   ui_endPin(view, true);
   view->pinPressed = true;
   ui_hoverAt(view, e);
   ui_tick(view);
}
/* What a pin cannot go to is gray; a cable goes from its tab to the mouse. */
static void ui_drawPin(View *view, Canvas *g) {
   setInk(view->canvas, C(BG, 0.7));
   paintRect(view->canvas, rect(1216, 0, MT_GUI_W - 1216, MT_GUI_H));
   paintRect(view->canvas, rect(0, 268, 1216, MT_GUI_H - 268));
   if (view->pinPage > 0) strokeRound(view->canvas, inset(view->c[view->pinOver].r, 2, 1), 6, 1.5, C(PLUME, 1));
   const Rect from = pinRect(view->pin);
   setInk(g, C(PLUME, 0.7));
   setWidth(g, 1.5);
   startPath(g);
   moveTo(g, from.origin.x + 5, from.origin.y + 5);
   lineTo(g, view->pinAt.x, view->pinAt.y);
   strokePath(g);
   const Rect ptch = pitchRect();   /* over the cable */
   fillRound(view->canvas, ptch, 5, C(view->pinPage == 0 ? PLUME : PANEL, 1));
   strokeRound(view->canvas, ptch, 5, 1, C(PLUME, 1));
   drawText(view->canvas, "PTCH", rect(ptch.origin.x, ptch.origin.y + 3, ptch.size.width, 15), 11, SEMI, C(view->pinPage == 0 ? DARK : LABEL, 1), CENTER);
   if (view->pinPage) fillRound(view->canvas, rect(view->pinAt.x - 4, view->pinAt.y - 4, 8, 8), 4, C(PLUME, 1));   /* not over a lit PTCH */
}

/* ---- editing --------------------------------------------------------------------- */

static bool ui_reaches(View *view, const Ctl *c) {
   if (c->kind == C_TITLE || c->kind == C_METER || !ui_visible(view, c)) return false;
   /* an open window takes the mouse, but for the buttons that open another and the six tracks' band, which it does not cover */
   if (view->setup >= 0 && c->section < S_VEL && c->kind != C_SETUP && c->kind != C_PATTERN && c->kind != C_WIN && c->r.origin.y < kBandY) return false;
   if ((c->kind == C_OBOX || c->kind == C_OKNOB) && ui_ownOff(view, c->id)) return false;
   return !((c->kind >= C_COPY && c->kind <= C_PASTE) || (c->kind >= C_PCOPY && c->kind <= C_PLOCKS)) || ui_copyButtonShown(view, c);
}
static int ui_hit(View *view, Point pt) {
   for (int i = 0; i < view->n; ++i) {
      if (!ui_reaches(view, &view->c[i])) continue;
      if (view->c[i].kind == C_TAB && contains(pt, routeRect(view->c[i].id))) return i;
      if (view->c[i].kind == C_PAD) {
         const Point o = point(midX(view->c[i].r), view->c[i].r.origin.y + 49);
         if (pt.x >= view->c[i].r.origin.x && pt.x < maxX(view->c[i].r) && pt.y >= view->c[i].r.origin.y && hypot(pt.x - o.x, fmax(0, pt.y - o.y)) <= 24) return i;
      } else if (contains(pt, ui_boxOf(&view->c[i]))) return i;
   }
   return -1;
}
/* An edit of the pattern, named for the host's undo list: "Lock FILT BASE". */
static void ui_changed(View *view, const char *what, int ident) {
   char t[64];
   snprintf(t, sizeof t, "%s %s", what, view->info[ident].name);
   mt_ui_pattern_changed(view->p, t);
}
/* The held trigs as steps of the pattern. */
static uint64_t ui_heldSteps(View *view) {
   uint64_t m = 0;
   for (int t = 0; t < UI_PAGE; ++t)
      if (ui_held(view) >> t & 1) m |= 1ull << ui_stepOf(view, t);
   return m;
}
/* x: the lock, or -1 to unlock. */
static void ui_lock(View *view, int ident, uint64_t steps, int x) {
   MtPattern *q = ui_pat(view);
   bool changed = false;
   for (int t = 0; t < UI_STEPS; ++t)
      if (steps >> t & 1) changed |= mt_ui_set_lock(view->p, q, t, ident, x) != x;
   if (changed) ui_changed(view, x < 0 ? "Unlock" : "Lock", ident);
}
static void ui_writeLock(View *view, int ident, double v) {
   view->edited |= ui_held(view);
   ui_lock(view, ident, ui_heldSteps(view), (int)lrint(ui_clampTo(view, ident, v)));
}
static void ui_clearLock(View *view, int ident) {
   view->edited |= ui_held(view);
   ui_lock(view, ident, ui_heldSteps(view), -1);
}
/* Whether a knob moved now records: the kit's lockable ones do. */
static bool ui_turns(View *view, int ident) { return ident < UI_LOCKS && !ui_held(view) && ui_recording(view); }
/* Taken by a press or a scroll, it locks the steps to come, turned or not, until let go. */
static double ui_take(View *view, int ident) {
   const double v = mt_ui_snap(view->p, ident, ui_sounding(view, ident));
   view->recValue = (int)lrint(v);
   mt_ui_rec_hold(view->p, ident, v);
   return v;
}
static void ui_turn(View *view, int ident, double v) {
   const int x = (int)lrint(ui_clampTo(view, ident, v));
   if (x == view->recValue) return;
   view->recValue = x;
   mt_ui_rec_hold(view->p, ident, x);
   mt_ui_rec_turn(view->p, ident, x);
}
/* A tap places a trig on ALL, the unit's TRIG SELECT default: the three trigs with the last pitch played or edited (0x47), or takes a
 * step's trigs away (0x4f). With Shift it is a NOTE OFF, the unit's FUNCTION + TRIG. */
static void ui_toggleTrig(View *view, int pad) {
   const int t = ui_stepOf(view, pad);
   const unsigned b = ui_bits(view, t);
   const bool shift = (view->downShift >> pad & 1) != 0, all = !shift && (b & 7) != 7, off = shift && !(b & 8);
   ui_setBits(view, all ? 0x47 : off ? 8 : 0, t);
   if (all) atomic_store_explicit(&ui_pat(view)->pitch[t], ui_trigPitch(view), memory_order_relaxed);
   mt_ui_pattern_changed(view->p, off ? "Note Off" : all ? "Trig" : "Clear Trig");
}
static void ui_padDown(View *view, int step, bool shift) {
   view->downAt[step] = seconds();
   view->edited &= ~(1u << step);
   view->downShift = shift ? view->downShift | 1u << step : view->downShift & ~(1u << step);
}
/* A tap toggles the trig; a longer press, or one that edited a lock, leaves it alone. */
static void ui_padUp(View *view, int step) {
   if (!(view->edited >> step & 1) && seconds() - view->downAt[step] < kTapSeconds) ui_toggleTrig(view, step);
}
/* A host's note while steps are held: theirs, with the three trigs, as a key played while holding a [TRIG] on the unit. Played
 * while another key is down, it is a chord's next note instead, on a step with a pitch: up to five, each once. */
static void ui_noteSteps(View *view, uint64_t steps, int key, bool chord) {
   MtPattern *q = ui_pat(view);
   bool added = false;
   for (int t = 0; t < UI_STEPS; ++t) {
      if (!(steps >> t & 1)) continue;
      const int base = atomic_load_explicit(&q->pitch[t], memory_order_relaxed);
      if (chord && base != UI_NO_PITCH) {
         if (base == key) continue;
         for (int c = 0; c < UI_CHORD; ++c) {
            const int x = atomic_load_explicit(&q->chord[t][c], memory_order_relaxed);
            if (x == key) break;
            if (x == UI_NO_PITCH) { atomic_store_explicit(&q->chord[t][c], (uint8_t)key, memory_order_relaxed); added = true; break; }
         }
         continue;
      }
      ui_setBits(view, 0x47, t);
      atomic_store_explicit(&q->pitch[t], (uint8_t)key, memory_order_relaxed);
      mt_ui_set_chord(q, t, NULL, 0);
      added = true;
   }
   view->edited |= ui_held(view);   /* letting go is no tap */
   if (added) mt_ui_pattern_changed(view->p, chord ? "Chord Note" : "Note");
}
/* The arrows while steps are held move their notes, as the unit's while a [TRIG] is held: Up and Down a semitone, Left and Right
 * an octave. Pitchless steps start together. The last edited step in pattern order sets the next trig's pitch. */
static bool ui_moveNotes(View *view, int by) {
   const uint64_t steps = ui_heldSteps(view);
   if (!steps) return false;
   MtPattern *q = ui_pat(view);
   const uint8_t start = ui_trigPitch(view);
   uint8_t last = start;
   for (int t = 0; t < UI_STEPS; ++t) {
      if (!(steps >> t & 1)) continue;
      int p = atomic_load_explicit(&q->pitch[t], memory_order_relaxed);
      if (p == UI_NO_PITCH) p = start;
      last = (uint8_t)(p + by < 0 ? 0 : p + by > 127 ? 127 : p + by);
      atomic_store_explicit(&q->pitch[t], last, memory_order_relaxed);
   }
   atomic_store_explicit(&view->ui->trig_pitch, last, memory_order_relaxed);
   view->edited |= ui_held(view);
   mt_ui_pattern_changed(view->p, "Note");
   return true;
}
/* ERASE, until its button and its key are both up, or REC is off (see tick:). */
static void ui_erase(View *view, bool on, int who) {
   view->erasing = on ? view->erasing | who : view->erasing & ~who;
   atomic_store_explicit(&view->ui->erase, view->erasing && ui_armed(view), memory_order_relaxed);
}
/* A press on REC or its key turns it on or off. Held down longer than a tap, it is on until it is let go. */
static void ui_rec(View *view, bool down, int who) {
   if (down) {
      mt_ui_rec(view->p, !ui_armed(view));
      view->recBy = who;
      view->recAt = seconds();
   } else if (view->recBy == who) {
      view->recBy = 0;
      if (seconds() - view->recAt >= kTapSeconds) mt_ui_rec(view->p, false);
   }
}
static void ui_letKeysGo(View *view) {
   view->heldKey = 0;
   view->tookSpace = false;
   ui_erase(view, false, 2);
   ui_rec(view, false, 2);
}
/* Nothing to clear is no edit, but the held trigs' keys were no taps. */
static void ui_clearLocks(View *view) {
   const unsigned h = ui_held(view);
   view->edited |= h;
   if (!ui_canClear(view)) return;
   MtPattern *q = ui_pat(view);
   for (int t = 0; t < UI_PAGE; ++t)
      if (h >> t & 1)
         for (int id = 0; id < UI_LOCKS; ++id) mt_ui_set_lock(view->p, q, ui_stepOf(view, t), id, -1);
   mt_ui_pattern_changed(view->p, "Clear Locks");
}
static void ui_setKeys(View *view, bool on) {
#ifdef MT_DIAGNOSTICS
   if (view->diag && on != view->keys) ++view->diag->ui.captures;
#endif
   view->keys = on;
   atomic_store_explicit(&view->ui->learn_input, !on && view->visible, memory_order_relaxed);

   if (!on) ui_letKeysGo(view);
   view->dirty = true;
}
static void ui_rightMouseDown(View *view, UiEvent e) {

   if (view->rhythmScroll >= 0) ui_endScroll(view);
   if (view->list >= 0) { ui_closeList(view); return; }
   const Point pt = e.pos;
   const int i = ui_hit(view, pt);
   if (view->pinLoose || (i >= 0 && view->c[i].kind == C_TAB && view->dragCtl < 0)) ui_rightPin(view, pt);
   else if (i >= 0 && view->c[i].kind == C_PAD) view->heldLatch ^= 1u << view->c[i].id;
   else if (i >= 0 && view->c[i].kind == C_PAGE && view->dragCtl < 0) ui_selectPage(view, view->c[i].id);
   else if (i >= 0 && view->c[i].kind == C_GRID) ui_moveCursor(view, ui_cellAt(view, pt));
   else if (i >= 0 && view->c[i].kind == C_LANE && view->dragCtl < 0) { ui_pressLane(view, &view->c[i], pt, true); ui_tick(view); }
   else if (i >= 0 && view->c[i].kind == C_MENU && view->dragCtl < 0) ui_openMenu(view, &view->c[i]);
   else if (i >= 0 && view->c[i].kind == C_STRIP && view->dragCtl < 0) ui_openTrackMenu(view, &view->c[i], pt);
}
static void ui_rightMouseDragged(View *view, UiEvent e) {   /* not a mouseMoved: the button may still be down */
   if (view->pinLoose) ui_movePin(view, e.pos);
   else if (view->laneDrag >= 0) ui_paintLane(view, e.pos);
}
static void ui_rightMouseUp(View *view, UiEvent e) { (void)e; ui_endLane(view); }
static void ui_mouseDown(View *view, UiEvent e) {
   const Point pt = e.pos;
   if (view->rhythmScroll >= 0) ui_endScroll(view);
   if (view->list >= 0) {   /* a click on a line picks it, anywhere else closes the list */
      const int k = ui_listRowAt(view, pt);
      if (k >= 0) ui_pick(view, k, ui_resetTrackAt(view, pt, k)); else ui_closeList(view);
      return;
   }
   if (e.clickCount > 1 && view->pinPressed) return;
   view->pinPressed = false;
   if (view->pinLoose) { ui_pressPin(view, e, pt); return; }
   ui_closeField(view, 2);   /* a click elsewhere takes what was typed */
   int i = ui_hit(view, pt);
   if (i < 0) i = ui_valueHit(view, pt);   /* a knob's value line: a double-click types it, nothing turns it */
   if (view->setup >= 0 && i < 0 && !contains(pt, ui_setupRect(view->setup))) { ui_showSetup(view, -1); return; }   /* a click outside closes it */
   if (i < 0) return;
   const Ctl *c = &view->c[i];
   switch (c->kind) {
   case C_PAD:
      if (e.modifierFlags & KEY_CTRL) { view->heldLatch ^= 1u << c->id; return; }   /* ctrl-click is right-click */
      view->heldMouse |= 1u << c->id;
      ui_padDown(view, c->id, (e.modifierFlags & KEY_SHIFT) != 0);
      view->dragCtl = i;
      break;
   case C_TAB:
      if (e.modifierFlags & KEY_CTRL && contains(pt, pinRect(c->id))) { ui_rightPin(view, pt); return; }
      view->tab = c->id;
      view->dragCtl = i;
      if (contains(pt, pinRect(c->id))) ui_startPin(view, c->id, pt, false);
      break;
   case C_PAGE:
      if (e.modifierFlags & KEY_CTRL) { ui_selectPage(view, c->id); return; }
      /* past the end, or a double-click: the pattern ends with this page, as the unit's SCALE sets whole pages */
      if (c->id > ui_lastPage(view) || e.clickCount == 2) mt_ui_set_length(view->p, UI_PAGE * (c->id + 1));
      ui_showPage(view, c->id);
      view->dragCtl = i;
      break;
   case C_SETUP: ui_showSetup(view, view->setup == c->id ? -1 : c->id); break;
   case C_LANES: view->laneSet = c->id; break;
   case C_STRIP:   /* the host brings that track's editor in place of this one; a window of the track's own opens in it again */
      if (c->id == view->track) break;
      mt_ui_show_track(view->p, c->id, view->setup == W_JOY || view->setup == W_ARP ? view->setup : -1);
      break;
   case C_ARP:
      if (c->id == view->track) { ui_showSetup(view, view->setup == W_ARP ? -1 : W_ARP); break; }
      mt_ui_show_track(view->p, c->id, W_ARP);
      break;
   case C_WIN: ui_showSetup(view, view->setup == c->id ? -1 : c->id); break;
   case C_RHYTHM: {
      ui_endOwnScroll(view);
      const int step = ui_rhythmHit(view, pt, c);
      if (step < 0) {
         view->arpPage = (int)floor((pt.x - c->r.origin.x) / (4 * kStepW)) & 3;
         view->arpHover = -1;
         break;
      }
      view->rhythmPattern = mt_ui_arp_pattern(view->p);
      const double y = pt.y - c->r.origin.y - kLaneH2;
      if (y >= 26) {
         if (e.clickCount == 2) ui_openOffset(view, i, step);
         break;
      }
      if (y >= 4) {   /* TRIG key: a rest comes back at zero */
         mt_ui_arp_step_set(view->p, view->rhythmPattern, step, mt_ui_arp_step(view->p, view->rhythmPattern, step) < 0 ? 64 : -1);
         break;
      }
      if (e.clickCount == 2) { mt_ui_arp_step_set(view->p, view->rhythmPattern, step, 64); break; }
      view->rhythmDrag = true;
      view->rhythmLast = step;
      mt_ui_change_begin(view->p);   /* one undo step, ended by mouseUp */
      ui_drawOffset(view, pt, c);
      break;
   }
   case C_KIT: ui_openKit(view, c); return;   /* the editor may be gone */
   case C_OSW: mt_ui_own_set(view->p, c->id, !mt_ui_own(view->p, c->id)); break;
   case C_OBOX: case C_OKNOB:
      ui_endOwnScroll(view);
      if (ownField(c)) {
         const bool onValue = contains(pt, ui_valueArea(view, c));
         if (e.clickCount == 2) {
            if (onValue) ui_openField(view, i);
            else mt_ui_own_set(view->p, c->id, mt_ui_own_def(view->p, c->id));
            return;
         }
         if (c->kind == C_OKNOB && onValue) return;   /* the readout never starts a drag */
      } else if (mt_ui_own_hi(view->p, c->id) > 1) {
         ui_openOwnList(view, i); view->listPress = true; view->listAt = pt; break;
      }
      view->ownDrag = i;
      view->ownMoved = false;
      view->ownValue = mt_ui_own(view->p, c->id);
      view->ownLast = pt;
      break;
   case C_TRACK: if (c->id != view->track) mt_ui_show_track(view->p, c->id, -1); break;   /* the host brings that track's editor in place of this one */
   case C_MACHINE: ui_openMachines(view, i); view->listPress = true; view->listAt = pt; break;   /* held and let go on a line, it picks it */
   case C_PATTERN: ui_showSetup(view, view->setup == 2 ? -1 : 2); break;
   case C_CLOSE: ui_showSetup(view, -1); break;
   case C_PCHANGE: mt_ui_grid_set(view->p, P_PAT_NOW, c->id); break;
   case C_GKIT: ui_openKitLink(view, c); return;
   case C_LANE: ui_pressLane(view, c, pt, false); break;   /* the one trig, as the unit's TRIG SELECT on AMP, FILTER or LFO, or the step in the track's slide or swing track; ctrl-click too (the user's choice) */
   case C_GRID: {   /* a click picks one; ctrl-click, as right-click, only puts CPY and PST there */
      const int k = ui_cellAt(view, pt);
      if (k < 0) break;
      if (e.modifierFlags & KEY_CTRL) ui_moveCursor(view, k);
      else ui_pickPattern(view, k);
      break;
   }
   case C_GCOPY: case C_GPASTE: case C_GCLEAR:
      if (ui_copyButtonEnabled(view, c)) {
         if (c->kind == C_GCOPY) mt_ui_copy_pattern(view->p, view->cursor);
         else if (c->kind == C_GPASTE) mt_ui_paste_pattern(view->p, view->cursor);
         else mt_ui_clear_pattern(view->p, view->cursor);
         view->hasAt = 0;
         view->flashCtl = i;
         view->flashAt = seconds();
      }
      break;
   case C_SPEED: {
      MtPattern *q = ui_pat(view);
      atomic_store_explicit(&q->speed, (int8_t)((atomic_load_explicit(&q->speed, memory_order_relaxed) + 1) % (mt_ui_expanded(view->p) ? 6 : 4)), memory_order_relaxed);
      mt_ui_pattern_changed(view->p, "Speed");
      break;
   }
   case C_LEN:
      if (e.clickCount == 2) { mt_ui_set_length(view->p, 16); break; }
      view->lenValue = ui_length(view);
      view->dragCtl = i;
      view->dragLast = pt;
      mt_ui_change_begin(view->p);
      break;
   case C_KEYS: ui_setKeys(view, !view->keys); break;
   case C_KEEP: if (ui_keepable(view)) mt_ui_keep_keys(view->p, view->keys); break;
   case C_REC: ui_rec(view, true, 1); break;
   case C_ERASE: ui_erase(view, true, 1); break;   /* until mouseUp */
   case C_MENU: ui_openMenu(view, c); return;   /* the editor may be gone */
   case C_SWITCH:
      if ((c->id == P_HPKEY || c->id == P_LPKEY) && mt_ui_expanded(view->p) && ui_switchOn(view, c)) {
         view->trackingId = c->id;
         view->trackingStart = mt_ui_tracking(view->p, c->id);
         view->trackingY = pt.y;
         view->trackingMoved = false;
         mt_ui_change_begin(view->p);
      } else mt_ui_set(view->p, c->id, ui_base(view, c->id) >= 0.5 ? 0 : 1);
      break;
   case C_COPY: case C_PASTE:
      view->edited |= 1u << c->id;        /* so releasing the key does not count as a tap */
      if (ui_copyButtonEnabled(view, c)) {
         if (c->kind == C_COPY) ui_copyStep(view, ui_stepOf(view, c->id)); else ui_pasteStep(view, ui_stepOf(view, c->id));
         view->flashCtl = i;
         view->flashAt = seconds();
      }
      break;
   case C_PCOPY: case C_PPASTE: case C_PLOCKS:
      view->edited |= ui_held(view);
      if (ui_copyButtonEnabled(view, c)) {
         if (c->kind == C_PCOPY) mt_ui_copy_page(view->p, view->page); else mt_ui_paste_page(view->p, view->page, c->kind == C_PLOCKS);
         view->flashCtl = i;
         view->flashAt = seconds();
      }
      break;
   case C_CLEAR: ui_clearLocks(view); break;
   case C_KNOB: case C_SLIDER: case C_FADER: {
      const int ident = ui_paramOf(view, c);
      const clap_plugin_t *target = ui_targetOf(view, c);
      if (mt_ui_unused(target, ident)) return;
      ui_endScroll(view);
      if (ident == P_BEND && mt_ui_expanded(view->p) && pt.x < c->r.origin.x + 44 && pt.y < c->r.origin.y + 16) {
         ui_openBend(view, pt);
         return;
      }
      const bool lockEdit = ui_held(view) && ident < UI_LOCKS, rec = ui_turns(view, ident);
      if (e.clickCount == 2 && contains(pt, ui_valueArea(view, c))) { if (ui_listed(ident)) { ui_openList(view, i); view->listPress = true; view->listAt = pt; } else ui_openField(view, i); return; }   /* the editor may be gone; a list's press, held and let go on a line, picks it */
      if (!contains(pt, ui_boxOf(c))) return;
      if (c->kind == C_FADER && contains(pt, ui_valueArea(view, c))) return;   /* the number is for typing */
      if (e.clickCount == 2 && !lockEdit) {
         const double reset = mt_ui_snap(target, ident, view->info[ident].default_value);
         if (rec) mt_ui_rec_turn(view->p, ident, reset);
         else mt_ui_set(target, ident, reset);
         return;
      }
      view->dragValue = c->kind == C_FADER ? ui_levelOf(view, c) : rec ? ui_take(view, ident) : ui_shown(view, ident);
      view->dragTarget = target;
      view->dragCtl = i;
      view->dragId = ident;
      view->dragHeld = ui_held(view);
      view->dragLast = pt;
      view->dragMoved = false;
      view->dragGesture = !lockEdit && !rec;
      view->dragRec = rec;
      if (lockEdit) mt_ui_change_begin(view->p);   /* ended by mouseUp or endDrag */
      else if (!rec) mt_ui_begin(target, ident);
      break;
   }
   }
   ui_hoverAt(view, e);   /* a tab or a window may have put another control here */
   ui_tick(view);
}
/* Continuous dials sweep their actual range, including the short PAGE and DEST
 * ranges. For ON/OFF dials the direction alone picks the stop. */
static double controlDelta(const Ctl *c, UiEvent e, double distance, double range, double span) {
   if (c->kind == C_OBOX) range = fmax(range, 20);
   return distance * range / span * (e.modifierFlags & KEY_SHIFT ? 0.1 : 1);
}
static void ui_mouseDragged(View *view, UiEvent e) {
   ui_checkHolds(view);
   const Point pt = e.pos;
   if (view->listPress) {   /* the press that opened a list, dragged over it: the line under the pointer, as in a menu */
      if (view->list >= 0) ui_hoverList(view, pt);
      return;
   }
   if (view->trackingId) {
      const int delta = (int)lrint(view->trackingY - pt.y);
      if (abs(delta) >= 2 || view->trackingMoved) {
         view->trackingMoved = true;
         mt_ui_tracking_set(view->p, view->trackingId, view->trackingStart + delta);
         ui_tick(view);
      }
      return;
   }
   if (view->rhythmDrag) {
      for (int i = 0; i < view->n; ++i) if (view->c[i].kind == C_RHYTHM) ui_drawOffset(view, pt, &view->c[i]);
      ui_tick(view);
      return;
   }
   if (view->laneDrag >= 0) { ui_paintLane(view, pt); return; }
   if (view->pin >= 0) { ui_movePin(view, pt); return; }
   if (view->ownDrag >= 0) {
      const Ctl *c = &view->c[view->ownDrag];
      const int k = c->id, hi = mt_ui_own_hi(view->p, k);
      const double delta = controlDelta(c, e, view->ownLast.y - pt.y, hi, kDragSpan);
      view->ownLast = pt;
      if (delta == 0) return;
      if (!view->ownMoved) { view->ownMoved = true; mt_ui_own_begin(view->p, k); }
      view->ownValue = fmin(fmax(view->ownValue + delta, 0), hi);
      if ((int)lround(view->ownValue) != mt_ui_own(view->p, k)) mt_ui_own_set(view->p, k, (int)lround(view->ownValue));
      ui_tick(view);
      return;
   }
   if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_TAB) {   /* a press on a tab selects whichever tab it slides onto */
      const int i = ui_hit(view, pt);
      if (i >= 0 && view->c[i].kind == C_TAB && view->c[i].id != view->tab) { view->tab = view->c[i].id; ui_tick(view); }
      return;
   }
   if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_PAGE) {   /* the same for pages, but only those the pattern has */
      const int i = ui_hit(view, pt);
      if (i >= 0 && view->c[i].kind == C_PAGE && view->c[i].id != view->page && view->c[i].id <= ui_lastPage(view)) { ui_showPage(view, view->c[i].id); ui_tick(view); }
      return;
   }
   if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_LEN) {   /* 62 steps over 200 points, as a knob's range */
      ui_moveLength(view, (view->dragLast.y - pt.y) * 62 / 200 * (e.modifierFlags & KEY_SHIFT ? 0.1 : 1));
      view->dragLast = pt;
      return;
   }
   if (view->dragId < 0) return;
   const clap_param_info_t *info = &view->info[view->dragId];
   const double range = info->max_value - info->min_value;
   const Ctl *c = &view->c[view->dragCtl];
   const double span = c->kind == C_KNOB ? kDragSpan : c->kind == C_FADER ? faderRail(c).size.width : c->r.size.width;
   const double delta = controlDelta(c, e, c->kind == C_KNOB ? view->dragLast.y - pt.y : pt.x - view->dragLast.x, range, span);
   if (delta == 0) return;
   const bool binary = mt_ui_onoff(view->dragTarget, view->dragId);
   if (binary && fabs(view->dragLast.y - pt.y) < 4) return;   /* a little play on reversal */
   view->dragLast = pt;
   view->dragMoved = true;
   if (binary) {
      const double next = delta > 0 ? info->max_value : info->min_value;
      if (view->dragValue == next && (view->dragGesture || view->dragRec)) return;
      view->dragValue = next;
   } else view->dragValue = fmin(fmax(view->dragValue + delta, info->min_value), info->max_value);   /* the float keeps slow drags moving through steps */
   if (view->dragGesture) mt_ui_set(view->dragTarget, view->dragId, view->dragValue);
   else if (view->dragRec) ui_turn(view, view->dragId, view->dragValue);
   else ui_writeLock(view, view->dragId, view->dragValue);
   ui_tick(view);
}
static void ui_mouseUp(View *view, UiEvent e) {
   if (view->listPress) {   /* let go on a line: it is picked; on the button that opened the list: the list stays, for a click; elsewhere: nothing */
      const Point at = e.pos;
      const bool still = hypot(at.x - view->listAt.x, at.y - view->listAt.y) < 3;   /* a click: the list stays, whatever lies under the pointer */
      const int k = view->list >= 0 && !still ? ui_listRowAt(view, at) : -1;
      view->listPress = false;
      if (k >= 0) { ui_pick(view, k, ui_resetTrackAt(view, at, k)); return; }   /* the editor may be made anew */
      if (view->list >= 0 && !still && !contains(at, view->listFrom)) ui_closeList(view);
      else if (view->list >= 0) { view->listRow = view->listNow; view->listResetTrack = false; view->dirty = true; }
      ui_tick(view);
      return;
   }
   if (view->trackingId) {
      const int id = view->trackingId;
      view->trackingId = 0;
      mt_ui_change_end(view->p);
      if (!view->trackingMoved) mt_ui_set(view->p, id, 0);
      ui_tick(view);
      return;
   }
   view->rhythmDrag = false;   /* its undo step ends below, and a lane's */
   view->laneDrag = -1;
   ui_checkHolds(view);
   ui_erase(view, false, 1);
   ui_rec(view, false, 1);
   if (view->pinLoose) return;   /* its press was not on a knob */
   if (view->pin >= 0) {
      ui_movePin(view, e.pos);
      ui_endPin(view, true);
   }
   if (view->ownDrag >= 0) {   /* an own parameter's box of two let go where it was pressed: the other */
      const int i = view->ownDrag, k = view->c[i].id, hi = mt_ui_own_hi(view->p, k);
      const bool moved = view->ownMoved;
      ui_endOwn(view);
      if (!moved && view->c[i].kind == C_OBOX && hi == 1) mt_ui_own_set(view->p, k, !mt_ui_own(view->p, k));
   }
   if (view->dragCtl >= 0 && view->c[view->dragCtl].kind == C_PAD) {
      const int step = view->c[view->dragCtl].id;
      view->heldMouse &= ~(1u << step);
      ui_padUp(view, step);
   } else if (view->dragId >= 0) {
      if (view->dragGesture) mt_ui_end(view->dragTarget, view->dragId);
      else if (view->dragRec) mt_ui_rec_hold(view->p, -1, 0);
      else if (!view->dragMoved) {   /* click a knob while holding a trig: the unit's lock / unlock */
         const double base = ui_clampTo(view, view->dragId, ui_base(view, view->dragId));
         const int x = ui_heldLock(view, view->dragId) >= 0 ? -1 : (int)lrint(mt_ui_snap(view->p, view->dragId, base));
         view->edited |= ui_held(view);
         ui_lock(view, view->dragId, ui_heldSteps(view), x);
      }
   }
   view->dragCtl = view->dragId = -1;
   view->dragGesture = view->dragRec = false;
   mt_ui_change_end(view->p);
   ui_hoverAt(view, e);
   ui_tick(view);
}
/* LEN moves by whole steps; the fraction stays for the next move. */
static void ui_moveLength(View *view, double delta) {
   if (lround(view->lenValue) != ui_length(view)) view->lenValue = ui_length(view);   /* changed elsewhere since */
   view->lenValue = fmin(fmax(view->lenValue + delta, 2), UI_STEPS);
   if (lround(view->lenValue) != ui_length(view)) mt_ui_set_length(view->p, (int)lround(view->lenValue));
   ui_tick(view);
}
/* How far the fingers or the wheel went, up positive: macOS inverts it for natural scrolling, which a knob does not follow.
 * The glide goes on as the fingers went, whatever its own events say. */
static double ui_scrolled(View *view, UiEvent e) {
   const double dy = e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 1 : 8);
   if (dy && e.momentumPhase == PHASE_NONE) view->scrollFlip = e.directionInvertedFromDevice;
   return view->scrollFlip ? -dy : dy;
}
/* A wheel notch is one semitone. Collect the equivalent finger travel on a trackpad,
 * without carrying fractions between steps or letting momentum edit the pattern. */
static void ui_scrollRhythm(View *view, int step, double px, bool precise) {
   const int pattern = mt_ui_arp_pattern(view->p);
   if (view->rhythmScroll >= 0 && view->rhythmPattern != pattern) ui_endScroll(view);
   if (view->rhythmScroll != step || px * view->rhythmDelta < 0) view->rhythmDelta = 0;
   view->rhythmPattern = pattern;
   view->arpHover = view->rhythmScroll = step;
   view->scrollUntil = seconds() + kScrollPause;
   const int v = mt_ui_arp_step(view->p, pattern, step);
   if (v < 0) return;
   view->rhythmDelta += precise ? px / 8 : copysign(1, px);
   const double whole = trunc(view->rhythmDelta);
   view->rhythmDelta -= whole;
   const int next = (int)fmin(fmax(v + whole, 0), 127);
   if (next == v) return;
   if (!view->rhythmChanged) { mt_ui_change_begin(view->p); view->rhythmChanged = true; }
   mt_ui_arp_step_set(view->p, pattern, step, next);
   ui_tick(view);
}
static void ui_scrollWheel(View *view, UiEvent e) {
   if (view->list >= 0) return;   /* the knob under it stays */
   const double px = ui_scrolled(view, e);
   view->scrollTouch = (e.phase & (PHASE_BEGAN | PHASE_STATIONARY | PHASE_CHANGED)) != 0;
   if (view->pin >= 0) return;
   const double now = seconds();
   const bool wheel = e.phase == PHASE_NONE && e.momentumPhase == PHASE_NONE;
   const bool starts = e.phase == PHASE_BEGAN || e.phase == PHASE_MAYBEGIN || (wheel && now - view->scrollLast > kScrollPause);
   view->scrollLast = now;
   if (starts) {
      ui_endScroll(view);
      ui_endOwnScroll(view);
      view->scrollDead = false;
      view->scrollHeld = ui_held(view);
   }
   if (view->scrollRec) {   /* let go, and whether it glides on is known at once */
      if (e.phase & (PHASE_ENDED | PHASE_CANCELLED)) view->scrollUntil = now + kScrollLift;
      if (e.momentumPhase & (PHASE_ENDED | PHASE_CANCELLED)) ui_endScroll(view);
   }
   ui_checkHolds(view);
   const Point pt = e.pos;
   const int i = ui_hit(view, pt);
   if (i >= 0 && view->c[i].kind == C_RHYTHM) {
      if (view->field || view->rhythmDrag || view->ownDrag >= 0 || view->dragCtl >= 0 || e.momentumPhase) return;
      const int step = ui_rhythmHit(view, pt, &view->c[i]);
      if (step >= 0 && px && !(e.phase & PHASE_CANCELLED)) {
         if (view->scrollId >= 0) ui_endScroll(view);
         ui_endOwnScroll(view);
         ui_scrollRhythm(view, step, px, e.hasPreciseScrollingDeltas);
      }
      if (view->rhythmScroll >= 0 && (e.phase & (PHASE_ENDED | PHASE_CANCELLED))) ui_endScroll(view);
      return;
   }
   if (view->rhythmScroll >= 0) ui_endScroll(view);
   if (i >= 0 && view->c[i].kind == C_LEN) {
      ui_moveLength(view, px * 62 / kScrollSpan * (e.modifierFlags & KEY_SHIFT ? 0.1 : 1));
      return;
   }
   if (i >= 0 && (view->c[i].kind == C_OKNOB || view->c[i].kind == C_OBOX)) {   /* an own parameter: one scroll is one gesture, ended in tick */
      const int k = view->c[i].id, hi = mt_ui_own_hi(view->p, k);
      const double delta = controlDelta(&view->c[i], e, px, hi, kScrollSpan);
      if (delta == 0 || view->ownDrag >= 0) return;
      if (view->ownScroll != k) { ui_endOwnScroll(view); view->ownScroll = k; view->ownScrolled = false; view->ownScrollValue = mt_ui_own(view->p, k); }
      view->ownScrollUntil = now + kScrollPause;
      view->ownScrollValue = fmin(fmax(view->ownScrollValue + delta, 0), hi);
      if ((int)lround(view->ownScrollValue) != mt_ui_own(view->p, k)) {
         if (!view->ownScrolled) { view->ownScrolled = true; mt_ui_own_begin(view->p, k); }
         mt_ui_own_set(view->p, k, (int)lround(view->ownScrollValue));
      }
      ui_tick(view);
      return;
   }
   if (view->scrollDead || view->dragRec) return;   /* one knob is held at a time */
   if (i < 0 || (view->c[i].kind != C_KNOB && view->c[i].kind != C_SLIDER && view->c[i].kind != C_FADER)) return;
   const int ident = ui_paramOf(view, &view->c[i]);
   const clap_plugin_t *target = ui_targetOf(view, &view->c[i]);
   if (mt_ui_unused(target, ident)) return;
   if (ident == P_LEVEL && (view->dragId == P_LEVEL || (e.momentumPhase && (view->scrollId != ident || view->scrollTarget != target)))) return;
   const bool binary = mt_ui_onoff(target, ident);
   if (binary && (e.momentumPhase || (e.phase & PHASE_CANCELLED))) return;
   const clap_param_info_t *info = &view->info[ident];
   const double delta = controlDelta(&view->c[i], e, px, info->max_value - info->min_value, kScrollSpan);
   if (delta == 0) return;         /* a gesture's begin and end events carry none */
   const bool lockEdit = ui_held(view) && ident < UI_LOCKS;
   if (view->scrollId != ident || view->scrollTarget != target) {       /* one scroll is one gesture, ended in tick: after a pause */
      ui_endScroll(view);
      view->scrollIsLock = lockEdit;
      view->scrollRec = ui_turns(view, ident);
      view->switchTravel = 0;
      view->scrollValue = view->c[i].kind == C_FADER ? ui_levelOf(view, &view->c[i]) : view->scrollRec ? ui_take(view, ident) : ui_shown(view, ident);
      view->scrollId = ident;
      view->scrollTarget = target;
      if (lockEdit) mt_ui_change_begin(view->p);   /* ended by endScroll */
      else if (!view->scrollRec) mt_ui_begin(target, ident);
   }
   view->scrollUntil = now + kScrollPause;
   if (binary) {
      if (view->switchTravel * px < 0) view->switchTravel = 0;
      view->switchTravel += px;
      if (e.hasPreciseScrollingDeltas && fabs(view->switchTravel) < 8) return;
      view->switchTravel = 0;
      const double next = px > 0 ? info->max_value : info->min_value;
      if (view->scrollValue == next && !lockEdit) return;
      view->scrollValue = next;
   } else view->scrollValue = fmin(fmax(view->scrollValue + delta, info->min_value), info->max_value);   /* the float keeps small trackpad moves adding up */
   if (lockEdit) ui_writeLock(view, ident, view->scrollValue);
   else if (view->scrollRec) ui_turn(view, ident, view->scrollValue);
   else mt_ui_set(target, ident, view->scrollValue);
   ui_tick(view);
}

/* The trig whose key it is, or K_REC, K_ERASE, K_CLEAR; -1: the host's. */
static int ui_padForKey(View *view, UiEvent e) {
   if (!view->keys) return -1;
   for (int i = 0; i < K_COUNT; ++i)
      if (kKeyCode[i] == e.keyCode) return i;
   return -1;
}
static void ui_keyDown(View *view, UiEvent e) {

   const unsigned mods = KEY_SUPER | KEY_CTRL | KEY_ALT;
   if (e.keyCode == kSpace) {
      /* Only physical trig keys take Space. Repeats and key-up belong to whoever got the press. */
      if (!e.isARepeat) {
         view->tookSpace = view->keys && view->heldKey && !(e.modifierFlags & (mods | KEY_SHIFT));
         if (view->tookSpace) {
            view->heldLatch |= view->heldKey;
            view->edited |= view->heldKey;   /* even a quick release is no tap */
            ui_tick(view);
         }
      }
      return;
   }
   const int k = e.modifierFlags & mods ? -1 : ui_padForKey(view, e);
   if (k < 0) return;       /* no pad action for this key */
   if (e.isARepeat) return;
   if (k < UI_PAGE) {
      view->heldKey |= 1u << k;
      ui_padDown(view, k, (e.modifierFlags & KEY_SHIFT) != 0);
   } else if (view->pin < 0) {   /* what their buttons do, which a pin on its way leaves alone */
      if (k == K_REC) ui_rec(view, true, 2);
      else if (k == K_ERASE) ui_erase(view, true, 2);
      else ui_clearLocks(view);
   }
   ui_tick(view);
}
/* A release is taken with any modifier, or a hold would not end. */
static void ui_keyUp(View *view, UiEvent e) {

   if (e.keyCode == kSpace && view->tookSpace) { view->tookSpace = false; return; }
   const int k = ui_padForKey(view, e);
   if (k < 0 || (k < UI_PAGE && !(view->heldKey >> k & 1))) { return; }
   if (k < UI_PAGE) {
      view->heldKey &= ~(1u << k);
      ui_padUp(view, k);
   } else if (k == K_REC) ui_rec(view, false, 2);
   else if (k == K_ERASE) ui_erase(view, false, 2);
   ui_tick(view);
}
