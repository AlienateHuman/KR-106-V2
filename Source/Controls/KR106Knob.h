#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "KR106Skin.h"
#include "KR106Tooltip.h"
#include "PluginProcessor.h"

// ============================================================================
// KR106Knob — Knob with manhattan distance drag.
// Both vertical and horizontal mouse movement contribute to the value.
// Up and right increase; down and left decrease.
// ============================================================================
class KR106Knob : public KR106SkinnedControl
{
public:
    KR106Knob(KR106Skin& skin, juce::RangedAudioParameter* param, KR106Tooltip* tip = nullptr)
        : KR106SkinnedControl(skin)
        , mParam(param)
        , mTooltip(tip)
    {
    }

    void setMidiLearn(KR106AudioProcessor* proc, int paramIdx)
    { mProcessor = proc; mParamIdx = paramIdx; }

    void setSnapCenter(bool snap) { mSnapCenter = snap; }
    void setGearing(float g) { mGearing = g; }

    // Optional callback fired on mouse-up at the end of a drag (after the
    // gesture is finalized). Use for side-effects that should happen once
    // per gesture rather than on every drag-pixel value change.
    std::function<void()> onDragEnd;

    void paintSkin(juce::Graphics& g) override
    {
        const float cx = 14.f, cy = 13.5f, val = mParam ? mParam->getValue() : 0.f;
        mSkin.paint(g, *this, KR106Skin::kBoutonRond, cx, cy);
        juce::Path mark; // trait du bouton : vertical au centre, 4,7 radians d'un bout a l'autre
        mark.addRectangle(-0.55f, -6.f, 1.1f, 4.6f);
        g.setColour(juce::Colour(0xff17171a));
        g.fillPath(mark, juce::AffineTransform::rotation((val - 0.5f) * 4.7f).translated(cx, cy));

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
        if (mTooltip && !mDragging && !mEditor)
        {
            updateCCLine();
            mTooltip->show(mParam, this);
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (mTooltip && !mDragging) mTooltip->hide();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        applyCursorWorkaround(e);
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
        // Left click cancels MIDI learn if active, then falls through to start drag
        if (mProcessor && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) >= 0)
        {
            mProcessor->cancelMidiLearn();
            if (mTooltip) mTooltip->hide();
            repaint();
        }
        mDragging = true;
        mAccumVal = mParam ? mParam->getValue() : 0.f;
        mLastRawDelta = 0.f;
        if (mParam) mParam->beginChangeGesture();
        if (mTooltip) mTooltip->show(mParam, this);
        setMouseCursor(juce::MouseCursor::NoCursor);
        e.source.enableUnboundedMouseMovement(true);
        if (isAppleHost()) mCursorDirty = true;
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        applyCursorWorkaround(e);
        if (!mParam) return;

        float offsetY = (float)e.getOffsetFromDragStart().y;
        float offsetX = (float)e.getOffsetFromDragStart().x;

        // Manhattan drag: -(dY - dX) so up+right = increase
        float rawDelta = -(offsetY - offsetX);
        float increment = rawDelta - mLastRawDelta;
        mLastRawDelta = rawDelta;

        // Cumulative gearing: shift only affects new movement
        // Scale by display DPI so non-retina screens get the same physical throw
        float dpiScale = std::max(1.f, static_cast<float>(getTopLevelComponent()->getDesktopScaleFactor()));
        float gearing = mGearing;
        if (e.mods.isCommandDown()) gearing *= 100.f;
        else if (e.mods.isShiftDown()) gearing *= 10.f;
        gearing /= dpiScale;
        mAccumVal = juce::jlimit(0.f, 1.f, mAccumVal + increment / gearing);
        float newVal = mAccumVal;

        // Three-zone center snap: 0-99px = -100..-1 cents,
        // 100-105px = 0 cents (detent), 106-205px = +1..+100 cents.
        // Maps the 0..1 accumulator through a piecewise function that
        // creates a dead zone at center without skipping any values.
        if (mSnapCenter)
        {
            // Accumulator pixel position (0..205 across 0..1 range)
            float px = mAccumVal * gearing;
            float half = gearing * 0.5f;       // 102.5
            float snapHalf = 3.f;              // 3px each side of center
            float negEnd = half - snapHalf;    // 99.5
            float posStart = half + snapHalf;  // 105.5

            if (px <= negEnd)
            {
                // -100..-1 cents: map 0..99.5 to 0..0.495
                newVal = (px / negEnd) * 0.495f;
            }
            else if (px >= posStart)
            {
                // +1..+100 cents: map 105.5..205 to 0.505..1.0
                newVal = 0.505f + ((px - posStart) / (gearing - posStart)) * 0.495f;
            }
            else
            {
                newVal = 0.5f; // snap to 0 cents
                if (!mInSnapZone)
                {
                    mAccumVal = 0.5f; // reset once on entry
                    mInSnapZone = true;
                }
            }
            if (px <= negEnd || px >= posStart)
                mInSnapZone = false;
        }

        mParam->setValueNotifyingHost(newVal);
        if (mTooltip) mTooltip->update();
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& /*e*/) override
    {
        if (!mParam) return;
        if (mEditor) dismissEdit();
        if (mTooltip) mTooltip->hide();

        auto* parent = mTooltip ? mTooltip->getParentComponent() : getTopLevelComponent();
        if (!parent) return;

        mEditor = std::make_unique<juce::TextEditor>();
        mEditor->setFont(juce::FontOptions(11.f));
        KR106EditBoxLook::apply(*mEditor);
        mEditor->setJustification(juce::Justification::centred);

        juce::String displayText = mParam->getCurrentValueAsText();
        mEditor->setText(displayText, false);

        auto srcBounds = parent->getLocalArea(getParentComponent(), getBounds());
        juce::Font font{juce::FontOptions(11.f)};
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(font, displayText, 0.f, 0.f);
        int tw = std::max(50, juce::roundToInt(glyphs.getBoundingBox(0, -1, false).getWidth()) + 16);
        int th = 16;
        int tx = srcBounds.getCentreX() - tw / 2;
        int ty = srcBounds.getBottom() + 2;
        auto pb = parent->getLocalBounds();
        tx = juce::jlimit(0, pb.getWidth() - tw, tx);
        ty = juce::jmin(pb.getHeight() - th, ty);
        mEditor->setBounds(tx, ty, tw, th);

        parent->addAndMakeVisible(mEditor.get());
        mEditor->grabKeyboardFocus();

        int numEnd = findNumericEnd(displayText);
        mEditor->setHighlightedRegion(juce::Range<int>(0, numEnd));

        mEditor->onReturnKey = [this]() { commitEdit(); };
        mEditor->onEscapeKey = [this]() { dismissEdit(); };
        mEditor->onFocusLost = [this]() { dismissEdit(); };
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (!mDragging) return;
        mDragging = false;
        if (mParam) mParam->endChangeGesture();
        if (mTooltip) mTooltip->hide();
        setMouseCursor(juce::MouseCursor::NormalCursor);
        e.source.enableUnboundedMouseMovement(false);

        // Warp cursor to centre of knob so it appears on the control after release
        auto screenPos = localPointToGlobal(juce::Point<int>(getWidth() / 2, getHeight() / 2));
        juce::Desktop::getInstance().getMainMouseSource().setScreenPosition(screenPos.toFloat());
        if (isAppleHost()) mCursorDirty = true;

        if (onDragEnd) onDragEnd();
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

private:
    void commitEdit()
    {
        if (!mEditor || !mParam) return;
        juce::String raw = mEditor->getText().trim();
        if (raw.isEmpty()) { dismissEdit(); return; }
        float normalized = juce::jlimit(0.f, 1.f, mParam->getValueForText(raw));
        mParam->beginChangeGesture();
        mParam->setValueNotifyingHost(normalized);
        mParam->endChangeGesture();
        repaint();
        dismissEdit();
    }

    void dismissEdit()
    {
        if (!mEditor) return;
        auto editor = std::move(mEditor);
        editor->setLookAndFeel(nullptr);
        editor->onFocusLost = nullptr;
        if (auto* parent = editor->getParentComponent())
            parent->removeChildComponent(editor.get());
    }

    static int findNumericEnd(const juce::String& text)
    {
        int i = 0, len = text.length();
        if (i < len && (text[i] == '+' || text[i] == '-')) i++;
        bool hasDigit = false;
        while (i < len && (juce::CharacterFunctions::isDigit(text[i]) || text[i] == '.'))
        { if (text[i] != '.') hasDigit = true; i++; }
        return hasDigit ? i : len;
    }

    juce::RangedAudioParameter* mParam = nullptr;
    KR106Tooltip* mTooltip = nullptr;
    KR106AudioProcessor* mProcessor = nullptr;
    int mParamIdx = -1;
    float mAccumVal = 0.f;
    float mLastRawDelta = 0.f;
    bool mDragging = false;
    bool mCursorDirty = false;
    bool mSnapCenter = false;
    bool mInSnapZone = false;
    float mGearing = 127.f;
    std::unique_ptr<juce::TextEditor> mEditor;

    void applyCursorWorkaround(const juce::MouseEvent& e)
    {
        if (!mCursorDirty) return;
        mCursorDirty = false;
        if (auto* source = juce::Desktop::getInstance().getMouseSource(e.source.getIndex()))
        {
            source->showMouseCursor(getMouseCursor());
            source->forceMouseCursorUpdate();
        }
    }
};
