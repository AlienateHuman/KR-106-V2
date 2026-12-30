#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "KR106Skin.h"
#include "KR106Tooltip.h"
#include "PluginProcessor.h"

// ============================================================================
// KR106Switch — Vertical multi-position switch.
// For 2-way params: shows positions 0 and 2 (skipping middle).
// Click cycles through states; vertical drag snaps to nearest position.
// ============================================================================
class KR106Switch : public KR106SkinnedControl
{
public:
    KR106Switch(KR106Skin& skin, juce::RangedAudioParameter* param,
                int numPositions, KR106Tooltip* tip = nullptr)
        : KR106SkinnedControl(skin)
        , mParam(param)
        , mNumPositions(numPositions)
        , mTooltip(tip)
    {
    }

    void setMidiLearn(KR106AudioProcessor* proc, int paramIdx)
    { mProcessor = proc; mParamIdx = paramIdx; }

    void paintSkin(juce::Graphics& g) override
    {
        const int pos = currentIdx(), image = mNumPositions == 2 ? pos * 2 : pos;
        mSkin.paint(g, *this, static_cast<KR106Skin::Piece>(KR106Skin::kLevierV0 + image), 4.5f, 12.f);
        paintMidiLearnBorder(g);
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
        mDragStartY = e.position.y;
        mDragStartIdx = currentIdx();
        mDragged = false;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!mParam || mNumPositions <= 1) return;

        float totalDrag = e.position.y - mDragStartY;
        if (std::abs(totalDrag) > 3.f) mDragged = true;

        int steps = (int)(totalDrag / 12.f); // one position every 12 px
        int newIdx = mDragStartIdx + steps;
        newIdx = juce::jlimit(0, mNumPositions - 1, newIdx);

        float newVal = (mNumPositions > 1) ? (float)newIdx / (float)(mNumPositions - 1) : 0.f;
        mParam->beginChangeGesture();
        mParam->setValueNotifyingHost(newVal);
        mParam->endChangeGesture();
        repaint();
    }

    void mouseUp(const juce::MouseEvent& /*e*/) override
    {
        if (!mDragged && mParam && mNumPositions > 1)
        {
            int idx = (currentIdx() + 1) % mNumPositions;
            float newVal = (float)idx / (float)(mNumPositions - 1);
            mParam->beginChangeGesture();
            mParam->setValueNotifyingHost(newVal);
            mParam->endChangeGesture();
            repaint();
        }
    }

private:
    int currentIdx() const
    {
        float val = mParam ? mParam->getValue() : 0.f;
        return juce::jlimit(0, mNumPositions - 1, (int)std::round(val * (mNumPositions - 1)));
    }

    void paintMidiLearnBorder(juce::Graphics& g)
    {
        if (mProcessor && mParamIdx >= 0
            && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) == mParamIdx)
        {
            g.setColour(KR106Theme::bright());
            g.drawRect(getLocalBounds(), 1);
        }
    }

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
    KR106AudioProcessor* mProcessor = nullptr;
    int mParamIdx = -1;
    KR106Tooltip* mTooltip = nullptr;
    int mNumPositions = 2;
    float mDragStartY = 0.f;
    int mDragStartIdx = 0;
    bool mDragged = false;
};

// ============================================================================
// KR106HorizontalSwitch — Horizontal multi-position switch.
// For 2-way params: shows positions 0 and 2 (skipping middle).
// Drag is horizontal instead of vertical.
// ============================================================================
class KR106HorizontalSwitch : public KR106SkinnedControl
{
public:
    KR106HorizontalSwitch(KR106Skin& skin, juce::RangedAudioParameter* param,
                          int numPositions, KR106Tooltip* tip = nullptr)
        : KR106SkinnedControl(skin)
        , mParam(param)
        , mNumPositions(numPositions)
        , mTooltip(tip)
    {
    }

    void setMidiLearn(KR106AudioProcessor* proc, int paramIdx)
    { mProcessor = proc; mParamIdx = paramIdx; }

    void paintSkin(juce::Graphics& g) override
    {
        const int pos = currentIdx(), image = mNumPositions == 2 ? pos * 2 : pos;
        mSkin.paint(g, *this, static_cast<KR106Skin::Piece>(KR106Skin::kLevierH0 + image), 12.f, 4.5f);
        paintMidiLearnBorder(g);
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
        mDragStartX = e.position.x;
        mDragStartIdx = currentIdx();
        mDragged = false;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!mParam || mNumPositions <= 1) return;

        float totalDrag = e.position.x - mDragStartX;
        if (std::abs(totalDrag) > 3.f) mDragged = true;

        int steps = (int)(totalDrag / 12.f); // one position every 12 px
        int newIdx = mDragStartIdx + steps;
        newIdx = juce::jlimit(0, mNumPositions - 1, newIdx);

        float newVal = (mNumPositions > 1) ? (float)newIdx / (float)(mNumPositions - 1) : 0.f;
        mParam->beginChangeGesture();
        mParam->setValueNotifyingHost(newVal);
        mParam->endChangeGesture();
        repaint();
    }

    void mouseUp(const juce::MouseEvent& /*e*/) override
    {
        if (!mDragged && mParam && mNumPositions > 1)
        {
            int idx = (currentIdx() + 1) % mNumPositions;
            float newVal = (float)idx / (float)(mNumPositions - 1);
            mParam->beginChangeGesture();
            mParam->setValueNotifyingHost(newVal);
            mParam->endChangeGesture();
            repaint();
        }
    }

private:
    int currentIdx() const
    {
        float val = mParam ? mParam->getValue() : 0.f;
        return juce::jlimit(0, mNumPositions - 1, (int)std::round(val * (mNumPositions - 1)));
    }

    void paintMidiLearnBorder(juce::Graphics& g)
    {
        if (mProcessor && mParamIdx >= 0
            && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) == mParamIdx)
        {
            g.setColour(KR106Theme::bright());
            g.drawRect(getLocalBounds(), 1);
        }
    }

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
    KR106AudioProcessor* mProcessor = nullptr;
    int mParamIdx = -1;
    KR106Tooltip* mTooltip = nullptr;
    int mNumPositions = 2;
    float mDragStartX = 0.f;
    int mDragStartIdx = 0;
    bool mDragged = false;
};
