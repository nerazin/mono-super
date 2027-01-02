/* Native key and mouse events arrive here in the editor's coordinate space.
 * SPDX-License-Identifier: GPL-3.0-only */
enum { POINTER_DOWN, POINTER_UP, POINTER_MOVE, POINTER_LEAVE, POINTER_WHEEL };
static void drawEditor(View *v, Canvas *g) {
   v->canvas = g;
   g->alpha = g->width = 1;
   ui_drawAll(v);
   if (v->field) {
      Rect r = v->fieldBox;
      r.size.width = fmax(r.size.width, fmin(248, 7*strlen(v->typed)+16));
      r.origin.x = fmin(r.origin.x, MT_GUI_W-r.size.width-3);
      fillRound(g,r,3,C(v->selected ? (v->invalid ? TRIG : NOTE) : DARK,1));
      strokeRound(g,r,3,1,C(v->invalid ? TRIG : NOTE,1));
      char s[CLAP_NAME_SIZE+2];
      snprintf(s,sizeof s,"%s%s",tailText(v->typed,(int)(r.size.width/6.6)-1),v->selected ? "" : "|");
      drawText(g,s,inset(r,2,0),10.5,SEMI,C(v->selected ? DARK : VALUE,1),CENTER);
   } else if (v->hover >= 0 && v->c[v->hover].kind == C_MENU && v->list < 0 && !v->panel.mode) {
      char text[64];
      snprintf(text,sizeof text,"Menu  %d%%%s",percent(mt_ui_logical_width(v->p)),ui_sizeIsDefault(v) ? " (default)" : "");
      fillRound(g,rect(16,44,154,22),4,C(DARK,1));
      labelAt(v,text,23,48,140,11,LABEL);
   }
   if (v->panel.mode) drawPanel(v);
   v->canvas = NULL;
   v->dirty = false;
}
static void pointer(View *v, int type, int buttonCode, UiEvent e) {
   Panel *d = &v->panel;
   if (!v->visible) return;
   if (d->mode == D_SLOTS) {
      int hit = kitHit(&d->kits,e.pos.x,e.pos.y);
      if (type == POINTER_DOWN && e.clickCount <= 1) kitChoose(v,buttonCode == 3 ? KG_CANCEL : hit);
      else if (type == POINTER_MOVE || type == POINTER_LEAVE) {
         if (d->kits.hover != hit) { d->kits.hover = hit; v->dirty = true; }
      }
      return;
   }
   if (d->mode) {
      d->mouse = type == POINTER_LEAVE ? point(-1,-1) : e.pos;
      d->hot = -1;
      v->dirty = true;
      if (type == POINTER_WHEEL && (d->mode == D_REPORT || d->mode == D_FILES || d->mode == D_IMPORT))
         scrollRows(d,e.scrollingDeltaY > 0 ? -3 : 3);
      if (type != POINTER_DOWN) return;
      if (buttonCode == 3) { cancelPanel(v); return; }
      for (int i = 0; i < d->count; ++i) {
         Button b = d->buttons[i];
         if (contains(e.pos,b.box)) { panelAction(v,b.action,b.arg,e.clickCount > 1); return; }
      }
      if (d->mode <= D_BEND) ui_closePanel(v);
      return;
   }
   if (type == POINTER_MOVE) {
      if (buttonCode == 1) ui_mouseDragged(v,e);
      else if (buttonCode == 3) ui_rightMouseDragged(v,e);
      else ui_mouseMoved(v,e);
      return;
   }
   v->dirty = true;
   if (type == POINTER_LEAVE) ui_mouseExited(v,e);
   else if (type == POINTER_WHEEL) ui_scrollWheel(v,e);
   else if (type == POINTER_DOWN) {
      if (buttonCode == 1) ui_mouseDown(v,e);
      if (buttonCode == 3) ui_rightMouseDown(v,e);
   } else if (type == POINTER_UP) {
      if (buttonCode == 1) ui_mouseUp(v,e);
      if (buttonCode == 3) ui_rightMouseUp(v,e);
   }
}
static Point toDesign(View *v, int x, int y) {
   return point((double)x*MT_GUI_W/v->width,(double)y*MT_GUI_H/v->height);
}
static void focusChanged(View *v, bool focused) {
   v->focused = focused;
   v->dirty = true;
   if (!focused) {
      ui_letKeysGo(v);
      ui_closeList(v);
      ui_endScroll(v);
      ui_endOwnScroll(v);
      ui_closeField(v,2);
   }
}
static void typeText(View *v, const char *input) {
   Panel *d = &v->panel;
   if ((!v->field && !d->edit) || !*input) return;
   char *s = d->edit ? d->text : v->typed;
   bool *selected = d->edit ? &d->selecting : &v->selected;
   size_t cap = d->edit ? (d->edit == E_WAVE ? 5 : sizeof d->text) : sizeof v->typed;
   size_t n = *selected ? 0 : strlen(s);
   if (n + strlen(input) >= cap) return;
   for (const char *p = input; *p; ++p) if ((unsigned char)*p < 32 || *p == 127) return;
   strcpy(s+n,input);
   *selected = false;
   v->invalid = false;
   v->dirty = true;
}
static bool entryKey(View *v, int k, unsigned mods) {
   Panel *d = &v->panel;
   bool *selected = d->edit ? &d->selecting : &v->selected;
   char *s = d->edit ? d->text : v->typed;
   if (k == 27) {
      if (d->edit) d->edit = 0;
      else ui_closeField(v,0);
   } else if (k == '\r' || k == '\t') {
      if (d->edit) applyDialog(v,false);
      else ui_closeField(v,1);
   } else if (k == 8 || k == UI_DELETE) {
      size_t n = strlen(s);
      if (*selected) s[0] = 0;
      else if (n && k == 8) {
         --n;
         while (n && ((unsigned char)s[n] & 0xc0) == 0x80) --n;
         s[n] = 0;
      }
      *selected = v->invalid = false;
   } else if (k == 'A' && (mods & KEY_CTRL)) *selected = true;
   else if (k == UI_END || k == UI_RIGHT) *selected = false;
   else return false;
   return true;
}
static bool handleKey(View *v, UiEvent e, bool down) {
   if (!v->visible) return false;
   const int k = e.keyCode;
   Panel *d = &v->panel;
   v->dirty = true;
   if (!down) {
      bool took = ui_padForKey(v,e) >= 0 || (k == kSpace && v->tookSpace);
      ui_keyUp(v,e);
      return took;
   }
   if (v->field || d->edit) return entryKey(v,k,e.modifierFlags);
   const int dx = (k == UI_RIGHT) - (k == UI_LEFT), dy = (k == UI_DOWN) - (k == UI_UP);
   if (d->mode == D_SLOTS) {
      if (e.modifierFlags & (KEY_CTRL|KEY_ALT|KEY_SUPER)) return false;
      int action = k == 27 ? KG_CANCEL : k == '\r' ? KG_APPLY :
         dx ? (dx < 0 ? KG_LEFT : KG_RIGHT) : dy ? (dy < 0 ? KG_UP : KG_DOWN) :
         k == 8 ? KG_BACK : k >= '0' && k <= '9' ? KG_DIGIT + k-'0' : -1;
      if (action < 0) return false;
      if (!e.isARepeat || dx || dy || k == 8) kitChoose(v,action);
      return true;
   }
   if (d->mode) {
      if (e.modifierFlags & (KEY_CTRL|KEY_ALT|KEY_SUPER)) return false;
      if (k == 27) { if (!e.isARepeat) cancelPanel(v); }
      else if (d->mode == D_WAVES && (dx || dy)) {
         int slot = mt_ui_wave_browser(v->p)->slot + dx + 8*dy;
         if (d->from < 0 && (unsigned)slot < MT_WAVE_SLOTS) selectWave(v,slot,false);
      } else if (d->mode == D_WAVES && k == kSpace && !e.isARepeat) previewWave(v,!d->playing);
      else if (d->mode == D_DEST && (dx || dy)) {
         int next = d->slot + dx + 16*dy;
         if ((unsigned)next < MT_KITS) d->slot = next;
      } else if (d->mode == D_REPORT || d->mode == D_IMPORT || d->mode == D_FILES) {
         if (dy || k == UI_PREV || k == UI_NEXT) scrollRows(d,dy ? dy : k == UI_PREV ? -8 : 8);
         else if (k == '\r' && d->mode == D_FILES && !e.isARepeat) fileAction(v,false);
      } else if (d->mode <= D_BEND && d->count && dy)
         d->hot = d->hot < 0 ? (dy < 0 ? d->count-1 : 0) : (d->hot+dy+d->count)%d->count;
      else if (k == '\r' && !e.isARepeat) {
         if (d->hot >= 0 && d->hot < d->count) panelAction(v,d->buttons[d->hot].action,d->buttons[d->hot].arg,false);
         else if (d->mode == D_DEST) applyDialog(v,false);
         else if (d->mode == D_NOTICE) ui_closePanel(v);
      }
      return true;
   }
   if (!e.modifierFlags && k == kSlash) {
      if (!e.isARepeat) ui_setKeys(v,!v->keys);
      return true;
   }
   bool reset = k == '\r' && v->listId == -1 && e.modifierFlags == KEY_SHIFT;
   if (v->list >= 0 && (!e.modifierFlags || reset)) {
      if (dy) { ui_listBy(v,dy); return true; }
      if (k == '\r') {
         if (!e.isARepeat) {
            if (v->listRow >= 0) ui_pick(v,v->listRow,reset);
            else ui_closeList(v);
         }
         return true;
      }
   }
   if (!e.modifierFlags && v->list < 0) {
      if (v->setup < 0 && ui_held(v) && (dx || dy)) return ui_moveNotes(v,12*dx-dy);
      if (v->setup == W_PAT) {
         if (dx || dy) {
            int row = v->cursor/16 + dy, col = v->cursor%16 + dx;
            ui_moveCursor(v,16*MAX(0,MIN(7,row))+MAX(0,MIN(15,col)));
            return true;
         }
         if (k == '\r') { if (!e.isARepeat) ui_pickPattern(v,v->cursor); return true; }
      }
   }
   if (!e.modifierFlags && k == 27) {
      if (e.isARepeat) return true;
      if (v->list >= 0) ui_closeList(v);
      else if (v->pin >= 0) ui_endPin(v,false);
      else if (v->setup >= 0) ui_showSetup(v,-1);
      else if (v->heldLatch) v->heldLatch = 0;
      else if (v->pageSel) v->pageSel = false;
      else return false;
      return true;
   }
   ui_keyDown(v,e);
   return (k == kSpace && v->tookSpace) || (!(e.modifierFlags & ~KEY_SHIFT) && ui_padForKey(v,e) >= 0);
}

static void platformClose(View *v);
static void platformResize(View *v);
static void platformVisible(View *v, bool show);
static void initView(View *v, const clap_plugin_t *p, MtUi *ui) {
#ifdef MT_DIAGNOSTICS
   v->diag = mt_diag_track(p);
#endif
   ui_initWithPlugin(v,p,ui);
   MtWaveBrowser *b = mt_ui_wave_browser(p);
   if (b && b->open) openWaves(v);
}
void *mt_gui_create(const clap_plugin_t *p, MtUi *ui) {
   View *v = calloc(1,sizeof *v);
   if (!v) return NULL;
   v->width = MT_GUI_W; v->height = MT_GUI_H;
   initView(v,p,ui);
   return v;
}
void mt_gui_destroy(void *gui) {
   View *v = gui;
   if (!v) return;
   atomic_store(&v->ui->learn_input,false);
   ui_closeEditing(v);
   platformClose(v);
   free(v);
}
void mt_gui_set_size(void *gui, uint32_t w, uint32_t h) {
   View *v = gui;
   if (!w || !h) return;
   v->width = w; v->height = h;
   v->dirty = true;
   if (v->platform) platformResize(v);
}
int mt_gui_dragged(void *gui, uint32_t width, uint32_t height) {
   View *v = gui;
   if (!v->visible || !v->platform) return 0;
   /* Some hosts keep the opposite dimension fixed at the start of
    * a side drag. Others use the last constrained rectangle. */
   const bool w = width != v->width, h = height != v->height;
   const double now = seconds();
   int edge = w != h ? (w ? 1 : 2) : 0;
   if (!edge && now-v->proposedAt < kResizePause) {
      if (v->edge == 1 && height == v->proposalH) edge = 1;
      if (v->edge == 2 && width == v->proposalW) edge = 2;
   }
#ifdef _WIN32
   if (!edge && w && h && GetKeyState(VK_LBUTTON) < 0) edge = 3;
#endif
   v->proposalW = width;
   v->proposalH = height;
   v->proposedAt = now;
   v->edge = edge;
   return edge;
}
void mt_gui_resized(void *gui) { ui_resized(gui); }
void mt_gui_loaded(void *gui) {
   View *v = gui;
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   bool waves = b && b->open;
   ui_loaded(v);
   if (waves) openWaves(v);
}
void mt_gui_show(void *gui) {
   View *v = gui;
   v->visible = v->dirty = true;
   atomic_store(&v->ui->learn_input,!v->keys);
   if (v->platform) platformVisible(v,true);
}
void mt_gui_hide(void *gui) {
   View *v = gui;
   if (v->focused) focusChanged(v,false);
   v->visible = false;
   atomic_store(&v->ui->learn_input,false);
   ui_closeEditing(v);
   if (v->platform) platformVisible(v,false);
}
