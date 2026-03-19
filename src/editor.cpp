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

static constexpr CCoord kEditorWidth  = 350;
static constexpr CCoord kEditorHeight = 110;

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

    // --- "Gain" label -------------------------------------------------------
    CRect labelRect(12, 60, 70, 82);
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
    CRect sliderRect(78, 58, 338, 84);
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
    if (pControl != mGainSlider)
        return;

    const ParamValue v = mGainSlider->getValue();
    EditController* ec = getController();
    if (ec)
    {
        ec->beginEdit(kGain);
        ec->performEdit(kGain, v);
        ec->endEdit(kGain);
    }
}

} // namespace AegisAudio
