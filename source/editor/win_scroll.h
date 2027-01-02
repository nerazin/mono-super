/* SPDX-License-Identifier: GPL-3.0-only */
static bool winScroll(View *v, POINT pt, unsigned mods, double delta) {
   if (!v->visible || !isfinite(delta) || !delta || fabs(delta) > 1024 ||
       pt.x < 0 || pt.y < 0 || (uint32_t)pt.x >= v->width || (uint32_t)pt.y >= v->height) return false;
   UiEvent e = {.pos=toDesign(v,pt.x,pt.y),.modifierFlags=mods};
   const int i = ui_hit(v,e.pos), mode = v->panel.mode;
   const int kind = i < 0 ? -1 : v->c[i].kind;
   if (!mode && (v->list >= 0 || v->pin >= 0 || v->field || (kind != C_KNOB && kind != C_SLIDER &&
       kind != C_FADER && kind != C_OKNOB && kind != C_OBOX && kind != C_RHYTHM && kind != C_LEN))) return false;
   if (mode && mode != D_FILES && mode != D_REPORT && mode != D_IMPORT) return false;
   WinWheel *s = &v->platform->wheel;
   bool accel = !mode && !(mods & KEY_SHIFT) && kind != C_RHYTHM;
#ifdef MT_DIAGNOSTICS
   int direction = s->direction;
#endif
   const double motion = wheelMotion(s,seconds(),mode ? -mode : i,delta,accel);
#ifdef MT_DIAGNOSTICS
   if (v->diag) {
      MtUiTiming *u = &v->diag->ui;
      ++u->accepted;
      u->partial += fabs(delta-round(delta)) > 1e-5;
      u->reverse += direction*delta < 0;
      u->held += motion == 0;
      u->fast += !s->precise && fabs(motion) > fabs(delta);
      u->raw += fabs(delta);
      u->motion += fabs(motion);
      u->maxDelta = fmax(u->maxDelta,fabs(delta));
      if (!s->precise) u->maxGain = fmax(u->maxGain,fabs(motion/delta));
   }
#endif
   if (!motion) return true;
   if (mode) {
      s->rows -= motion * 3;
      int rows = (int)trunc(s->rows);
      s->rows -= rows;
      if (rows) { scrollRows(&v->panel,rows); v->dirty = true; }
   } else {
      e.hasPreciseScrollingDeltas = s->precise;
      e.scrollingDeltaY = motion * (s->precise ? 8 : 1);
      pointer(v,POINTER_WHEEL,0,e);
   }
   return true;
}
#ifdef MT_VST3
bool mt_gui_host_wheel(void *gui, double distance) {
   View *v = gui;
   POINT pt;
#ifdef MT_DIAGNOSTICS
   if (v && v->diag) ++v->diag->ui.hostWheel;
#endif
   if (!v || !v->platform || !v->visible) return false;
   HWND h = v->platform->window;
   DPI_AWARENESS_CONTEXT previous = enterWindowDpi(h);
   bool hit = GetCursorPos(&pt) && WindowFromPoint(pt) == h && ScreenToClient(h,&pt);
   leaveWindowDpi(previous);
   if (!hit) return false;
   bool took = winScroll(v,pt,modifiers(),distance);
   if (took && v->dirty) InvalidateRect(v->platform->window,NULL,FALSE);
   return took;
}
#endif
