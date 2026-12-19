#include "editor.h"

#include "public.sdk/source/vst/vsteditcontroller.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/controls/ctextlabel.h"
#include "vstgui/lib/controls/cknob.h"
#include "vstgui/lib/cdrawcontext.h"

using namespace VSTGUI;
using namespace Steinberg;
using namespace Steinberg::Vst;

namespace AegisAudio {

static constexpr CCoord kEditorWidth  = 380;
static constexpr CCoord kEditorHeight = 116;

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
    frame->setBackgroundColor(CColor(210, 210, 210, 255));

    // --- Title label --------------------------------------------------------
    CRect titleRect(0, 8, kEditorWidth, 36);
    auto* title = new CTextLabel(titleRect, "AegisReverb");
    title->setFont(kNormalFontBig);
    title->setFontColor(CColor(40, 40, 40, 255));
    title->setBackColor(CColor(0, 0, 0, 0));
    title->setFrameColor(CColor(0, 0, 0, 0));
    title->setHoriAlign(kCenterText);
    frame->addView(title);

    // --- "Dry/Wet" label ----------------------------------------------------
    CRect dryWetLabelRect(0, 84, 190, 104);
    auto* dryWetLabel = new CTextLabel(dryWetLabelRect, "Dry/Wet");
    dryWetLabel->setFont(kNormalFont);
    dryWetLabel->setFontColor(CColor(60, 60, 60, 255));
    dryWetLabel->setBackColor(CColor(0, 0, 0, 0));
    dryWetLabel->setFrameColor(CColor(0, 0, 0, 0));
    dryWetLabel->setHoriAlign(kCenterText);
    frame->addView(dryWetLabel);

    // --- Dry/Wet knob -------------------------------------------------------
    CRect dryWetKnobRect(77, 40, 113, 76);
    mDryWetKnob = new CKnob(dryWetKnobRect, this, kMix, nullptr, nullptr, CPoint(0, 0),
                            CKnob::kHandleCircleDrawing | CKnob::kCoronaDrawing);
    mDryWetKnob->setCoronaColor(CColor(80, 120, 200, 255));
    mDryWetKnob->setColorHandle(CColor(80, 120, 200, 255));
    mDryWetKnob->setColorShadowHandle(CColor(30, 30, 34, 255));
    mDryWetKnob->setValue(static_cast<float>(controller->getParamNormalized(kMix)));
    frame->addView(mDryWetKnob);

    // --- "Gain" label -------------------------------------------------------
    CRect labelRect(190, 84, 380, 104);
    auto* gainLabel = new CTextLabel(labelRect, "Gain");
    gainLabel->setFont(kNormalFont);
    gainLabel->setFontColor(CColor(60, 60, 60, 255));
    gainLabel->setBackColor(CColor(0, 0, 0, 0));
    gainLabel->setFrameColor(CColor(0, 0, 0, 0));
    gainLabel->setHoriAlign(kCenterText);
    frame->addView(gainLabel);

    // --- Gain knob ----------------------------------------------------------
    CRect gainKnobRect(267, 40, 303, 76);
    mGainKnob = new CKnob(gainKnobRect, this, kGain, nullptr, nullptr, CPoint(0, 0),
                          CKnob::kHandleCircleDrawing | CKnob::kCoronaDrawing);
    mGainKnob->setCoronaColor(CColor(72, 160, 90, 255));
    mGainKnob->setColorHandle(CColor(72, 160, 90, 255));
    mGainKnob->setColorShadowHandle(CColor(30, 30, 34, 255));
    mGainKnob->setValue(static_cast<float>(controller->getParamNormalized(kGain)));
    frame->addView(mGainKnob);

    frame->open(parent, platformType);
    return true;
}

// ---------------------------------------------------------------------------
// close — tear down the UI
// ---------------------------------------------------------------------------
void PLUGIN_API AegisReverbEditor::close()
{
    mDryWetKnob = nullptr;
    mGainKnob = nullptr;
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

    if (pControl == mDryWetKnob)
    {
        const ParamValue v = mDryWetKnob->getValue();
        ec->beginEdit(kMix);
        ec->performEdit(kMix, v);
        ec->endEdit(kMix);
        return;
    }

    if (pControl == mGainKnob)
    {
        const ParamValue v = mGainKnob->getValue();
        ec->beginEdit(kGain);
        ec->performEdit(kGain, v);
        ec->endEdit(kGain);
    }
}

} // namespace AegisAudio
