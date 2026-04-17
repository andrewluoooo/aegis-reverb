#include "editor.h"

#include "public.sdk/source/vst/vsteditcontroller.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/controls/ctextlabel.h"
#include "vstgui/lib/controls/cslider.h"
#include "vstgui/lib/cdrawcontext.h"

using namespace VSTGUI;
using namespace Steinberg;
using namespace Steinberg::Vst;

namespace AegisAudio {

static constexpr CCoord kEditorWidth  = 380;
static constexpr CCoord kEditorHeight = 150;

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------
AegisReverbEditor::AegisReverbEditor(void* controller)
    : VSTGUIEditor(controller)
{
    ViewRect viewRect(0, 0,
                      static_cast<int32>(kEditorWidth),
                      static_cast<int32>(kEditorHeight));
    setRect(viewRect);
}

// ---------------------------------------------------------------------------
// open — build the UI
// ---------------------------------------------------------------------------
bool PLUGIN_API AegisReverbEditor::open(void* parent, const PlatformType& platformType)
{
    CRect frameRect(0, 0, kEditorWidth, kEditorHeight);
    frame = new CFrame(frameRect, this);
    frame->setBackgroundColor(CColor(32, 32, 36, 255));

    // --- Title label --------------------------------------------------------
    CRect titleRect(0, 8, kEditorWidth, 36);
    auto* title = new CTextLabel(titleRect, "AegisReverb");
    title->setFont(kNormalFontBig);
    title->setFontColor(CColor(220, 220, 220, 255));
    title->setBackColor(CColor(0, 0, 0, 0));
    title->setFrameColor(CColor(0, 0, 0, 0));
    title->setHoriAlign(kCenterText);
    frame->addView(title);

    // --- "Dry/Wet" label ----------------------------------------------------
    CRect dryWetLabelRect(12, 60, 80, 82);
    auto* dryWetLabel = new CTextLabel(dryWetLabelRect, "Dry/Wet");
    dryWetLabel->setFont(kNormalFont);
    dryWetLabel->setFontColor(CColor(180, 180, 180, 255));
    dryWetLabel->setBackColor(CColor(0, 0, 0, 0));
    dryWetLabel->setFrameColor(CColor(0, 0, 0, 0));
    dryWetLabel->setHoriAlign(kLeftText);
    frame->addView(dryWetLabel);

    // --- Dry/Wet slider -----------------------------------------------------
    CRect dryWetSliderRect(90, 58, 368, 84);
    const int32_t dryWetSliderRange = static_cast<int32_t>(dryWetSliderRect.getWidth());
    mDryWetSlider = new CSlider(dryWetSliderRect, this, kMix,
                                0, dryWetSliderRange,
                                nullptr, nullptr);
    mDryWetSlider->setDrawStyle(CSlider::kDrawBack | CSlider::kDrawFrame | CSlider::kDrawValue);
    mDryWetSlider->setBackColor(CColor(55, 55, 60, 255));
    mDryWetSlider->setFrameColor(CColor(110, 110, 120, 255));
    mDryWetSlider->setValueColor(CColor(80, 120, 200, 255));
    mDryWetSlider->setValue(static_cast<float>(controller->getParamNormalized(kMix)));
    frame->addView(mDryWetSlider);

    // --- "Gain" label -------------------------------------------------------
    CRect labelRect(12, 98, 70, 120);
    auto* gainLabel = new CTextLabel(labelRect, "Gain");
    gainLabel->setFont(kNormalFont);
    gainLabel->setFontColor(CColor(180, 180, 180, 255));
    gainLabel->setBackColor(CColor(0, 0, 0, 0));
    gainLabel->setFrameColor(CColor(0, 0, 0, 0));
    gainLabel->setHoriAlign(kLeftText);
    frame->addView(gainLabel);

    // --- Gain slider --------------------------------------------------------
    // iMinPos / iMaxPos are the pixel positions (within the slider rect)
    // where the handle center travels — use 0 to rect-width for full range.
    CRect sliderRect(90, 96, 368, 122);
    const int32_t sliderRange = static_cast<int32_t>(sliderRect.getWidth());

    mGainSlider = new CSlider(sliderRect, this, kGain,
                              0, sliderRange,
                              nullptr, nullptr);
    mGainSlider->setDrawStyle(CSlider::kDrawBack | CSlider::kDrawFrame | CSlider::kDrawValue);
    mGainSlider->setBackColor(CColor(55, 55, 60, 255));
    mGainSlider->setFrameColor(CColor(110, 110, 120, 255));
    mGainSlider->setValueColor(CColor(72, 160, 90, 255));

    // Seed slider with current normalized value from the controller
    mGainSlider->setValue(static_cast<float>(controller->getParamNormalized(kGain)));
    frame->addView(mGainSlider);

    frame->open(parent, platformType);
    return true;
}

// ---------------------------------------------------------------------------
// close — tear down the UI
// ---------------------------------------------------------------------------
void PLUGIN_API AegisReverbEditor::close()
{
    mDryWetSlider = nullptr;
    mGainSlider = nullptr;
    if (frame)
    {
        frame->close();
        frame->forget();
        frame = nullptr;
    }
}

// ---------------------------------------------------------------------------
// valueChanged — slider moved by user
// ---------------------------------------------------------------------------
void AegisReverbEditor::valueChanged(CControl* pControl)
{
    EditController* ec = getController();
    if (!ec)
        return;

    if (pControl == mDryWetSlider)
    {
        const ParamValue v = mDryWetSlider->getValue();
        ec->beginEdit(kMix);
        ec->performEdit(kMix, v);
        ec->endEdit(kMix);
        return;
    }

    if (pControl == mGainSlider)
    {
        const ParamValue v = mGainSlider->getValue();
        ec->beginEdit(kGain);
        ec->performEdit(kGain, v);
        ec->endEdit(kGain);
    }
}

} // namespace AegisAudio
