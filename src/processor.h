#pragma once

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "parameters.h"
#include <array>
#include <cstdint>

namespace AegisAudio {

// ---------------------------------------------------------------------------
// AegisReverbProcessor
//
// Inherits from Steinberg::Vst::AudioEffect — the standard base class for
// VST3 audio-effect processors.  The host calls process() on the real-time
// audio thread; all other methods run on the main thread.
// ---------------------------------------------------------------------------
class AegisReverbProcessor : public Steinberg::Vst::AudioEffect
{
public:
    AegisReverbProcessor();
    ~AegisReverbProcessor() override = default;

    // -----------------------------------------------------------------------
    // Steinberg::Vst::AudioEffect overrides
    // -----------------------------------------------------------------------

    /** Called once after instantiation. Set up bus topology here. */
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;

    /** Called when the plugin is removed. Release resources here. */
    Steinberg::tresult PLUGIN_API terminate() override;

    /** Host queries supported processing modes (offline, real-time, etc.). */
    Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) override;

    /** Called before the first process() call and whenever stream params change. */
    Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& setup) override;

    /** Activate / deactivate (host starts/stops audio). */
    Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) override;

    /** Main real-time audio callback. */
    Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override;

    /** Serialize plugin state to a stream (save preset / project). */
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) override;

    /** Restore plugin state from a stream (load preset / project). */
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) override;

    // -----------------------------------------------------------------------
    // Factory helper — called by the VST3 factory in entry.cpp
    // -----------------------------------------------------------------------
    static Steinberg::FUnknown* createInstance(void* /*context*/)
    {
        return static_cast<Steinberg::Vst::IAudioProcessor*>(new AegisReverbProcessor());
    }

private:
    // -----------------------------------------------------------------------
    // Internal helpers
    // -----------------------------------------------------------------------

    /** Read and apply all parameter changes arriving in a process block. */
    void handleParameterChanges(Steinberg::Vst::IParameterChanges* changes);
    void handleNoteEvents(Steinberg::Vst::IEventList* events);
    void noteOn(int16_t pitch, int16_t velocity);
    void noteOff(int16_t pitch);
    float renderSawSynth();

    /** Reset internal DSP state (e.g. clear delay lines, reset filters). */
    void resetDSP();

    // -----------------------------------------------------------------------
    // Parameters (normalized 0.0 – 1.0 unless noted)
    // -----------------------------------------------------------------------
    bool  mBypass   = false;
    float mMix      = 0.5f;   // Dry/Wet
    float mRoomSize = 0.5f;   // Room size
    float mDamping  = 0.5f;   // High-freq damping
    float mPreDelay = 0.0f;   // Pre-delay (normalized; map to ms in DSP)
    float mGain     = 1.0f;   // Output gain (normalized 0–1)

    // -----------------------------------------------------------------------
    // DSP state
    // -----------------------------------------------------------------------
    double mSampleRate = 44100.0;

    static constexpr int kNumCombs = 4;
    static constexpr int kNumAllpass = 2;
    static constexpr int kMaxDelaySamples = 96000; // ~2s at 48k
    static constexpr int kMaxVoices = 8;

    struct Voice
    {
        bool active = false;
        int16_t pitch = -1;
        float velocity = 0.0f;
        float phase = 0.0f;
        float phaseInc = 0.0f;
    };
    std::array<Voice, kMaxVoices> mVoices {};

    // Pre-delay line (mono input before diffusion)
    std::array<float, kMaxDelaySamples> mPreDelayLine {};
    int mPreDelayWritePos = 0;

    // Comb section (L/R use slightly different delay lengths for width)
    std::array<std::array<float, kMaxDelaySamples>, kNumCombs> mCombDelayL {};
    std::array<std::array<float, kMaxDelaySamples>, kNumCombs> mCombDelayR {};
    std::array<int, kNumCombs> mCombWritePosL {};
    std::array<int, kNumCombs> mCombWritePosR {};
    std::array<int, kNumCombs> mCombDelayLenL {};
    std::array<int, kNumCombs> mCombDelayLenR {};
    std::array<float, kNumCombs> mCombDampStateL {};
    std::array<float, kNumCombs> mCombDampStateR {};

    // All-pass diffusion section
    std::array<std::array<float, kMaxDelaySamples>, kNumAllpass> mAllpassDelayL {};
    std::array<std::array<float, kMaxDelaySamples>, kNumAllpass> mAllpassDelayR {};
    std::array<int, kNumAllpass> mAllpassWritePosL {};
    std::array<int, kNumAllpass> mAllpassWritePosR {};
    std::array<int, kNumAllpass> mAllpassDelayLenL {};
    std::array<int, kNumAllpass> mAllpassDelayLenR {};
};

} // namespace AegisAudio
