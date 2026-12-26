/* mono_six.h - what lies between a Monomachine's tracks.
 *
 * The unit has two DSPs of three tracks each. Kernel B runs tracks 1-3 into
 * its three bus buffers (AB, CD, EF), cleared at each block, and sends them
 * to kernel A with its aux buffer (track 3's output) and each track's mono
 * sum. Kernel A's tracks 4-6 add to what B sent; A then applies AB=MIX or
 * 6xMONO and plays the buses.
 *
 * Per track (P:$113-$131, $2ed-$31f, $143-$218, $b3e-$b49 in kernel A):
 *   - the input: the aux buffer (word 37 bit 4), which holds the track before's
 *     output (NEIBOR) or, with bits 6/7, a copy of the ADC; else a bus buffer
 *     (bits 12/13, else EF) as it stands when the track runs;
 *   - the output is written to the aux buffer and added to the buses of bits
 *     0-2, each sum through the 24-bit limiter; with bit 3 and that bus's
 *     bit 12-14 it replaces the bus instead (an insert).
 *
 * mk_block is one kernel's block; m6_block joins the two as the DMA link does.
 * The tracks are the caller's: a kernel holds only what lies between them.
 * C99. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_SIX_H
#define MONO_SIX_H

#include "mono_track.h"

#define MK_TRACKS 3
#define MK_BUS (2 * MT_FRAMES)   /* a bus buffer: 16 frames, L/R interleaved */

enum { MK_OUT_AB = 1, MK_OUT_CD = 2, MK_OUT_EF = 4, MK_BUS_IN = 8, MK_AUX_IN = 0x10, MK_ADC_L = 0x40, MK_ADC_R = 0x80,
       MK_AB_MIX = 0x100, MK_6_MONO = 0x400, MK_BUS_AB = 0x1000, MK_BUS_CD = 0x2000, MK_BUS_EF = 0x4000 };

static const uint8_t mk_unit_machine[MT_MACHINES] = {1, 2, 4, 5, 14, 8, 9, 10, 12, 13, 15, 16, 17, 18, 19, 11, 3, 6, 7, 32, 33, 0};   /* the unit's numbers */

typedef struct {
   MonoTrack *track[MK_TRACKS];
   int rings, at;                 /* the aux buffers: three in kernel A, two in B, the next one each block */
   int32_t aux[3][MK_BUS];
   int32_t sums[3][MK_TRACKS * MT_FRAMES]; /* local and incoming 6xMONO rows */
   int32_t impulse[MK_TRACKS][64];  /* the last oscillator to use each track's impulse ring */
   int32_t sent[3][3][MK_BUS];   /* previous bus sets for prefetch and inherited sample reads */
   int32_t y62[32];               /* Y:$62.., the kernel's scratch the last delay pass left: the next track's AMP reads it */
   int32_t work[SR_MEM];          /* X:$0..$ff shared by the three tracks */
   MtCarry carry;
   int32_t ya4[12];              /* the last RINGMOD, FLANGER or SID in this kernel */
   int32_t yd4[12];              /* EQ samples from a stereo track or FM operator data */
   int startup;                   /* kernel B counts the first 17 blocks at Y:$126 */
   int32_t env, stage;            /* MULTI ENV: its level Y:$4ff and stage X:$500 */
   int32_t peak[MK_TRACKS][2];    /* each track's largest output sample of the last block, for its meter: read only */
} MonoKernel;

static void mk_reset(MonoKernel *k, int rings, MonoTrack *const track[MK_TRACKS]) {
   memset(k, 0, sizeof *k);
   k->rings = rings;
   memcpy(k->track, track, sizeof k->track);
}

/* MULTI ENV (P:$4a8), one more envelope over a kernel's three tracks: LEVEL
 * multiplies by its square. Only the first track runs it, from its own words:
 * 33 is a command (1 attack, 2 release) that becomes the stage, 24-27 are ATK,
 * DEC, SUS and REL, read through the AMP envelope's tables. Any other stage,
 * the one at power-on too, holds it at full. */
static void mk_env(MonoKernel *k, const int32_t *w) {
   const int wide = k->track[0] && k->track[0]->wide;
   if (w[W_MCMD]) k->stage = w[W_MCMD];
   if (k->stage == 1) {
      const mc_acc a = mc_w(k->env) + mc_w(wide && w[W_MATK] < 65536 ? 8388608 : mf_attack[(w[W_MATK] >> 16) & 127]);
      k->env = mc_sat(a);
      if (a >> 47 != 0 && a >> 47 != -1) k->stage = 4;   /* past full: decay */
   } else if (k->stage == 4) {
      const mc_acc a = -mc_mpy(k->env, (wide ? xr_multi : mf_decay)[(w[W_MDEC] >> 16) & 127]);
      if (a > mc_mpy(w[W_MSUS], w[W_MSUS])) k->env = mc_sat(a);
      else k->stage = 5;                                  /* sustain, from the next block */
   } else if (k->stage == 5) k->env = mc_sat(mc_mpy(w[W_MSUS], w[W_MSUS]));
   else if (k->stage == 2) k->env = mc_sat(-mc_mpy(k->env, (wide ? xr_multi : mf_decay)[(w[W_MREL] >> 16) & 127]));
   else k->env = MC_ONE;
}

/* The first DC lookup or FLANGER sweep after an assignment can
 * land in another track's storage. Read the active ring
 * if it owns this word. An effect awaiting init still has its samples
 * in the shared storage written by the previous machine. */
static int32_t mk_sample(const void *kernel, unsigned at) {
   const MonoKernel *k = (const MonoKernel *)kernel;
   if (at - DP_ROM < DP_ROM_WORDS) return dp_rom_at(at);
   if (at - 0x120000u < MK_TRACKS * 2 * MD_LINE) {
      const unsigned line = (at - 0x120000u) / MD_LINE;
      return k->track[line / 2]->delay.line[line % 2][at & MD_MASK];
   }
   if (at - 0x114000u >= MK_TRACKS * 0x4000u) return 0;
   const MonoTrack *t = k->track[(at - 0x114000u) / 0x4000];
   const unsigned i = at & 0x3fff;
   if (!t->init && !t->none) {
      if ((t->machine == MT_ENS || t->machine == MT_DENS) && i < 1024) return t->sw.delay[i];
      if (t->machine == MT_FLANGER && i < 2 * MFL_RING) return t->flanger.ring[i / MFL_RING][i & MFL_MASK];
      if (t->machine == MT_CHORUS && i < 4096) {
         const unsigned pos = t->chorus.pos;
         return t->chorus.ring[i / 2048][(pos - 2048 + ((i - pos) & 2047)) & MH_MASK];
      }
   }
   return t->reverb.ram[i];
}

/* Shared X and Y words outside the machine. An incoming DC blocker
 * reads X only. SRR can also use the corresponding Y word as a fraction. */
static int32_t mk_track_word(const MonoTrack *t, unsigned i, int low) {
   const MonoCore *f = &t->filter;
   const McChannel *left = &f->ch[0], *right = &f->ch[1];
   const MonoDelay *d = &t->delay;
   if (low && i < 0xc1) return 0;
   switch (i) {
   case 0x01: return t->pitch;
   case 0x02: return t->trn.target;
   case 0x03: return t->trn.start;
   case 0x04: return mc_hi(t->trn.now);
   case 0x05: return dp_sx(mc_lo(t->trn.now));
   case 0x06: return t->glide.start;
   case 0x07: return t->glide.target;
   case 0x08: return mc_hi(t->glide.now);
   case 0x09: return dp_sx(mc_lo(t->glide.now));
   case 0x0b: return t->none ? 0 : mt_headroom[t->machine];
   case 0x0e: return t->history.previous_pulse_index;
   case 0x0f: return !t->none && !mt_stereo[t->machine];
   case 0x27: return t->neighbour;
   case 0xc1: return low ? f->hp.step : f->hp.shifted;
   case 0xc2: return low ? f->lp.step : f->lp.shifted;
   case 0xc3: return low ? left->down[0] : left->down[1];
   case 0xc4: return low ? left->down[2] : left->down[3];
   case 0xc5: return low ? right->down[0] : left->down[4];
   case 0xc6: return low ? right->down[1] : right->down[2];
   case 0xc7: return low ? right->down[3] : right->down[4];
   case 0xc8: return low ? left->up[0] : left->up[1];
   case 0xc9: return low ? left->up[2] : right->up[0];
   case 0xca: return low ? right->up[1] : right->up[2];
   case 0xcb: return low ? d->hist[0] : d->hist[1];
   case 0xcc: return low ? d->aa[1] : d->aa[0];
   case 0xcd: return low ? dp_sx(md_lo(d->target_rate)) : md_hi(d->target_rate);
   case 0xce: return low ? dp_sx(md_lo(d->target_time)) : md_hi(d->target_time);
   case 0xcf: return low ? dp_sx(md_lo(d->rate)) : md_hi(d->rate);
   case 0xd0: return low ? dp_sx(md_lo(d->time)) : md_hi(d->time);
   case 0xd1: return low ? 0x120000 + 2 * MD_LINE * d->slot : 0;
   case 0xd3: return low ? d->hp_x[1] : d->hp_x[0];
   case 0xd4: return low ? d->hp_y[1] : d->hp_y[0];
   case 0xd5: return low ? d->lp[1] : d->lp[0];
   case 0xd6: return low ? dp_sx(md_lo(d->wpos)) : md_hi(d->wpos);
   case 0xd7: return low ? t->amp.level : 0;
   case 0xd8: return low ? t->amp.held : t->amp.stage;
   case 0xd9: return low ? t->eqf : t->hp_target;
   case 0xda: return low ? t->lp_target : t->fheld;
   case 0xdb: return low ? t->fstage : t->fenv;
   case 0xdc: return low ? left->eq_in[1] : left->eq_in[0];
   case 0xdd: return low ? left->eq_ap[1] : left->eq_ap[0];
   case 0xde: return low ? right->eq_in[1] : right->eq_in[0];
   case 0xdf: return low ? right->eq_ap[1] : right->eq_ap[0];
   case 0xe0: return low ? f->lp.a : f->lp.b;
   case 0xe1: return low ? f->lp.gain : 0;
   case 0xe2: return low ? dp_sx(mc_lo(left->lp_a)) : mc_hi(left->lp_a);
   case 0xe3: return low ? dp_sx(mc_lo(left->lp_b)) : mc_hi(left->lp_b);
   case 0xe4: return low ? dp_sx(mc_lo(right->lp_a)) : mc_hi(right->lp_a);
   case 0xe5: return low ? dp_sx(mc_lo(right->lp_b)) : mc_hi(right->lp_b);
   case 0xe6: return low ? f->hp.a : f->hp.b;
   case 0xe7: return low ? f->hp.gain : 0;
   case 0xe8: return low ? left->hp_in[0] : left->hp_in[1];
   case 0xe9: return low ? dp_sx(mc_lo(left->hp_a)) : mc_hi(left->hp_a);
   case 0xea: return low ? dp_sx(mc_lo(left->hp_b)) : mc_hi(left->hp_b);
   case 0xeb: return low ? right->hp_in[0] : right->hp_in[1];
   case 0xec: return low ? dp_sx(mc_lo(right->hp_a)) : mc_hi(right->hp_a);
   case 0xed: return low ? dp_sx(mc_lo(right->hp_b)) : mc_hi(right->hp_b);
   case 0xee: return low ? f->smooth_f : f->smooth_g;
   case 0xef: return low ? dp_sx(mc_lo(left->smooth[0])) : mc_hi(left->smooth[0]);
   case 0xf0: return low ? dp_sx(mc_lo(right->smooth[0])) : mc_hi(right->smooth[0]);
   case 0xf1: return low ? dp_sx(mc_lo(left->smooth[1])) : mc_hi(left->smooth[1]);
   case 0xf2: return low ? dp_sx(mc_lo(right->smooth[1])) : mc_hi(right->smooth[1]);
   case 0xf3: return low ? f->dc_c : f->dc_t;
   case 0xf4: return low ? dp_sx(mc_lo(left->dc[0])) : mc_hi(left->dc[0]);
   case 0xf5: return low ? dp_sx(mc_lo(right->dc[0])) : mc_hi(right->dc[0]);
   case 0xf6: return low ? left->dc_in[0] : right->dc_in[0];
   case 0xf7: return low ? dp_sx(mc_lo(left->dc[1])) : mc_hi(left->dc[1]);
   case 0xf8: return low ? dp_sx(mc_lo(right->dc[1])) : mc_hi(right->dc[1]);
   case 0xf9: return low ? left->dc_in[1] : right->dc_in[1];
   case 0xfa: return low ? t->amp.gain[1] : t->amp.gain[0];
   case 0xfb: return low ? t->srr.last[1] : t->srr.last[0];
   case 0xfc: return low ? dp_sx(t->srr.phase_lo) : t->srr.phase_hi;
   case 0xfd: return low ? t->srr.s1[1] : t->srr.s1[0];
   case 0xfe: return low ? t->srr.s2[1] : t->srr.s2[0];
   case 0xff: return low ? t->level : 0;
   default: return 0;
   }
}

/* A stale index can reach the buses and NEIBOR as well. A has three
 * sets at X:$140, B has two. The current set includes earlier tracks'
 * contributions in this block, including any inserts. */
static int32_t mk_pole_sample(const MonoKernel *k, unsigned at, int32_t bus[3][MK_BUS]) {
   if (at < SR_MEM) return k->work[at];
   if (at - 0x500u < 0x300u) {
      const unsigned n = (at - 0x500u) / 256, i = at & 255;
      if (i - 0x80u < 64) return k->impulse[n][i - 0x80];
      if (i - 0x28u < 0x58) return mt_machine_word(k->track[n], (int)i - 0x28, 0);
      if (!i && !n) return k->stage;
      return mk_track_word(k->track[n], i, 0);
   }
   const unsigned pos = at - (k->rings == 2 ? 0x24du : 0x2ccu);
   if (pos < (unsigned)k->rings * MK_TRACKS * MT_FRAMES)
      return k->sums[pos / (MK_TRACKS * MT_FRAMES)][pos % (MK_TRACKS * MT_FRAMES)];
   if (at - 0x140u >= 4u * k->rings * MK_BUS) return mk_sample(k, at);
   const int offset = (int)at - 0x140;
   const int row = offset / (k->rings * MK_BUS), slot = (offset / MK_BUS) % k->rings;
   const int i = offset % MK_BUS;
   if (row == 3) return k->aux[slot][i];
   return slot == k->at ? bus[row][i] : k->sent[slot][row][i];
}

static const int32_t *mk_impulse(const MonoTrack *t) {
   if (t->none) return NULL;
   if (t->machine == MT_VO6) return t->vo6.osc.ring;
   if (t->machine == MT_RINGMOD) return t->ringmod.ring;
   if (t->machine >= MT_SAW && t->machine <= MT_ENS) return t->sw.ring;
   return NULL;
}

/* The rare SRR read past the filter uses the same live samples as
 * an inherited DC coefficient. Keep the two paths on the same data. */
typedef struct {
   const MonoKernel *kernel;
   const int32_t (*w)[MT_WORDS];
   const int32_t *adc;
   int track;
   int32_t (*bus)[MK_BUS];
} MkSources;

static int32_t mk_srr_word(const void *context, unsigned addr, int low) {
   const MkSources *src = (const MkSources *)context;
   const MonoKernel *k = src->kernel;
   if (addr >= 0x100000) {
      if (addr >= 0x114000 && addr < 0x138000) return mk_sample(k, addr);
      return mt_data_word(k->track[0], addr);
   }
   if (low) {
      if (addr - 0x100u < MK_BUS) return k->track[src->track]->srr.raw[addr - 0x100];
      if (addr - 0x131u < 515) return ms_impulse[addr - 0x131];
      if (addr - 0x334u < 256) return dp_fir[(addr - 0x334) / 32][(addr - 0x334) % 32];
      if (addr - 0x500u < 0x300u) {
         const int n = (addr - 0x500) / 256, i = addr & 255;
         if (i == 36) return k->track[n]->none ? 0 : mk_unit_machine[k->track[n]->machine];
         if (i < MT_WORDS) return src->w[n][i];
         if (i < 0x80) return mt_machine_word(k->track[n], i - 0x28, 1);
         if (i >= 0xc1) return mk_track_word(k->track[n], i, 1);
      }
      if (addr - 0x120u < MK_TRACKS) {
         const MonoTrack *t = k->track[addr - 0x120];
         return t->none ? 0 : mk_unit_machine[t->machine];
      }
      if (addr == 0x126 && k->rings == 2) return 0x400 + k->startup;
      if (addr == 0x123) return 0x528 + 256*src->track;
      if (addr == 0x124) return src->track;
      if (addr == 0x4ff) return k->env;
      return 0;
   }
   /* Pointers into the live bus and mono rows. The writing pointer
    * advances by one track while the base stays fixed. */
   const int b = k->rings == 2, n = src->track;
   const unsigned p = addr - (b ? 0x240u : 0x2c0u);
   if (p < 4) return 0x140 + (int)(k->at + k->rings*p)*MK_BUS;
   if (p == (b ? 5u : 4u)) return src->w[n][W_ROUTE];
   if (b) {
      if (p == 11) return 0x24d + (3*k->at + n)*MT_FRAMES;
      if (p == 12) return 0x24d + (1-k->at)*3*MT_FRAMES;
   } else {
      const int row = (3 - k->at) % 3;
      if (p == 8) return 0x140 + ((k->at + 2) % 3)*MK_BUS;
      if (p == 9) return 0x2cc + (3*row + n)*MT_FRAMES;
      if (p == 10) return 0x2cc + (2-k->at)*3*MT_FRAMES;
      if (p == 11) return 0x2cc + row*3*MT_FRAMES;
   }
   /* The current machine has already added its edges this block. */
   const unsigned tap = addr - (0x580u + 256u*n);
   if (tap < 64) {
      const int32_t *ring = mk_impulse(k->track[n]);
      if (ring) return ring[tap];
   }
   if (addr - 0x100u < MK_BUS) return src->adc[addr - 0x100];
   if (addr >= 0x35c && addr < 0x500) return mt_data_word(k->track[0], addr);
   return addr < 0x800 ? mk_pole_sample(k, addr, src->bus) : 0;
}

/* One block of three tracks. w: their block words. adc: 16 ADC frames, L/R.
 * bus: AB, CD, EF as they stand (B: zeros; A: what B sent), then with these
 * tracks. mono: 16 words a track, its (L + R) / 2. */
static void mk_inputs(MonoKernel *k, const int32_t w[MK_TRACKS][MT_WORDS], const int32_t *const input[MK_TRACKS],
                      int32_t bus[3][MK_BUS], int32_t mono[MK_TRACKS * MT_FRAMES]) {
   if (k->rings == 2 && k->startup < 17) ++k->startup;
   int32_t *aux = k->aux[k->at];
   const int stage = w[0][W_MCMD] ? w[0][W_MCMD] : k->stage;
   k->track[0]->multi_pre = stage == 4 ? mc_sat(mc_mpy(w[0][W_MSUS], w[0][W_MSUS])) : w[0][W_MCMD];
   mk_env(k, w[0]);
   for (int n = 0; n < MK_TRACKS; ++n) {
      MonoTrack *t = k->track[n];
      const uint32_t r = (uint32_t)w[n][W_ROUTE];
      const int32_t *adc = input[n];
      if (r & (MK_ADC_L | MK_ADC_R))   /* P:$2ed: one side to both, or both */
         for (int i = 0; i < MK_BUS; ++i)
            aux[i] = adc[(r & MK_ADC_L) && (r & MK_ADC_R) ? i : (i & ~1) | (r & MK_ADC_R ? 1 : 0)];
      const int32_t *src = r & MK_AUX_IN ? aux : bus[r & MK_BUS_AB ? 0 : r & MK_BUS_CD ? 1 : 2];
      for (int i = 0; i < MT_FRAMES; ++i) { t->in[0][i] = src[2 * i]; t->in[1][i] = src[2 * i + 1]; }

      /* DYNAMIX prefetches the right sample just beyond its input.
       * It goes to X:$61, which SRR can use when its step drops. */
      if (t->machine == MT_DYNAMIX) {
         const int b = r & MK_AUX_IN ? 3 : r & MK_BUS_AB ? 0 : r & MK_BUS_CD ? 1 : 2;
         int next = k->at + 1, row = b;
         if (next == k->rings) { next = 0; ++row; }
         const int32_t sample = row < 3 ? k->sent[next][row][1] :
            row == 3 ? k->aux[next][1] : 0x140 + (2*k->rings - 1)*MK_BUS;
         const int32_t inp = w[n][W_SYN + 7];
         k->work[0x61] = mx_sat(mx_mpy(sample, mx_sat(mx_mpy(inp, inp))) * 4);
      }

      int32_t out[2][MT_FRAMES];
      memcpy(t->delay.y62, k->y62, sizeof k->y62);
      t->delay.slot = n;
      if (t->history.ram_at) {
         const unsigned tap = t->history.ram_at - (0x580u + 256u*n);
         if (tap < 64) t->history.pole_tap = tap + 1;
         else t->history.pole = mk_pole_sample(k, t->history.ram_at, bus);
         t->history.ram_at = 0;
      }
      t->carry = k->carry;
      memcpy(t->ya4, k->ya4, sizeof k->ya4);
      if (t->srr.phase_hi < 0 && !t->wide) {
         const MonoDelay *prev = &k->track[n ? n - 1 : MK_TRACKS - 1]->delay;
         memcpy(t->srr.y91 + (0xd4 - 0x91), k->yd4, sizeof k->yd4);
         memcpy(t->srr.y91 + (0xe0 - 0x91), prev->ye0, sizeof prev->ye0);
      }
      t->fade = k->env;
      t->neighbour = n ? k->track[n - 1]->pitch : 0;   /* X:(r6-1): the track before wrote its pitch there in this block */
      const MflMemory memory = {k, 0x114000u + n*0x4000u, mk_sample};
      const MkSources sources = {k, w, adc, n, bus};
      const SrMemory shared = {&sources, mk_srr_word, 0x140 + (3*k->rings + k->at)*MK_BUS};
      mt_block_work(t, w[n], out, k->work, &memory, &shared);
      for (int ch = 0; ch < 2; ++ch) {
         int32_t pk = 0;
         for (int i = 0; i < MT_FRAMES; ++i) { const int32_t a = out[ch][i] < 0 ? -out[ch][i] : out[ch][i]; if (a > pk) pk = a; }
         k->peak[n][ch] = pk;
      }
      memcpy(k->y62, t->delay.y62, sizeof k->y62);
      if (t->none || mt_stereo[t->machine]) memcpy(k->yd4, t->srr.y91 + (0xd4 - 0x91), sizeof k->yd4);
      else if (t->machine >= MT_STAT && t->machine <= MT_DYN) memcpy(k->yd4, t->fm.yd4, sizeof k->yd4);
      k->carry = t->carry;
      /* Mixing into a bus prefetches the first delay return. With
       * no addition the LEVEL pass leaves Y:$40 in Y0 instead. */
      const uint32_t added = (r & MK_BUS_IN) ? r & ~(r >> 12) : r;
      if (!(added & 7)) k->carry.vowel = k->carry.y40;
      if (t->none) {}   /* no machine yet: nothing writes them */
      else if (t->machine == MT_ENS) memcpy(k->ya4, t->sw.ya4, sizeof t->sw.ya4);
      else if (t->machine == MT_RINGMOD) memcpy(k->ya4, t->ringmod.ya4, sizeof k->ya4);
      else if (t->machine == MT_FLANGER) memcpy(k->ya4, t->flanger.ya4, sizeof k->ya4);
      else if (t->machine == MT_SID) memcpy(k->ya4, t->sid.ya4, sizeof k->ya4);   /* SID's samples lie over them too */
      /* A cycles through mono sets 0, 2, 1 while B uses 0, 1. */
      const int row = k->rings == 2 ? k->at : (3 - k->at) % 3;
      memcpy(k->sums[row] + n * MT_FRAMES, t->mono, sizeof t->mono);
      memcpy(mono + n * MT_FRAMES, t->mono, sizeof t->mono);
      const int32_t *ring = mk_impulse(t);
      if (ring) memcpy(k->impulse[n], ring, sizeof k->impulse[n]);
      for (int i = 0; i < MT_FRAMES; ++i) { aux[2 * i] = out[0][i]; aux[2 * i + 1] = out[1][i]; }

      for (int b = 0; b < 3; ++b) {   /* P:$143 */
         if (!(r & (1u << b))) continue;
         if ((r & MK_BUS_IN) && (r & (MK_BUS_AB << b))) memcpy(bus[b], aux, sizeof bus[b]);
         else for (int i = 0; i < MK_BUS; ++i) bus[b][i] = mc_sat(mc_w(bus[b][i]) + mc_w(aux[i]));
      }
   }
   if (k->rings == 2) memcpy(k->sent[k->at], bus, sizeof k->sent[0]);
   k->at = (k->at + 1) % k->rings;
}

/* Isolated kernel with one common DMA position for all three tracks. */
static void mk_block(MonoKernel *k, const int32_t w[MK_TRACKS][MT_WORDS], const int32_t *adc,
                     int32_t bus[3][MK_BUS], int32_t mono[MK_TRACKS * MT_FRAMES]) {
   const int32_t *input[MK_TRACKS] = {adc, adc, adc};
   mk_inputs(k, w, input, bus, mono);
}

/* Kernel A's end of block (P:$1a3), by its last track's word 37. bmono: B's
 * three mono sums, mono: A's. */
static void mk_modes(MonoKernel *k, uint32_t route, int32_t bus[3][MK_BUS], const int32_t *bmono, const int32_t *mono) {
   if (route & MK_AB_MIX) {   /* AB + CD + EF, each x (1 - 2^-23) */
      for (int i = 0; i < MK_BUS; ++i)
         bus[0][i] = mc_sat(mc_mpy(0x7fffff, bus[0][i]) + mc_mpy(0x7fffff, bus[1][i]) + mc_mpy(0x7fffff, bus[2][i]));
   } else if (route & MK_6_MONO) {   /* a track an output: A-C are B's tracks, D-F are A's */
      for (int i = 0; i < MT_FRAMES; ++i) {
         bus[0][2 * i] = bmono[i];
         bus[0][2 * i + 1] = bmono[MT_FRAMES + i];
         bus[1][2 * i] = bmono[2 * MT_FRAMES + i];
         bus[1][2 * i + 1] = mono[i];
         bus[2][2 * i] = mono[MT_FRAMES + i];
         bus[2][2 * i + 1] = mono[2 * MT_FRAMES + i];
      }
   }
   memcpy(k->sent[(k->at + 2) % 3], bus, sizeof k->sent[0]);
   if (route & MK_AB_MIX) k->carry.vowel = MC_ONE;
}

/* ---- the two kernels joined ---------------------------------------------------
 * Read from the kernels' DMA set-up (the lab's kernel harness has no second
 * DSP; the whole emulated unit has): A, after its first track, toggles a port
 * C pin and arms a DMA from its serial receiver into the bus buffers and the
 * aux buffer of its NEXT block (four rows of 32 words), then into the mono
 * buffer its 6xMONO reads at the end of THIS block (P:$189, $259). B waits
 * for that pin, sends the block it has just finished (buses, aux buffer, then
 * mono sums; P:$193, $211) and starts its next one. So B's buses reach the
 * outputs two blocks after A's of the same block words, track 3 reaches track
 * 4 as late, and B's mono sums come one block after.
 * The whole-unit trace confirms both transfers in all three routing modes. */
typedef struct {
   MonoKernel b, a;                         /* tracks 1-3, tracks 4-6 */
   int32_t sent[2][3][MK_BUS];              /* B's buses of the last block and of the one before */
   int32_t aux[2][MK_BUS];                  /* and its aux buffer, track 3's output: the DMA's fourth row (B P:$19b, A P:$197) */
   int32_t bmono[MK_TRACKS * MT_FRAMES];    /* B's mono sums of the last block */
   int32_t pitch[2], prch[2];             /* pitch in transit and the two held PRCH words */
} MonoSix;

static void m6_reset(MonoSix *s, MonoTrack *const track[2 * MK_TRACKS]) {
   memset(s, 0, sizeof *s);
   mk_reset(&s->b, 2, track);
   mk_reset(&s->a, 3, track + MK_TRACKS);
}

/* Before changing any track pointers, sample the previous block's X:$701.
 * The two control transfers alternate. A reading travels for one more
 * block before the other DSP uses it, then stays there for two blocks.
 * Track 1 follows 6, track 4 follows 3. The other tracks use X:(r6-1). */
static void m6_prch(MonoSix *s, int32_t w[2 * MK_TRACKS][MT_WORDS], int first) {
   if (first) {
      s->prch[0] = s->pitch[0];
      s->pitch[1] = s->b.track[MK_TRACKS - 1]->pitch;
   } else {
      s->prch[1] = s->pitch[1];
      s->pitch[0] = s->a.track[MK_TRACKS - 1]->pitch;
   }
   w[0][W_PRCH] = s->prch[0];
   w[MK_TRACKS][W_PRCH] = s->prch[1];
}

/* Each track copies the completed half of the 32-frame ADC ring.
 * Track 3 has crossed the next DMA boundary. The other DSP's half
 * starts five samples after track 1's in the two-DSP trace. */
enum { M6_AHEAD = MT_FRAMES + 3, M6_INPUT = MT_FRAMES + M6_AHEAD };

static const int32_t *m6_input(int track, const int32_t *adc) {
   const int offset = track < 2 ? 0 : track == 2 ? MT_FRAMES : 5;
   return adc + 2 * offset;
}

/* RINGMOD latches a second position during assignment, then advances
 * it by one block per call. These are the most frequent offsets from
 * INP A+B. Tracks 2 and 3 can start one sample earlier on the unit. */
static void m6_ext(int track, const int32_t adc[2 * M6_INPUT], int32_t out[2][MT_FRAMES]) {
   static const int offset[2 * MK_TRACKS] = {8, 14, 3, -1, 4, 9};
   const int32_t *src = m6_input(track, adc) + 2 * offset[track];
   for (int i = 0; i < MT_FRAMES; ++i) {
      out[0][i] = src[2*i];
      out[1][i] = src[2*i + 1];
   }
}

/* One block of all six tracks. adc starts at track 1 and includes
 * M6_AHEAD future frames. bus is the three pairs A/B, C/D, E/F. */
static void m6_block(MonoSix *s, const int32_t w[2 * MK_TRACKS][MT_WORDS], const int32_t adc[2 * M6_INPUT],
                     int32_t bus[3][MK_BUS]) {
   int32_t mono[MK_TRACKS * MT_FRAMES];
   const int32_t *input[2 * MK_TRACKS];
   for (int i = 0; i < 2 * MK_TRACKS; ++i) {
      MonoTrack *t = (i < MK_TRACKS ? s->b.track : s->a.track)[i % MK_TRACKS];
      input[i] = m6_input(i, adc);
      if (t->machine == MT_RINGMOD) m6_ext(i, adc, t->ext);
   }
   memcpy(bus, s->sent[1], sizeof s->sent[1]);
   memcpy(s->a.sums[2 - s->a.at], s->bmono, sizeof s->bmono);
   memcpy(s->a.aux[s->a.at], s->aux[1], sizeof s->aux[1]);   /* so track 4's NEIBOR is track 3, as late as B's buses */
   mk_inputs(&s->a, w + MK_TRACKS, input + MK_TRACKS, bus, mono);
   mk_modes(&s->a, (uint32_t)w[2 * MK_TRACKS - 1][W_ROUTE], bus, s->bmono, mono);
   memcpy(s->sent[1], s->sent[0], sizeof s->sent[0]);
   memset(s->sent[0], 0, sizeof s->sent[0]);
   memcpy(s->aux[1], s->aux[0], sizeof s->aux[0]);
   const int32_t *aux = s->b.aux[s->b.at];
   mk_inputs(&s->b, w, input, s->sent[0], s->bmono);
   memcpy(s->aux[0], aux, sizeof s->aux[0]);
}

#endif
