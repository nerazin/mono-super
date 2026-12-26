/* The normal timing of the 1.32B control loop, measured across both
 * DSPs. The editor uses the same periods as the audio thread.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_CLOCK_H
#define MONO_CLOCK_H

enum {
   MT_FRAMES = 16,
   MT_CONTROL_BLOCKS = 2,
   MT_CONTROL_SAMPLES = MT_CONTROL_BLOCKS * MT_FRAMES,
   MT_GATE_SAMPLES = 2 * MT_CONTROL_SAMPLES,
   MT_LFO_BLOCKS = 8 * MT_CONTROL_BLOCKS,
   MT_LFO_SAMPLES = MT_LFO_BLOCKS * MT_FRAMES
};

#endif
