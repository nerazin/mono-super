/* Each button records exactly its painted bounds. SPDX-License-Identifier: GPL-3.0-only */
static void notice(View *v, const char *text) {
   snprintf(v->panel.notice,sizeof v->panel.notice,"%s",text);
   v->dirty = true;
}
static void switchPanel(View *v, int mode) {
   Panel *d = &v->panel;
   d->mode = mode;
   d->count = d->edit = 0;
   d->hot = -1;
   d->mouse = point(-1,-1);
   d->notice[0] = 0;
   v->dirty = true;
}
static void ui_closePanel(View *v) {
   Panel *d = &v->panel;
   if (!d->mode) return;
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   if (b && b->open) { b->open = false; mt_ui_wave_play(v->p,-1,0); }
   free(d->incoming);
   if (d->outgoing) mt_ui_export_free(d->outgoing);
   free(d->bytes);
   free(d->report.lines);
   freeListing(&d->list);
   memset(d,0,sizeof *d);
   v->dirty = true;
}
static void showDialog(View *v, int mode, Point anchor) {
   ui_closePanel(v);
   ui_closeField(v,2);
   ui_endScroll(v);
   ui_endOwn(v);
   ui_letKeysGo(v);
   ui_setHover(v,-1);
   switchPanel(v,mode);
   v->panel.anchor = anchor;
   v->panel.from = -1;
}
static void ui_openKit(View *v, const Ctl *c) {
   Rect r = ui_boxOf(c);
   showDialog(v,D_KIT,point(minX(r),minY(r)-285));
}
static void ui_openKitLink(View *v, const Ctl *c) {
   showDialog(v,D_SLOTS,c->r.origin);
   Panel *d = &v->panel;
   d->pattern = v->cursor;
   d->operation = K_LINK;
   d->slot = mt_ui_pattern_kit(v->p,v->cursor);
   if (d->slot < 0) d->slot = mt_ui_kit(v->p);
}
static void ui_openTrackMenu(View *v, const Ctl *c, Point pt) {
   showDialog(v,D_TRACK,point(pt.x,pt.y-272));
   v->panel.track = c->id;
}
static void ui_openMenu(View *v, const Ctl *c) { showDialog(v,D_MENU,point(minX(c->r),maxY(c->r)+3)); }
static void ui_openBend(View *v, Point pt) { showDialog(v,D_BEND,pt); }
static void openWaves(View *v) {
   switchPanel(v,D_WAVES);
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   b->open = true;
   if (b->slot < 0 || b->slot >= MT_WAVE_SLOTS) {
      b->slot = 0;
      char name[5];
      for (int i = 0; i < MT_WAVE_SLOTS; ++i) if (mt_ui_wave_info(v->p,i,name,NULL)) { b->slot = i; break; }
   }
   if (b->octave < 2 || b->octave > 5) b->octave = 3;
   v->panel.from = -1;
}
static void ui_refreshPanel(View *v) {
   Panel *d = &v->panel;
   if (d->mode == D_WAVES && d->playing != mt_ui_wave_playing(v->p)) { d->playing = !d->playing; v->dirty = true; }
}
static void confirm(View *v, int action, int arg, const char *text) {
   Panel *d = &v->panel;
   d->prev = d->mode;
   d->confirm = action;
   d->arg = arg;
   snprintf(d->message,sizeof d->message,"%s",text);
   switchPanel(v,D_CONFIRM);
}
static void message(View *v, const char *text) {
   ui_closePanel(v);
   snprintf(v->panel.message,sizeof v->panel.message,"%s",text);
   switchPanel(v,D_NOTICE);
}
static void labelAt(View *v, const char *s, double x, double y, double w, double pt, unsigned color) {
   drawText(v->canvas,s,rect(x,y,w,pt+5),pt,MEDIUM,C(color,1),LEFT);
}
static bool buttonHot(Panel *d, Rect r, int action, int arg) {
   if (!action || (size_t)d->count >= sizeof d->buttons / sizeof d->buttons[0]) return false;
   int index = d->count++;
   d->buttons[index] = (Button){r,action,arg};
   return d->hot == index || (d->hot < 0 && contains(d->mouse,r));
}
static void button(View *v, Rect r, const char *s, int action, int arg, bool selected) {
   bool hot = buttonHot(&v->panel,r,action,arg);
   Canvas *g = v->canvas;
   fillRound(g,r,4,C(hot ? VALUE : selected ? NOTE : LINE,action || selected ? 1 : 0.45));
   drawText(g,s,inset(r,3,1),11,SEMI,C(hot || selected ? DARK : action ? VALUE : MUTED,1),CENTER);
}
static void menuItem(View *v, Point *p, const char *s, int action, int arg, bool on) {
   Rect r = rect(p->x,p->y,274,23);
   bool hot = buttonHot(&v->panel,r,action,arg);
   if (hot) fillRound(v->canvas,r,4,C(VALUE,1));
   if (on) fillRound(v->canvas,rect(p->x+7,p->y+9,6,6),3,C(hot ? DARK : NOTE,1));
   labelAt(v,s,p->x+21,p->y+4,248,11.5,hot ? DARK : action ? VALUE : MUTED);
   p->y += 24;
}
static void menuBreak(View *v, Point *p) {
   fillRound(v->canvas,rect(p->x+4,p->y+3,266,1),0,C(LINE,1));
   p->y += 8;
}
static void drawPopup(View *v) {
   Panel *d = &v->panel;
   double height = d->mode == D_MENU ? 480 : d->mode == D_KIT ? 280 : d->mode == D_TRACK ? 280 : 208;
   Point p = point(fmin(d->anchor.x,MT_GUI_W-292),fmax(4,fmin(d->anchor.y,MT_GUI_H-height-4)));
   Rect frame = rect(p.x,p.y,286,height);
   fillRound(v->canvas,shiftRect(frame,2,4),7,C(0,0.5));
   fillRound(v->canvas,frame,7,C(PANEL,1));
   strokeRound(v->canvas,frame,7,1,C(MUTED,0.75));
   p.x += 6; p.y += 6;
   char line[96];
   if (d->mode == D_TRACK) {
      static const char *names[] = {"Track","Melody","Machine"};
      snprintf(line,sizeof line,"TRACK %d",d->track+1);
      menuItem(v,&p,line,0,0,false);
      for (int k = 0; k < MT_CP_KINDS; ++k) {
         menuBreak(v,&p);
         int from = mt_ui_track_clip(v->p,k);
         snprintf(line,sizeof line,"Copy %s",names[k]);
         menuItem(v,&p,line,A_TRACK,3*k,false);
         snprintf(line,sizeof line,from >= 0 ? "Paste %s from Track %d" : "Paste %s",names[k],from+1);
         menuItem(v,&p,line,from < 0 ? 0 : A_TRACK,3*k+1,false);
         snprintf(line,sizeof line,"Clear %s",k == MT_CP_MELODY ? "Locks" : names[k]);
         menuItem(v,&p,line,A_TRACK,3*k+2,false);
      }
      return;
   }
   if (d->mode == D_BEND) {
      static const int steps[] = {1,2,3,5,6,7,12};
      menuItem(v,&p,"SET JOY R/L 1 TO PITCH",0,0,false);
      for (int i = 0; i < 7; ++i) {
         snprintf(line,sizeof line,"±%d semitone%s",steps[i],i ? "s" : "");
         menuItem(v,&p,line,A_BEND,steps[i],false);
      }
      return;
   }
   if (d->mode == D_MENU) {
      const int now = percent(mt_ui_logical_width(v->p));
      for (int k = 50; k <= 150; k += 25) {
         snprintf(line,sizeof line,"%d%%",k);
         menuItem(v,&p,line,A_SIZE,k,now == k);
      }
      snprintf(line,sizeof line,"Set %d%% as Default Size",now);
      menuItem(v,&p,line,ui_sizeIsDefault(v) ? 0 : A_DEFAULT,0,false);
      menuBreak(v,&p);
      menuItem(v,&p,"Hide Precise Values",A_PRECISE,0,mt_ui_precise_hidden());
      menuItem(v,&p,"Extended Ranges (experimental)",A_EXTENDED,0,mt_ui_extended(v->p));
      menuBreak(v,&p);
   }
   snprintf(line,sizeof line,"Load Kit...   (playing %02d)",mt_ui_kit(v->p)+1);
   menuItem(v,&p,line,A_KIT,K_LOAD,false);
   menuItem(v,&p,"Save Kit As...",A_KIT,K_SAVE,false);
   menuItem(v,&p,"Clear Kit...",A_KIT,K_EMPTY,false);
   menuBreak(v,&p);
   menuItem(v,&p,"Import SysEx...",A_IMPORT,0,false);
   menuItem(v,&p,"Export Kit as SysEx...",A_EXPORT,MT_SX_ONE_KIT,false);
   menuItem(v,&p,"Export Pattern as SysEx...",A_EXPORT,MT_SX_ONE_PATTERN,false);
   menuItem(v,&p,"Export Bulk SysEx...",A_BULK,0,false);
   menuBreak(v,&p);
   int waves = mt_ui_waves(v->p);
   menuItem(v,&p,"DigiPRO Manager...",A_WAVES,0,false);
   menuItem(v,&p,"Export User Waveforms as SysEx...",waves ? A_EXPORT_WAVES : 0,0,false);
   menuItem(v,&p,"Erase User Waveforms...",waves ? A_CLEAR_WAVES : 0,0,false);
}
static void frameDialog(View *v, const char *title) {
   fillRound(v->canvas,rect(0,0,MT_GUI_W,MT_GUI_H),0,C(0,0.68));
   Rect r = rect(198,24,972,504);
   fillRound(v->canvas,r,10,C(PANEL,1));
   strokeRound(v->canvas,r,10,1,C(MUTED,0.65));
   labelAt(v,title,222,44,788,16,VALUE);
   button(v,rect(1050,40,96,26),"CLOSE",A_CLOSE,0,false);
   if (v->panel.notice[0]) labelAt(v,v->panel.notice,222,487,694,11,LOCK);
}
static void drawGrid(View *v) {
   Panel *d = &v->panel;
   const bool dest = d->mode == D_DEST, bulk = d->mode == D_BULK;
   const bool pat = dest ? d->group == MT_IN_PATTERN : bulk && d->kind > MT_SX_KITS;
   char line[144], code[8], name[MT_KIT_NAME+1];
   const char *choices[] = {"LOAD KIT","SAVE KIT AS","CLEAR KIT","LINK KIT","SAVE AND LINK"};
   if (dest) frameDialog(v,d->destination < 0 ? "Place selected items starting at" : "Choose destination");
   else if (bulk) {
      frameDialog(v,"Export Bulk SysEx");
      const char *modes[] = {"ALL KITS + PATTERNS","KITS","PATTERNS + KITS","PATTERNS ONLY"};
      for (int k = 0; k < 4; ++k) button(v,rect(222+190*k,80,183,27),modes[k],A_TYPE,k,k == d->kind);
   } else {
      char id[4]; patternName(d->pattern,id);
      snprintf(line,sizeof line,"%s   %s",choices[d->operation],d->operation >= K_LINK ? id : "");
      frameDialog(v,line);
      if (d->operation >= K_LINK) {
         button(v,rect(222,80,145,27),"LINK SAVED KIT",A_LINK_SAVE,0,d->operation == K_LINK);
         button(v,rect(375,80,185,27),"SAVE PLAYING + LINK",A_LINK_SAVE,1,d->operation == K_SAVE_LINK);
         button(v,rect(568,80,188,27),"KEEP CURRENT / UNLINK",A_UNLINK,0,false);
         int link = mt_ui_pattern_kit(v->p,d->pattern);
         if (link >= 0) snprintf(line,sizeof line,"Linked to kit %02d",link+1);
         else strcpy(line,"Unlinked");
         labelAt(v,line,785,86,320,12,NOTE);
      } else labelAt(v,"Choose a slot. Saved kits have a blue dot.",222,88,780,12,LABEL);
   }
   if (dest) labelAt(v,"Orange dots mark occupied slots. Confirm the full plan on the review screen.",222,88,800,12,LABEL);
   for (int k = 0; k < UI_PATTERNS; ++k) {
      Rect r = rect(222 + (k%16)*58,124 + (k/16)*37,53,32);
      bool used = dest ? d->incoming->occupied[d->group][k] : !bulk && mt_ui_kit_info(v->p,k,NULL);
      if (pat) patternName(k,code); else snprintf(code,sizeof code,"%02d",k+1);
      bool on = bulk ? (k >= d->first && k <= d->last) : d->slot == k;
      button(v,r,code,bulk && d->kind == MT_SX_ALL ? 0 : A_SLOT,k,on);
      if (used) fillRound(v->canvas,rect(maxX(r)-9,minY(r)+4,5,5),2.5,C(on ? DARK : dest ? LOCK : NOTE,1));
   }
   if (bulk) {
      char lo[16],hi[16];
      if (pat) { patternName(d->first,lo); patternName(d->last,hi); }
      else { snprintf(lo,sizeof lo,"%02d",d->first+1); snprintf(hi,sizeof hi,"%02d",d->last+1); }
      snprintf(line,sizeof line,"FIRST   %s",lo);
      button(v,rect(222,438,125,27),line,d->kind ? A_RANGE : 0,0,!d->range);
      snprintf(line,sizeof line,"LAST   %s",hi);
      button(v,rect(355,438,125,27),line,d->kind ? A_RANGE : 0,1,d->range);
      labelAt(v,d->kind ? "Choose an endpoint, then click a slot." : "Includes empty slots.",500,445,450,11,LABEL);
      button(v,rect(989,476,156,31),"REVIEW EXPORT",A_EXPORT,d->kind,true);
   } else if (dest) {
      button(v,rect(222,439,120,28),"BACK",A_BACK,0,false);
      button(v,rect(989,476,156,31),"USE SELECTION",A_APPLY,0,true);
   } else {
      bool used = mt_ui_kit_info(v->p,d->slot,name);
      bool save = d->operation == K_SAVE || d->operation == K_SAVE_LINK;
      snprintf(line,sizeof line,"Kit %02d   %s%s",d->slot+1,used ? (*name ? name : "Saved") : "Empty",
               d->slot == mt_ui_kit(v->p) ? "   /   Playing" : "");
      labelAt(v,line,222,434,750,13,VALUE);
      if (d->operation >= K_LINK) labelAt(v,mt_ui_pattern_trigs(v->p,d->pattern) ?
         "The link takes effect on the next selection." : "Empty pattern. Use NOW to recall.",222,458,740,11,MUTED);
      else if (save && used) labelAt(v,"Saving replaces the kit for every pattern that uses it.",222,458,750,11,LOCK);
      button(v,rect(968,476,177,31),choices[d->operation],save || used ? A_APPLY : 0,0,save || used);
   }
}
