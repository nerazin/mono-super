/* File and menu actions run on the UI thread. SPDX-License-Identifier: GPL-3.0-only */
static void drawPanel(View *v) {
   Panel *d = &v->panel;
   d->count = 0;
   switch (d->mode) {
   case D_MENU: case D_KIT: case D_TRACK: case D_BEND: drawPopup(v); break;
   case D_SLOTS: case D_DEST: case D_BULK: drawGrid(v); break;
   case D_WAVES: case D_WAVE_SOURCE: drawWaves(v); break;
   case D_FILES: drawFiles(v); break;
   case D_IMPORT: drawPlan(v); break;
   case D_REPORT: drawReport(v); break;
   case D_CONFIRM: case D_NOTICE: {
      bool ask = d->mode == D_CONFIRM;
      fillRound(v->canvas,rect(0,0,MT_GUI_W,MT_GUI_H),0,C(0,0.64));
      Rect box = rect(296,204,776,144);
      fillRound(v->canvas,box,8,C(PANEL,1));
      strokeRound(v->canvas,box,8,1,C(MUTED,1));
      labelAt(v,ask ? "CONFIRM" : "MONO SUPER",320,222,730,12,ask ? LOCK : NOTE);
      labelAt(v,d->message,320,254,730,12,VALUE);
      if (ask) button(v,rect(743,297,144,30),"CANCEL",A_NO,0,false);
      button(v,rect(897,297,150,30),ask ? "CONTINUE" : "OK",ask ? A_YES : A_CLOSE,0,!ask);
      break;
   }
   }
}
static bool changeDir(View *v, const char *path) {
   Listing next = {0};
   Panel *d = &v->panel;
   if (!*path || strlen(path) >= PATH_CAP || !listDir(path,&next)) {
      freeListing(&next);
      notice(v,"Cannot open that folder.");
      return false;
   }
   if (next.count) qsort(next.entries,(size_t)next.count,sizeof *next.entries,entryOrder);
   freeListing(&d->list);
   d->list = next;
   memmove(d->dir,path,strlen(path)+1);
   size_t n = strlen(d->dir);
   while (n > 1 && d->dir[n-1] == '/' && d->dir[n-2] != ':') d->dir[--n] = 0;
   d->offset = d->edit = 0;
   d->focus = -1;
   d->notice[0] = 0;
   if (d->fileKind != FILE_OUT) d->name[0] = 0;
   return true;
}
static void openFiles(View *v, int kind, const char *name) {
   Panel *d = &v->panel;
   switchPanel(v,D_FILES);
   d->fileKind = kind;
   snprintf(d->name,sizeof d->name,"%s",name);
   char home[PATH_CAP];
   if (*d->dir && changeDir(v,d->dir)) return;
   if (!homeDir(home,false) || !changeDir(v,home)) notice(v,"Enter a folder path and press Return.");
}
static void leaveFiles(View *v) {
   Panel *d = &v->panel;
   if (!mt_ui_wave_browser(v->p)->open) { ui_closePanel(v); return; }
   free(d->bytes);
   d->bytes = NULL;
   memset(d->waves,0,sizeof d->waves);
   freeListing(&d->list);
   openWaves(v);
}
static void goUp(View *v) {
   char path[PATH_CAP];
   strcpy(path,v->panel.dir);
   char *sep = strrchr(path,'/');
#ifdef _WIN32
   if (sep && sep == path+2 && path[1] == ':') {
      if (!sep[1]) return;
      sep[1] = 0;
   } else
#endif
   if (!sep || sep == path) path[1] = 0;
   else *sep = 0;
   changeDir(v,path);
}
static void previewWave(View *v, bool play) {
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   if (!mt_ui_wave_play(v->p,play ? b->slot : -1,b->octave)) notice(v,"Preview is unavailable during offline rendering.");
}
static void editValue(Panel *d, int edit, const char *value) {
   d->edit = edit;
   d->selecting = true;
   snprintf(d->text,sizeof d->text,"%s",value);
}
static void startExport(View *v, int kind) {
   Panel *d = &v->panel;
   d->kind = kind;
   d->outgoing = mt_ui_export_make(v->p,kind,d->first,d->last);
   if (!d->outgoing) { message(v,"Could not prepare the SysEx file."); return; }
   exportReport(&d->report,d->outgoing);
   if (d->report.failed) { message(v,"Could not prepare the export review."); return; }
   if (!d->report.n) reportLine(&d->report,"No compatibility changes detected in the selected data.");
   switchPanel(v,D_REPORT);
   d->offset = 0;
}
static void readInput(View *v, const char *path) {
   Panel *d = &v->panel;
   size_t n = 0;
   uint8_t *bytes = readDump(path,&n);
   if (!bytes) { notice(v,"Choose a readable .syx file up to 64 MiB."); return; }
   if (d->fileKind == FILE_WAVE) {
      int first = -1;
      for (size_t i = 0; i + MT_WAVE_DUMP <= n; ++i) if (bytes[i] == 0xf0) {
         int k = mt_ui_wave_source(bytes+i,MT_WAVE_DUMP,NULL);
         if (k < 0 || k >= MT_WAVE_SLOTS) continue;
         d->waves[k] = bytes+i;
         if (first < 0) first = k;
         i += MT_WAVE_DUMP-1;
      }
      if (first < 0) { free(bytes); notice(v,"No DigiPRO waveforms found in this file."); return; }
      d->bytes = bytes;
      d->slot = first;
      switchPanel(v,D_WAVE_SOURCE);
      return;
   }
   MtImport *f = mt_ui_import_read(v->p,bytes,n);
   free(bytes);
   if (!f || !(f->count[0] + f->count[1] + f->count[2])) {
      free(f);
      notice(v,"No valid kits, patterns or DigiPRO waves in this file.");
      return;
   }
   switchPanel(v,D_IMPORT);
   d->incoming = f;
   d->group = f->count[0] ? MT_IN_KIT : f->count[1] ? MT_IN_PATTERN : MT_IN_WAVE;
   d->load = f->count[0] == 1 && !f->count[1] && !f->count[2];
   d->offset = 0;
   reviewPlan(v);
}
static void fileAction(View *v, bool confirmed) {
   Panel *d = &v->panel;
   bool save = d->fileKind == FILE_OUT;
   if (d->edit == E_FOLDER) {
#ifdef _WIN32
      for (char *p = d->text; *p; ++p) if (*p == '\\') *p = '/';
      if (strlen(d->text) < 3 || d->text[1] != ':' || d->text[2] != '/') { notice(v,"Enter a full folder path including the drive letter."); return; }
#else
      if (*d->text != '/') { notice(v,"Enter an absolute folder path."); return; }
#endif
      changeDir(v,d->text);
      return;
   }
   if (d->edit == E_NAME) { strcpy(d->name,d->text); d->edit = 0; }
   if (!*d->name || strpbrk(d->name,"/\\:") || strlen(d->name) >= PATH_CAP-5) {
      notice(v,"Enter a filename without a directory."); return;
   }
   if (save && !isSyx(d->name)) strcat(d->name,".syx");
   char path[PATH_CAP];
   if (!joinPath(path,d->dir,d->name)) { notice(v,"Choose a shorter file path."); return; }
   if (!save) { readInput(v,path); return; }
   if (!confirmed && fileExists(path)) { confirm(v,A_APPLY,0,"Replace the existing file at this location?"); return; }
   MtExport *f = d->outgoing;
   if (!writeFile(path,f ? f->bytes : d->bytes,f ? f->size : d->size,confirmed)) {
      notice(v,"Could not save this file. Check the folder and filename."); return;
   }
   bool stored = !f || mt_ui_export_store(v->p,f);
   leaveFiles(v);
   if (!stored) message(v,"File saved. The working kit changed during review and was left untouched.");
   else if (v->panel.mode) notice(v,"Waveform saved.");
}
static void applyDialog(View *v, bool confirmed) {
   Panel *d = &v->panel;
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   switch (d->mode) {
   case D_FILES: fileAction(v,confirmed); return;
   case D_REPORT:
      openFiles(v,FILE_OUT,d->kind == MT_SX_ONE_KIT ? "Mono Super Kit.syx" :
         d->kind == MT_SX_ONE_PATTERN ? "Mono Super Pattern.syx" : "Mono Super Bank.syx");
      return;
   case D_DEST:
      if (d->destination < 0) {
         if (!placeItems(d,d->slot)) { notice(v,"Not enough space. Choose an earlier starting point."); return; }
      } else d->incoming->item[d->group][d->destination].dest = d->slot;
      switchPanel(v,D_IMPORT);
      reviewPlan(v);
      return;
   case D_IMPORT:
      if (!d->valid) return;
      if (mt_ui_import_apply(v->p,d->incoming,d->load) > 0) { v->hasAt = 0; ui_closePanel(v); }
      else notice(v,"Nothing imported. Check whether a destination changed and reopen the file.");
      return;
   case D_WAVES:
      if (d->edit == E_WAVE) {
         if (mt_ui_wave_rename(v->p,b->slot,d->text)) d->edit = 0;
         else notice(v,"Use one to four printable ASCII characters.");
      }
      return;
   case D_WAVE_SOURCE: {
      char name[5];
      if (!confirmed && mt_ui_wave_info(v->p,b->slot,name,NULL)) {
         confirm(v,A_APPLY,0,"Replace this user waveform for all kits that use its slot?"); return;
      }
      if (!mt_ui_wave_replace(v->p,b->slot,d->waves[d->slot],MT_WAVE_DUMP)) { notice(v,"Could not replace the waveform."); return; }
      leaveFiles(v);
      if (b->automatic) previewWave(v,true);
      return;
   }
   case D_SLOTS: {
      const int slot = d->slot, op = d->operation;
      if (!confirmed && op != K_LINK && op != K_LOAD && mt_ui_kit_info(v->p,slot,NULL)) {
         confirm(v,A_APPLY,0,op == K_EMPTY ? "Clear this saved kit? The playing sound stays." :
                 "Replace this saved kit for every pattern that uses it?");
         return;
      }
      bool ok = op == K_LOAD ? mt_ui_kit_load(v->p,slot) : op == K_SAVE ? mt_ui_kit_save(v->p,slot) :
                op == K_EMPTY ? mt_ui_kit_clear(v->p,slot) : op == K_LINK ? mt_ui_link_kit(v->p,d->pattern,slot) :
                mt_ui_save_link(v->p,d->pattern,slot);
      if (ok) { v->hasAt = 0; ui_closePanel(v); }
      else notice(v,"The selected kit slot is unavailable.");
      return;
   }
   }
}
static void cancelPanel(View *v) {
   Panel *d = &v->panel;
   if (d->edit) { d->edit = 0; return; }
   if (d->mode == D_CONFIRM) switchPanel(v,d->prev);
   else if (d->mode == D_DEST) switchPanel(v,D_IMPORT);
   else if (d->mode == D_WAVE_SOURCE || d->mode == D_FILES) leaveFiles(v);
   else if (d->mode == D_WAVES && d->from >= 0) d->from = -1;
   else ui_closePanel(v);
}
static void selectWave(View *v, int k, bool twice) {
   Panel *d = &v->panel;
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   if (d->mode == D_WAVE_SOURCE) { if (d->waves[k]) d->slot = k; return; }
   d->edit = 0;
   if (d->from >= 0) {
      if (k != d->from && !mt_ui_wave_move(v->p,d->from,k)) { notice(v,"Could not move that waveform."); return; }
      d->from = -1;
   }
   b->slot = k;
   previewWave(v,twice || b->automatic);
}
static void scrollRows(Panel *d, int delta) {
   d->offset = MAX(0,MIN(d->offset + delta,d->maximum));
   d->hot = -1;
}
static void panelAction(View *v, int action, int arg, bool twice) {
   Panel *d = &v->panel;
   MtWaveBrowser *b = mt_ui_wave_browser(v->p);
   bool confirmed = action == A_YES;
   if (confirmed) {
      action = d->confirm;
      arg = d->arg;
      switchPanel(v,d->prev);
   }
   d->notice[0] = 0;
   d->hot = -1;
   v->dirty = true;
   switch (action) {
   case A_CLOSE: ui_closePanel(v); return;
   case A_BACK: case A_NO: cancelPanel(v); return;
   case A_APPLY: applyDialog(v,confirmed); return;
   case A_SIZE:
      ui_closePanel(v);
      if (!mt_ui_resize(v->p,arg)) message(v,"The host declined this editor size.");
      return;
   case A_DEFAULT: case A_PRECISE:
      ui_closePanel(v);
      if (!savePreferences(action == A_DEFAULT ? mt_ui_logical_width(v->p) : defaultWidth, mt_ui_precise_hidden() != (action == A_PRECISE)))
         message(v,"Could not save your editor preferences.");
      return;
   case A_EXTENDED:
      ui_closePanel(v);
      ui_endPin(v,false);
      mt_ui_set_extended(v->p,!mt_ui_extended(v->p));
      v->arpPage = 0;
      v->arpHover = v->arpAt = -1;
      for (int i = 0; i < P_LEVEL; ++i) v->params->get_info(v->p,(clap_id)i,&v->info[i]);
      return;
   case A_BEND: ui_closePanel(v); ui_pickBend(v,arg); return;
   case A_TRACK:
      if (arg%3 == 0) mt_ui_track_copy(v->p,d->track,arg/3);
      if (arg%3 == 1) mt_ui_track_paste(v->p,d->track,arg/3);
      if (arg%3 == 2) mt_ui_track_clear(v->p,d->track,arg/3);
      ui_closePanel(v);
      return;
   case A_KIT:
      switchPanel(v,D_SLOTS);
      d->operation = arg;
      d->slot = mt_ui_kit(v->p);
      return;
   case A_LINK_SAVE: d->operation = arg ? K_SAVE_LINK : K_LINK; return;
   case A_UNLINK: mt_ui_link_kit(v->p,d->pattern,-1); v->hasAt = 0; ui_closePanel(v); return;
   case A_SLOT:
      if (d->mode == D_BULK) {
         if (!d->range) { d->first = arg; if (arg > d->last) d->last = arg; }
         else { d->last = arg; if (arg < d->first) d->first = arg; }
         d->range = !d->range;
      } else d->slot = arg;
      return;
   case A_WAVES: openWaves(v); return;
   case A_EXPORT_WAVES:
      d->bytes = mt_ui_sysex_waves(v->p,&d->size);
      if (d->bytes) openFiles(v,FILE_OUT,"Mono Super Waves.syx");
      else message(v,"There are no user waveforms to export.");
      return;
   case A_CLEAR_WAVES:
      if (!confirmed) { confirm(v,action,0,"Remove all user waves from this project and restore the factory waves?"); return; }
      mt_ui_waves_erase(v->p);
      ui_closePanel(v);
      return;
   case A_WAVE: selectWave(v,arg,twice); return;
   case A_PREVIEW: previewWave(v,!mt_ui_wave_playing(v->p)); return;
   case A_AUTO: b->automatic = !b->automatic; previewWave(v,b->automatic); return;
   case A_OCTAVE: b->octave = arg; if (b->automatic || d->playing) previewWave(v,true); return;
   case A_LOAD: previewWave(v,false); openFiles(v,FILE_WAVE,""); return;
   case A_RENAME: {
      char name[5];
      if (mt_ui_wave_info(v->p,b->slot,name,NULL)) editValue(d,E_WAVE,name);
      return;
   }
   case A_MOVE: d->from = d->from < 0 ? b->slot : -1; return;
   case A_SAVE: {
      char filename[80];
      d->bytes = malloc(MT_WAVE_DUMP);
      if (!d->bytes || !mt_ui_wave_dump(v->p,b->slot,d->bytes)) {
         free(d->bytes); d->bytes = NULL; notice(v,"Waveform unavailable."); return;
      }
      d->size = MT_WAVE_DUMP;
      snprintf(filename,sizeof filename,"Mono Super Wave %02d.syx",b->slot+1);
      openFiles(v,FILE_OUT,filename);
      return;
   }
   case A_ERASE:
      if (!confirmed) { confirm(v,action,0,"Erase this user wave and restore the factory wave in its slot?"); return; }
      previewWave(v,false);
      mt_ui_wave_erase(v->p,b->slot);
      return;
   case A_IMPORT: openFiles(v,FILE_IN,""); return;
   case A_EXPORT: startExport(v,arg); return;
   case A_BULK: switchPanel(v,D_BULK); d->last = UI_PATTERNS-1; return;
   case A_TYPE:
      d->kind = arg;
      if (arg == MT_SX_ALL) { d->first = 0; d->last = UI_PATTERNS-1; }
      d->range = 0;
      return;
   case A_RANGE: d->range = arg; return;
   case A_GROUP: d->group = arg; d->offset = 0; return;
   case A_INCLUDE: d->incoming->include_kits = !d->incoming->include_kits; break;
   case A_LOAD_KIT: d->load = !d->load; return;
   case A_TOGGLE: {
      MtImportItem *r = &d->incoming->item[d->group][arg];
      r->selected = !r->selected;
      break;
   }
   case A_SELECT:
      for (int g = 0; g < MT_IN_KINDS; ++g) if (arg < 2 || d->group == g)
         for (int k = 0; k < UI_PATTERNS; ++k)
            if (d->incoming->item[g][k].version) d->incoming->item[g][k].selected = (arg & 1) != 0;
      break;
   case A_DEST:
      switchPanel(v,D_DEST);
      d->destination = arg;
      d->slot = arg < 0 ? 0 : d->incoming->item[d->group][arg].dest;
      return;
   case A_PLACE:
      if (!placeItems(d,arg)) notice(v,"Not enough free slots. The plan is unchanged.");
      break;
   case A_HOME: {
      char home[PATH_CAP];
      if (homeDir(home,false)) changeDir(v,home);
      return;
   }
   case A_UP: goUp(v); return;
   case A_EDIT:
      if (d->edit == arg) { if (arg == E_FOLDER) fileAction(v,false); return; }
      if (d->edit == E_NAME) strcpy(d->name,d->text);
      editValue(d,arg,arg == E_FOLDER ? d->dir : d->name);
      return;
   case A_FILE: {
      if (arg < 0 || arg >= d->list.count) return;
      Entry *e = &d->list.entries[arg];
      if (e->dir) {
         char path[PATH_CAP];
         if (joinPath(path,d->dir,e->name)) changeDir(v,path);
         return;
      }
      d->edit = 0;
      d->focus = arg;
      snprintf(d->name,sizeof d->name,"%s",e->name);
      if (twice && d->fileKind != FILE_OUT) fileAction(v,false);
      return;
   }
   case A_SCROLL: scrollRows(d,arg); return;
   default: return;
   }
   reviewPlan(v);
}
