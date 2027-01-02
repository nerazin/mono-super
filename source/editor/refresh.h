/* Mono Super editor for Win32 and X11. SPDX-License-Identifier: GPL-3.0-only */
static bool ui_recLit(View *view) { return ui_recording(view) && !(ui_playing(view) & 2); }
static void ui_drawRec(View *view, const Ctl *c) {
   const bool erase = c->kind == C_ERASE, on = ui_armed(view);
   const bool lit = erase ? on && atomic_load_explicit(&view->ui->erase, memory_order_relaxed) : ui_recLit(view);
   Ink color = on ? C(TRIG, 1) : erase ? C(LINE, 1) : C(MUTED, 0.8);
   if (lit) fillRound(view->canvas, c->r, 3, color);
   else strokeRound(view->canvas, c->r, 3, 1, color);
   Ink name = lit ? C(DARK, 1) : on ? C(TRIG, 1) : erase ? C(MUTED, 0.4) : C(LABEL, 0.85);
   ui_drawName(view, c, erase ? "S" : "A", 9, name, lit ? C(DARK, 1) : ui_keysReach(view) && (on || !erase) ? on ? name : C(MUTED, 1) : C(MUTED, 0.4));
}
/* The pads show another page: what was held on this one is let go. */
static void ui_showPage(View *view, int k) {
   mt_ui_set_scale_page(view->p, k);   /* even a click on the first page of a shorter track counts */
   if (k == view->page) return;
   view->page = k;
   view->heldKey = view->heldLatch = 0;
   if (view->dragId >= 0) ui_endDrag(view);
   ui_endScroll(view);
   view->dirty = true;
}
/* A right-click on a page shows and selects it, and lets it go when it is. One past the end is not there to copy to. */
static void ui_selectPage(View *view, int k) {
   if (k > ui_lastPage(view)) return;
   view->pageSel = !(view->pageSel && k == view->page);
   ui_showPage(view, k);
}
/* Opens setup window w (0 VEL, 1 KEY), or closes it at -1. A twist in the old one ends. */
static void ui_showSetup(View *view, int w) {
   if (w == view->setup) return;
   ui_closeList(view);
   ui_endOwn(view);
   if (view->trackingId) { view->trackingId = 0; mt_ui_change_end(view->p); }
   if (view->rhythmDrag) { view->rhythmDrag = false; mt_ui_change_end(view->p); }
   ui_endLane(view);
   view->winSeen = -1;
   view->arpHover = view->arpAt = -1;
   if (view->dragId >= 0) ui_endDrag(view);
   view->dragCtl = -1;
   ui_endScroll(view);

   if (view->setup >= 0) view->dirty = true;
   view->setup = w;
   if (w == 2) {   /* the grid starts on the pattern playing */
      view->cursor = ui_patNow(view);
      view->gridHover = -1;
      view->hasAt = 0;
      ui_followPatterns(view);
   }
   if (view->track >= 0) *mt_ui_grid_cursor(view->p) = w == W_PAT ? view->cursor : -1;
   if (w >= 0) {
      view->dirty = true;
      for (int i = 0; i < view->n; ++i)
         if (view->c[i].section == S_VEL + w) view->sig[i] = ui_signature(view, &view->c[i]);
   }
}
/* A MIDI note's line under its step: 16 at the note, fading to 0. */
static int ui_noteLevel(View *view, int step) {
   const double t = (seconds() - view->noteAt[step]) / kNoteFade;
   return t >= 1 ? 0 : (int)ceil((1 - t) * (1 - t) * 16);
}

/* ---- refresh: at the display rate, redrawing only what changed --------------------- */

static uint64_t mix(uint64_t h, double x) {
   uint64_t u;
   memcpy(&u, &x, sizeof u);
   return (h ^ u) * 0x100000001b3ULL;
}

static uint64_t mixText(uint64_t h, const char *t) {
   for (; *t; ++t) h = (h ^ (unsigned char)*t) * 0x100000001b3ULL;
   return h;
}

/* ---- the LFO graphs ------------------------------------------------------------------ */

/* An LFO's speed in cycles a second, and how fast that is for its graph: 0 slow enough to
 * follow the dot, rising to 1 from 4 to 12 cycles a second. At 60 frames a second a faster
 * dot lands anywhere on the wave from one frame to the next and only flickers, so the dot
 * fades out and the whole wave turns pink instead. */
static double ui_lfoHz(View *view, int l) { return atomic_load_explicit(&view->ui->lfo_inc[l], memory_order_relaxed) / 8388608.0 * 44100 / MT_LFO_SAMPLES; }
/* Once a frame: each graph's speed eases toward its LFO's (a fade of about a quarter of a
 * second), the dot's last move is noted, and RND's steps are read while they can be followed. */
static void ui_followLfos(View *view) {
   const double now = seconds(), dt = fmin(now - view->lfoTick, 0.1);
   view->lfoTick = now;
   for (int l = 0; l < 3; ++l) {
      const double target = fmin(fmax((ui_lfoHz(view, l) - 4) / 8, 0), 1);
      view->fast[l] += (target - view->fast[l]) * (1 - exp(-dt / 0.08));
      if (fabs(target - view->fast[l]) < 0.02) view->fast[l] = target;
      const int32_t pos = atomic_load_explicit(&view->ui->lfo_pos[l], memory_order_relaxed);
      const int mode = view->lfoMode[l] = atomic_load_explicit(&view->ui->lfo_mode[l], memory_order_relaxed);
      const int voices = mode == 2 ? atomic_load_explicit(&view->ui->lfo_holds, memory_order_relaxed) : 1;
      const int32_t inc = atomic_load_explicit(&view->ui->lfo_inc[l], memory_order_relaxed);
      const bool pinned = view->traces[l] && view->gate[l][0].pinned;
      view->traces[l] = 0;
      for (int i = 0; i < voices; ++i) {
         const uint64_t timer = atomic_load_explicit(&view->ui->lfo_intl[l][i], memory_order_relaxed);
         if (!timer) continue;
         const int32_t held = mode == 2 ? atomic_load_explicit(&view->ui->lfo_hold_val[l][i], memory_order_relaxed) : 0;
         view->gate[l][view->traces[l]++] = lfoGate(timer, pos, inc, mode, held, pinned);
      }
      if (pos != view->seenPos[l]) { view->seenPos[l] = pos; view->movedAt[l] = now; }
      if (view->fast[l] < 0.5)
         for (int k = 0; k < 8; ++k) view->rnd[l][k] = atomic_load_explicit(&view->ui->lfo_rnd[l][k], memory_order_relaxed);
   }
}
/* The dot's plume: full while it moves, gone 0.3 s after it stops. */
static double ui_lfoTrail(View *view, int l) { return fmax(0, 1 - (seconds() - view->movedAt[l]) / 0.3); }
static uint64_t ui_lfoSignature(View *view, int l) {
   const int wave = atomic_load_explicit(&view->ui->lfo_wave[l], memory_order_relaxed);
   uint64_t h = mix(mix(0, wave), atomic_load_explicit(&view->ui->lfo_depth[l], memory_order_relaxed) == 0);
   h = mix(mix(h, floor(view->fast[l] * 32)), lfoRampStop(view->lfoMode[l], wave, view->seenPos[l]));
   if (!view->traces[l] && view->fast[l] < 1)
      h = mix(mix(h, floor(view->seenPos[l] / 8388608.0 * 104)), floor(ui_lfoTrail(view, l) * 16));
   if (wave == 10)
      for (int k = 0; k < 8; ++k) h = mix(h, view->rnd[l][k]);
   if (view->traces[l]) {
      for (int i = 0; i < view->traces[l]; ++i) h = mix(h ^ lfoGateKey(view->gate[l][i]), i);
   } else if (view->lfoMode[l] == 2) {
      const int n = atomic_load_explicit(&view->ui->lfo_holds, memory_order_relaxed);
      h = mix(h, n);
      for (int i = 0; i < n; ++i)
         h = mix(mix(h, floor(atomic_load_explicit(&view->ui->lfo_hold_pos[l][i], memory_order_relaxed) / 8388608.0 * 104)),
                 atomic_load_explicit(&view->ui->lfo_hold_val[l][i], memory_order_relaxed) >> 16);
   }
   return h;
}
/* INTL moves the contour itself. Otherwise the dot follows the wave
 * or marks each held value, with a ring at the next sampling position. */
static void ui_drawLfo(View *view, int l, Rect g, bool on) {
   Canvas *ctx = view->canvas;
   const int wave = atomic_load_explicit(&view->ui->lfo_wave[l], memory_order_relaxed);
   const double fast = view->fast[l], x0 = g.origin.x, w = g.size.width, mid = midY(g), half = g.size.height / 2 - 1.5;
   const int8_t *rnd = view->rnd[l];
   Curve at = {.area = g, .wave = wave, .rnd = rnd};
   const double alpha = atomic_load_explicit(&view->ui->lfo_depth[l], memory_order_relaxed) == 0 ? 0.4 : 1;   /* DPTH 0: it moves nothing */
   saveAlpha(ctx);
   Ink ink = C(on ? VALUE : LABEL, 1);
   if (view->traces[l]) {
      for (int i = view->traces[l] - 1; i >= 0; --i) {
         const LfoGate gate = view->gate[l][i];
         setAlpha(ctx, alpha * (i ? 0.45 : 1));
         drawLfoWave(ctx, (Curve){g, wave, rnd, gate}, fast, ink);
      }
      restoreAlpha(ctx);
      return;
   }
   setAlpha(ctx, alpha);
   drawLfoWave(ctx, at, fast, ink);
   const bool hold = view->lfoMode[l] == 2;
   if (fast < 1 && hold) {
      const Point p = curvePoint(at, fmin(view->seenPos[l] / 8388608.0, 0.9999));
      setAlpha(ctx, alpha * (1 - fast));
      setWidth(ctx, 1);
      setInk(ctx, C(MUTED, 1));
      strokeOval(ctx, rect(p.x - 2.5, p.y - 2.5, 5, 5));
   }
   if (hold) {
      setAlpha(ctx, alpha);
      for (int i = atomic_load_explicit(&view->ui->lfo_holds, memory_order_relaxed) - 1; i >= 0; --i) {
         const int32_t pos = atomic_load_explicit(&view->ui->lfo_hold_pos[l][i], memory_order_relaxed);
         if (pos < 0) continue;   /* no trig yet: it sends 0 */
         const double r = i ? 1.75 : 2.5, y = atomic_load_explicit(&view->ui->lfo_hold_val[l][i], memory_order_relaxed) / 8388608.0;
         const Point p = point(x0 + fmin(pos / 8388608.0, 0.9999) * w, mid - y *half);
         setInk(ctx, C(on ? PANEL : BG, 1));
         fillOval(ctx, rect(p.x - r - 1.25, p.y - r - 1.25, 2 * r + 2.5, 2 * r + 2.5));
         setInk(ctx, C(VALUE, 1));
         fillOval(ctx, rect(p.x - r, p.y - r, 2 * r, 2 * r));
      }
   }
   const bool rampStop = lfoRampStop(view->lfoMode[l], wave, view->seenPos[l]);
   if ((fast < 1 || rampStop) && !hold) {
      const double x = fmin(view->seenPos[l] / 8388608.0, 0.9999);
      setAlpha(ctx, rampStop ? alpha : alpha * (1 - fast));
      drawLfoDot(ctx, at, x, ui_lfoHz(view, l), fast < 1 ? ui_lfoTrail(view, l) : 0, on ? PANEL : BG, rampStop);
   }
   restoreAlpha(ctx);
}
static uint64_t ui_signature(View *view, const Ctl *c) {
   uint64_t h = 0xcbf29ce484222325ULL ^ (uint64_t)c->kind;
   switch (c->kind) {
   case C_TITLE: return mix(h, ui_held(view) ? ui_heldLocksInSection(view, c->section, 0) : 0);
   case C_MACHINE: return mix(mix(h, ui_held(view) ? ui_heldLocksInSection(view, c->section, 0) : 0), view->list >= 0 && view->c[view->list].kind == C_MACHINE);
   case C_TRACK: return mix(h, c->id == view->track);
   case C_TAB: {
      char t[32];
      h = mix(mix(h, view->routeHot >> c->id & 1), ui_routeToTab(view, c->id));
      ui_cycle(view, c->id, t);
      return mixText(mix(mix(mix(h, c->id == view->tab), ui_held(view) ? ui_heldLocksInSection(view, 4, c->id) : 0), ui_lfoSignature(view, c->id)), t);
   }
   case C_KNOB: case C_SLIDER: {
      const int ident = ui_paramOf(view, c);
      const unsigned sources = ui_sources(view, ident);
      if (ident == P_BEND && mt_ui_expanded(view->p)) h = mix(h, ui_shortBend(view));
      h = mix(mix(mix(h, sources), sources & view->routeHot), ui_routeToKnob(view, ident));
      const bool routed = ident < UI_LOCKS && mt_lfo_assigned(view->routes, ident / 8 + 1, ident % 8);
      h = mix(h, routed);
      if (routed) {
         const MtLfoSpan span = view->motion[ident];
         h = mix(mix(mix(h, span.from), span.to), span.sources != 0);
         h = mix(h, ui_mod(view, ident) != 0);
      }
      const double b = ui_shown(view, ident);
      h = mix(mix(mix(mix(h, ident), b), ui_base(view, ident)), ui_effective(view, ident, b));
      h = mix(mix(h, ui_heldLock(view, ident)), ui_activeLock(view, ident));
      if ((ident >= P_LFO && ident < P_LEVEL && (ident - P_LFO) % 8 == 1) || (ident >= P_ASSIGN && (ident - P_ASSIGN) % 3 == 1))
         h = mix(h, ui_written(view, ident - 1));   /* DEST's name comes from its PAGE */
      if (mt_ui_precise(view->p, ident)) {   /* it also comes from the host's tempo and bar, SPD's from its MULT, DEP's from DEL, WDTH's from BASE and a switch, DPTH's from DEST and so on; or it is hidden */
         char t[CLAP_NAME_SIZE];
         ui_valueOf(view, c, t);
         h = mixText(h, t);
      }
      return mix(mix(h, ui_held(view) != 0), ui_turning(view, ident));
   }
   case C_SWITCH:
      if ((c->id == P_HPKEY || c->id == P_LPKEY) && mt_ui_expanded(view->p)) h = mix(h, mt_ui_tracking(view->p, c->id));
      return mix(h, ui_switchOn(view, c));
   case C_KEYS: return mix(mix(h, view->keys), ui_keysReach(view));
   case C_KEEP: return mix(h, ui_keepable(view));
   case C_SETUP: return mix(h, view->setup == c->id);
   case C_PATTERN: return mix(mix(mix(h, view->setup == 2), ui_patNow(view)), ui_patNext(view));
   case C_PCHANGE: return mix(h, ui_base(view, P_PAT_NOW) >= 0.5);
   case C_LANE: return mix(mix(mix(mix(h, (double)((view->laneSet ? mt_ui_track_mask(view->p, c->id) : atomic_load_explicit(&ui_pat(view)->mask[c->id], memory_order_relaxed)) >> (16 * view->page) & 0xffff)), view->page), ui_length(view)), view->laneSet);
   case C_LANES: return mix(h, view->laneSet == c->id);
   case C_STRIP: return mix(mix(h, mt_ui_own(view->p, SU_PER * c->id + SU_MACHINE)), mt_ui_own(view->p, SU_MUTE + c->id));
   case C_FADER: return mix(mix(mix(mix(h, ui_levelOf(view, c)), mt_ui_level_mod(ui_targetOf(view, c))), view->dragCtl == c - view->c), mt_ui_precise_hidden());
   case C_OSW: return mix(h, mt_ui_own(view->p, c->id));
   case C_OBOX: case C_OKNOB: {
      char t[CLAP_NAME_SIZE] = "";
      const bool off = ui_ownOff(view, c->id);
      if (!off || c->kind == C_OKNOB) ui_ownText(view, c->id, t);   /* dimmed knobs have readouts too */
      return mixText(mix(mix(mix(mix(h, mt_ui_precise_hidden()), mt_ui_own(view->p, c->id)), off), view->list == c - view->c || view->ownDrag == c - view->c), t);
   }
   case C_WIN: return mix(h, view->setup == c->id);
   case C_KIT: return mix(h, mt_ui_kit(view->p));
   case C_ARP: return mix(mix(h, mt_ui_own(view->p, SU_ARP + SU_ARP_PER * c->id + A_MODE)), view->setup == W_ARP);
   case C_METER:
      if (!view->bandPoly) h = mix(h, mt_ui_precise_hidden() ? -1 : ui_stripLevel(view, c));
      return mix(mix(h, (double)lround(view->meter[c->id][0] * 166)), (double)lround(view->meter[c->id][1] * 166));
   case C_CLOSE: return h;
   case C_RHYTHM: {
      const int pattern = mt_ui_arp_pattern(view->p), first = mt_ui_expanded(view->p) ? 16 * view->arpPage : 0;
      h = mix(mix(mix(mix(h, mt_ui_expanded(view->p)), first), view->arpAt), view->arpHover);
      h = mix(h, view->fieldCtl == c - view->c ? view->fieldId : -1);
      for (int i = 0; i < 16; ++i) h = mix(h, mt_ui_arp_step(view->p, pattern, first + i));
      return mix(h, mt_ui_arp_length(view->p));
   }
   case C_GRID: {
      const int next = ui_patNext(view);
      h = mix(mix(mix(mix(mix(h, ui_patNow(view)), next), view->cursor), view->gridHover), next != ui_patNow(view) ? ui_pulseLevel() : 0);
      if (view->track >= 0) {
         h = mix(h, mt_ui_own(view->p, SU_PAT_LINK));
         const int show = view->gridHover < 0 ? view->cursor : view->gridHover;
         for (int k = 0; k < UI_PATTERNS; ++k) {
            const int kit = mt_ui_pattern_kit(view->p, k);
            char name[MT_KIT_NAME + 1];
            const bool saved = mt_ui_kit_info(view->p, kit, k == show ? name : NULL);
            h = mix(h, kit + 1 + 256*saved);
            if (k == show) h = mixText(h, name);
         }
      }
      for (int w = 0; w < 4; ++w) h = mix(h, (double)(uint32_t)(view->has[w >> 1] >> (32 * (w & 1))));   /* whole in a double */
      return h;
   }
   case C_GKIT: {
      const int kit = mt_ui_pattern_kit(view->p, view->cursor);
      return mix(mix(mix(h, view->cursor), kit), mt_ui_kit_info(view->p, kit, NULL));
   }
   case C_CLEAR: return mix(mix(h, ui_canClear(view)), ui_keysReach(view));
   case C_COPY: case C_PASTE: case C_PCOPY: case C_PPASTE: case C_PLOCKS: case C_GCOPY: case C_GPASTE: case C_GCLEAR: {
      const bool shown = ui_copyButtonShown(view, c);
      return mix(mix(h, shown), shown ? ui_copyButtonEnabled(view, c) * 2 + ui_flashing(view, (int)(c - view->c)) : 0);
   }
   case C_REC: return mix(mix(mix(h, ui_armed(view)), ui_recLit(view)), ui_keysReach(view));
   case C_ERASE: return mix(mix(mix(h, ui_armed(view)), atomic_load_explicit(&view->ui->erase, memory_order_relaxed)), ui_keysReach(view));
   case C_MENU: return h;   /* hover invalidates the button directly */
   case C_LEN: return mix(h, ui_length(view));
   case C_SPEED: return mix(h, atomic_load_explicit(&ui_pat(view)->speed, memory_order_relaxed));
   case C_PAGE: {
      const int play = ui_playing(view);
      return mix(mix(mix(mix(h, c->id == view->page), view->pageSel), c->id <= ui_lastPage(view)), play >= 0 && play / UI_PAGE == c->id ? play : -1);
   }
   default: {
      const int t = ui_stepOf(view, c->id);
      const unsigned pages = ui_stepPages(view, t);
      h = mix(mix(mix(mix(mix(h, t), ui_bits(view, t)), atomic_load_explicit(&ui_pat(view)->pitch[t], memory_order_relaxed)), atomic_load_explicit(&ui_pat(view)->chord[t][0], memory_order_relaxed)), pages);
      h = mix(h, mt_ui_chord(ui_pat(view), t, NULL));
      h = mix(mix(h, ui_held(view) >> c->id & 1), view->heldLatch >> c->id & 1);
      h = mix(mix(mix(h, ui_playing(view) == t), ui_keysReach(view)), t >= ui_length(view));
      return mix(mix(h, pages ? ui_pulseLevel() : 0), ui_noteLevel(view, t));
   }
   }
}
static void ui_tick(View *view) {
   ui_refreshPanel(view);
   if (view->scrollId >= 0 && seconds() > view->scrollUntil && !(view->scrollRec && view->scrollTouch)) ui_endScroll(view);
   if (view->rhythmScroll >= 0 && !view->scrollTouch && seconds() > view->scrollUntil) ui_endScroll(view);
   if (view->resizedAt && seconds() > view->resizedAt + kResizePause) ui_sizeSettled(view);

   if (seconds() > view->settingsAt) { view->settingsAt = seconds() + kSettingsPause; followSettings(); }
   ui_checkHolds(view);
   if (!ui_armed(view)) view->erasing = 0;
   if (ui_focused(view) != view->focus) { view->focus = !view->focus; view->dirty = true; }   /* its frame */
   if (view->page > ui_lastPage(view)) ui_showPage(view, 0);   /* the pattern got shorter: back to the first page, as the unit goes */
   const uint32_t keys = atomic_load_explicit(&view->ui->keys_count, memory_order_acquire);
   if (keys - view->keySeen > 8) view->keySeen = keys - 8;   /* more than the ring holds: the newest */
   for (; view->keySeen != keys; ++view->keySeen) {
      const uint32_t k = atomic_load_explicit(&view->ui->keys_in[view->keySeen % 8], memory_order_relaxed);
      if (ui_held(view)) ui_noteSteps(view, ui_heldSteps(view), (int)(k & 0x7f), (k >> 8) != 0);
   }
   for (int t = 0; t < UI_STEPS; ++t) {
      const uint32_t n = atomic_load_explicit(&view->ui->notes[t], memory_order_relaxed);
      if (n != view->noteSeen[t]) { view->noteSeen[t] = n; view->noteAt[t] = seconds(); }
   }
   ui_followLfos(view);
   ui_followRoutes(view);
   ui_followPatterns(view);
   if (view->track >= 0) ui_followBand(view);
   ui_followMeters(view);
   if (view->ownScroll >= 0 && seconds() > view->ownScrollUntil) ui_endOwnScroll(view);
   if (view->setup == W_ARP) {
      const int step = atomic_load_explicit(&view->ui->arp_step, memory_order_relaxed);
      view->arpAt = step >= 0 && step < mt_ui_arp_length(view->p) && mt_ui_own(view->p, SU_ARP + SU_ARP_PER * view->track + A_MODE) ? step : -1;
      if (view->rhythmPattern != mt_ui_arp_pattern(view->p)) {
         if (view->field && view->c[view->fieldCtl].kind == C_RHYTHM) ui_closeField(view, 0);
         if (view->rhythmScroll >= 0) ui_endScroll(view);
         if (view->rhythmDrag) { view->rhythmDrag = false; mt_ui_change_end(view->p); }
      }
   }
   if (view->setup == W_MULTI) {
      const uint64_t env = mt_ui_env(view->p);
      if (env != view->envSeen) { view->envSeen = env; view->dirty = true; }
   }
   if (view->setup == W_JOY) {   /* its headings say what MIRR does */
      const int joy = SU_JOY + SU_JOY_PER * view->track, mirr = mt_ui_own(view->p, joy + SU_JOY_MIRR) + 2 * mt_ui_own(view->p, joy + SU_JOY_MIRR + 1);
      if (mirr != view->winSeen) { view->winSeen = mirr; view->dirty = true; }
   }
   for (int i = 0; i < view->n; ++i) {
      if (!ui_visible(view, &view->c[i])) continue;
      const uint64_t s = ui_signature(view, &view->c[i]);
      if (s != view->sig[i]) {
         view->sig[i] = s;
#ifdef _WIN32
         int k = motionPart(&view->c[i]);
         if (k >= 0) {
            view->animate |= 1u << k;
            continue;
         }
#endif
         view->dirty = true;
      }
   }
}
