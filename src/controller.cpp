#include "controller.h"
#include "editor.h"
#include "version.h"

#include "public.sdk/source/vst/vsteditcontroller.h"
#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace AegisAudio {

// ---------------------------------------------------------------------------
// initialize — register all parameters with the host
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbController::initialize(FUnknown* context)
{
    tresult result = EditController::initialize(context);
    if (result != kResultOk)
        return result;

    // -------------------------------------------------------------------
    // Bypass — hosts expect a boolean bypass parameter
    // -------------------------------------------------------------------
    parameters.addParameter(
        STR16("Bypass"),
        /*units=*/ nullptr,
        /*stepCount=*/ 1,           // 1 = toggle (0 or 1)
        /*defaultValue=*/ 0.0,
        ParameterInfo::kCanAutomate | ParameterInfo::kIsBypass,
        kBypass);

    // -------------------------------------------------------------------
    // Mix (Dry/Wet)
    // -------------------------------------------------------------------
    auto* mixParam = new RangeParameter(
        STR16("Mix"), kMix, STR16("%"),
        /*minVal=*/ 0.0, /*maxVal=*/ 100.0, /*defaultVal=*/ 50.0,
        /*stepCount=*/ 0,
        ParameterInfo::kCanAutomate);
    parameters.addParameter(mixParam);

    // -------------------------------------------------------------------
    // Room Size
    // -------------------------------------------------------------------
    auto* roomParam = new RangeParameter(
        STR16("Room Size"), kRoomSize, STR16("%"),
        0.0, 100.0, 50.0, 0,
        ParameterInfo::kCanAutomate);
    parameters.addParameter(roomParam);

    // -------------------------------------------------------------------
    // Damping
    // -------------------------------------------------------------------
    auto* dampParam = new RangeParameter(
        STR16("Damping"), kDamping, STR16("%"),
        0.0, 100.0, 50.0, 0,
        ParameterInfo::kCanAutomate);
    parameters.addParameter(dampParam);

    // -------------------------------------------------------------------
    // Pre-Delay
    // -------------------------------------------------------------------
    auto* preDelayParam = new RangeParameter(
        STR16("Pre-Delay"), kPreDelay, STR16("ms"),
        0.0, 100.0, 0.0, 0,
        ParameterInfo::kCanAutomate);
    parameters.addParameter(preDelayParam);

    // -------------------------------------------------------------------
    // Gain
    // -------------------------------------------------------------------
    auto* gainParam = new RangeParameter(
        STR16("Gain"), kGain, STR16(""),
        0.0, 1.0, 1.0, 0,
        ParameterInfo::kCanAutomate);
    parameters.addParameter(gainParam);

    return kResultOk;
}

// ---------------------------------------------------------------------------
// terminate
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbController::terminate()
{
    return EditController::terminate();
}

// ---------------------------------------------------------------------------
// createView
// ---------------------------------------------------------------------------
IPlugView* PLUGIN_API AegisReverbController::createView(FIDString name)
{
    if (name && strcmp(name, ViewType::kEditor) == 0)
        return new AegisReverbEditor(this);
    return nullptr;
}

// ---------------------------------------------------------------------------
// setComponentState
// Called by the host to sync the controller's parameter display values with
// the processor's saved state after a project load.
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbController::setComponentState(IBStream* state)
{
    if (!state) return kResultFalse;

    IBStreamer streamer(state, kLittleEndian);
    float v = 0.f;
    int8  b = 0;

    if (!streamer.readFloat(v))  return kResultFalse;
    setParamNormalized(kMix,      v);           // Mix is already 0–1 normalized

    if (!streamer.readFloat(v))  return kResultFalse;
    setParamNormalized(kRoomSize, v);

    if (!streamer.readFloat(v))  return kResultFalse;
    setParamNormalized(kDamping,  v);

    if (!streamer.readFloat(v))  return kResultFalse;
    setParamNormalized(kPreDelay, v);

    if (!streamer.readInt8(b))   return kResultFalse;
    setParamNormalized(kBypass,   b ? 1.0 : 0.0);

    return kResultOk;
}

} // namespace AegisAudio
