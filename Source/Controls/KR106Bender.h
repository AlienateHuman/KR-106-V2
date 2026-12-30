#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "KR106Skin.h"
#include "PluginProcessor.h"

// ============================================================================
// KR106Bender -- 2D pitch bend lever (Juno-106 style)
// Horizontal: pitch bend (spring-back to center)
// Vertical push-up: LFO trigger on/off (handle shifts up, spring-back)
// ============================================================================
class KR106Bender : public KR106SkinnedControl
{
public:
    KR106Bender(KR106Skin& skin, juce::RangedAudioParameter* param, KR106AudioProcessor* processor)
        : KR106SkinnedControl(skin), mParam(param), mProcessor(processor)
    {}

    void paintSkin(juce::Graphics& g) override
    {
        // Rainure
        g.setColour(juce::Colour(0xff060607));
        g.fillRoundedRectangle(4.f, 4.f, 52.f, 8.f, 2.f);
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.fillRect(6.f, 12.f, 48.f, 0.4f);

        // Molette : elle suit le pitch bend, et monte de 4 px quand le LFO est declenche
        const bool triggered = mTriggered || (mProcessor && mProcessor->mLfoTriggered.load(std::memory_order_relaxed));
        const float val = mParam ? mParam->getValue() : 0.5f;
        mSkin.paint(g, *this, KR106Skin::kMolette, 30.f + (val - 0.5f) * 36.f, triggered ? 4.f : 8.f);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!mParam) return;

        // Map click x to bender value
        float lx = static_cast<float>(e.getPosition().x);
        float midpoint = 30.f;
        float value = (lx - midpoint) / midpoint;
        value = juce::jlimit(-1.f, 1.f, value);

        mParam->beginChangeGesture();
        mParam->setValueNotifyingHost((value + 1.f) / 2.f);
        mDragStartVal = (value + 1.f) / 2.f;
        mDragStartY = e.getPosition().y;

        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!mParam) return;

        // Horizontal: pitch bend
        float scale = e.mods.isShiftDown() ? 512.f : 128.f;
        float dX = static_cast<float>(e.getDistanceFromDragStartX());
        float value = mDragStartVal * 2.f - 1.f;
        value += dX / scale;
        value = juce::jlimit(-1.f, 1.f, value);
        mParam->setValueNotifyingHost((value + 1.f) / 2.f);

        // Vertical: trigger LFO when dragged up past threshold
        bool wasTriggered = mTriggered;
        int dY = e.getPosition().y - mDragStartY;
        mTriggered = (dY < -3); // 3px upward threshold

        if (mTriggered != wasTriggered && mProcessor)
            mProcessor->sendMidiFromUI(0xB0, 1, mTriggered ? 127 : 0);

        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (!mParam) return;

        // Spring back: pitch to center, trigger off
        mParam->setValueNotifyingHost(0.5f);
        mParam->endChangeGesture();

        if (mTriggered && mProcessor)
            mProcessor->sendMidiFromUI(0xB0, 1, 0);
        mTriggered = false;

        repaint();
    }

private:
    juce::RangedAudioParameter* mParam = nullptr;
    KR106AudioProcessor* mProcessor = nullptr;
    float mDragStartVal = 0.5f;
    int mDragStartY = 0;
    bool mTriggered = false;
};
