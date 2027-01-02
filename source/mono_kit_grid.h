/* One in-editor kit chooser for AppKit, Win32 and X11. The host can
 * detach or restore a project without unwinding a modal event loop.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
enum { K_LOAD, K_SAVE, K_EMPTY, K_LINK, K_SAVE_LINK };
enum { KG_CLOSE = MT_KITS, KG_APPLY, KG_LINK, KG_SAVE_LINK, KG_UNLINK, KG_CANCEL,
       KG_LEFT, KG_RIGHT, KG_UP, KG_DOWN, KG_BACK, KG_DIGIT };
typedef struct {
   int op, slot, pattern, hover, number, digits;
   bool confirm, failed;
   double typed;
} KitGrid;
typedef struct { int x,y,w,h; } KitRect;
static void kitFill(void *g, KitRect r, unsigned color, double alpha, int radius);
static void kitOutline(void *g, KitRect r);
static void kitText(void *g, KitRect r, const char *s, int size, unsigned color, bool center);

static KitGrid kitGrid(const clap_plugin_t *p, int op, int pattern) {
   int slot = op == K_LINK ? mt_ui_pattern_kit(p,pattern) : -1;
   return (KitGrid){.op=op,.pattern=pattern,.slot=slot >= 0 ? slot : mt_ui_kit(p),.hover=-1};
}
static KitRect kitBox(int action) {
   switch (action) {
   case KG_CLOSE: return (KitRect){1034,40,112,26};
   case KG_APPLY: return (KitRect){968,476,177,31};
   case KG_CANCEL: return (KitRect){822,476,134,31};
   case KG_LINK: return (KitRect){222,80,145,27};
   case KG_SAVE_LINK: return (KitRect){375,80,185,27};
   case KG_UNLINK: return (KitRect){568,80,188,27};
   default: return (KitRect){222 + (action%16)*58,124 + (action/16)*37,53,32};
   }
}
static int kitHit(const KitGrid *k, double x, double y) {
   for (int i = 0; i <= KG_CANCEL; ++i) {
      if (k->confirm && i != KG_CANCEL && i != KG_APPLY && i != KG_CLOSE) continue;
      if (!k->confirm && i == KG_CANCEL) continue;
      if (i >= KG_LINK && i <= KG_UNLINK && k->op < K_LINK) continue;
      KitRect r = kitBox(i);
      if (x >= r.x && x < r.x+r.w && y >= r.y && y < r.y+r.h) return i;
   }
   return -1;
}
static bool kitValid(const KitGrid *k) {
   return !k->digits || (k->number >= 1 && k->number <= MT_KITS);
}
static bool kitCanApply(const KitGrid *k, bool saved) {
   return kitValid(k) && (saved || k->op == K_SAVE || k->op == K_SAVE_LINK);
}
/* True closes the panel. Until an explicit confirmation, selection,
 * typing and arrow keys leave both the project and undo stack alone. */
static bool kitAction(KitGrid *k, const clap_plugin_t *p, int action, double now) {
   if (action < 0) return false;
   if (action == KG_CLOSE) return true;
   if (action == KG_CANCEL) {
      if (!k->confirm) return true;
      k->confirm = false;
      k->hover = -1;
      return false;
   }
   if (k->confirm && action != KG_APPLY) return false;
   k->failed = false;
   k->hover = -1;
   if (action == KG_APPLY) {
      const int slot = k->slot, op = k->op;
      const bool saved = mt_ui_kit_info(p,slot,NULL);
      if (!kitCanApply(k,saved)) return false;
      if (!k->confirm && saved && (op == K_EMPTY || op == K_SAVE || op == K_SAVE_LINK)) {
         k->confirm = true;
         return false;
      }
      if (op == K_LOAD ? mt_ui_kit_load(p,slot) : op == K_SAVE ? mt_ui_kit_save(p,slot) :
          op == K_EMPTY ? mt_ui_kit_clear(p,slot) : op == K_LINK ? mt_ui_link_kit(p,k->pattern,slot) :
          mt_ui_save_link(p,k->pattern,slot)) return true;
      k->confirm = false;
      k->failed = true;
   } else if (action == KG_UNLINK && k->op >= K_LINK) {
      if (mt_ui_link_kit(p,k->pattern,-1)) return true;
      k->failed = true;
   } else if (action >= KG_DIGIT || action == KG_BACK) {
      if (action == KG_BACK) {
         if (k->digits) { --k->digits; k->number /= 10; }
      } else {
         if (now-k->typed > 1) k->digits = k->number = 0;
         if (k->digits < 4) { ++k->digits; k->number = 10*k->number + action-KG_DIGIT; }
      }
      k->typed = now;
      if (k->digits && kitValid(k)) k->slot = k->number-1;
   } else {
      k->digits = k->number = 0;
      if (action < MT_KITS) k->slot = action;
      if (action == KG_LINK || action == KG_SAVE_LINK) k->op = action == KG_LINK ? K_LINK : K_SAVE_LINK;
      if (action >= KG_LEFT && action <= KG_DOWN) {
         const int slot = k->slot + (int[]){-1,1,-16,16}[action-KG_LEFT];
         if ((unsigned)slot < MT_KITS) k->slot = slot;
      }
   }
   return false;
}
static void kitButton(void *g, const KitGrid *k, int action, const char *title, bool on, bool enabled, bool dot) {
   const bool hot = enabled && action == k->hover;
   KitRect r = kitBox(action);
   kitFill(g,r,hot ? VALUE : on ? NOTE : LINE,enabled || on ? 1 : .45,4);
   kitText(g,r,title,11,hot || on ? DARK : enabled ? VALUE : MUTED,true);
   if (dot) kitFill(g,(KitRect){r.x+r.w-9,r.y+4,5,5},on || hot ? DARK : NOTE,1,3);
}
static void kitDraw(void *g, const KitGrid *k, const clap_plugin_t *p) {
   static const char *const titles[] = {"LOAD KIT","SAVE KIT AS","CLEAR KIT","LINK KIT","SAVE AND LINK"};
   const bool link = k->op >= K_LINK;
   const int current = mt_ui_kit(p);
   const int linked = link ? mt_ui_pattern_kit(p,k->pattern) : -1;
   char line[160], name[MT_KIT_NAME+1] = {0};
   const bool used = mt_ui_kit_info(p,k->slot,name);
   kitFill(g,(KitRect){0,0,MT_GUI_W,MT_GUI_H},0,.68,0);
   KitRect frame = {198,24,972,504};
   kitFill(g,frame,PANEL,1,10);
   kitOutline(g,frame);
   if (link) snprintf(line,sizeof line,"%s    %c%02d",titles[k->op],'A'+k->pattern/16,k->pattern%16+1);
   else snprintf(line,sizeof line,"%s",titles[k->op]);
   kitText(g,(KitRect){222,42,780,23},line,16,VALUE,false);
   kitButton(g,k,KG_CLOSE,k->confirm ? "CLOSE" : "CLOSE  ESC",false,true,false);
   if (link) {
      kitButton(g,k,KG_LINK,"LINK SAVED KIT",k->op == K_LINK,!k->confirm,false);
      kitButton(g,k,KG_SAVE_LINK,"SAVE PLAYING + LINK",k->op == K_SAVE_LINK,!k->confirm,false);
      kitButton(g,k,KG_UNLINK,"KEEP CURRENT / UNLINK",false,!k->confirm,false);
      if (linked < 0) strcpy(line,"Unlinked");
      else snprintf(line,sizeof line,"Linked to kit %02d%s",linked+1,mt_ui_kit_info(p,linked,NULL) ? "" : " (missing)");
      kitText(g,(KitRect){784,83,345,20},line,12,NOTE,false);
   } else {
      kitText(g,(KitRect){222,85,900,20},"Select a slot or type 1–128. Blue dots mark saved kits.",12,VALUE,false);
   }
   for (int i = 0; i < MT_KITS; ++i) {
      snprintf(line,sizeof line,"%02d",i+1);
      kitButton(g,k,i,line,k->slot == i && kitValid(k),!k->confirm,mt_ui_kit_info(p,i,NULL));
   }
   if (!kitValid(k)) snprintf(line,sizeof line,"%d    Enter a kit number from 1 to 128.",k->number);
   else snprintf(line,sizeof line,"Kit %02d    %s%s",k->slot+1,used ? (*name ? name : "Saved") :
                 k->slot == linked ? "Missing" : "Empty",k->slot == current ? "    /    Playing" : "");
   kitText(g,(KitRect){222,430,890,22},line,13,kitValid(k) ? VALUE : LOCK,false);
   const char *hint = "Use the arrow keys to move and Enter to confirm.";
   unsigned color = MUTED;
   if (k->confirm) {
      hint = k->op == K_EMPTY ? "Clear this saved kit? The playing sound stays." :
                                "Replace this saved kit for every pattern that uses it?";
      color = LOCK;
      kitButton(g,k,KG_CANCEL,"CANCEL  ESC",false,true,false);
   } else if (k->failed) { hint = "The selected slot is unavailable."; color = LOCK; }
   else if (link) hint = mt_ui_pattern_trigs(p,k->pattern) ?
      "The link takes effect on the next selection." : "Empty pattern. Use NOW to recall.";
   else if (k->op == K_LOAD) hint = "Loading replaces any unsaved changes to the playing kit.";
   else if (k->op == K_EMPTY) hint = "Clearing a saved kit leaves the playing sound unchanged.";
   kitText(g,(KitRect){222,458,742,18},hint,11,color,false);
   bool can = kitCanApply(k,used);
   kitButton(g,k,KG_APPLY,k->confirm ? (k->op == K_EMPTY ? "CONFIRM CLEAR" : "REPLACE KIT") :
             titles[k->op],can,can,false);
}
