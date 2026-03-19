#include "processor.h"
#include "version.h"

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "base/source/fstreamer.h"

#include <cstring>   // memset
#include <algorithm> // std::clamp

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace AegisAudio {

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------
AegisReverbProcessor::AegisReverbProcessor()
{
    // Tell the base class which controller handles the UI / parameters
    setControllerClass(AegisReverbControllerUID);
}

// ---------------------------------------------------------------------------
// initialize
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::initialize(FUnknown* context)
{
    tresult result = AudioEffect::initialize(context);
    if (result != kResultOk)
        return result;

    // Add a stereo audio input bus and a stereo audio output bus.
    // Use kAux for sidechain inputs.
    addAudioInput (STR16("Stereo In"),  SpeakerArr::kStereo);
    addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);

    return kResultOk;
}

// ---------------------------------------------------------------------------
// terminate
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::terminate()
{
    // Free any heap-allocated DSP resources here
    return AudioEffect::terminate();
}

// ---------------------------------------------------------------------------
// canProcessSampleSize
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::canProcessSampleSize(int32 symbolicSampleSize)
{
    // Support 32-bit float processing; return kResultFalse for 64-bit if unneeded
    if (symbolicSampleSize == kSample32)
        return kResultTrue;
    if (symbolicSampleSize == kSample64)
        return kResultFalse; // change to kResultTrue if you add double-precision paths
    return kResultFalse;
}

// ---------------------------------------------------------------------------
// setupProcessing
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::setupProcessing(ProcessSetup& setup)
{
    mSampleRate = setup.sampleRate;
    resetDSP();
    return AudioEffect::setupProcessing(setup);
}

// ---------------------------------------------------------------------------
// setActive
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::setActive(TBool state)
{
    if (state)
        resetDSP(); // Clear DSP state on activation
    return AudioEffect::setActive(state);
}

// ---------------------------------------------------------------------------
// process  (real-time audio thread — no allocations, no locks!)
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::process(ProcessData& data)
{
    // 1. Handle incoming parameter changes (automation, UI knobs, etc.)
    if (data.inputParameterChanges)
        handleParameterChanges(data.inputParameterChanges);

    // 2. If bypassed, copy input → output and return early
    if (mBypass)
    {
        // Pass-through: copy each input channel to the corresponding output
        for (int32 ch = 0; ch < data.numInputs; ++ch)
        {
            AudioBusBuffers& inBus  = data.inputs[ch];
            AudioBusBuffers& outBus = data.outputs[ch];
            for (int32 c = 0; c < inBus.numChannels; ++c)
            {
                if (inBus.channelBuffers32[c] && outBus.channelBuffers32[c])
                    std::memcpy(outBus.channelBuffers32[c],
                                inBus.channelBuffers32[c],
                                data.numSamples * sizeof(Sample32));
            }
        }
        return kResultOk;
    }

    // 3. Guard: nothing to process
    if (data.numInputs == 0 || data.numOutputs == 0 || data.numSamples == 0)
        return kResultOk;

    // 4. Grab I/O buffers (stereo assumed)
    AudioBusBuffers& inBus  = data.inputs[0];
    AudioBusBuffers& outBus = data.outputs[0];

    Sample32* inL  = inBus.channelBuffers32[0];
    Sample32* inR  = (inBus.numChannels > 1) ? inBus.channelBuffers32[1] : inBus.channelBuffers32[0];
    Sample32* outL = outBus.channelBuffers32[0];
    Sample32* outR = (outBus.numChannels > 1) ? outBus.channelBuffers32[1] : outBus.channelBuffers32[0];

    const float wet = mMix;
    const float dry = 1.0f - mMix;

    // 5. DSP loop — replace the body with your reverb algorithm
    for (int32 i = 0; i < data.numSamples; ++i)
    {
        float dryL = inL[i];
        float dryR = inR[i];

        // --- TODO: insert your reverb processing here ---
        // float wetL, wetR;
        // mReverb.process(dryL, dryR, wetL, wetR);
        float wetL = dryL; // placeholder: pass-through
        float wetR = dryR;
        // -------------------------------------------------

        outL[i] = mGain * (dry * dryL + wet * wetL);
        outR[i] = mGain * (dry * dryR + wet * wetR);
    }

    return kResultOk;
}

// ---------------------------------------------------------------------------
// getState  (serialize → save)
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::getState(IBStream* state)
{
    IBStreamer streamer(state, kLittleEndian);
    streamer.writeFloat(mMix);
    streamer.writeFloat(mRoomSize);
    streamer.writeFloat(mDamping);
    streamer.writeFloat(mPreDelay);
    streamer.writeInt8(mBypass ? 1 : 0);
    return kResultOk;
}

// ---------------------------------------------------------------------------
// setState  (deserialize → load)
// ---------------------------------------------------------------------------
tresult PLUGIN_API AegisReverbProcessor::setState(IBStream* state)
{
    IBStreamer streamer(state, kLittleEndian);
    float v = 0.f;
    int8  b = 0;
    if (!streamer.readFloat(v))  return kResultFalse; mMix      = v;
    if (!streamer.readFloat(v))  return kResultFalse; mRoomSize = v;
    if (!streamer.readFloat(v))  return kResultFalse; mDamping  = v;
    if (!streamer.readFloat(v))  return kResultFalse; mPreDelay = v;
    if (!streamer.readInt8(b))   return kResultFalse; mBypass   = (b != 0);
    return kResultOk;
}

// ---------------------------------------------------------------------------
// handleParameterChanges  (private)
// ---------------------------------------------------------------------------
void AegisReverbProcessor::handleParameterChanges(IParameterChanges* changes)
{
    int32 numParamsChanged = changes->getParameterCount();
    for (int32 p = 0; p < numParamsChanged; ++p)
    {
        IParamValueQueue* queue = changes->getParameterData(p);
        if (!queue) continue;

        ParamID id = queue->getParameterId();
        int32 numPoints = queue->getPointCount();
        // Take only the last point in the queue (most up-to-date value)
        ParamValue value = 0.0;
        int32 sampleOffset = 0;
        if (queue->getPoint(numPoints - 1, sampleOffset, value) != kResultTrue)
            continue;

        switch (id)
        {
            case kBypass:   mBypass   = (value > 0.5);              break;
            case kMix:      mMix      = static_cast<float>(value);  break;
            case kRoomSize: mRoomSize = static_cast<float>(value);  break;
            case kDamping:  mDamping  = static_cast<float>(value);  break;
            case kPreDelay: mPreDelay = static_cast<float>(value);  break;
            case kGain:     mGain     = static_cast<float>(value);  break;
            default: break;
        }
    }
}

// ---------------------------------------------------------------------------
// resetDSP  (private)
// ---------------------------------------------------------------------------
void AegisReverbProcessor::resetDSP()
{
    // Clear all internal DSP state here.
    // e.g. memset(mDelayLine, 0, sizeof(mDelayLine));
    //      mDelayWritePos = 0;
}

} // namespace AegisAudio
