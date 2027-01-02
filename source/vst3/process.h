/* VST3 process data to Super's native event stream.
 * SPDX-License-Identifier: GPL-3.0-only */

/* One cursor per parameter queue plus the host's ordered event list.
 * Memory and work before the first sample depend on the number of
 * automated parameters, not the number of points. At equal offsets,
 * host queue order wins, then notes. No allocation on the audio thread. */
static bool before(const Cursor *a, const Cursor *b) {
   return a->time == b->time ? a->order < b->order : a->time < b->time;
}
static void sift(Block *b, int i) {
   const Cursor v = b->heap[i];
   while (i * 2 + 1 < b->queues) {
      int j = i * 2 + 1;
      if (j + 1 < b->queues && before(&b->heap[j+1], &b->heap[j])) ++j;
      if (!before(&b->heap[j], &v)) break;
      b->heap[i] = b->heap[j];
      i = j;
   }
   b->heap[i] = v;
}
static void cursor_read(Block *b, Cursor *c) {
   int32_t sample = 0;
   if (c->queue) {
      if (c->queue->lpVtbl->getPoint(c->queue, c->index, &sample, &c->value) != OK) c->value = NAN;
   } else {
      if (b->notes->lpVtbl->getEvent(b->notes, c->index, &b->note) != OK) b->note.busIndex = -1;
      sample = b->note.sampleOffset;
   }
   c->time = sample < 0 || !b->frames ? 0 : (uint32_t)(sample >= b->frames ? b->frames - 1 : sample);
}
static bool prepare_block(Instrument *s, ProcessData *data) {
   Block *b = &s->block;
   b->next = b->count = b->queues = 0;
   b->frames = data->numSamples;
   b->notes = s->notes ? data->inputEvents : NULL;
   b->replies = s->replies ? data->outputEvents : NULL;
   IParameterChanges *changes = data->inputParameterChanges;
   int n = changes ? changes->lpVtbl->getParameterCount(changes) : 0;
   if (n < 0 || n > V_IDS) return false;
   for (int i = 0; i <= n; ++i) {
      Cursor c = {.order = i};
      if (i == n) {
         if (!b->notes) break;
         c.count = b->notes->lpVtbl->getEventCount(b->notes);
      } else {
         c.queue = changes->lpVtbl->getParameterData(changes, i);
         if (!c.queue) continue;
         c.id = c.queue->lpVtbl->getParameterId(c.queue);
         if (!control(s, c.id)) continue;
         c.count = c.queue->lpVtbl->getPointCount(c.queue);
      }
      if (c.count <= 0) continue;
      if (UINT32_MAX - b->count < (uint32_t)c.count) return false;
      b->count += (uint32_t)c.count;
      cursor_read(b, &c);
      b->heap[b->queues++] = c;
   }
   for (int i = b->queues / 2; i > 0; --i) sift(b, i - 1);
   return true;
}
static uint32_t input_size(const clap_input_events_t *in) { return ((Instrument *)in->ctx)->block.count; }
static const clap_event_header_t *input_get(const clap_input_events_t *in, uint32_t i) {
   Instrument *s = in->ctx;
   Block *b = &s->block;
   Input *e = &b->current;
   if (i < b->next) return i + 1 == b->next ? &e->header : NULL;
   if (i != b->next || !b->queues) return NULL;
   Cursor *c = &b->heap[0];
   /* Unknown events are inert, but occupy their place in host time. */
   e->header = (clap_event_header_t){sizeof e->header, c->time, UINT16_MAX, 0, 0};
   if (c->queue) {
      Control *ctrl = &s->control[c->id];
      double value = expand(ctrl, c->value);
      if (isfinite(c->value) && c->id < V_MIDI) {
         e->param = (clap_event_param_value_t){{sizeof e->param, c->time, 0, CLAP_EVENT_PARAM_VALUE, 0},
                                             c->id, NULL, -1, -1, -1, -1, value};
         atomic_store(&ctrl->pending, false);
      } else if (isfinite(c->value)) {
         int k = c->id - V_MIDI, v = (int)value;
         atomic_store(&s->midi[k], v);
         e->midi = (clap_event_midi_t){{sizeof e->midi, c->time, 0, CLAP_EVENT_MIDI, 0}, 0,
            {(uint8_t)((k < 16 ? 0xe0 : 0xb0) | (k % 16)), (uint8_t)(k < 16 ? v & 127 : k / 16),
             (uint8_t)(k < 16 ? v >> 7 : v)}};
      }
   } else if (b->note.busIndex == 0) {
      const Event *v = &b->note;
      const uint32_t flags = v->flags & Steinberg_Vst_Event_EventFlags_kIsLive ? CLAP_EVENT_IS_LIVE : 0;
      if (v->type == V_NOTE_ON || v->type == V_NOTE_OFF) {
         bool on = v->type == V_NOTE_ON;
         int16_t ch = on ? v->Steinberg_Vst_Event_noteOn.channel : v->Steinberg_Vst_Event_noteOff.channel;
         int16_t pitch = on ? v->Steinberg_Vst_Event_noteOn.pitch : v->Steinberg_Vst_Event_noteOff.pitch;
         if (ch >= 0 && ch < 16 && pitch >= 0 && pitch < 128)
            e->note = (clap_event_note_t){{sizeof e->note, c->time, 0, on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF, flags},
               on ? v->Steinberg_Vst_Event_noteOn.noteId : v->Steinberg_Vst_Event_noteOff.noteId, 0, ch, pitch,
               unit(on ? v->Steinberg_Vst_Event_noteOn.velocity : v->Steinberg_Vst_Event_noteOff.velocity)};
      } else if (v->type == V_DATA && v->Steinberg_Vst_Event_data.type == Steinberg_Vst_DataEvent_DataTypes_kMidiSysEx && v->Steinberg_Vst_Event_data.bytes) {
         e->sysex = (clap_event_midi_sysex_t){{sizeof e->sysex, c->time, 0, CLAP_EVENT_MIDI_SYSEX, flags},
                                             0, v->Steinberg_Vst_Event_data.bytes, v->Steinberg_Vst_Event_data.size};
      }
   }
   ++b->next;
   if (++c->index == c->count) *c = b->heap[--b->queues];
   else cursor_read(b, c);
   if (b->queues) sift(b, 0);
   return &e->header;
}
static bool reply(const clap_output_events_t *out, const clap_event_header_t *h) {
   Block *b = out->ctx;
   if (!b->replies || h->type != CLAP_EVENT_MIDI_SYSEX) return false;
   const clap_event_midi_sysex_t *e = (const void *)h;
   Event v = {.sampleOffset = (int32_t)h->time, .type = V_DATA};
   v.Steinberg_Vst_Event_data.type = Steinberg_Vst_DataEvent_DataTypes_kMidiSysEx;
   v.Steinberg_Vst_Event_data.bytes = e->buffer;
   v.Steinberg_Vst_Event_data.size = e->size;
   return b->replies->lpVtbl->addEvent(b->replies, &v) == OK;
}
static uint32_t VCALL requirements(void *self) {
   (void)self;
   return V_NEED(ProjectTimeMusic) | V_NEED(CycleMusic) | V_NEED(Tempo) | V_NEED(TimeSignature) | V_NEED(TransportState);
}
static clap_beattime beat(double x) {
   return isfinite(x) && fabs(x) < 4294967296.0 ? llround(x * CLAP_BEATTIME_FACTOR) : 0;
}
static clap_event_transport_t transport(Instrument *s, const ProcessContext *c) {
   if ((c->state & V_STATE(TempoValid)) && isfinite(c->tempo) && c->tempo > 0 && c->tempo < 2.5 * s->setup.sampleRate) s->bpm = c->tempo;
   clap_event_transport_t t = {.header = {sizeof t, 0, 0, CLAP_EVENT_TRANSPORT, 0},
      .flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE, .tempo = s->bpm};
   t.song_pos_beats = beat(c->state & V_STATE(ProjectTimeMusicValid) ? c->projectTimeMusic
                                      : (double)c->projectTimeSamples * s->bpm / (60 * s->setup.sampleRate));
   if (c->state & V_STATE(Playing)) t.flags |= CLAP_TRANSPORT_IS_PLAYING;
   if (c->state & V_STATE(Recording)) t.flags |= CLAP_TRANSPORT_IS_RECORDING;
   if ((c->state & V_STATE(CycleActive)) && (c->state & V_STATE(CycleValid))) {
      t.flags |= CLAP_TRANSPORT_IS_LOOP_ACTIVE;
      t.loop_start_beats = beat(c->cycleStartMusic);
      t.loop_end_beats = beat(c->cycleEndMusic);
   }
   if ((c->state & V_STATE(TimeSigValid)) && c->timeSigNumerator > 0 && c->timeSigNumerator <= UINT16_MAX &&
       c->timeSigDenominator > 0 && c->timeSigDenominator <= UINT16_MAX) {
      t.flags |= CLAP_TRANSPORT_HAS_TIME_SIGNATURE;
      t.tsig_num = (uint16_t)c->timeSigNumerator;
      t.tsig_denom = (uint16_t)c->timeSigDenominator;
   }
   return t;
}

static Result VCALL arrangements(void *self, Arrangement *in, int32_t ni, Arrangement *out, int32_t no) {
   (void)self;
   if (ni != 1 || no != 3 || !in || !out || *in != Steinberg_Vst_SpeakerArr_kStereo) return NO;
   for (int i = 0; i < no; ++i) if (out[i] != Steinberg_Vst_SpeakerArr_kStereo) return NO;
   return OK;
}
static Result VCALL arrangement(void *self, int32_t dir, int32_t i, Arrangement *out) {
   (void)self;
   if (!out || i < 0 || i >= (dir == V_IN ? 1 : dir == V_OUT ? 3 : 0)) return INVALID;
   *out = Steinberg_Vst_SpeakerArr_kStereo;
   return OK;
}
static Result VCALL precision(void *self, int32_t kind) { (void)self; return kind == V_F32 || kind == V_F64 ? OK : NO; }
static uint32_t VCALL latency(void *self) {
   Instrument *s = PROCESSOR(self);
   if (!s->p) return 0;
   const clap_plugin_latency_t *lat = s->p->get_extension(s->p, CLAP_EXT_LATENCY);
   return lat->get(s->p);
}
static Result VCALL setup(void *self, ProcessSetup *config) {
   Instrument *s = PROCESSOR(self);
   if (!s->p || s->active || !config || config->maxSamplesPerBlock < 1 || precision(self, config->symbolicSampleSize) != OK ||
       !isfinite(config->sampleRate) || config->sampleRate < MT_MIN_RATE || config->sampleRate > MT_MAX_RATE) return NO;
   s->setup = *config;
   const clap_plugin_render_t *render = s->p->get_extension(s->p, CLAP_EXT_RENDER);
   render->set(s->p, config->processMode == Steinberg_Vst_ProcessModes_kOffline ? CLAP_RENDER_OFFLINE : CLAP_RENDER_REALTIME);
   return OK;
}
static Result VCALL processing(void *self, VBool on) {
   Instrument *s = PROCESSOR(self);
   if (!s->p || !s->active) return NO;
   if (!!on == atomic_load(&s->processing)) return OK;
   if (on) {
      if (!s->p->start_processing(s->p)) return NO;
   } else {
      s->p->stop_processing(s->p);
      s->p->reset(s->p);
   }
   atomic_store(&s->processing, !!on);
   return OK;
}

/* VST3 allows empty buffers on inactive buses. Supply scratch for
 * missing channels and never overwrite an aliased input before reading it. */
static Result VCALL process(void *self, ProcessData *d) {
   Instrument *s = PROCESSOR(self);
   if (!s->p || !d || d->numSamples < 0 || d->numSamples > s->setup.maxSamplesPerBlock ||
       d->numInputs < 0 || d->numOutputs < 0 || (d->numInputs && !d->inputs) || (d->numOutputs && !d->outputs)) return INVALID;
   if (d->numSamples && (!s->active || !s->processing || d->symbolicSampleSize != s->setup.symbolicSampleSize)) return NO;
#ifdef MT_DIAGNOSTICS
   MtDiagnostics *diag = mt_diag_instrument(s->p);
   diag->adapterStart = atomic_load_explicit(&diag->state,memory_order_relaxed) ? mt_diag_clock() : 0;
   diag->outputs = s->output[0] + s->output[1] + s->output[2];
#endif
   if (!prepare_block(s, d)) return INVALID;
   const clap_input_events_t in = {s, input_size, input_get};
   const clap_output_events_t out = {&s->block, reply};
   if (!d->numSamples) {
      s->params->flush(s->p, &in, NULL);
      return OK;
   }
   const bool dbl = d->symbolicSampleSize == V_F64;
   clap_audio_buffer_t input = {.channel_count = 2}, outputs[3] = {0};
   float *a32[4][2];
   double *a64[4][2];
   for (int i = 0; i < 4; ++i) {
      const bool active = i ? s->output[i-1] : s->input;
      AudioBusBuffers *v = i ? (i <= d->numOutputs ? &d->outputs[i-1] : NULL) : (d->numInputs ? d->inputs : NULL);
      clap_audio_buffer_t *b = i ? &outputs[i-1] : &input;
      b->channel_count = 2;
      if (dbl) b->data64 = a64[i]; else b->data32 = a32[i];
      for (int ch = 0; ch < 2; ++ch) {
         bool use = active && v && v->numChannels > ch && (i || !(v->silenceFlags & (1u << ch)));
         if (dbl) {
            double **data = use ? v->Steinberg_Vst_AudioBusBuffers_channelBuffers64 : NULL;
            a64[i][ch] = data && data[ch] ? data[ch] : i ? s->discard : NULL;
         } else {
            float **data = use ? v->Steinberg_Vst_AudioBusBuffers_channelBuffers32 : NULL;
            a32[i][ch] = data && data[ch] ? data[ch] : i ? s->discard : NULL;
         }
      }
      if (i && v) v->silenceFlags = active ? 0 : 3;
   }
   clap_event_transport_t t;
   if (d->processContext) t = transport(s, d->processContext);
   clap_process_t pr = {.steady_time = s->steady, .frames_count = (uint32_t)d->numSamples,
      .transport = d->processContext ? &t : NULL, .audio_inputs = &input, .audio_outputs = outputs,
      .audio_inputs_count = 1, .audio_outputs_count = 3, .in_events = &in, .out_events = &out};
   s->steady += d->numSamples;
   return s->p->process(s->p, &pr) == CLAP_PROCESS_ERROR ? NO : OK;
}
static uint32_t VCALL tail(void *self) { (void)self; return Steinberg_Vst_kInfiniteTail; }
