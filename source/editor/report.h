/* Summarize the exact bytes being saved, including omitted rows and
 * chord pitches. The source project stays intact. SPDX-License-Identifier: GPL-3.0-only */
static void reportLine(Report *r, const char *format, ...) {
   if (r->failed) return;
   if (r->n >= r->cap) {
      int cap = r->cap ? 2 * r->cap : 16;
      void *v = realloc(r->lines, sizeof *r->lines * (size_t)cap);
      if (!v) { r->failed = true; return; }
      r->lines = v;
      r->cap = cap;
   }
   va_list args;
   va_start(args,format);
   vsnprintf(r->lines[r->n++],sizeof *r->lines,format,args);
   va_end(args);
}
static void reportSlots(Report *r, const char *what, uint64_t bits) {
   char slots[96] = "";
   for (int i = 0; i < 64; ++i) if ((bits >> i) & 1) {
      size_t n = strlen(slots);
      snprintf(slots+n,sizeof slots-n," %02d",i+1);
      if (strlen(slots) >= 72) { reportLine(r,"%s%s",what,slots); slots[0] = 0; }
   }
   if (*slots) reportLine(r,"%s%s",what,slots);
}
static void exportReport(Report *r, const MtExport *f) {
   if (f->extended)
      reportLine(r,"Extended Ranges saves positions only. The other controls and range switch stay in the project.");
   reportSlots(r,"Filter tracking amounts omitted on tracks",f->tracking);
   if (f->has_digipro) {
      reportLine(r,"DigiPRO waves travel separately. Use Export User Waveforms to copy the bank.");
      reportSlots(r,"User slots in use",f->used_waves);
   }
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const MtPatternReport *p = &f->pattern[k];
      if (!p->included) continue;
      char name[4];
      patternName(k,name);
      if (p->unlinked && p->used) reportLine(r,"%s   No link. The file assigns the playing kit %02d.",name,p->kit+1);
      if (p->missing) reportLine(r,"%s   Missing kit %02d. %s",name,p->kit+1,
         f->with_kits ? "The file includes a default kit." : "Only the kit number is saved.");
      if (p->unsaved) reportLine(r,"%s   Kit %02d has unsaved edits. Export it separately.",name,p->kit+1);
      if (p->locks > MT_SX_LOCKS) reportLine(r,"%s   The file keeps the first %d of %d lock rows.",name,MT_SX_LOCKS,p->locks);
      if (p->used && p->swing != p->file_swing) reportLine(r,"%s   Swing changes from %d%% to %d%%.",name,p->swing,p->file_swing);
      const int speed = (unsigned)p->speed[0] > 3 ? 0 : p->speed[0];
      for (int t = 0; t < SU_TRACKS; ++t) {
         if (p->speed[t] != speed || p->length[t] != p->length[0])
            reportLine(r,"%s   T%d changes from %d steps at %s to %d at %s.",name,t+1,p->length[t],
                       (unsigned)p->speed[t] < 6 ? kSpeed[p->speed[t]] : "?",p->length[0],kSpeed[speed]);
         if (p->rhythm & (1u << t)) reportLine(r,"%s   T%d omits ARP steps after step 16.",name,t+1);
         if (p->arp_len[t] != p->file_len[t] || p->arp_speed[t] != p->file_speed[t])
            reportLine(r,"%s   T%d ARP changes from %d steps / %d clocks to %d steps / %d clocks.",
               name,t+1,p->arp_len[t],p->arp_speed[t],p->file_len[t],p->file_speed[t]);
         static const char *pages[] = {"SYN","AMP","FILT","EFX","LFO1","LFO2","LFO3","MIDI"};
         for (int id = 0; id < 64; ++id) if ((p->dropped[t] >> id) & 1)
            reportLine(r,"%s   T%d omits %s %d %s%s.",name,t+1,pages[id/8],id%8+1,
               mt_ui_export_label(p->machine[t],id),(p->reserved[t] >> id) & 1 ? " (reserved)" : "");
      }
      if (p->notes <= MT_SX_CHORDS) continue;
      reportLine(r,"%s   The file keeps the first %d of %d extra chord notes.",name,MT_SX_CHORDS,p->notes);
      int i = 0;
      while (i < p->notes-MT_SX_CHORDS) {
         int where = p->omitted[i] & 511;
         char pitches[90] = "";
         while (i < p->notes-MT_SX_CHORDS && (p->omitted[i] & 511) == where && strlen(pitches) < 75) {
            int pitch = p->omitted[i++] >> 9;
            size_t n = strlen(pitches);
            snprintf(pitches+n,sizeof pitches-n," %s%d",kNotes[pitch%12],pitch/12-1);
         }
         reportLine(r,"%s   T%d step %02d omits%s.",name,(where >> 6)+1,(where & 63)+1,pitches);
      }
   }
}
