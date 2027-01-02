/* Bit comparison with the full FIR on every output sample. Include
 * silence, ring wraps, asymmetrical inputs, fractional offsets and resets.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include "../source/mono_resampler.h"

static Frame full(const Resampler *r) {
   const double pos = rs_pos(r), pp = (pos-floor(pos))*PHASES;
   const int phase = (int)fmin(PHASES-1,(int)pp);
   const float *a = r->kernel + (size_t)phase*r->taps, *b = a+r->taps;
   Frame out = {{0,0}};
   for (int i = 0; i < r->taps; ++i) {
      int64_t at = (int64_t)floor(pos)-r->half+1+i;
      if (at < 0) continue;
      const Frame *f = &r->history[(size_t)at & (HISTORY-1)];
      double w = a[i] + (b[i]-a[i])*(pp-phase);
      for (int ch = 0; ch < 2; ++ch) out.x[ch] += f->x[ch]*w;
   }
   return out;
}
static size_t check(double from, double to) {
   Resampler r = {0};
   if (!rs_prepare(&r,from,to)) exit(1);
   size_t n = 0;
   uint32_t rnd = 12;
   for (int pass = 0; pass < 2; ++pass) {
      rs_reset(&r);
      r.offset = pass ? r.half + 13.625 : 0;
      int seen = 0;
      for (int i = 0; i <= 3*HISTORY+r.taps+100; ++i) {
         Frame f = {{0,0}};
         if (i == r.half+1 || i == HISTORY-1 || i == HISTORY+1 || i == 3*HISTORY)
            f.x[(i+pass)&1] = -1;
         if (i >= HISTORY+8 && i < HISTORY+3000) {
            rnd = rnd*1664525u+1013904223u;
            f.x[rnd & 1] = (int32_t)rnd / 2147483648.;
         }
         rs_push(&r,f);
         while (rs_ready(&r)) {
            Frame want = full(&r);
            Frame got = rs_pop(&r);
            if (memcmp(&want,&got,sizeof got)) {
               fprintf(stderr,"%.0f to %.0f, offset %.3f, input %d, output %zu\n",from,to,r.offset,i,n);
               exit(1);
            }
            seen |= (got.x[0] != 0) | (got.x[1] != 0) << 1;
            ++n;
         }
      }
      if (seen != 3) exit(1);
   }
   free(r.kernel);
   return n;
}
int main(void) {
   const double rates[] = {1000,8000,22050,32000,44100,47999,48000,88200,96000,192000,384000,1536000};
   size_t frames = 0;
   for (size_t i = 0; i < sizeof rates/sizeof *rates; ++i)
      frames += check(rates[i],44100) + check(44100,rates[i]);
   printf("PASS %zu stereo frames match the complete interpolation window\n",frames);
   return 0;
}
