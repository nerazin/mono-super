/* SysEx files for Mono Super. Included by mono_track_super.h.
 * SPDX-License-Identifier: GPL-3.0-only */

/* One bounded allocation per open file. Decode before showing any
 * controls. The review never sends MIDI commands, takes a kit, or needs
 * a pointer to a plug-in that the host could remove in a modal loop. */
_Static_assert((int)MT_KITS == UI_PATTERNS && (int)MT_WAVE_SLOTS <= UI_PATTERNS, "slot maps");
typedef struct {
   MtImport view;
   uint8_t kit[MT_KITS][MX_KIT_SIZE], pattern[UI_PATTERNS][MX_PATTERN_SIZE];
   int size[2][UI_PATTERNS];   /* valid short dumps overwrite a prefix */
   uint8_t wave[MT_WAVE_SLOTS][MX_WAVE_BYTES];
   char name[MT_WAVE_SLOTS][4];
} SuImportFile;

static bool su_import_decode(SuImportFile *f, const uint8_t *m, int n) {
   const int id = mx_id(m, n);
   if (id != MX_KIT && id != MX_PATTERN && id != MX_WAVE) return false;
   for (int j = 7; j < n-1; ++j) if (m[j] & 0x80) return false;
   const int kind = id == MX_PATTERN ? MT_IN_PATTERN : id == MX_KIT ? MT_IN_KIT : MT_IN_WAVE;
   int k;
   MtImportItem row = {.selected = true, .kit = -1};
   if (id == MX_WAVE) {
      k = mt_ui_wave_source(m, (size_t)n, row.name);
      if (k < 0) return false;
      memcpy(f->name[k], m+10, 4);
      su_wave_unpack(m, f->wave[k]);
      row.version = 1;
   } else {
      uint8_t image[MX_PATTERN_SIZE] = {0};
      const int cap = id == MX_KIT ? MX_KIT_SIZE : MX_PATTERN_SIZE;
      const int size = mx_open(m, n, &row.version, &k, image, cap);
      if (size <= 0 || k >= UI_PATTERNS) return false;
      if (id == MX_KIT) {
         if (row.version != MX_KIT_VERSION) return false;
         su_kit_name(image, row.name);
         memcpy(f->kit[k], image, (size_t)size);
      } else {
         if (row.version < 2 || row.version > MX_PATTERN_VERSION) return false;
         row.keep_link = size <= XP_KIT;
         if (!row.keep_link && image[XP_KIT] < MT_KITS) row.kit = image[XP_KIT];
         if (size > XP_LENGTH) row.steps = image[XP_LENGTH] < 2 ? 2 : image[XP_LENGTH] > UI_STEPS ? UI_STEPS : image[XP_LENGTH];
         memcpy(f->pattern[k], image, (size_t)size);
      }
      f->size[kind][k] = size;
      if (size < cap) ++f->view.partial;
   }
   row.dest = k;
   if (f->view.item[kind][k].version) ++f->view.repeats;
   else ++f->view.count[kind];
   f->view.item[kind][k] = row;   /* last valid dump of a slot wins */
   return true;
}

MtImport *mt_ui_import_read(const clap_plugin_t *p, const uint8_t *bytes, size_t size) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || !bytes || !size) return NULL;
   SuImportFile *f = calloc(1, sizeof *f);
   if (!f) return NULL;
   MtImport *v = &f->view;
   for (size_t at = 0; at < size;) {
      if (bytes[at++] != 0xf0) continue;
      const size_t start = at-1;
      while (at < size && bytes[at] != 0xf7 && bytes[at] != 0xf0) ++at;
      if (at == size || bytes[at] != 0xf7) { ++v->skipped; continue; }
      ++at;
      if (at-start > SU_SYSEX_OUT || !su_import_decode(f, bytes+start, (int)(at-start))) ++v->skipped;
   }
   v->playing = u->kit_at;
   v->current = atomic_load(&u->track[0]->ui.cur);
   for (int k = 0; k < UI_PATTERNS; ++k) {
      v->occupied[MT_IN_KIT][k] = mt_ui_kit_info(p, k, v->kit_name[k]);
      v->occupied[MT_IN_PATTERN][k] = mt_ui_pattern_occupied(p, k);
      v->links[k] = mt_ui_pattern_kit(p, k);
      if (k < MT_WAVE_SLOTS) v->occupied[MT_IN_WAVE][k] = u->wave[k] != NULL;
   }
   v->include_kits = true;
   return v;
}

/* Index incoming links by source. A swap 01 -> 02, 02 -> 01 must
 * resolve each link once, never feed a destination back into the map.
 * An unselected kit retains its number. Do not silently attach a
 * different incoming kit to an unresolved reference at that number. */
bool mt_ui_import_map(const MtImport *v, MtImportMap *m) {
   if (!v || !m || v->current < 0 || v->current >= UI_PATTERNS || v->playing < 0 || v->playing >= MT_KITS) return false;
   memset(m, 0, sizeof *m);
   memset(m->source, -1, sizeof m->source);
   memset(m->link, -1, sizeof m->link);
   m->load = m->collision = -1;
   m->referenced[v->playing] = true;
   int single = -1;
   bool valid = true;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const MtImportItem *r = &v->item[MT_IN_PATTERN][k];
      if (r->version && r->selected && r->kit >= 0 && r->kit < MT_KITS && v->include_kits) m->needed[r->kit] = true;
   }
   for (int g = 0; g < MT_IN_KINDS; ++g) {
      for (int k = 0; k < UI_PATTERNS; ++k) {
         const MtImportItem *r = &v->item[g][k];
         if (!r->version || !(r->selected || (g == MT_IN_KIT && m->needed[k]))) continue;
         const int dst = r->dest;
         if (dst < 0 || dst >= UI_PATTERNS || (g == MT_IN_WAVE && (k >= MT_WAVE_SLOTS || dst != k))) {
            m->conflict[g][k] = true;
            valid = false;
            continue;
         }
         const int prev = m->source[g][dst];
         if (prev >= 0) {
            m->conflict[g][k] = m->conflict[g][prev] = true;
            valid = false;
         }
         m->source[g][dst] = k;
         if (g == MT_IN_KIT) single = dst;
         ++m->count[g];
         ++m->total;
         if (v->occupied[g][dst]) ++m->replacements;
      }
   }
   if (!m->total) return false;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const int old = v->links[k];
      if (old >= 0 && old < MT_KITS && m->source[MT_IN_PATTERN][k] < 0) {
         m->referenced[old] = true;
         if (m->source[MT_IN_KIT][old] >= 0) ++m->affected;
      }
      const MtImportItem *r = &v->item[MT_IN_PATTERN][k];
      if (!r->version || !r->selected) continue;
      if (r->keep_link && (unsigned)r->dest < UI_PATTERNS) {
         const int link = m->link[k] = v->links[r->dest];
         if ((unsigned)link < MT_KITS) {
            m->referenced[link] = true;
            if (m->source[MT_IN_KIT][link] >= 0) ++m->affected;
            else if (!v->occupied[MT_IN_KIT][link]) { m->missing[k] = true; ++m->unresolved; }
            else m->existing[k] = true;
         }
         continue;
      }
      if (r->kit < 0) continue;
      const int original = r->kit;
      if (original >= MT_KITS) return false;
      const MtImportItem *kit = &v->item[MT_IN_KIT][original];
      const bool included = kit->version && (kit->selected || m->needed[original]);
      const int dest = included ? kit->dest : original;
      if (dest < 0 || dest >= MT_KITS) continue;  /* already marked invalid */
      m->link[k] = dest;
      if (!included) m->referenced[dest] = true;
      if (!included && m->source[MT_IN_KIT][dest] >= 0) {
         m->conflict[MT_IN_PATTERN][k] = m->conflict[MT_IN_KIT][m->source[MT_IN_KIT][dest]] = true;
         if (m->collision < 0) m->collision = dest;
         valid = false;
      } else if (!included && !v->occupied[MT_IN_KIT][dest]) {
         m->missing[k] = true;
         ++m->unresolved;
      } else if (!included) m->existing[k] = true;
   }
   /* A single kit file plays that kit. For a bank, give the current
    * pattern's link priority, then refresh a replaced working slot. */
   const int now = m->source[MT_IN_PATTERN][v->current];
   if (m->count[MT_IN_KIT] == 1) m->load = single;
   else if (m->source[MT_IN_KIT][v->playing] >= 0) m->load = v->playing;
   if (now >= 0 && m->link[now] >= 0 && !m->missing[now]) {
      const int k = m->link[now];
      if (m->source[MT_IN_KIT][k] >= 0 || k != v->playing) m->load = k;
      else m->load = -1;
   }
   return valid;
}

/* Build every replacement first. Reserve tails and wave storage before
 * modifying any project data, so a failed allocation cannot leave a
 * partially imported bank. Empty reserved storage is never serialized. */
static bool su_import_pattern(const Super *u, const SuImportFile *f, int src, int dst, int link, uint8_t *image) {
   const int n = f->size[MT_IN_PATTERN][src];
   if (n < MX_PATTERN_SIZE) su_pat_image(u, dst, image);
   memcpy(image, f->pattern[src], (size_t)n);
   const int version = f->view.item[MT_IN_PATTERN][src].version;
   if (version < MX_PATTERN_VERSION) mx_pattern_upgrade(image, version);
   if (link >= 0 || f->view.item[MT_IN_PATTERN][src].keep_link) image[XP_KIT] = link < 0 ? SU_NO_KIT : (uint8_t)link;
   if (image[XP_CHORDS] <= UI_CHORD) return true;
   for (int t = 0; t < SU_TRACKS; ++t) {
      uint8_t notes[UI_CHORD_MAX];
      uint64_t mask = mx_mask(image + XP_CHORD + 8*t);
      for (int st = 0; mask; ++st, mask >>= 1)
         if ((mask & 1) && su_image_chord(image, t, st, notes) > UI_CHORD) {
            if (!reserve_chords(&u->track[t]->ui.pat[dst])) return false;
            break;
         }
   }
   return true;
}

int mt_ui_import_apply(const clap_plugin_t *p, const MtImport *v, bool load) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   MtImportMap map;
   if (!u || !mt_ui_import_map(v, &map)) return 0;
   const SuImportFile *f = (const SuImportFile *)v;
   uint8_t *ready[UI_PATTERNS] = {0};
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const int src = map.source[MT_IN_PATTERN][k];
      if (src < 0) continue;
      if (!v->occupied[MT_IN_PATTERN][k] && mt_ui_pattern_occupied(p, k)) goto cancel;
      if (v->item[MT_IN_PATTERN][src].keep_link && v->links[k] != mt_ui_pattern_kit(p,k)) goto cancel;
      if (map.existing[src] && !u->kit_has[map.link[src]]) goto cancel;
      ready[k] = malloc(MX_PATTERN_SIZE);
      if (!ready[k] || !su_import_pattern(u, f, src, k, map.link[src], ready[k])) goto cancel;
   }
   for (int k = 0; k < MT_KITS; ++k)
      if (map.source[MT_IN_KIT][k] >= 0 && !v->occupied[MT_IN_KIT][k] && u->kit_has[k]) goto cancel;
   for (int k = 0; k < MT_WAVE_SLOTS; ++k)
      if (map.source[MT_IN_WAVE][k] >= 0 && ((!v->occupied[MT_IN_WAVE][k] && u->wave[k]) || !su_wave_reserve(u,k))) goto cancel;

   const int play = load ? map.load : -1;
   su_kit_enter(u);
   if (play >= 0 && (u->kit_at != v->playing || atomic_load(&u->track[0]->ui.cur) != v->current ||
                    (map.source[MT_IN_KIT][play] < 0 && !u->kit_has[play]))) {
      su_kit_leave(u);
      goto cancel;
   }
   for (int k = 0; k < MT_KITS; ++k) {
      const int src = map.source[MT_IN_KIT][k];
      if (src < 0) continue;
      if (!u->kit_has[k] && f->size[MT_IN_KIT][src] < MX_KIT_SIZE) su_kit_new(u->kit[k]);
      memcpy(u->kit[k], f->kit[src], (size_t)f->size[MT_IN_KIT][src]);
      u->kit_has[k] = 1;
   }
   for (int k = 0; k < UI_PATTERNS; ++k) {
      if (!ready[k]) continue;
      free(u->pat_raw[k]);
      u->pat_raw[k] = ready[k];
      su_list_bytes(u, k);
      su_pat_take(u, k, ready[k]);
   }
   if (map.count[MT_IN_WAVE]) {
      su_wave_enter(u);
      for (int k = 0; k < MT_WAVE_SLOTS; ++k)
         if (map.source[MT_IN_WAVE][k] >= 0) su_wave_write(u, k, f->name[k], f->wave[k]);
      su_wave_leave(u);
   }
   if (play >= 0) {
      su_kit_take(u, play);
      atomic_store(&u->pat_played, v->current);
   } else if (ready[v->current]) su_keep_working_kit(u, v->current);
   su_kit_leave(u);
#ifndef MT_CHECK
   if (map.count[MT_IN_PATTERN] && u->gui) mt_gui_loaded(u->track[u->shown]->gui);
#endif
   if (play >= 0 || map.count[MT_IN_WAVE]) su_refresh_editor(u);
   su_state_changed(u, "Import SysEx");
   return map.total;
cancel:
   for (int k = 0; k < UI_PATTERNS; ++k) free(ready[k]);
   return 0;
}

int mt_ui_sysex_import(const clap_plugin_t *p, const uint8_t *bytes, size_t n) {
   MtImport *file = mt_ui_import_read(p, bytes, n);
   if (!file) return 0;
   const int taken = mt_ui_import_apply(p, file, true);
   free(file);
   return taken;
}
