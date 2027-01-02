/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#define MT_VERSION "1.0.2"
#define MT_BUILD 51
#define MT_REPO "https://github.com/nerazin/mono-super"
#define MT_VENDOR "Independent DSP"
#ifdef MT_DIAGNOSTICS
#define MT_NAME "Mono Super Test"
#define MT_CLAP_ID "works.reconstruction.monosuper.test"
#else
#define MT_NAME "Mono Super"
#define MT_CLAP_ID "works.reconstruction.monosuper"
#endif
#define MT_MIN_RATE 1000.0
#define MT_MAX_RATE 1536000.0
