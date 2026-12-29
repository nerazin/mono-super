/* VST3 parameter/controller side. Included by mono_vst3.c.
 * SPDX-License-Identifier: GPL-3.0-only */

/* UTF-8 readouts include note symbols, the minus sign and microseconds. */
static void utf16(TChar *dst, size_t capacity, const char *src) {
   const unsigned char *p = (const unsigned char *)src;
   size_t n = 0;
   while (*p && n+1 < capacity) {
      unsigned a = *p++;
      if (a >= 128) {
         unsigned more = a < 194 || a > 244 ? 0 : a < 224 ? 1 : a < 240 ? 2 : 3;
         a = more ? a & (63u >> more) : 0xfffd;
         while (more--) {
            if ((*p & 192) != 128) { a = 0xfffd; break; }
            a = (a << 6) | (*p++ & 63);
         }
         if ((a >= 0xd800 && a <= 0xdfff) || a > 0x10ffff) a = 0xfffd;
      }
      if (a > 65535) {
         if (n+2 >= capacity) break;
         a -= 65536;
         dst[n++] = (TChar)(0xd800 + (a >> 10));
         a = 0xdc00 + (a & 1023);
      }
      dst[n++] = (TChar)a;
   }
   dst[n] = 0;
}
static void to_utf16(String128 dst, const char *src) { utf16(dst,128,src); }
static bool from_utf16(char dst[512], const TChar *src) {
   int n = 0;
   for (int i = 0; i < 128; ++i) {
      unsigned a = (uint16_t)src[i];
      if (!a) { dst[n] = 0; return true; }
      if (a >= 0xd800 && a <= 0xdfff) {
         if (a >= 0xdc00 || i == 127) return false;
         unsigned b = (uint16_t)src[++i];
         if (b < 0xdc00 || b > 0xdfff) return false;
         a = 0x10000 + ((a - 0xd800) << 10) + b - 0xdc00;
      }
      if (a < 128) dst[n++] = (char)a;
      else {
         if (a >= 65536) dst[n++] = (char)(240 | (a >> 18));
         if (a >= 2048) dst[n++] = (char)((a >= 65536 ? 128 : 224) | ((a >> 12) & 63));
         dst[n++] = (char)((a >= 2048 ? 128 : 192) | ((a >> 6) & 63));
         dst[n++] = (char)(128 | (a & 63));
      }
   }
   return false;
}

#include "units.h"

static bool index_controls(Instrument *s) {
   s->unit_count = 1;
   s->units[0] = (Group){-1,MT_NAME};
   s->selected = 0;
   s->controls = (int)s->params->count(s->p);
   for (int i = 0; i < s->controls; ++i) {
      clap_param_info_t info;
      if (!s->params->get_info(s->p, i, &info) || info.id >= V_MIDI || info.max_value <= info.min_value) return false;
      if (unit_path(s,info.module,true) < 0) return false;
      Control *c = &s->control[info.id];
      c->lo = info.min_value;
      c->hi = info.max_value;
      c->index = i + 1;
      c->stepped = (info.flags & CLAP_PARAM_IS_STEPPED) != 0;
   }
   for (int i = 0; i < V_CC_COUNT; ++i) {
      Control *c = &s->control[V_MIDI + i];
      c->hi = i < 16 ? 16383 : 127;
      c->stepped = true;
      c->index = s->controls + i + 1;
      atomic_store(&s->midi[i], i < 16 ? 8192 : 0);
   }
   return true;
}
static int32_t VCALL param_count(void *self) {
   Instrument *s = CONTROLLER(self);
   return s->p ? s->controls + V_CC_COUNT : 0;
}
static Result VCALL param_info(void *self, int32_t i, ParameterInfo *out) {
   Instrument *s = CONTROLLER(self);
   if (!out || i < 0 || i >= param_count(self)) return INVALID;
   memset(out, 0, sizeof *out);
   if (i >= s->controls) {
      int j = i - s->controls;
      out->id = V_MIDI + j;
      out->stepCount = (int)s->control[out->id].hi;
      out->defaultNormalizedValue = j < 16 ? 8192.0 / 16383 : 0;
      out->flags = V_PARAM(IsHidden) | V_PARAM(IsReadOnly);
      char name[64];
      static const char *const kind[] = {"Pitch Bend", "CC 1", "CC 2", "CC 3"};
      snprintf(name, sizeof name, "MIDI %d %s", 1 + j % 16, kind[j / 16]);
      to_utf16(out->title, name);
   } else {
      clap_param_info_t info;
      if (!s->params->get_info(s->p, i, &info)) return NO;
      out->id = info.id;
      /* Older projects can put Extended Ranges on the first ID bank. */
      out->unitId = unit_path(s,info.module,false);
      if (out->unitId < 0) return NO;
      Control *c = &s->control[info.id];
      to_utf16(out->title, info.name);
      out->stepCount = c->stepped ? (int)(c->hi - c->lo) : 0;
      out->defaultNormalizedValue = normalize(c, info.default_value);
      if (info.flags & CLAP_PARAM_IS_HIDDEN) out->flags |= V_PARAM(IsHidden) | V_PARAM(IsReadOnly);
      else if (info.flags & CLAP_PARAM_IS_AUTOMATABLE) out->flags |= V_PARAM(CanAutomate);
      if (info.flags & CLAP_PARAM_IS_ENUM) out->flags |= V_PARAM(IsList);
   }
   memcpy(out->shortTitle, out->title, sizeof out->title);
   return OK;
}
static Result VCALL get_text(void *self, ParamID id, double v, String128 text) {
   Instrument *s = CONTROLLER(self);
   Control *c = control(s, id);
   if (!c || !s->p || !text || !isfinite(v)) return INVALID;
   char utf8[512];
   double x = expand(c, v);
   if (id >= V_MIDI || !s->params->value_to_text(s->p, id, x, utf8, sizeof utf8))
      snprintf(utf8, sizeof utf8, "%g", x);
   to_utf16(text, utf8);
   return OK;
}
static Result VCALL parse_text(void *self, ParamID id, TChar *text, double *out) {
   Instrument *s = CONTROLLER(self);
   Control *c = control(s, id);
   char utf8[512];
   if (!s->p || !c || !text || !out || !from_utf16(utf8, text)) return INVALID;
   double x;
   if (id >= V_MIDI) {
      char *end;
      x = strtod(utf8, &end);
      if (end == utf8 || *end || !isfinite(x)) return NO;
   } else if (!s->params->text_to_value(s->p, id, utf8, &x)) return NO;
   *out = normalize(c, x);
   return OK;
}
static double VCALL to_plain(void *self, ParamID id, double v) { return expand(control(CONTROLLER(self), id), v); }
static double VCALL to_normal(void *self, ParamID id, double v) { return normalize(control(CONTROLLER(self), id), v); }
static double VCALL get_normal(void *self, ParamID id) {
   Instrument *s = CONTROLLER(self);
   Control *c = control(s, id);
   if (!c || !s->p) return 0;
   if (atomic_load(&c->pending)) return c->display;
   double x = 0;
   if (id >= V_MIDI) x = atomic_load(&s->midi[id - V_MIDI]);
   else s->params->get_value(s->p, id, &x);
   return normalize(c, x);
}
static uint32_t single_count(const clap_input_events_t *in) { (void)in; return 1; }
static const clap_event_header_t *single_get(const clap_input_events_t *in, uint32_t i) { return i ? NULL : in->ctx; }
static Result VCALL set_normal(void *self, ParamID id, double v) {
   Instrument *s = CONTROLLER(self);
   Control *c = control(s, id);
   if (!s->p || !c || !isfinite(v)) return INVALID;
   double x = expand(c, v);
   if (id >= V_MIDI) atomic_store(&s->midi[id - V_MIDI], (int)x);
   else if (s->active) {
      /* A controller update must not move an audio-thread event ahead
       * of its sample offset. process() consumes the actual queue. */
      c->display = normalize(c, x);
      atomic_store(&c->pending, true);
   } else {
      clap_event_param_value_t e = {{sizeof e, 0, 0, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, x};
      const clap_input_events_t in = {&e, single_count, single_get};
      s->params->flush(s->p, &in, NULL);
      atomic_store(&c->pending, false);
   }
   return OK;
}
static Result VCALL cc_map(void *self, int32_t bus, int16_t ch, int16_t cc, ParamID *id) {
   (void)self;
   if (!id || bus || ch < 0 || ch >= 16) return INVALID;
   int kind = cc == Steinberg_Vst_ControllerNumbers_kPitchBend ? 0 : cc >= 1 && cc <= 3 ? cc : -1;
   if (kind < 0 || (kind == 3 && ch >= 6)) return NO;
   *id = V_MIDI + kind * 16 + ch;
   return OK;
}
