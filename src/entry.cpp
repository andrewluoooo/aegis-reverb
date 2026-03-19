// ---------------------------------------------------------------------------
// entry.cpp — VST3 module entry point
//
// This file defines:
//   • GetPluginFactory()  — mandatory C export queried by every VST3 host
//   • Platform init/exit hooks (ModuleEntry / ModuleExit) via the SDK macro
// ---------------------------------------------------------------------------

#include "processor.h"
#include "controller.h"
#include "version.h"

// pluginfactory.h provides BEGIN_FACTORY_DEF / DEF_CLASS2 / END_FACTORY
// and also pulls in the platform ModuleEntry / ModuleExit stubs.
#include "public.sdk/source/main/pluginfactory.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

// ---------------------------------------------------------------------------
// BEGIN_FACTORY_DEF registers plugin metadata visible in the host's browser.
//   arg1: Vendor name
//   arg2: Vendor URL
//   arg3: Vendor email
// ---------------------------------------------------------------------------
BEGIN_FACTORY_DEF(
    AEGIS_REVERB_VENDOR,
    AEGIS_REVERB_URL,
    AEGIS_REVERB_EMAIL)

    // -----------------------------------------------------------------------
    // Register the Processor component
    // -----------------------------------------------------------------------
    DEF_CLASS2(
        INLINE_UID_FROM_FUID(AegisReverbProcessorUID),
        PClassInfo::kManyInstances,
        kVstAudioEffectClass,           // category: audio effect
        AEGIS_REVERB_NAME,              // plugin name shown in the host
        Vst::kDistributable,            // processor and controller can be on different machines
        Vst::PlugType::kFx,             // sub-category: generic FX
        AEGIS_REVERB_VERSION_STRING,
        kVstVersionString,              // SDK version (defined in the SDK)
        AegisAudio::AegisReverbProcessor::createInstance)

    // -----------------------------------------------------------------------
    // Register the Controller component
    // -----------------------------------------------------------------------
    DEF_CLASS2(
        INLINE_UID_FROM_FUID(AegisReverbControllerUID),
        PClassInfo::kManyInstances,
        kVstComponentControllerClass,   // category: controller
        AEGIS_REVERB_NAME "Controller",
        0,                              // no sub-category flags for controllers
        "",
        AEGIS_REVERB_VERSION_STRING,
        kVstVersionString,
        AegisAudio::AegisReverbController::createInstance)

END_FACTORY
