#include "processor.h"
#include "version.h"

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "base/source/fstreamer.h"

#include <cstring>   // memset
#include <algorithm> // std::clamp
#include <array>
#include <cmath>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace AegisAudio {
namespace {
constexpr std::array<int, 4> kCombTuningSamples44100 {{1116, 1188, 1277, 1356}};
constexpr std::array<int, 2> kAllpassTuningSamples44100 {{225, 556}};

inline int wrapInc(int index, int length)
{
    ++index;
    return (index >= length) ? 0 : index;
}
} // namespace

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
    addEventInput(STR16("Event In"), 1);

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
    if (data.inputEvents)
        handleNoteEvents(data.inputEvents);

    // 2. If bypassed, copy input → output and return early
    if (mBypass)
    {
        // Pass-through: copy each input channel to the corresponding output
        const int32 busCount = std::min(data.numInputs, data.numOutputs);
        for (int32 ch = 0; ch < busCount; ++ch)
        {
            AudioBusBuffers& inBus  = data.inputs[ch];
            AudioBusBuffers& outBus = data.outputs[ch];
            if (!inBus.channelBuffers32 || !outBus.channelBuffers32)
                continue;

            const int32 channelCount = std::min(inBus.numChannels, outBus.numChannels);
            for (int32 c = 0; c < channelCount; ++c)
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
    if (inBus.numChannels < 1 || outBus.numChannels < 1)
        return kResultOk;
    if (!inBus.channelBuffers32 || !outBus.channelBuffers32)
        return kResultOk;

    Sample32* inL  = inBus.channelBuffers32[0];
    Sample32* inR  = (inBus.numChannels > 1) ? inBus.channelBuffers32[1] : inBus.channelBuffers32[0];
    Sample32* outL = outBus.channelBuffers32[0];
    Sample32* outR = (outBus.numChannels > 1) ? outBus.channelBuffers32[1] : outBus.channelBuffers32[0];
    if (!inL || !inR || !outL || !outR)
        return kResultOk;

    const float wet = mMix;
    const float dry = 1.0f - mMix;
    const float feedback = std::clamp(0.65f + 0.27f * mRoomSize, 0.0f, 0.98f);
    const float damp = std::clamp(0.05f + 0.90f * mDamping, 0.0f, 0.99f);
    const float preDelayMs = std::clamp(mPreDelay, 0.0f, 1.0f) * 200.0f;
    const int preDelaySamples = std::clamp(static_cast<int>(preDelayMs * static_cast<float>(mSampleRate) / 1000.0f),
                                           0, kMaxDelaySamples - 1);
    constexpr float combNorm = 1.0f / static_cast<float>(kNumCombs);
    constexpr float allpassFeedback = 0.5f;

    // 5. DSP loop — simple Schroeder reverb (pre-delay -> combs -> all-pass)
    for (int32 i = 0; i < data.numSamples; ++i)
    {
        const float synth = renderSawSynth();
        float dryL = inL[i] + synth;
        float dryR = inR[i] + synth;
        const float monoIn = 0.5f * (dryL + dryR);

        mPreDelayLine[mPreDelayWritePos] = monoIn;
        int preDelayReadPos = mPreDelayWritePos - preDelaySamples;
        if (preDelayReadPos < 0)
            preDelayReadPos += kMaxDelaySamples;
        const float reverbIn = mPreDelayLine[preDelayReadPos];
        mPreDelayWritePos = wrapInc(mPreDelayWritePos, kMaxDelaySamples);

        float combSumL = 0.0f;
        float combSumR = 0.0f;
        for (int c = 0; c < kNumCombs; ++c)
        {
            const int idxL = mCombWritePosL[c];
            const float delayedL = mCombDelayL[c][idxL];
            mCombDampStateL[c] = delayedL * (1.0f - damp) + mCombDampStateL[c] * damp;
            mCombDelayL[c][idxL] = reverbIn + mCombDampStateL[c] * feedback;
            mCombWritePosL[c] = wrapInc(idxL, mCombDelayLenL[c]);
            combSumL += delayedL;

            const int idxR = mCombWritePosR[c];
            const float delayedR = mCombDelayR[c][idxR];
            mCombDampStateR[c] = delayedR * (1.0f - damp) + mCombDampStateR[c] * damp;
            mCombDelayR[c][idxR] = reverbIn + mCombDampStateR[c] * feedback;
            mCombWritePosR[c] = wrapInc(idxR, mCombDelayLenR[c]);
            combSumR += delayedR;
        }

        float wetL = combSumL * combNorm;
        float wetR = combSumR * combNorm;

        for (int a = 0; a < kNumAllpass; ++a)
        {
            const int idxL = mAllpassWritePosL[a];
            const float delayedL = mAllpassDelayL[a][idxL];
            const float yL = -wetL + delayedL;
            mAllpassDelayL[a][idxL] = wetL + delayedL * allpassFeedback;
            mAllpassWritePosL[a] = wrapInc(idxL, mAllpassDelayLenL[a]);
            wetL = yL;

            const int idxR = mAllpassWritePosR[a];
            const float delayedR = mAllpassDelayR[a][idxR];
            const float yR = -wetR + delayedR;
            mAllpassDelayR[a][idxR] = wetR + delayedR * allpassFeedback;
            mAllpassWritePosR[a] = wrapInc(idxR, mAllpassDelayLenR[a]);
            wetR = yR;
        }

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
        if (numPoints <= 0)
            continue;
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

void AegisReverbProcessor::handleNoteEvents(IEventList* events)
{
    const int32 eventCount = events->getEventCount();
    for (int32 i = 0; i < eventCount; ++i)
    {
        Event e {};
        if (events->getEvent(i, e) != kResultOk)
            continue;

        switch (e.type)
        {
            case Event::kNoteOnEvent:
                noteOn(e.noteOn.pitch, static_cast<int16_t>(e.noteOn.velocity * 127.0f));
                break;
            case Event::kNoteOffEvent:
                noteOff(e.noteOff.pitch);
                break;
            default:
                break;
        }
    }
}

void AegisReverbProcessor::noteOn(int16_t pitch, int16_t velocity)
{
    Voice* slot = nullptr;
    for (auto& voice : mVoices)
    {
        if (!voice.active)
        {
            slot = &voice;
            break;
        }
    }
    if (!slot)
        slot = &mVoices[0]; // simple voice stealing

    const float clampedVelocity = std::clamp(static_cast<float>(velocity) / 127.0f, 0.0f, 1.0f);
    const float freq = 440.0f * std::pow(2.0f, (static_cast<float>(pitch) - 69.0f) / 12.0f);

    slot->active = true;
    slot->pitch = pitch;
    slot->velocity = clampedVelocity;
    slot->phase = 0.0f;
    slot->phaseInc = freq / static_cast<float>(mSampleRate);
}

void AegisReverbProcessor::noteOff(int16_t pitch)
{
    for (auto& voice : mVoices)
    {
        if (voice.active && voice.pitch == pitch)
        {
            voice.active = false;
            voice.pitch = -1;
            voice.velocity = 0.0f;
        }
    }
}

float AegisReverbProcessor::renderSawSynth()
{
    float sample = 0.0f;
    int activeVoices = 0;

    for (auto& voice : mVoices)
    {
        if (!voice.active)
            continue;

        const float saw = 2.0f * voice.phase - 1.0f;
        sample += saw * voice.velocity;
        ++activeVoices;

        voice.phase += voice.phaseInc;
        if (voice.phase >= 1.0f)
            voice.phase -= 1.0f;
    }

    if (activeVoices == 0)
        return 0.0f;

    return 0.15f * (sample / static_cast<float>(activeVoices));
}

// ---------------------------------------------------------------------------
// resetDSP  (private)
// ---------------------------------------------------------------------------
void AegisReverbProcessor::resetDSP()
{
    const double sampleRateScale = std::clamp(mSampleRate / 44100.0, 0.5, 4.0);
    constexpr std::array<int, kNumCombs> kStereoSpread {{0, 23, 41, 59}};
    constexpr std::array<int, kNumAllpass> kAllpassSpread {{0, 17}};

    std::fill(mPreDelayLine.begin(), mPreDelayLine.end(), 0.0f);
    mPreDelayWritePos = 0;

    for (int c = 0; c < kNumCombs; ++c)
    {
        std::fill(mCombDelayL[c].begin(), mCombDelayL[c].end(), 0.0f);
        std::fill(mCombDelayR[c].begin(), mCombDelayR[c].end(), 0.0f);
        mCombWritePosL[c] = 0;
        mCombWritePosR[c] = 0;
        mCombDampStateL[c] = 0.0f;
        mCombDampStateR[c] = 0.0f;

        const int tuned = static_cast<int>(kCombTuningSamples44100[c] * sampleRateScale);
        mCombDelayLenL[c] = std::clamp(tuned, 1, kMaxDelaySamples - 1);
        mCombDelayLenR[c] = std::clamp(tuned + kStereoSpread[c], 1, kMaxDelaySamples - 1);
    }

    for (int a = 0; a < kNumAllpass; ++a)
    {
        std::fill(mAllpassDelayL[a].begin(), mAllpassDelayL[a].end(), 0.0f);
        std::fill(mAllpassDelayR[a].begin(), mAllpassDelayR[a].end(), 0.0f);
        mAllpassWritePosL[a] = 0;
        mAllpassWritePosR[a] = 0;

        const int tuned = static_cast<int>(kAllpassTuningSamples44100[a] * sampleRateScale);
        mAllpassDelayLenL[a] = std::clamp(tuned, 1, kMaxDelaySamples - 1);
        mAllpassDelayLenR[a] = std::clamp(tuned + kAllpassSpread[a], 1, kMaxDelaySamples - 1);
    }

    for (auto& voice : mVoices)
        voice = Voice {};
}

} // namespace AegisAudio
