/* Paired CLAP / VST3 renders, state transfer and controller checks.
 * SPDX-License-Identifier: GPL-3.0-only */
#include "host.h"

enum { BLOCK = 257, QUEUES = 64, QUEUE_POINTS = 4, OWN = 6 * 256, ROUTING = OWN + 30 };
typedef union { clap_event_header_t h; clap_event_note_t n; clap_event_param_value_t v; clap_event_midi_t m; } Msg;
typedef struct { IParamValueQueue q; ParamID id; int n, time[QUEUE_POINTS]; double value[QUEUE_POINTS]; } Queue;
typedef struct { IParameterChanges changes; int n; Queue queue[QUEUES]; } Changes;
typedef struct { IEventList list; int n; Event notes[32]; } Notes;
typedef struct { IBStream stream; size_t at, size, capacity; unsigned char *data; } State;
static int64_t write_bytes(const clap_ostream_t *out, const void *src, uint64_t n) {
   State *st = out->ctx;
   if (n > 1493) n = 1493;   /* short writes */
   if (n + st->size > st->capacity) {
      st->capacity = 2 * (n + st->size);
      st->data = realloc(st->data, st->capacity);
      CHECK(st->data, "state allocation");
   }
   memcpy(st->data + st->size, src, (size_t)n);
   st->size += n;
   return (int64_t)n;
}
static int64_t read_bytes(const clap_istream_t *in, void *dst, uint64_t n) {
   State *st = in->ctx;
   if (n > st->size - st->at) n = st->size - st->at;
   if (n > 2029) n = 2029;
   memcpy(dst, st->data + st->at, (size_t)n);
   st->at += n;
   return (int64_t)n;
}
static Result VCALL stream_read(void *p, void *dst, int32_t n, int32_t *done) {
   *done = (int32_t)read_bytes(&(clap_istream_t){p, read_bytes}, dst, n);
   return *done == n ? OK : NO;
}
static Result VCALL stream_write(void *p, void *src, int32_t n, int32_t *done) {
   *done = (int32_t)write_bytes(&(clap_ostream_t){p, write_bytes}, src, n);
   return OK;
}
static void compare_state(Pair *t) {
   static Steinberg_IBStreamVtbl api = {.read = stream_read, .write = stream_write};
   State a = {{&api}, 0, 0, 0, NULL}, b = a;
   CHECK(t->state->save(t->p, &(clap_ostream_t){&a, write_bytes}) && !t->c->lpVtbl->getState(t->c, &b.stream), "save");
   CHECK(a.size == b.size && a.size > 4096 && !memcmp(a.data, b.data, a.size), "project differs %zu vs %zu", a.size, b.size);
   CHECK(!t->c->lpVtbl->setState(t->c, &a.stream) && a.at == a.size, "CLAP to VST3");
   CHECK(t->state->load(t->p, &(clap_istream_t){&b, read_bytes}) && b.at == b.size, "VST3 to CLAP");
   a.size /= 2;
   a.at = 0;
   CHECK(t->c->lpVtbl->setState(t->c, &a.stream) != OK, "rejected short state");
   free(a.data);
   free(b.data);
}
static void check_contract(Pair *t) {
   IEditController *e = t->edit;
   IUnitInfo *groups = NULL;
   CHECK(!e->lpVtbl->queryInterface(e,Steinberg_Vst_IUnitInfo_iid,(void **)&groups) && groups,"automation groups");
   int n = groups->lpVtbl->getUnitCount(groups);
   CHECK(n > 1 && n <= 256,"unit count %d",n);
   char paths[256][128] = {{0}};
   for (int i = 0; i < n; ++i) {
      UnitInfo g;
      CHECK(!groups->lpVtbl->getUnitInfo(groups,i,&g) && g.id == i && g.name[0] &&
            (i ? g.parentUnitId >= 0 && g.parentUnitId < i : g.parentUnitId == -1),"unit %d",i);
      if (!i) continue;
      size_t used = strlen(paths[g.parentUnitId]);
      if (used) {
         memcpy(paths[i],paths[g.parentUnitId],used);
         paths[i][used++] = '/';
      }
      for (int j = 0; g.name[j]; ++j) {
         CHECK(used < sizeof paths[i]-1 && g.name[j] < 128,"unit path %d",i);
         paths[i][used++] = (char)g.name[j];
      }
   }
   groups->lpVtbl->release(groups);
   const double invalid[] = {-1, 0, 999.99, 1536001, INFINITY, NAN};
   for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
      ProcessSetup setup = {0, V_F32, BLOCK, invalid[i]};
      CHECK(!t->p->activate(t->p, setup.sampleRate, 1, BLOCK) &&
            t->proc->lpVtbl->setupProcessing(t->proc, &setup) != OK, "invalid sample rate");
   }
   CHECK(t->params->count(t->p) == 1596 && e->lpVtbl->getParameterCount(e) == 1650, "controls and MIDI lanes");
   CHECK(t->c->lpVtbl->getBusCount(t->c, V_AUDIO, V_IN) == 1 && t->c->lpVtbl->getBusCount(t->c, V_AUDIO, V_OUT) == 3, "ports");
   for (unsigned i = 0; i < 1596; ++i) {
      clap_param_info_t ci;
      ParameterInfo vi;
      CHECK(t->params->get_info(t->p, i, &ci) && !e->lpVtbl->getParameterInfo(e, (int)i, &vi) && vi.id == ci.id, "id %u", i);
      CHECK(vi.unitId > 0 && vi.unitId < n && !strcmp(paths[vi.unitId],ci.module),"unit of id %u",vi.id);
      if (vi.flags & V_PARAM(IsHidden))
         CHECK((vi.flags & V_PARAM(IsReadOnly)) && !(vi.flags & V_PARAM(CanAutomate)),"hidden id %u",vi.id);
      CHECK(e->lpVtbl->normalizedParamToPlain(e, vi.id, 0) == ci.min_value &&
            e->lpVtbl->normalizedParamToPlain(e, vi.id, 1) == ci.max_value, "bounds id %u", vi.id);
      double v = e->lpVtbl->getParamNormalized(e, vi.id), plain;
      CHECK(t->params->get_value(t->p, vi.id, &plain) && fabs(e->lpVtbl->plainParamToNormalized(e, vi.id, plain) - v) < 1e-12, "value %u", i);
      String128 str;
      CHECK(!e->lpVtbl->getParamStringByValue(e, vi.id, v, str), "display id %u", vi.id);
   }
   for (int ch = 0; ch < 16; ++ch) for (int cc = 0; cc < 130; ++cc) {
      ParamID id;
      const bool valid = cc == 129 || cc == 1 || cc == 2 || (cc == 3 && ch < 6);
      CHECK((t->map->lpVtbl->getMidiControllerAssignment(t->map, 0, ch, cc, &id) == OK) == valid, "map %d, %d", ch, cc);
      if (valid) CHECK(id == 4096u + (cc == 129 ? 0 : cc*16) + ch, "MIDI id");
   }
   compare_state(t);
}
static int32_t VCALL events_count(void *p) { return ((Notes *)p)->n; }
static Result VCALL event_get(void *p, int32_t i, Event *e) { *e = ((Notes *)p)->notes[i]; return OK; }
static int32_t VCALL changes_count(void *p) { return ((Changes *)p)->n; }
static IParamValueQueue *VCALL queue_get(void *p, int32_t i) { return &((Changes *)p)->queue[i].q; }
static ParamID VCALL queue_id(void *p) { return ((Queue *)p)->id; }
static int32_t VCALL point_count(void *p) { return ((Queue *)p)->n; }
static Result VCALL point(void *p, int32_t i, int32_t *at, double *value) {
   const Queue *q = p;
   *at = q->time[i];
   *value = q->value[i];
   return OK;
}
static Msg messages[QUEUES * QUEUE_POINTS + 32];
static uint32_t nmsg;
static uint32_t count(const clap_input_events_t *in) { (void)in; return nmsg; }
static const clap_event_header_t *get(const clap_input_events_t *in, uint32_t i) { (void)in; return &messages[i].h; }
static void push(Msg e) {
   unsigned i = nmsg++;
   while (i && messages[i-1].h.time > e.h.time) { messages[i] = messages[i-1]; --i; }
   messages[i] = e;
}
static void change(Pair *t, Changes *changes, ParamID id, int at, double plain) {
   static Steinberg_Vst_IParamValueQueueVtbl api = {.getParameterId = queue_id, .getPointCount = point_count, .getPoint = point};
   int j = 0;
   while (j < changes->n && changes->queue[j].id != id) ++j;
   CHECK(j < QUEUES, "queue capacity");
   Queue *q = &changes->queue[j];
   if (j == changes->n) { *q = (Queue){.q = {&api}, .id = id}; ++changes->n; }
   CHECK(q->n < QUEUE_POINTS, "point capacity");
   q->time[q->n] = at;
   q->value[q->n++] = t->edit->lpVtbl->plainParamToNormalized(t->edit, id, plain);
   if (id >= 4096) {
      int k = (int)id - 4096, v = (int)plain;
      push((Msg){.m = {{sizeof(clap_event_midi_t), at, 0, CLAP_EVENT_MIDI, 0}, 0,
            {(uint8_t)((k < 16 ? 0xe0 : 0xb0) | (k%16)), (uint8_t)(k < 16 ? v & 127 : k/16), (uint8_t)(k < 16 ? v >> 7 : v)}}});
   } else push((Msg){.v = {{sizeof(clap_event_param_value_t), at, 0, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, plain}});
}
static void note(Notes *list, int at, int ch, int key, bool on) {
   Event *v = &list->notes[list->n++];
   *v = (Event){.type = on ? V_NOTE_ON : V_NOTE_OFF, .sampleOffset = at};
   if (on) {
      v->Steinberg_Vst_Event_noteOn.channel = ch;
      v->Steinberg_Vst_Event_noteOn.pitch = key;
      v->Steinberg_Vst_Event_noteOn.velocity = 0.75f;
   } else {
      v->Steinberg_Vst_Event_noteOff.channel = ch;
      v->Steinberg_Vst_Event_noteOff.pitch = key;
   }
   push((Msg){.n = {{sizeof(clap_event_note_t), at, 0, on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF, 0}, 0, 0, ch, key, on ? 0.75 : 0}});
}
static void render(Pair *t, double rate, bool dbl, int blocks) {
   static Steinberg_Vst_IParameterChangesVtbl qa = {.getParameterCount = changes_count, .getParameterData = queue_get};
   static Steinberg_Vst_IEventListVtbl ea = {.getEventCount = events_count, .getEvent = event_get};
   Changes moves = {.changes = {&qa}};
   Notes notes = {.list = {&ea}};
   IAudioProcessor *a = t->proc;
   ProcessSetup setup = {0, dbl ? V_F64 : V_F32, BLOCK, rate};
   CHECK(!a->lpVtbl->setupProcessing(a, &setup), "setup");
   Arrangement in = 3, outputs[3] = {3, 3, 3};
   CHECK(!a->lpVtbl->setBusArrangements(a, &in, 1, outputs, 3), "stereo");
   for (int i = 0; i < 3; ++i) CHECK(!t->c->lpVtbl->activateBus(t->c, V_AUDIO, V_OUT, i, 1), "output");
   CHECK(!t->c->lpVtbl->setActive(t->c, 1) && t->p->activate(t->p, rate, 1, BLOCK), "activate");
   const clap_plugin_latency_t *lat = t->p->get_extension(t->p, CLAP_EXT_LATENCY);
   uint32_t expected = rate == 44100 ? 67 :
      (uint32_t)(ceil(40 * fmax(1, rate/44100)) + ceil((67 + ceil(40 * fmax(1, 44100/rate))) * rate / 44100));
   CHECK(lat->get(t->p) == expected && expected == a->lpVtbl->getLatencySamples(a), "latency at %g Hz", rate);
   CHECK(!a->lpVtbl->setProcessing(a, 1) && t->p->start_processing(t->p), "start");
   static float f[14][BLOCK];
   static double d[14][BLOCK];
   double *pd[7][2];
   float *pf[7][2];
   clap_audio_buffer_t cb[4] = {0};
   AudioBusBuffers vb[4] = {0};
   for (int i = 0; i < 7; ++i) {
      for (int c = 0; c < 2; ++c) {
         pd[i][c] = d[i*2+c];
         pf[i][c] = f[i*2+c];
      }
      if (i < 4) {
         cb[i].channel_count = 2;
         if (dbl) cb[i].data64 = pd[i]; else cb[i].data32 = pf[i];
      }
      if (i == 0 || i > 3) {
         AudioBusBuffers *v = &vb[i ? i-3 : 0];
         v->numChannels = 2;
         if (dbl) v->Steinberg_Vst_AudioBusBuffers_channelBuffers64 = pd[i];
         else v->Steinberg_Vst_AudioBusBuffers_channelBuffers32 = pf[i];
      }
   }
   const clap_input_events_t ev = {NULL, count, get};
   clap_event_transport_t tr = {.tempo = 123, .tsig_num = 4, .tsig_denom = 4};
   ProcessContext clock = {.tempo = 123, .sampleRate = rate, .timeSigNumerator = 4, .timeSigDenominator = 4};
   clap_process_t pr = {.audio_inputs = cb, .audio_outputs = cb + 1, .audio_inputs_count = 1, .audio_outputs_count = 3,
                        .transport = &tr, .in_events = &ev};
   ProcessData v = {.symbolicSampleSize = setup.symbolicSampleSize, .numInputs = 1, .numOutputs = 3, .inputs = vb,
      .outputs = vb + 1, .inputEvents = &notes.list, .inputParameterChanges = &moves.changes, .processContext = &clock};
   nmsg = 0;
   change(t, &moves, ROUTING, 0, 2);
   change(t, &moves, ROUTING + 2, 0, 0);
   CHECK(!a->lpVtbl->process(a, &v), "zero frame flush");
   t->params->flush(t->p, &ev, NULL);
   unsigned audible = 0;
   int elapsed = 0;
   for (int block = 0; block < blocks; ++block) {
      moves.n = notes.n = nmsg = 0;
      int n = block % 5 == 4 ? 113 : BLOCK;
      bool play = block < 140 || block >= 177;
      v.numSamples = pr.frames_count = n;
      clock.projectTimeSamples = pr.steady_time = elapsed;
      clock.projectTimeMusic = elapsed * 123.0 / (rate * 60) - 0.125;
      clock.state = V_STATE(ProjectTimeMusicValid) | V_STATE(TempoValid) | V_STATE(TimeSigValid) | (play ? V_STATE(Playing) : 0);
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_TIME_SIGNATURE | (play ? CLAP_TRANSPORT_IS_PLAYING : 0);
      tr.song_pos_beats = llround(clock.projectTimeMusic * CLAP_BEATTIME_FACTOR);
      if (block % 16 == 0) {
         for (int i = 0; i < 6; ++i) {
            change(t, &moves, OWN + i*5, i, (block/16+i) % 22);
            change(t, &moves, OWN + i*5 + 4, i, 3);
            change(t, &moves, 256*i + 10, i+1, 120);
         }
      }
      for (int i = 0; i < 6; ++i) {
         change(t, &moves, 256*i + 56, 9 + i, 89 + i);
         change(t, &moves, 256*i + 56, 70 + i, 105 - i);
      }
      change(t, &moves, 4096 + block%6, 12, 3000 + (block*251)%12000);
      change(t, &moves, 4112 + block%6, 27, block%128);
      change(t, &moves, 4128 + block%6, 1, (block*13)%128);
      change(t, &moves, 4144 + block%6, 98, block%7 == 1 ? 127 : 0);
      if (block % 8 == 0 || block % 8 == 6)
         for (int i = 0; i < 6; ++i) note(&notes, 12 + i, i, 45 + i + block/8 % 18, block%8 == 0);
      for (int i = 0; i < n; ++i) for (int ch = 0; ch < 2; ++ch) {
         d[ch][i] = (((elapsed+i)*91 + 33*ch)%127 - 63) / 512.0;
         f[ch][i] = (float)d[ch][i];
      }
      CHECK(t->p->process(t->p, &pr) != CLAP_PROCESS_ERROR && a->lpVtbl->process(a, &v) == OK, "render");
      for (int ch = 2; ch < 8; ++ch) for (int i = 0; i < n; ++i) {
         double x = dbl ? d[ch][i] : f[ch][i], y = dbl ? d[ch+6][i] : f[ch+6][i];
         CHECK(isfinite(x) && x == y, "%g Hz %d-bit block %d sample %d ch %d: CLAP %.12g VST3 %.12g", rate, dbl ? 64 : 32, block, i, ch-2, x, y);
         if (x != 0) audible |= 1u << (ch-2);
      }
      elapsed += n;
   }
   CHECK(audible == 63, "active channels %x at %g Hz", audible, rate);
   t->p->stop_processing(t->p);
   t->p->reset(t->p);
   t->p->deactivate(t->p);
   CHECK(!a->lpVtbl->setProcessing(a, 0) && !t->c->lpVtbl->setActive(t->c, 0), "deactivate");
   t->p->on_main_thread(t->p);
   compare_state(t);
   printf("Matched %d samples across six channels at %.10g Hz, %d-bit\n", 6 * elapsed, rate, dbl ? 64 : 32);
}
int main(int argc, char **argv) {
   CHECK(argc == 3 && temporary_settings(), "usage: vst3_test CLAP VST3");
   int rate[] = {44100, 48000, 96000};
   for (int i = 0; i < 6; ++i) {
      Pair pair = open_pair(argv[1], argv[2]);
      if (!i) check_contract(&pair);
      render(&pair, rate[i/2], i%2, 352);
      close_pair(&pair);
   }
   /* At very low rates a host sample can span several DSP updates.
    * Exercise both sides of that boundary and the longest FIRs. */
   const double edges[] = {1000, 1234.5678, 2756.24, 2756.25, 8000, 192000, 1234567.8, 1536000};
   for (size_t i = 0; i < sizeof edges / sizeof *edges; ++i) {
      Pair pair = open_pair(argv[1], argv[2]);
      render(&pair, edges[i], i%2, edges[i] < 44100 ? 8 : 64);
      close_pair(&pair);
   }
   CHECK(clean_settings(), "settings");
   puts("PASS: module lifecycle, 1,596 parameter IDs, MIDI mapping, automation, notes, audio, transport, latency and project exchange");
   return 0;
}
