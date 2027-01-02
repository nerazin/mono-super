/* Audio producer. The editor consumes at most one record per second of
 * audio plus any transitions. Never wait for a reader or touch a file.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "Windows diagnostics need lock-free counters");

static void mt_timing_publish(MtDiagnostics *d) {
   unsigned head = atomic_load_explicit(&d->head,memory_order_relaxed);
   unsigned next = (head + 1) % MT_DIAG_QUEUE;
   if (next != atomic_load_explicit(&d->tail,memory_order_acquire)) {
      d->queue[head] = d->accumulating;
      atomic_store_explicit(&d->head,next,memory_order_release);
   } else atomic_fetch_add_explicit(&d->dropped,1,memory_order_relaxed);
   d->accumulating = (MtTiming){0};
}
static void mt_timing_block(MtDiagnostics *d, const clap_process_t *p, unsigned state,
                            uint64_t start, double rate, unsigned events, bool playing, bool offline) {
   const uint64_t end = mt_diag_clock();
   unsigned frames = p->frames_count;
   if (!frames || end <= start) return;
   MtTiming *t = &d->accumulating;
   bool visible = state == 2;
   unsigned bits = p->audio_outputs[0].data64 ? 64 : 32;
#ifdef MT_VST3
   const unsigned outputs = d->outputs;
   uint64_t extra = d->adapterStart && d->adapterStart < start ? start - d->adapterStart : 0;
#else
   const unsigned outputs = p->audio_outputs_count;
   uint64_t extra = 0;
#endif
   if (t->blocks && (t->visible != visible || t->rate != rate || t->offline != offline ||
                     t->bits != bits || t->outputs != outputs)) mt_timing_publish(d);
   if (!t->blocks) {
      t->rate = rate;
      t->min = frames;
      t->bits = bits;
      t->outputs = outputs;
      t->visible = visible;
      t->offline = offline;
   }
   const uint64_t elapsed = end - start + extra;
   const double load = (double)elapsed * rate * 100.0 / ((double)d->hz * frames);
   unsigned bin = load < 100 ? (unsigned)load : 100;
   ++t->hist[bin];
   t->ticks += elapsed;
   t->adapter += extra;
   t->end = end;
   t->frames += frames;
   t->events += events;
   ++t->blocks;
   if (frames < t->min) t->min = frames;
   if (frames > t->max) t->max = frames;
   if (playing) ++t->playing;
   if (load >= 100) ++t->overruns;
   if (load > t->worst) t->worst = load;
   if (t->frames >= rate) mt_timing_publish(d);
}
