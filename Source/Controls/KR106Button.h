#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "KR106Skin.h"
#include "KR106Tooltip.h"
#include "PluginProcessor.h"

// Couleur d'un bouton : elle peut changer avec la facade (60 / 106)
enum class KR106ButtonColour { cream, yellowOrCream, yellowOrTeal, orange };

// Bouton de 17 x 19, centre en (cx, cy) dans le controle c. Enfonce, il descend un peu.
static inline void paintKR106Button(juce::Graphics& g, KR106Skin& skin, const juce::Component& c,
                                    KR106ButtonColour colour, bool pressed, float cx, float cy)
{
    int piece = KR106Skin::kBoutonOrange;
    if (colour == KR106ButtonColour::cream)         piece = KR106Skin::kBoutonCreme;
    if (colour == KR106ButtonColour::yellowOrCream) piece = skin.j106 ? KR106Skin::kBoutonCreme : KR106Skin::kBoutonJaune;
    if (colour == KR106ButtonColour::yellowOrTeal)  piece = skin.j106 ? KR106Skin::kBoutonSarcelle : KR106Skin::kBoutonJaune;
    if (pressed) piece += KR106Skin::kBoutonCremeEnfonce - KR106Skin::kBoutonCreme;
    skin.paint(g, c, static_cast<KR106Skin::Piece>(piece), cx, cy + (pressed ? 0.6f : 0.f));
}

// ============================================================================
// KR106ButtonLED — Button with LED indicator above it.
// Total size: 17x28 (LED 9x9 at top, button 17x19 below).
// LED is on when param value > 0.5 AND power param value > 0.5.
// ============================================================================
class KR106ButtonLED : public KR106SkinnedControl
{
public:
    KR106ButtonLED(KR106Skin& skin, juce::RangedAudioParameter* param, KR106ButtonColour colour,
                   juce::RangedAudioParameter* powerParam,
                   KR106Tooltip* tip = nullptr)
        : KR106SkinnedControl(skin)
        , mParam(param)
        , mColour(colour)
        , mPowerParam(powerParam)
        , mTooltip(tip)
    {
    }

    void setMidiLearn(KR106AudioProcessor* proc, int paramIdx)
    { mProcessor = proc; mParamIdx = paramIdx; }

    void paintSkin(juce::Graphics& g) override
    {
        const bool powered = mPowerParam && mPowerParam->getValue() > 0.5f;
        const bool on = powered && mParam && mParam->getValue() > 0.5f;
        paintKR106Button(g, mSkin, *this, mColour, mPressed, 8.5f, 18.5f);
        mSkin.paint(g, *this, on ? KR106Skin::kTemoinAllume : KR106Skin::kTemoinEteint, 8.5f, 4.5f);

        // Green border when in MIDI learn mode
        if (mProcessor && mParamIdx >= 0
            && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) == mParamIdx)
        {
            g.setColour(KR106Theme::bright());
            g.drawRect(getLocalBounds(), 1);
        }
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        if (mTooltip)
        {
            updateCCLine();
            mTooltip->show(mParam, this);
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (mTooltip) mTooltip->hide();
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && mProcessor && mParamIdx >= 0)
        {
            mProcessor->startMidiLearn(mParamIdx);
            updateCCLine();
            if (mTooltip) mTooltip->show(mParam, this);
            repaint();
            return;
        }
        if (e.mods.isPopupMenu()) return;
        if (mProcessor && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) >= 0)
        {
            mProcessor->cancelMidiLearn();
            if (mTooltip) mTooltip->hide();
            repaint();
        }
        if (!mParam) return;
        mPressed = true;
        float newVal = mParam->getValue() > 0.5f ? 0.f : 1.f;
        mParam->beginChangeGesture();
        mParam->setValueNotifyingHost(newVal);
        mParam->endChangeGesture();
        repaint();
    }

    void mouseUp(const juce::MouseEvent& /*e*/) override
    {
        mPressed = false;
        repaint();
    }

private:
    void updateCCLine()
    {
        if (!mTooltip) return;
        if (!mProcessor || mParamIdx < 0) { mTooltip->setLine2({}); return; }
        if (mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) == mParamIdx)
        {
            int cc = mProcessor->getCCForParam(mParamIdx);
            mTooltip->setLine2(cc >= 0 ? "MIDI LEARN (CC " + juce::String(cc) + ")" : "MIDI LEARN");
            return;
        }
        int cc = mProcessor->getCCForParam(mParamIdx);
        mTooltip->setLine2(cc >= 0 ? "CC " + juce::String(cc) : "CC ??");
    }

    juce::RangedAudioParameter* mParam = nullptr;
    juce::RangedAudioParameter* mPowerParam = nullptr;
    KR106AudioProcessor* mProcessor = nullptr;
    int mParamIdx = -1;
    KR106Tooltip* mTooltip = nullptr;
    KR106ButtonColour mColour;
    bool mPressed = false;
};

// ============================================================================
// KR106ClipLED — Standalone LED that lights when a level exceeds a threshold.
// Driven from timerCallback by reading an atomic peak value.
// Size: 9x9 (same LED as ButtonLED).
// ============================================================================
class KR106ClipLED : public KR106SkinnedControl
{
public:
    KR106ClipLED(KR106Skin& skin, float threshold)
        : KR106SkinnedControl(skin), mThreshold(threshold) {}

    void paintSkin(juce::Graphics& g) override
    {
        mSkin.paint(g, *this, mLit ? KR106Skin::kTemoinAllume : KR106Skin::kTemoinEteint, 4.5f, 4.5f);
    }

    // Call from timerCallback with the current peak value
    void update(float peak)
    {
        bool lit = peak >= mThreshold;
        if (lit != mLit) { mLit = lit; repaint(); }
    }

private:
    float mThreshold;
    bool mLit = false;
};

// ============================================================================
// KR106ChorusOff — Cream button that turns off both Chorus I and Chorus II.
// Size: 17x19.
// ============================================================================
class KR106ChorusOff : public KR106SkinnedControl
{
public:
    KR106ChorusOff(KR106Skin& skin, juce::RangedAudioParameter* chorusI, juce::RangedAudioParameter* chorusII)
        : KR106SkinnedControl(skin)
        , mChorusI(chorusI)
        , mChorusII(chorusII)
    {
    }

    void paintSkin(juce::Graphics& g) override
    {
        paintKR106Button(g, mSkin, *this, KR106ButtonColour::cream, mPressed, 8.5f, 9.5f);
    }

    void mouseDown(const juce::MouseEvent& /*e*/) override
    {
        mPressed = true;

        if (mChorusI)
        {
            mChorusI->beginChangeGesture();
            mChorusI->setValueNotifyingHost(0.f);
            mChorusI->endChangeGesture();
        }

        if (mChorusII)
        {
            mChorusII->beginChangeGesture();
            mChorusII->setValueNotifyingHost(0.f);
            mChorusII->endChangeGesture();
        }

        repaint();
    }

    void mouseUp(const juce::MouseEvent& /*e*/) override
    {
        mPressed = false;
        repaint();
    }

private:
    juce::RangedAudioParameter* mChorusI = nullptr;
    juce::RangedAudioParameter* mChorusII = nullptr;
    bool mPressed = false;
};
