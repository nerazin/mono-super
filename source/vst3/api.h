/* Short names for the unmodified Steinberg C interfaces.
 * SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <vst3_c_api.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VCALL SMTG_STDMETHODCALLTYPE
#define OK Steinberg_kResultOk
#define NO Steinberg_kResultFalse
#define INVALID Steinberg_kInvalidArgument
#define UNSUPPORTED Steinberg_kNoInterface
#define UID_IS(iid, name) (memcmp((iid), Steinberg_##name##_iid, 16) == 0)
#define VST_IS(iid, name) UID_IS(iid, Vst_##name)
#define VST_TYPE(name) typedef struct Steinberg_Vst_##name name
#define BASE_TYPE(name) typedef struct Steinberg_##name name
typedef Steinberg_tresult Result;
typedef Steinberg_TUID UID;
typedef Steinberg_TBool VBool;
typedef Steinberg_Vst_ParamID ParamID;
typedef Steinberg_Vst_String128 String128;
typedef Steinberg_Vst_TChar TChar;
typedef Steinberg_Vst_SpeakerArrangement Arrangement;
BASE_TYPE(FUnknown);
BASE_TYPE(IBStream);
BASE_TYPE(PClassInfo);
BASE_TYPE(PClassInfo2);
BASE_TYPE(PClassInfoW);
BASE_TYPE(PFactoryInfo);
BASE_TYPE(IPluginFactory);
BASE_TYPE(IPluginFactory2);
BASE_TYPE(IPluginFactory3);
BASE_TYPE(IPlugView);
BASE_TYPE(IPlugViewContentScaleSupport);
BASE_TYPE(IPlugFrame);
BASE_TYPE(ViewRect);
BASE_TYPE(Linux_ITimerHandler);
BASE_TYPE(Linux_IRunLoop);
VST_TYPE(IComponent);
VST_TYPE(IAudioProcessor);
VST_TYPE(IEditController);
VST_TYPE(IMidiMapping);
VST_TYPE(IUnitInfo);
VST_TYPE(UnitInfo);
VST_TYPE(ProgramListInfo);
VST_TYPE(IProcessContextRequirements);
VST_TYPE(IComponentHandler);
VST_TYPE(IComponentHandler2);
VST_TYPE(IEventList);
VST_TYPE(IParameterChanges);
VST_TYPE(IParamValueQueue);
VST_TYPE(ProcessData);
VST_TYPE(ProcessSetup);
VST_TYPE(ProcessContext);
VST_TYPE(AudioBusBuffers);
VST_TYPE(ParameterInfo);
VST_TYPE(BusInfo);
VST_TYPE(RoutingInfo);
VST_TYPE(Event);
#undef BASE_TYPE
#undef VST_TYPE

/* This ID identifies the instrument in projects. Keep it across versions.
 * SMTG_INLINE_UID handles the COM byte order on Windows. */
#ifdef MT_DIAGNOSTICS
/* The local test instrument can coexist with the release in one DAW. */
static const UID mono_super_cid = SMTG_INLINE_UID(0xD6742498, 0x327B445F, 0xA91485F7, 0x5E0F84F1);
#else
static const UID mono_super_cid = SMTG_INLINE_UID(0x145EF174, 0xE78E4A8F, 0x9080365B, 0xFD2EACC4);
#endif
#if defined(__APPLE__)
#define VIEW_API Steinberg_kPlatformTypeNSView
#elif defined(_WIN32)
#define VIEW_API Steinberg_kPlatformTypeHWND
#else
#define VIEW_API Steinberg_kPlatformTypeX11EmbedWindowID
#endif

enum {
   V_AUDIO = Steinberg_Vst_MediaTypes_kAudio, V_EVENT = Steinberg_Vst_MediaTypes_kEvent,
   V_IN = Steinberg_Vst_BusDirections_kInput, V_OUT = Steinberg_Vst_BusDirections_kOutput,
   V_NOTE_ON = Steinberg_Vst_Event_EventTypes_kNoteOnEvent,
   V_NOTE_OFF = Steinberg_Vst_Event_EventTypes_kNoteOffEvent,
   V_DATA = Steinberg_Vst_Event_EventTypes_kDataEvent,
   V_F32 = Steinberg_Vst_SymbolicSampleSizes_kSample32, V_F64 = Steinberg_Vst_SymbolicSampleSizes_kSample64
};
#define V_STATE(k) Steinberg_Vst_ProcessContext_StatesAndFlags_k##k
#define V_NEED(k) Steinberg_Vst_IProcessContextRequirements_Flags_kNeed##k
#define V_PARAM(k) Steinberg_Vst_ParameterInfo_ParameterFlags_k##k
#define V_RESTART(k) Steinberg_Vst_RestartFlags_k##k
