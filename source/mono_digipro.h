/* DigiPRO Manager for Mono Super. Included by mono_track_super.h.
 * SPDX-License-Identifier: GPL-3.0-only */

/* The kit and its locks address slots. Only user data travels. The
 * factory wave under each slot always stays at its original address. */
static bool su_wave_slot(int k) { return k >= 0 && k < MT_WAVE_SLOTS; }

MtWaveBrowser *mt_ui_wave_browser(const clap_plugin_t *p) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   return u ? &u->browser : NULL;
}

bool mt_ui_wave_info(const clap_plugin_t *p, int k, char label[5], float *cycle) {
   const Plugin *s = p->plugin_data;
   if (!s->super || !su_wave_slot(k)) return false;
   char name[5];
   snprintf(label, 5, "%s", wave_title(s, k, name));
   if (cycle)
      for (int i = 0; i < MT_WAVE_CYCLE; ++i)
         cycle[i] = dp_bank_at(s->waves, DP_BANK + 2048 * k + i) / 8388608.0f;
   return s->waves[k] != NULL;
}

int mt_ui_wave_source(const uint8_t *msg, size_t n, char label[5]) {
   if (!msg || n != MX_WAVE_MESSAGE || mx_id(msg, (int)n) != MX_WAVE || !su_wave_ok(msg, (int)n)) return -1;
   for (size_t i = 7; i + 1 < n; ++i) if (msg[i] & 0x80) return -1;
   if (label) wave_label((const char *)msg + 10, label);
   return msg[9];
}

bool mt_ui_wave_dump(const clap_plugin_t *p, int k, uint8_t out[MT_WAVE_DUMP]) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   return u && su_wave_slot(k) && u->wave[k] && out && su_wave_dump(u, k, out) == MX_WAVE_MESSAGE;
}

static void su_wave_changed(Super *u, const char *what) {
   /* Rescan the two sets of parameter names without replacing the open
    * editor. The undo snapshot must already see the complete operation. */
   atomic_store(&u->idle_info, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
   su_state_changed(u, what);
}

bool mt_ui_wave_replace(const clap_plugin_t *p, int k, const uint8_t *msg, size_t n) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || !su_wave_slot(k) || mt_ui_wave_source(msg, n, NULL) < 0) return false;
   uint8_t words[MX_WAVE_BYTES];
   su_wave_unpack(msg, words);
   if (u->wave[k] && !memcmp(u->wave_name[k], msg + 10, 4) && !memcmp(u->wave[k], words, sizeof words)) return true;
   if (!su_wave_put(u, k, (const char *)msg + 10, words)) return false;
   su_wave_changed(u, "Load Waveform");
   return true;
}

bool mt_ui_wave_rename(const clap_plugin_t *p, int k, const char *name) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || !su_wave_slot(k) || !u->wave[k] || !name) return false;
   char raw[4] = {0}, label[5];
   bool visible = false;
   for (int i = 0; name[i]; ++i) {
      if (i >= 4 || name[i] < ' ' || name[i] > '~') return false;
      raw[i] = name[i];
      visible |= name[i] != ' ';
   }
   if (!visible) return false;
   wave_label(u->wave_name[k], label);
   if (!strcmp(label, name)) return true;   /* preserve any bytes after a zero in an imported name */
   memcpy(u->wave_name[k], raw, 4);
   su_wave_changed(u, "Rename Waveform");
   return true;
}

bool mt_ui_wave_move(const clap_plugin_t *p, int from, int to) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || !su_wave_slot(from) || !su_wave_slot(to) || !u->wave[from] || from == to) return false;
   const bool swap = u->wave[to] != NULL;
   if (swap && !memcmp(u->wave_name[from], u->wave_name[to], 4)
       && !memcmp(u->wave[from], u->wave[to], MX_WAVE_BYTES)) return true;
   if (!su_wave_reserve(u, to)) return false;
   uint8_t words[MX_WAVE_BYTES];
   char name[4];
   memcpy(words, u->wave[from], sizeof words);
   memcpy(name, u->wave_name[from], 4);
   su_wave_enter(u);
   if (swap) su_wave_write(u, from, u->wave_name[to], u->wave[to]);
   else u->wave[from] = NULL;
   su_wave_write(u, to, name, words);
   su_wave_leave(u);
   su_wave_changed(u, swap ? "Swap Waveforms" : "Move Waveform");
   return true;
}

bool mt_ui_wave_erase(const clap_plugin_t *p, int k) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || !su_wave_slot(k) || !u->wave[k]) return false;
   su_wave_enter(u);
   u->wave[k] = NULL;
   su_wave_leave(u);
   su_wave_changed(u, "Erase Waveform");
   return true;
}

/* Dry DDRW through A/B. Play the same bank words as the instrument,
 * including the supplied band-limited levels. A private copy lets a
 * preview fade out even if its slot is replaced during playback. */
bool mt_ui_wave_play(const clap_plugin_t *p, int k, int octave) {
   Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u) return false;
   if (k == -1) {
      atomic_store(&u->preview.request, SU_PREVIEW_STOP);
      return true;
   }
   if (!su_wave_slot(k) || octave < 2 || octave > 5 || atomic_load(&u->preview.offline)) return false;
   atomic_store(&u->preview.request, (octave - 2) * MT_WAVE_SLOTS + k + 1);
   if (u->host->request_process) u->host->request_process(u->host);
   return true;
}

bool mt_ui_wave_playing(const clap_plugin_t *p) {
   const Super *u = ((const Plugin *)p->plugin_data)->super;
   if (!u || atomic_load(&u->preview.offline)) return false;
   const int command = atomic_load(&u->preview.request);
   return command ? command > 0 : atomic_load(&u->preview.sounding);
}

static void su_preview_reset(SuPreview *a) {
   a->left = a->next = 0;
   atomic_store(&a->sounding, false);
}

/* A host stop or project recall must silence the old voice even when
 * another click arrives before the next audio buffer. */
static void su_preview_clear(SuPreview *a) {
   atomic_store(&a->request, 0);
   atomic_store(&a->sounding, false);
   atomic_store(&a->clear, true);
}

static void su_preview_start(Super *u) {
   SuPreview *a = &u->preview;
   const int k = (a->next - 1) % MT_WAVE_SLOTS, octave = 2 + (a->next - 1) / MT_WAVE_SLOTS;
   const double rate = u->track[0]->rate;
   a->next = a->age = 0;
   a->left = (int)lrint(rate * 0.8);
   a->fade = (int)lrint(rate * 0.008);
   a->pos = MT_FRAMES;
   memcpy(a->words, u->play_wave[k] ? u->play_wave[k] : dp_bank + k * SU_WAVE_SIZE, SU_WAVE_SIZE);
   a->bank[0] = a->words;
   a->voice = (MonoDdrw){.user = a->bank};
   dd_init(&a->voice, (int32_t[8]){0});
   a->freq = ms_freq(((octave + 1) << 11) + 341);   /* TUNE 64, A4 at 440 Hz */
   if (!u->direct) {
      a->down.kernel = u->down[0].kernel;
      a->down.taps = u->down[0].taps;
      a->down.half = u->down[0].half;
      a->down.ratio = u->down[0].ratio;
      rs_reset(&a->down);
   }
   atomic_store(&a->sounding, true);
}

static void su_preview_command(Super *u) {
   SuPreview *a = &u->preview;
   if (atomic_load(&a->clear) && atomic_exchange(&a->clear, false)) su_preview_reset(a);
   int cmd = atomic_load(&a->request);
   /* A load with AUTO may just have published new words. Leave this play
    * pending until the audio snapshot includes them. Never wait here. */
   if (!cmd || (cmd > 0 && atomic_load(&u->wave_pending))) return;
   if (!atomic_compare_exchange_strong(&a->request, &cmd, 0)) return;
   if (atomic_load(&a->offline)) { su_preview_reset(a); return; }
   a->next = cmd > 0 ? cmd : 0;
   if (a->left > a->fade) a->left = a->fade;
   if (!a->left && a->next) su_preview_start(u);
}

static double su_preview_native(SuPreview *a) {
   if (a->pos == MT_FRAMES) {
      dd_block(&a->voice, (int32_t[8]){0}, a->freq, 0, a->block, NULL);
      a->pos = 0;
   }
   return a->block[a->pos++] / 8388608.0;
}
static void su_preview_sample(Super *u, double ab[2]) {
   SuPreview *a = &u->preview;
   double x;
   if (u->direct) x = su_preview_native(a);
   else {
      while (!rs_ready(&a->down)) rs_push(&a->down, (Frame){{su_preview_native(a), 0}});
      x = rs_pop(&a->down).x[0];
   }
   const int edge = a->age < a->left - 1 ? a->age : a->left - 1;
   x *= 0.2 * (edge < a->fade ? (double)edge / a->fade : 1);
   for (int c = 0; c < 2; ++c) ab[c] = clamp(ab[c] + x, -1, 1);
   ++a->age;
   if (!--a->left) {
      if (a->next) su_preview_start(u);
      else atomic_store(&a->sounding, false);
   }
}

/* Do not print the monitor to a host's offline bounce, even mid-note. */
static bool su_realtime_only(const clap_plugin_t *p) { (void)p; return false; }
static bool su_set_render(const clap_plugin_t *p, clap_plugin_render_mode mode) {
   Super *u = p->plugin_data;
   if (mode != CLAP_RENDER_REALTIME && mode != CLAP_RENDER_OFFLINE) return false;
   atomic_store(&u->preview.offline, mode == CLAP_RENDER_OFFLINE);
   if (mode == CLAP_RENDER_OFFLINE) su_preview_clear(&u->preview);
   return true;
}
static const clap_plugin_render_t su_render_mode = {su_realtime_only, su_set_render};
