#pragma once

#include "public.sdk/source/vst/vstguieditor.h"
#include "vstgui/lib/controls/cslider.h"
#include "vstgui/lib/controls/ctextlabel.h"
#include "parameters.h"

namespace AegisAudio {

// ---------------------------------------------------------------------------
// AegisReverbEditor
//
// Simple VSTGUI editor with a horizontal gain slider.
// ---------------------------------------------------------------------------
class AegisReverbEditor : public Steinberg::Vst::VSTGUIEditor,
                          public VSTGUI::IControlListener
{
public:
    explicit AegisReverbEditor(void* controller);
    ~AegisReverbEditor() override = default;

    // -----------------------------------------------------------------------
    // VSTGUIEditor overrides
    // -----------------------------------------------------------------------
    bool PLUGIN_API open(void* parent, const VSTGUI::PlatformType& platformType) override;
    void PLUGIN_API close() override;

    // -----------------------------------------------------------------------
    // CControlListener
    // -----------------------------------------------------------------------
    void valueChanged(VSTGUI::CControl* pControl) SMTG_OVERRIDE;

private:
    VSTGUI::CSlider* mDryWetSlider = nullptr;
    VSTGUI::CSlider* mGainSlider = nullptr;
};

} // namespace AegisAudio
