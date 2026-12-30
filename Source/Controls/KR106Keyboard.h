#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "KR106Skin.h"
#include "PluginProcessor.h"

// ============================================================================
// KR106Keyboard — 61-key keyboard (C2-C7)
// 792x114 pixels: 5px strip for transpose chevron + 109px keys
// ============================================================================
class KR106Keyboard : public KR106SkinnedControl
{
public:
    static constexpr int kMinNote = 36;  // C2
    static constexpr int kNumKeys = 61;

    KR106Keyboard(KR106Skin& skin, KR106AudioProcessor* processor, const juce::Image& chevronImage)
        : KR106SkinnedControl(skin)
        , mProcessor(processor)
        , mChevronImage(chevronImage)
    {
    }

    void paintSkin(juce::Graphics& g) override
    {
        static constexpr int kWhite[7] = {0, 2, 4, 5, 7, 9, 11};
        static constexpr int kBlack[5] = {1, 3, 6, 8, 10};
        static constexpr float kBlackX[5] = {13.f, 40.f, 79.f, 103.f, 128.f};
        const float top = 5.f; // the 5px strip above the keys holds the transpose indicator

        mSkin.paintWhiteKeys(g, *this, 5, [this](int i) { return mKeys[i / 7 * 12 + kWhite[i % 7]]; });
        shade(g, top, 10.f, 0.6f);
        for (int i = 0; i < 25; i++)
        {
            const bool down = mKeys[i / 5 * 12 + kBlack[i % 5]];
            mSkin.paint(g, *this, down ? KR106Skin::kToucheNoireEnfoncee : KR106Skin::kToucheNoire,
                        i / 5 * 154.f + kBlackX[i % 5] + 7.f, top + 29.f + (down ? 0.8f : 0.f));
        }
        shade(g, top, 5.f, 0.7f);

        // Transpose indicator — chevron bitmap in the 5px strip above keys
        if (mTransposeKey >= 0)
        {
            static const int xOffsets[12] = {0, 13, 22, 40, 44, 66, 79, 88, 103, 110, 128, 132};
            static const float kCX[12]    = {7.f, 7.f,12.f, 7.f,16.f, 7.f, 7.f,10.f, 7.f,13.f, 7.f,16.f};
            float kx = (mTransposeKey == 60) ? 770.f
                      : (mTransposeKey / 12) * 154.f + xOffsets[mTransposeKey % 12];
            float cx = kx + (mTransposeKey == 60 ? 12.f : kCX[mTransposeKey % 12]);
            float bw = mChevronImage.getWidth() / 2.f;   // 1x width
            float bh = mChevronImage.getHeight() / 2.f;  // 1x height
            g.setOpacity(1.f);
            g.drawImage(mChevronImage,
                        cx - bw / 2.f, (top - bh) / 2.f, bw, bh,
                        0, 0, mChevronImage.getWidth(), mChevronImage.getHeight());
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        int key = mouseToKey(e.position.x, e.position.y);
        if (key < 0) return;

        bool transposeOn = mProcessor && mProcessor->getParam(kTranspose)->getValue() > 0.5f;
        if (transposeOn)
        {
            int offset = (key + kMinNote) - 60;
            mTransposeKey = (offset == 0) ? -1 : key;
            setTransposeOffset(offset);
            mPressedKey = -1;
            repaint();
            return;
        }

        bool holdOn = mProcessor && mProcessor->getParam(kHold)->getValue() > 0.5f;
        if (holdOn && mKeys[key])
        {
            // Second click on held key: force release
            mKeys[key] = false;
            mForceReleasePending[key] = true;
            if (mProcessor) mProcessor->forceReleaseNote(key + kMinNote);
            mHoldRelease = true;
            mPressedKey = -1;
        }
        else
        {
            mKeys[key] = true;
            mPressedKey = key;
            sendNoteOn(key);
            mHoldRelease = false;
        }
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        bool transposeOn = mProcessor && mProcessor->getParam(kTranspose)->getValue() > 0.5f;
        if (transposeOn)
        {
            int key = mouseToKey(e.position.x, e.position.y);
            if (key < 0 || key == mTransposeKey) return;
            int offset = (key + kMinNote) - 60;
            mTransposeKey = (offset == 0) ? -1 : key;
            setTransposeOffset(offset);
            repaint();
            return;
        }

        if (mHoldRelease) return; // don't re-trigger during force release click

        int key = mouseToKey(e.position.x, e.position.y);
        if (key == mPressedKey) return;
        if (mPressedKey >= 0)
        {
            mKeys[mPressedKey] = false;
            sendNoteOff(mPressedKey);
        }
        if (key >= 0)
        {
            mKeys[key] = true;
            mPressedKey = key;
            sendNoteOn(key);
        }
        else
        {
            mPressedKey = -1;
        }
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        mHoldRelease = false;
        if (mPressedKey >= 0)
        {
            bool holdOn = mProcessor && mProcessor->getParam(kHold)->getValue() > 0.5f;
            if (!holdOn)
                mKeys[mPressedKey] = false;
            sendNoteOff(mPressedKey);
            mPressedKey = -1;
            repaint();
        }
    }

    // Called from editor timer (~30 Hz) to sync external MIDI display
    void updateFromProcessor()
    {
        if (!mProcessor) return;

        bool changed = false;
        for (int i = 0; i < kNumKeys; i++)
        {
            if (i == mPressedKey) continue; // don't override mouse-pressed key
            bool held = mProcessor->mKeyboardHeld.test(i + kMinNote);
            if (mForceReleasePending[i])
            {
                // Don't re-light until audio thread has processed the release
                if (!held)
                {
                    mForceReleasePending[i] = false;
                    if (mKeys[i]) { mKeys[i] = false; changed = true; }
                }
                continue;
            }
            if (mKeys[i] != held)
            {
                mKeys[i] = held;
                changed = true;
            }
        }
        // Sync transpose chevron from parameter (e.g. MIDI set transpose)
        auto* tp = mProcessor->getParam(kTransposeOffset);
        if (tp)
        {
            int offset = static_cast<int>(tp->convertFrom0to1(tp->getValue()));
            int key = offset + 60 - kMinNote;
            int newKey = (key >= 0 && key < kNumKeys) ? key : -1;
            if (offset == 0) newKey = -1;
            if (newKey != mTransposeKey) { mTransposeKey = newKey; changed = true; }
        }

        if (changed)
            repaint();
    }

    void setNoteFromMidi(int noteNum, bool played)
    {
        int key = noteNum - kMinNote;
        if (key < 0 || key >= kNumKeys) return;
        mKeys[key] = played;
        repaint();
    }

    // Restore transpose chevron from saved offset (called after state restore)
    void setTransposeKeyFromOffset(int semitones)
    {
        int key = semitones + 60 - kMinNote;
        if (key >= 0 && key < kNumKeys)
            mTransposeKey = key;
        else
            mTransposeKey = -1;
        repaint();
    }

private:
    // Shadow cast on the keys by the panel above them
    static void shade(juce::Graphics& g, float y, float h, float alpha)
    {
        g.setGradientFill({juce::Colours::black.withAlpha(alpha), 0.f, y, juce::Colours::transparentBlack, 0.f, y + h, false});
        g.fillRect(0.f, y, 792.f, h);
    }

    // ========== Hit detection ==========
    static constexpr int kTopOffsets[] = {13, 27, 40, 54, 66, 79, 93, 103, 117, 128, 142, 154};
    static constexpr int kBottomOffsets[] = {22, 22, 44, 44, 66, 88, 88, 110, 110, 132, 132, 154};

    int mouseToKey(float mx, float my) const
    {
        int lx = (int)mx;
        int ly = (int)my - 5; // account for 5px strip above keys
        if (lx < 0 || lx >= 792 || ly < 0 || ly >= 109) return -1;

        int octave = lx / 154;
        int offset = lx % 154;
        const int* offsets = (ly <= 56) ? kTopOffsets : kBottomOffsets;

        for (int i = 0; i < 12; i++)
        {
            if (offset < offsets[i])
            {
                int key = octave * 12 + i;
                return (key < kNumKeys) ? key : kNumKeys - 1;
            }
        }
        return -1;
    }

    // ========== MIDI helpers ==========
    void sendNoteOn(int key)
    {
        if (mProcessor)
            mProcessor->sendMidiFromUI(0x90, static_cast<uint8_t>(key + kMinNote), 127);
    }

    void sendNoteOff(int key)
    {
        if (mProcessor)
            mProcessor->sendMidiFromUI(0x80, static_cast<uint8_t>(key + kMinNote), 0);
    }

    void setTransposeOffset(int semitones)
    {
        if (!mProcessor) return;
        auto* p = mProcessor->getParam(kTransposeOffset);
        if (!p) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(semitones)));
        p->endChangeGesture();
    }

    // ========== State ==========
    KR106AudioProcessor* mProcessor = nullptr;
    juce::Image mChevronImage;
    bool mKeys[kNumKeys] = {};
    bool mForceReleasePending[kNumKeys] = {};
    int mPressedKey = -1;
    int mTransposeKey = -1;
    bool mHoldRelease = false;
};
