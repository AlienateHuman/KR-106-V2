#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "KR106Skin.h"
#include "KR106Tooltip.h"
#include "PluginProcessor.h"

// Curseur vertical : reperes, fente et poignee de l'habillage. Zone de 19 x 49.
class KR106Slider : public KR106SkinnedControl
{
public:
  KR106Slider(KR106Skin& skin, juce::RangedAudioParameter* param, KR106Tooltip* tip = nullptr)
    : KR106SkinnedControl(skin), mParam(param), mTooltip(tip) {}

  void setMidiLearn(KR106AudioProcessor* proc, int paramIdx)
  { mProcessor = proc; mParamIdx = paramIdx; }

  // Extra right-side pixel for tick marks (fills gap to adjacent slider)
  void setExtraRight(int px) { mExtraRight = px; }

  // Un repere de largeur w sur la ligne y (memes couleurs et epaisseur que sur la facade)
  static void tick(juce::Graphics& g, bool strong, float x, float y, float w)
  {
    g.setColour(strong ? juce::Colour(232, 231, 226) : juce::Colour(150, 150, 148).withAlpha(0.85f));
    g.fillRect(x, y + 0.15f, w, 0.7f);
  }

  // Override to customize tick marks. Default: 11 evenly spaced marks,
  // lines 0/5/10 bright, others dim.
  virtual void paintTickMarks(juce::Graphics& g)
  {
    for (int i = 0; i <= 10; i++)
      tick(g, i % 5 == 0, 1.f, 44.f - i * 4.f, 17.f + mExtraRight);
  }

  void paintSkin(juce::Graphics& g) override
  {
    paintTickMarks(g);
    // Fente (celle de la facade est sous les reperes)
    g.setColour(juce::Colour(9, 9, 10));
    g.fillRoundedRectangle(7.4f, 0.2f, 4.2f, 48.6f, 2.f);
    g.setColour(juce::Colour(52, 52, 55).withAlpha(0.35f));
    g.fillRect(10.3f, 2.5f, 0.6f, 44.f);
    // Poignee : suit la valeur au pixel d'ecran pres, pas au pixel de base
    const float val = mParam ? mParam->getValue() : 0.f;
    mSkin.paint(g, *this, KR106Skin::kCurseur, 9.5f, 44.5f - val * 40.f);
    paintMidiLearnBorder(g);
  }

  void paintMidiLearnBorder(juce::Graphics& g)
  {
    if (mProcessor && mParamIdx >= 0
        && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) == mParamIdx)
    {
      g.setColour(KR106Theme::bright());
      g.drawRect(0, 0, getWidth() - mExtraRight, getHeight(), 1);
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
      handleMidiLearnClick();
      return;
    }
    // Left click cancels MIDI learn if active, then falls through to start drag
    const bool wasLearning = mProcessor && mProcessor->mMidiLearnParam.load(std::memory_order_relaxed) >= 0;
    if (wasLearning)
    {
      mProcessor->cancelMidiLearn();
      if (mTooltip) mTooltip->hide();
      repaint();
    }
    mDragging = true;
    mRightDrag = false;
    mAccumVal = mParam ? mParam->getValue() : 0.f;
    mLastRawDY = 0.f;
    if (mParam) mParam->beginChangeGesture();
    if (mTooltip) mTooltip->show(mParam, this);
    setMouseCursor(juce::MouseCursor::NoCursor);
    e.source.enableUnboundedMouseMovement(true);
    if (isAppleHost()) mCursorDirty = true;

    // KR-106 V2 : un clic hors de la poignee l'amene a cet endroit (l'original ne bougeait pas).
    // Le glissement part ensuite de la. mouseDrag, sans deplacement, pose la valeur et son cran (HPF, RATE en mesure).
    if (mParam && !wasLearning && std::abs(e.position.y - (44.5f - mAccumVal * 40.f)) > kHandleHalf)
    {
      mAccumVal = juce::jlimit(0.f, 1.f, (44.5f - e.position.y) / 40.f);
      mouseDrag(e);
    }
  }

  void mouseDrag(const juce::MouseEvent& e) override
  {
    applyCursorWorkaround(e);
    if (!mParam) return;
    float dy = static_cast<float>(e.getOffsetFromDragStart().y);
    float increment = dy - mLastRawDY;
    mLastRawDY = dy;

    // Cumulative gearing: shift only affects new movement
    // Scale by display DPI so non-retina screens get the same physical throw
    float dpiScale = std::max(1.f, static_cast<float>(getTopLevelComponent()->getDesktopScaleFactor()));
    float gearing = 127.f;
    if (e.mods.isCommandDown()) gearing *= 100.f;       // Cmd/Ctrl = superfine
    else if (e.mods.isShiftDown()) gearing *= 10.f;     // Shift = fine
    gearing /= dpiScale;
    mAccumVal = juce::jlimit(0.f, 1.f, mAccumVal + -increment / gearing);
    float newVal = mAccumVal;
    mParam->setValueNotifyingHost(newVal);
    if (mTooltip) mTooltip->update();
    repaint();
  }

  void mouseUp(const juce::MouseEvent& e) override
  {
    if (!mDragging) return; // right-click MIDI learn, no drag to clean up
    mDragging = false;
    if (mParam) mParam->endChangeGesture();
    if (mTooltip) mTooltip->hide();
    e.source.enableUnboundedMouseMovement(false);
    setMouseCursor(juce::MouseCursor::NormalCursor);

    // Warp cursor to the handle so it appears on the control after release
    float val = mParam ? mParam->getValue() : 0.f;
    float fy = std::round(44.f - val * 40.f);
    auto screenPos = localPointToGlobal(juce::Point<int>(9, static_cast<int>(fy)));
    juce::Desktop::getInstance().getMainMouseSource().setScreenPosition(screenPos.toFloat());
    if (isAppleHost()) mCursorDirty = true;
  }

  void mouseDoubleClick(const juce::MouseEvent&) override
  {
    if (!mParam) return;
    if (dynamic_cast<juce::AudioParameterBool*>(mParam)) return;
    if (dynamic_cast<juce::AudioParameterInt*>(mParam)) return;
    if (mEditor) dismissEdit();

    if (mTooltip) mTooltip->hide();

    // Find a parent large enough to host the editor overlay
    auto* parent = mTooltip ? mTooltip->getParentComponent() : getTopLevelComponent();
    if (!parent) return;

    mEditor = std::make_unique<juce::TextEditor>();
    mEditor->setFont(juce::FontOptions(11.f));
    KR106EditBoxLook::apply(*mEditor);
    mEditor->setJustification(juce::Justification::centred);

    // Pre-fill with formatted value (includes units + bracket)
    juce::String displayText = mParam->getCurrentValueAsText();
    mEditor->setText(displayText, false);


    // Position below slider, sized to fit text (like tooltip)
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

    // Select only the numeric portion (not the unit suffix)
    int numEnd = findNumericEnd(displayText);
    mEditor->setHighlightedRegion(juce::Range<int>(0, numEnd));

    mEditor->onReturnKey = [this]() { commitEdit(); };
    mEditor->onEscapeKey = [this]() { dismissEdit(); };
    mEditor->onFocusLost = [this]() { dismissEdit(); };
  }

private:
  void commitEdit()
  {
    if (!mEditor || !mParam) return;
    juce::String raw = mEditor->getText().trim();
    if (raw.isEmpty()) { dismissEdit(); return; }

    // Parse via the parameter's own valueFromString (handles bracket [N]
    // with the correct per-param byte range, e.g. PWM uses 0-105 on J106).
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

  // Find where the numeric portion ends (for text selection)
  static int findNumericEnd(const juce::String& text)
  {
    int i = 0, len = text.length();
    if (i < len && (text[i] == '+' || text[i] == '-')) i++;
    bool hasDigit = false;
    while (i < len && (juce::CharacterFunctions::isDigit(text[i]) || text[i] == '.'))
    { if (text[i] != '.') hasDigit = true; i++; }
    return hasDigit ? i : len;
  }

  int getNumSteps() const
  {
    if (dynamic_cast<juce::AudioParameterBool*>(mParam)) return 1;
    if (auto* pi = dynamic_cast<juce::AudioParameterInt*>(mParam))
      return pi->getRange().getLength();
    return 0; // continuous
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

  void handleMidiLearnClick()
  {
    if (!mProcessor || mParamIdx < 0) return;
    mProcessor->startMidiLearn(mParamIdx);
    updateCCLine();
    if (mTooltip) mTooltip->show(mParam, this);
    repaint();
  }

protected:
  juce::RangedAudioParameter* mParam = nullptr;
  KR106AudioProcessor* mProcessor = nullptr;
  int mParamIdx = -1;
  int mExtraRight = 0;

private:
  static constexpr float kHandleHalf = 5.f; // demi-hauteur de la poignee (8,6 px de base) et un peu de marge
  KR106Tooltip* mTooltip = nullptr;
  std::unique_ptr<juce::TextEditor> mEditor;
  float mAccumVal = 0.f;
  float mLastRawDY = 0.f;
  bool mDragging = false;
  bool mRightDrag = false;
  bool mCursorDirty = false;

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

// HPF slider: draws tick marks, snaps to 4 positions in J60/J106 mode.
// In J6 mode (mSynthModel == kJ6), behaves as a continuous slider.
class KR106HPFSlider : public KR106Slider
{
public:
  KR106HPFSlider(KR106Skin& skin, juce::RangedAudioParameter* param, KR106Tooltip* tip,
                 kr106::Model* synthModel)
    : KR106Slider(skin, param, tip), mSynthModel(synthModel) {}

  void paintTickMarks(juce::Graphics& g) override
  {
    if (mSynthModel && *mSynthModel == kr106::kJ6)
      KR106Slider::paintTickMarks(g); // J6: 11 tick marks (continuous slider)
    else
      for (int i = 0; i < 4; i++) // J60/J106: 4 tick marks at switch positions, bright
        tick(g, true, 1.f, 44.f - i * (40.f / 3.f), 17.f + mExtraRight);
  }

  void mouseDrag(const juce::MouseEvent& e) override
  {
    KR106Slider::mouseDrag(e);
    // In J60/J106 mode, snap to 4 positions (0, 1/3, 2/3, 1)
    if (mSynthModel && *mSynthModel != kr106::kJ6 && mParam)
    {
      float val = mParam->getValue();
      float snapped = std::round(val * 3.f) / 3.f;
      if (snapped != val)
      {
        mParam->setValueNotifyingHost(snapped);
        repaint();
      }
    }
  }

  void mouseUp(const juce::MouseEvent& e) override
  {
    // Snap on release too for clean final position
    if (mSynthModel && *mSynthModel != kr106::kJ6 && mParam)
    {
      float val = mParam->getValue();
      float snapped = std::round(val * 3.f) / 3.f;
      if (snapped != val)
        mParam->setValueNotifyingHost(snapped);
    }
    KR106Slider::mouseUp(e);
  }

private:
  kr106::Model* mSynthModel = nullptr;
};

// Arp Rate slider: when DAW sync is enabled, draws tick marks for note
// divisions and snaps to discrete positions. When sync is off, behaves
// as a normal continuous slider (no tick marks).
class KR106ArpRateSlider : public KR106Slider
{
public:
  KR106ArpRateSlider(KR106Skin& skin, juce::RangedAudioParameter* rateParam,
                     juce::RangedAudioParameter* quantizeParam,
                     int rateParamIdx, int quantizeParamIdx,
                     KR106Tooltip* tip,
                     bool* syncFlag)
    : KR106Slider(skin, rateParam, tip),
      mRateParam(rateParam), mQuantizeParam(quantizeParam),
      mRateParamIdx(rateParamIdx), mQuantizeParamIdx(quantizeParamIdx),
      mSyncFlag(syncFlag) {}

  // Call from OnIdle to swap the active param when sync state changes
  void updateSyncState()
  {
    bool synced = mSyncFlag && *mSyncFlag;
    auto* wanted = synced ? mQuantizeParam : mRateParam;
    if (wanted != mParam)
    {
      mParam = wanted;
      mParamIdx = synced ? mQuantizeParamIdx : mRateParamIdx;
      repaint();
    }
  }

  void paintTickMarks(juce::Graphics& g) override
  {
    if (!mSyncFlag || !*mSyncFlag) { KR106Slider::paintTickMarks(g); return; }
    // 9 tick marks at division positions (evenly spaced across 40px travel)
    const int last = kr106::kNumArpDivisions - 1;
    for (int i = 0; i <= last; i++)
      tick(g, i == 0 || i == kr106::kNumArpDivisions / 2 || i == last, 1.f, 44.f - 40.f * i / last, 17.f + mExtraRight);
  }

  void mouseDrag(const juce::MouseEvent& e) override
  {
    KR106Slider::mouseDrag(e);
    if (mSyncFlag && *mSyncFlag && mParam)
    {
      float val = mParam->getValue();
      float steps = static_cast<float>(kr106::kNumArpDivisions - 1);
      float snapped = std::round(val * steps) / steps;
      if (snapped != val)
      {
        mParam->setValueNotifyingHost(snapped);
        repaint();
      }
    }
  }

  void mouseUp(const juce::MouseEvent& e) override
  {
    if (mSyncFlag && *mSyncFlag && mParam)
    {
      float val = mParam->getValue();
      float steps = static_cast<float>(kr106::kNumArpDivisions - 1);
      float snapped = std::round(val * steps) / steps;
      if (snapped != val)
        mParam->setValueNotifyingHost(snapped);
    }
    KR106Slider::mouseUp(e);
  }

private:
  juce::RangedAudioParameter* mRateParam = nullptr;
  juce::RangedAudioParameter* mQuantizeParam = nullptr;
  int mRateParamIdx = -1;
  int mQuantizeParamIdx = -1;
  bool* mSyncFlag = nullptr;
};

// LFO Rate slider: when DAW sync is enabled, draws tick marks for note
// divisions and snaps to discrete positions. Same pattern as ArpRateSlider
// but with 12 LFO divisions (includes Maxima/Longa/Breve).
class KR106LfoRateSlider : public KR106Slider
{
public:
  KR106LfoRateSlider(KR106Skin& skin, juce::RangedAudioParameter* rateParam,
                     juce::RangedAudioParameter* quantizeParam,
                     int rateParamIdx, int quantizeParamIdx,
                     KR106Tooltip* tip,
                     bool* syncFlag)
    : KR106Slider(skin, rateParam, tip),
      mRateParam(rateParam), mQuantizeParam(quantizeParam),
      mRateParamIdx(rateParamIdx), mQuantizeParamIdx(quantizeParamIdx),
      mSyncFlag(syncFlag) {}

  void updateSyncState()
  {
    bool synced = mSyncFlag && *mSyncFlag;
    auto* wanted = synced ? mQuantizeParam : mRateParam;
    if (wanted != mParam)
    {
      mParam = wanted;
      mParamIdx = synced ? mQuantizeParamIdx : mRateParamIdx;
      repaint();
    }
  }

  void paintTickMarks(juce::Graphics& g) override
  {
    if (!mSyncFlag || !*mSyncFlag) { KR106Slider::paintTickMarks(g); return; }
    // Right side: standard 11 ticks (same as base slider)
    for (int i = 0; i <= 10; i++)
      tick(g, i % 5 == 0, 10.f, 44.f - i * 4.f, 8.f + mExtraRight);
    // Left side: 7 division ticks (every other from 13 divisions)
    const int last = kr106::kNumLfoDivisions - 1;
    for (int i = 0; i <= last; i += 2)
      tick(g, i == 0 || i == last / 2 || i == last, 1.f, 44.f - 40.f * i / last, 6.f);
  }

  void mouseDrag(const juce::MouseEvent& e) override
  {
    KR106Slider::mouseDrag(e);
    if (mSyncFlag && *mSyncFlag && mParam)
    {
      float val = mParam->getValue();
      float steps = static_cast<float>(kr106::kNumLfoDivisions - 1);
      float snapped = std::round(val * steps) / steps;
      if (snapped != val)
      {
        mParam->setValueNotifyingHost(snapped);
        repaint();
      }
    }
  }

  void mouseUp(const juce::MouseEvent& e) override
  {
    if (mSyncFlag && *mSyncFlag && mParam)
    {
      float val = mParam->getValue();
      float steps = static_cast<float>(kr106::kNumLfoDivisions - 1);
      float snapped = std::round(val * steps) / steps;
      if (snapped != val)
        mParam->setValueNotifyingHost(snapped);
    }
    KR106Slider::mouseUp(e);
  }

private:
  juce::RangedAudioParameter* mRateParam = nullptr;
  juce::RangedAudioParameter* mQuantizeParam = nullptr;
  int mRateParamIdx = -1;
  int mQuantizeParamIdx = -1;
  bool* mSyncFlag = nullptr;
};
