#pragma once

#include <pluginterfaces/vst/vsttypes.h>

namespace AegisAudio {

// ---------------------------------------------------------------------------
// Parameter IDs — each parameter exposed to the host needs a unique uint32.
// Add new parameters here and register them in Controller::initialize().
// ---------------------------------------------------------------------------
enum ParameterID : Steinberg::Vst::ParamID
{
    kBypass   = 0,  // Bypass (required by many hosts)
    kMix      = 1,  // Dry/Wet mix          0.0 – 1.0
    kRoomSize = 2,  // Room size            0.0 – 1.0
    kDamping  = 3,  // High-frequency damp  0.0 – 1.0
    kPreDelay = 4,  // Pre-delay in ms      0.0 – 100.0 ms
    kGain     = 5,  // Output gain          0.0 – 1.0 (normalized)

    kNumParameters
};

} // namespace AegisAudio
