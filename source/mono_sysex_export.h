/* SysEx files for Mono Super. Included by mono_track_super.h.
 * SPDX-License-Identifier: GPL-3.0-only */

_Static_assert((int)XP_LOCK_SLOTS == MT_SX_LOCKS && (int)XP_CHORD_MAX == MT_SX_CHORDS, "file limits");
_Static_assert(MX_MESSAGE(MX_PATTERN_SIZE) <= MT_UI_SYSEX, "the editor's room for a dump");
typedef struct {
   MtExport view;
   uint8_t working[MX_KIT_SIZE];
} SuExportFile;

void mt_ui_export_free(MtExport *file) {
   if (!file) return;
   for (int k = 0; k < UI_PATTERNS; ++k) free(file->pattern[k].omitted);
   free(file->bytes);
   free(file);
}

const char *mt_ui_export_label(int machine, int id) {
   if (id < 0 || id >= 64 || (id < P_AMP && (machine < 0 || machine >= MT_MACHINES))) return "";
   return dest_name(machine, id/8+1, id%8);
}

static int su_export_machine(const uint8_t *kit, int t) {
   if (kit) for (int m = 0; m < MT_MACHINES; ++m)
      if (mk_unit_machine[m] == kit[XK_MACHINE+t]) return m;
   return -1;
}

static bool su_wave_selector(int machine, int id) {
   return (machine == MT_DDRW && (id == 0 || id == 2)) || (machine == MT_DENS && id == 3);
}
static void su_export_wave(MtExport *v, int pos) {
   if (pos < 128) v->used_waves |= v->user_waves & (UINT64_C(1) << (pos / 2));
}
static void su_export_kit_waves(MtExport *v, const uint8_t *kit) {
   if (!kit || !v->user_waves) return;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int machine = su_export_machine(kit, t);
      for (int i = 0; i < 4; ++i) if (su_wave_selector(machine, i)) {
         v->has_digipro = true;
         su_export_wave(v, kit[XK_PAGES + XK_PER*t + i]);
      }
   }
}

/* Inspect exactly the slots that made it to the wire, including MIDI
 * reservations in the running index. Automation and LFOs can also move
 * a wave selector, so distinguish known references from the whole bank. */
static void su_export_details(MtExport *v, MtPatternReport *r, const uint8_t *b, const uint8_t *kit) {
   int slot = 0;
   r->file_swing = 50 + b[XP_AMOUNT+3];
   r->swing = v->wide ? 20 + 2*b[XP_AMOUNT+3] : r->file_swing;
   su_export_kit_waves(v, kit);
   for (int t = 0; t < SU_TRACKS; ++t) {
      r->machine[t] = su_export_machine(kit, t);
      r->file_speed[t] = 1 + b[XP_ARP_SPEED+t];
      r->file_len[t] = b[XP_ARP_LENGTH+t];
      r->arp_speed[t] = v->wide ? xr_clocks(r->file_speed[t]-1) : r->file_speed[t];
      r->arp_len[t] = v->wide ? xr_arp_len(r->file_len[t]-1) : r->file_len[t];
      for (int i = 0; i < 64; ++i) {
         if (!(b[XP_SLOTS+8*t+i/8] >> (i%8) & 1)) continue;
         if (su_wave_selector(r->machine[t], i))
            for (int st = 0; st < UI_STEPS; ++st) su_export_wave(v, b[XP_LOCKS + UI_STEPS*slot + st]);
         ++slot;
      }
   }
}

/* Save panels and compatibility alerts can stay open across pattern
 * changes. Freeze the working kit, links, bytes and report as one file.
 * No host callbacks, saves or undo steps during this operation. */
MtExport *mt_ui_export_make(const clap_plugin_t *p, int what, int lo, int hi) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || what < MT_SX_ALL || what > MT_SX_ONE_PATTERN) return NULL;
   if (what == MT_SX_ALL) { lo = 0; hi = UI_PATTERNS-1; }
   if (what == MT_SX_ONE_PATTERN) lo = hi = atomic_load(&s->ui.cur);
   if (what == MT_SX_ONE_KIT) lo = hi = 0;   /* working kit, resolved below */
   if (lo < 0 || hi < lo || hi >= UI_PATTERNS) return NULL;
   const bool patterns = what != MT_SX_KITS && what != MT_SX_ONE_KIT;
   const bool with_kits = what != MT_SX_PATTERNS && what != MT_SX_ONE_PATTERN;
   const size_t count = (size_t)(hi-lo+1);
   const size_t cap = count * ((patterns ? MX_MESSAGE(MX_PATTERN_SIZE) : 0) + (with_kits ? MX_MESSAGE(MX_KIT_SIZE) : 0));
   SuExportFile *f = calloc(1, sizeof *f);
   if (!f) return NULL;
   MtExport *v = &f->view;
   v->bytes = malloc(cap);
   if (!v->bytes) { free(f); return NULL; }
   bool kits[MT_KITS];
   unsigned revision;
   do {
      revision = su_kit_snapshot(u, f->working);
      v->playing = u->kit_at;
      su_kit_walk(u, f->working, false);
      memset(kits, 0, sizeof kits);
      if (what == MT_SX_ONE_KIT) kits[v->playing] = true;
      for (int k = lo; k <= hi; ++k) {
         if (what == MT_SX_ALL || what == MT_SX_KITS) kits[k] = true;
         if (!patterns) continue;
         MtPatternReport *r = &v->pattern[k];
         r->included = true;
         const int link = mt_ui_pattern_kit(p, k);
         r->unlinked = link < 0;
         r->kit = r->unlinked ? v->playing : link;
         if (what == MT_SX_PAT_KITS) kits[r->kit] = true;
      }
      atomic_thread_fence(memory_order_acquire);
   } while (revision != atomic_load(&u->kit_revision));
   v->store = kits[v->playing];
   v->with_kits = with_kits;
   v->extended = mt_ui_extended(p);
   v->wide = expanded(s);
   if (v->wide)
      for (int t = 0; t < SU_TRACKS; ++t)
         if (atomic_load(&u->tracking[t][0]) != 100 || atomic_load(&u->tracking[t][1]) != 100)
            v->tracking |= 1u << t;
   for (int k = 0; k < MT_WAVE_SLOTS; ++k)
      if (u->wave[k]) v->user_waves |= UINT64_C(1) << k;
   uint8_t mem[MX_PATTERN_SIZE], runs[2 * MX_PATTERN_SIZE];
   for (int k = 0; k < MT_KITS; ++k) if (kits[k]) {
      const uint8_t *kit = k == v->playing ? f->working : u->kit_has[k] ? u->kit[k] : NULL;
      su_export_kit_waves(v, kit);
      if (!kit) { su_kit_new(mem); kit = mem; }
      v->size += (size_t)mx_dump(MX_KIT, MX_KIT_VERSION, k, kit, MX_KIT_SIZE, v->bytes+v->size, runs);
   }
   for (int k = lo; patterns && k <= hi; ++k) {
      MtPatternReport *r = &v->pattern[k];
      const int n = r->kit;
      const uint8_t *kit = n == v->playing && v->store ? f->working : u->kit_has[n] ? u->kit[n] : NULL;
      r->used = mt_ui_pattern_occupied(p,k);
      r->missing = !kit && r->used;
      r->unsaved = r->used && n == v->playing && !v->store && kit && memcmp(f->working,kit,MX_KIT_SIZE);
      if (u->pat_raw[k]) memcpy(mem, u->pat_raw[k], MX_PATTERN_SIZE); else mx_pattern_clear(mem);
      su_fill_pattern(u, k, mem, r);
      if (r->notes > XP_CHORD_MAX && !r->omitted) { mt_ui_export_free(v); return NULL; }
      if (!kit && n == v->playing) kit = f->working;
      su_export_details(v, r, mem, kit);
      if (r->unsaved) su_export_kit_waves(v, f->working);
      v->size += (size_t)mx_dump(MX_PATTERN, MX_PATTERN_VERSION, k, mem, MX_PATTERN_SIZE, v->bytes+v->size, runs);
   }
   return v;
}

bool mt_ui_export_store(const clap_plugin_t *p, const MtExport *file) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || !file) return false;
   if (!file->store) return true;
   const SuExportFile *f = (const SuExportFile *)file;
   uint8_t now[MX_KIT_SIZE];
   su_kit_prepare(u, now);
   const bool same = u->kit_at == file->playing && !memcmp(now, f->working, MX_KIT_SIZE);
   if (same) su_kit_store(u, file->playing, now);
   su_kit_leave(u);
   if (same) su_state_changed(u, "Save Kit");
   return same;
}

/* Direct (non-modal) file requests retain the same post-save behavior. */
int mt_ui_sysex_kit(const clap_plugin_t *p, uint8_t *out) {
   MtExport *f = mt_ui_export_make(p, MT_SX_ONE_KIT, 0, 0);
   if (!f) return 0;
   const int size = (int)f->size;
   memcpy(out, f->bytes, f->size);
   mt_ui_export_store(p, f);
   mt_ui_export_free(f);
   return size;
}
uint8_t *mt_ui_sysex_bulk(const clap_plugin_t *p, int what, int lo, int hi, size_t *size) {
   *size = 0;
   if (what < MT_SX_ALL || what > MT_SX_PATTERNS) return NULL;
   MtExport *f = mt_ui_export_make(p, what, lo, hi);
   if (!f) return NULL;
   mt_ui_export_store(p, f);
   uint8_t *bytes = f->bytes;
   *size = f->size;
   f->bytes = NULL;
   mt_ui_export_free(f);
   return bytes;
}
