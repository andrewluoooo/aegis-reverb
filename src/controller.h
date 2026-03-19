#pragma once

#include "public.sdk/source/vst/vsteditcontroller.h"
#include "parameters.h"

namespace AegisAudio { class AegisReverbEditor; }

namespace AegisAudio {

// ---------------------------------------------------------------------------
// AegisReverbController
//
// Handles parameter registration, automation, and (optionally) a custom GUI.
// Runs on the main/UI thread; communicates with the Processor via
// IComponentHandler and message passing.
// ---------------------------------------------------------------------------
class AegisReverbController : public Steinberg::Vst::EditController
{
public:
    AegisReverbController()  = default;
    ~AegisReverbController() override = default;

    // -----------------------------------------------------------------------
    // Steinberg::Vst::EditController overrides
    // -----------------------------------------------------------------------

    /** Register all parameters with the host. */
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;

    /** Called when the controller is removed. */
    Steinberg::tresult PLUGIN_API terminate() override;

    /** Restore controller state (called after setState on the processor). */
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream* state) override;

    // -----------------------------------------------------------------------
    // Custom GUI
    // -----------------------------------------------------------------------
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) override;

    // -----------------------------------------------------------------------
    // Factory helper
    // -----------------------------------------------------------------------
    static Steinberg::FUnknown* createInstance(void* /*context*/)
    {
        return static_cast<Steinberg::Vst::IEditController*>(new AegisReverbController());
    }
};

} // namespace AegisAudio
