/* SysEx placement, file selection and DigiPRO audition.
 * SPDX-License-Identifier: GPL-3.0-only */
static void drawPages(View *v, int count, int rows, double y) {
   Panel *d = &v->panel;
   d->maximum = count > rows ? count-rows : 0;
   d->offset = MIN(d->offset,d->maximum);
   char line[64];
   snprintf(line,sizeof line,"%d - %d  /  %d",count ? d->offset+1 : 0,MIN(d->offset+rows,count),count);
   labelAt(v,line,222,y+6,200,11,LABEL);
   button(v,rect(420,y,63,25),"FIRST",d->offset ? A_SCROLL : 0,-count,false);
   button(v,rect(490,y,63,25),"PREV",d->offset ? A_SCROLL : 0,-rows,false);
   button(v,rect(560,y,63,25),"NEXT",d->offset < d->maximum ? A_SCROLL : 0,rows,false);
   button(v,rect(630,y,63,25),"LAST",d->offset < d->maximum ? A_SCROLL : 0,count,false);
}
static void drawReport(View *v) {
   Panel *d = &v->panel;
   frameDialog(v,"Review SysEx compatibility");
   labelAt(v,"Save a host project to keep the complete sound. These differences apply to the SysEx file.",222,83,921,12,LOCK);
   drawPages(v,d->report.n,16,437);
   for (int i = 0; i < 16 && i+d->offset < d->report.n; ++i)
      labelAt(v,d->report.lines[i+d->offset],222,118+i*19,924,11.3,LABEL);
   if (d->outgoing->store) labelAt(v,"Saving the file will also store the included working kit if it is still unchanged.",222,485,710,11,MUTED);
   button(v,rect(968,476,177,31),"CHOOSE FILE...",A_APPLY,0,true);
}
static const char *tailText(const char *text, int len) {
   size_t n = strlen(text);
   if (n <= (size_t)len) return text;
   text += n - len;
   while (((unsigned char)*text & 0xc0) == 0x80) ++text;
   return text;
}
static void editLine(View *v, Rect r, int edit, const char *value) {
   Panel *d = &v->panel;
   bool input = d->edit == edit;
   bool hot = buttonHot(d,r,A_EDIT,edit);
   fillRound(v->canvas,r,4,C(input && d->selecting ? NOTE : DARK,1));
   strokeRound(v->canvas,r,4,1,C(input ? NOTE : hot ? LABEL : LINE,1));
   char text[256];
   snprintf(text,sizeof text,"%.254s%s",tailText(input ? d->text : value,(int)(r.size.width/7.4)-3),
            input && !d->selecting ? "|" : "");
   labelAt(v,text,minX(r)+7,minY(r)+6,r.size.width-14,11.5,input && d->selecting ? DARK : VALUE);
}
static void drawFiles(View *v) {
   Panel *d = &v->panel;
   bool save = d->fileKind == FILE_OUT;
   frameDialog(v,save ? "Save SysEx" : d->fileKind == FILE_WAVE ? "Load a DigiPRO waveform" : "Import SysEx");
   button(v,rect(222,83,74,27),"HOME",A_HOME,0,false);
   button(v,rect(303,83,55,27),"UP",A_UP,0,false);
   editLine(v,rect(365,83,706,27),E_FOLDER,d->dir);
   button(v,rect(1078,83,68,27),"GO",A_EDIT,E_FOLDER,false);
   drawPages(v,d->list.count,12,396);
   if (!d->list.count) labelAt(v,"No subfolders or .syx files here.",235,140,600,12,MUTED);
   for (int i = 0; i < 12 && i+d->offset < d->list.count; ++i) {
      int id = i+d->offset;
      Entry *e = &d->list.entries[id];
      Rect r = rect(222,121+i*22,924,21);
      bool hot = buttonHot(d,r,A_FILE,id), on = id == d->focus;
      fillRound(v->canvas,r,3,C(hot ? VALUE : on ? NOTE : BG,hot || on ? 1 : 0.6));
      labelAt(v,e->dir ? "FOLDER" : "SYX",232,minY(r)+3,72,11,hot || on ? DARK : e->dir ? NOTE : MUTED);
      labelAt(v,e->name,300,minY(r)+3,830,11.5,hot || on ? DARK : VALUE);
   }
   labelAt(v,save ? "NAME" : "FILE",222,445,62,11,MUTED);
   editLine(v,rect(289,439,856,27),E_NAME,d->name);
   button(v,rect(980,476,165,31),save ? "SAVE" : "OPEN",A_APPLY,0,true);
}
static bool incomingSelected(const Panel *d, int k) {
   const MtImportItem *r = &d->incoming->item[d->group][k];
   return r->version && (r->selected || (d->group == MT_IN_KIT && d->map.needed[k]));
}
static void reviewPlan(View *v) {
   Panel *d = &v->panel;
   d->valid = mt_ui_import_map(d->incoming,&d->map);
   if (!d->valid || d->map.load < 0) d->load = false;
   v->dirty = true;
}
/* Work on temporary destinations first. No partial move if the range overflows. */
static bool placeItems(Panel *d, int first) {
   if (d->group == MT_IN_WAVE) return false;
   int target[UI_PATTERNS], next = first < 0 ? 0 : first;
   for (int k = 0; k < UI_PATTERNS; ++k) if (incomingSelected(d,k)) {
      if (first == -1) while (next < UI_PATTERNS && (d->incoming->occupied[d->group][next] ||
              (d->group == MT_IN_KIT && d->map.referenced[next]))) ++next;
      if (next >= UI_PATTERNS) return false;
      target[k] = first == -2 ? k : next++;
   }
   for (int k = 0; k < UI_PATTERNS; ++k) if (incomingSelected(d,k))
      d->incoming->item[d->group][k].dest = target[k];
   return true;
}
static void drawPlan(View *v) {
   Panel *d = &v->panel;
   MtImport *f = d->incoming;
   const MtImportMap *m = &d->map;
   int g = d->group;
   char line[144];
   frameDialog(v,"Import SysEx");
   static const char *names[] = {"KITS","PATTERNS","WAVES"};
   for (int i = 0; i < 3; ++i) {
      snprintf(line,sizeof line,"%s  %d/%d",names[i],m->count[i],f->count[i]);
      button(v,rect(222+143*i,79,137,26),line,A_GROUP,i,g == i);
   }
   static const char *methods[] = {"SKIP FILE","USE FILE","SKIP GROUP","USE GROUP"};
   for (int i = 0; i < 4; ++i) button(v,rect(680+118*i,79,112,26),methods[i],A_SELECT,i,false);
   button(v,rect(222,113,184,25),"INCLUDE LINKED KITS",A_INCLUDE,0,f->include_kits);
   if (g != MT_IN_WAVE) {
      button(v,rect(417,113,151,25),"ORIGINAL SLOTS",A_PLACE,-2,false);
      button(v,rect(574,113,155,25),"FIRST AVAILABLE",A_PLACE,-1,false);
      button(v,rect(735,113,129,25),"START AT...",A_DEST,-1,false);
   } else labelAt(v,"Waves keep their slot numbers.",430,119,380,11,LABEL);
   snprintf(line,sizeof line,"%d skipped / %d repeated / %d partial",f->skipped,f->repeats,f->partial);
   labelAt(v,line,880,119,269,10.5,MUTED);
   labelAt(v,"USE          SOURCE       CONTENTS                                DESTINATION         RESULT",230,150,904,11,MUTED);
   drawPages(v,f->count[g],9,398);
   int row = -d->offset;
   for (int k = 0; k < UI_PATTERNS && row < 9; ++k) {
      MtImportItem *r = &f->item[g][k];
      if (!r->version || row++ < 0) continue;
      double y = 168+(row-1)*25;
      bool use = incomingSelected(d,k), needed = g == MT_IN_KIT && m->needed[k];
      const int dest = r->dest;
      bool replace = f->occupied[g][dest], conflict = m->conflict[g][k];
      char src[16],dst[16];
      if (g == MT_IN_PATTERN) {
         patternName(k,src); patternName(dest,dst);
         char link[48] = "No link";
         if (r->keep_link) strcpy(link,"Keep link");
         else if (r->kit >= 0) {
            if (use && m->link[k] >= 0 && m->link[k] != r->kit)
               snprintf(link,sizeof link,"Kit %02d to %02d",r->kit+1,m->link[k]+1);
            else snprintf(link,sizeof link,"Kit %02d",r->kit+1);
         }
         snprintf(line,sizeof line,"%2d steps    %s    v%d",r->steps,link,r->version);
      } else {
         snprintf(src,sizeof src,"%02d",k+1); snprintf(dst,sizeof dst,"%02d",dest+1);
         snprintf(line,sizeof line,"%s",*r->name ? r->name : "Untitled");
      }
      button(v,rect(222,y,69,22),needed ? "LINK" : use ? "YES" : "NO",needed ? 0 : A_TOGGLE,k,use);
      labelAt(v,src,315,y+4,65,11.5,VALUE);
      labelAt(v,line,400,y+4,235,11,use ? LABEL : MUTED);
      button(v,rect(655,y,103,22),dst,g != MT_IN_WAVE && use ? A_DEST : 0,k,false);
      snprintf(line,sizeof line,"%s%s%s",!use ? "Skipped" : conflict ? "Conflict" : replace ? "Replace" : "Free slot",
        !use || conflict ? "" : g == MT_IN_PATTERN ? (m->missing[k] ? "  /  Missing kit" : m->existing[k] ? "  /  Saved kit" :
        dest == f->current ? "  /  Playing" : "") : g == MT_IN_KIT && replace ? "  " : "",
        g == MT_IN_KIT && replace && use && !conflict ? f->kit_name[dest] : "");
      labelAt(v,line,790,y+4,350,11,!use ? MUTED : conflict ? TRIG : replace || (g == MT_IN_PATTERN && m->missing[k]) ? LOCK : LABEL);
   }
   if (m->load >= 0 && d->valid) {
      snprintf(line,sizeof line,"LOAD KIT %02d AFTER IMPORT (replaces edits)",m->load+1);
      button(v,rect(772,398,373,25),line,A_LOAD_KIT,0,d->load);
   }
   if (m->collision >= 0) snprintf(line,sizeof line,"Kit %02d is referenced. Move or skip the incoming kit %02d.",m->collision+1,m->source[MT_IN_KIT][m->collision]+1);
   else if (!d->valid) snprintf(line,sizeof line,"%s",m->total ? "Resolve conflicting destinations before importing." : "Select items to import.");
   else snprintf(line,sizeof line,"%d selected    %d replaced    %d existing links affected    %d missing kit links",
                 m->total,m->replacements,m->affected,m->unresolved);
   labelAt(v,line,222,445,917,12,!d->valid || m->replacements || m->unresolved ? LOCK : VALUE);
   button(v,rect(977,476,168,31),"IMPORT",d->valid ? A_APPLY : 0,0,d->valid);
}
static void waveTrace(Canvas *g, const float *cycle, Rect r, int n, unsigned rgb) {
   /* Normalize the picture only. Preview uses the original level. */
   double peak = 0.001;
   for (int i = 0; i < MT_WAVE_CYCLE; ++i) peak = fmax(peak,fabs(cycle[i]));
   setInk(g,C(rgb,1));
   setWidth(g,n > 100 ? 1.5 : 1);
   startPath(g);
   for (int i = 0; i < n; ++i)
      addPoint(g,point(minX(r)+r.size.width*i/(n-1),midY(r)-r.size.height*0.49*cycle[i*MT_WAVE_CYCLE/n]/peak),!i);
   strokePath(g);
}
static void drawWaves(View *v) {
   Panel *d = &v->panel;
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   bool load = d->mode == D_WAVE_SOURCE, moving = d->from >= 0, user = false;
   char name[5], line[96];
   float cycle[MT_WAVE_CYCLE];
   frameDialog(v,load ? "Choose a waveform from this file" : "DigiPRO Manager");
   for (int k = 0; k < MT_WAVE_SLOTS; ++k) {
      Rect r = rect(222+(k%8)*78,85+(k/8)*47,73,42);
      bool present = load ? d->waves[k] != NULL : mt_ui_wave_info(v->p,k,name,cycle);
      if (load && present) mt_ui_wave_source(d->waves[k],MT_WAVE_DUMP,name);
      bool on = k == (load ? d->slot : b->slot), hot = buttonHot(d,r,!load || present ? A_WAVE : 0,k);
      fillRound(v->canvas,r,4,C(on ? NOTE : hot ? LINE : DARK,1));
      if (k == d->from) strokeRound(v->canvas,r,4,2,C(LOCK,1));
      snprintf(line,sizeof line,"%02d %s",k+1,load && !present ? "" : name);
      labelAt(v,line,minX(r)+7,minY(r)+4,65,11,on ? DARK : present ? NOTE : MUTED);
      if (!load) waveTrace(v->canvas,cycle,rect(minX(r)+7,minY(r)+23,59,14),64,on ? DARK : present ? NOTE : LABEL);
   }
   if (load) {
      snprintf(line,sizeof line,"Load into slot %02d",b->slot+1);
      labelAt(v,line,870,92,269,13,VALUE);
      labelAt(v,"Only the highlighted slot changes.",870,123,271,11,MUTED);
      button(v,rect(870,171,275,32),"LOAD SELECTED",A_APPLY,0,true);
      button(v,rect(870,212,275,32),"BACK",A_BACK,0,false);
      return;
   }
   user = mt_ui_wave_info(v->p,b->slot,name,cycle);
   snprintf(line,sizeof line,"%02d   %s   /   %s",b->slot+1,name,user ? "USER" : "FACTORY");
   labelAt(v,line,870,90,280,14,VALUE);
   fillRound(v->canvas,rect(870,122,276,95),5,C(DARK,1));
   waveTrace(v->canvas,cycle,rect(879,128,258,83),384,NOTE);
   if (moving) {
      labelAt(v,"Click a slot to move or swap.",870,244,268,12,LOCK);
      button(v,rect(870,286,276,30),"CANCEL MOVE",A_MOVE,0,false);
   } else {
      button(v,rect(870,230,128,27),d->playing ? "STOP" : "PREVIEW",A_PREVIEW,0,d->playing);
      button(v,rect(1006,230,140,27),"AUTO",A_AUTO,0,b->automatic);
      for (int k = 0; k < 4; ++k) {
         snprintf(line,sizeof line,"C%d",k+2);
         button(v,rect(870+k*71,264,63,25),line,A_OCTAVE,k+2,b->octave == k+2);
      }
      button(v,rect(870,309,128,27),"LOAD...",A_LOAD,0,false);
      button(v,rect(1006,309,140,27),"EXPORT...",user ? A_SAVE : 0,0,false);
      if (d->edit == E_WAVE) {
         editLine(v,rect(870,344,128,27),E_WAVE,name);
         button(v,rect(1006,344,140,27),"ACCEPT",A_APPLY,0,true);
      } else {
         button(v,rect(870,344,128,27),"RENAME",user ? A_RENAME : 0,0,false);
         button(v,rect(1006,344,140,27),"MOVE / SWAP",user ? A_MOVE : 0,0,false);
      }
      button(v,rect(870,379,276,27),"ERASE SLOT",user ? A_ERASE : 0,0,false);
   }
   labelAt(v,"Preview plays on A/B.",870,423,276,11,MUTED);
   labelAt(v,"Slots are shared across all kits.",870,442,276,11,MUTED);
   if (!*d->notice) labelAt(v,"Kits, locks and automation keep their slot numbers when waves move.",222,485,901,11,LABEL);
}
