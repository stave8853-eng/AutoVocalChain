#include "PluginEditor.h"

namespace
{
    const juce::Colour kCyan    (0xff00e5ff);
    const juce::Colour kAmber   (0xffff9f1c);
    const juce::Colour kViolet  (0xffa855f7);
    const juce::Colour kEmerald (0xff10b981);
    const juce::Colour kRed     (0xffff4757);
}

AutoVocalChainAudioProcessorEditor::AutoVocalChainAudioProcessorEditor (AutoVocalChainAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&glassLnf);
    setSize (860, 596);
    scopeData.fill (0.0f);

    // Presets
    presetBox.addItem ("Custom",   1);
    presetBox.addItem ("Rap Dry",  2);
    presetBox.addItem ("R&B Lush", 3);
    presetBox.addItem ("Trap Air", 4);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff15161e));
    presetBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    presetBox.onChange = [this]() { audioProcessor.applyPreset (presetBox.getSelectedId()); };
    addAndMakeVisible (presetBox);

    // Analyze Button
    analyzeButton.setColour (juce::TextButton::buttonColourId, kCyan.withAlpha (0.16f));
    analyzeButton.setColour (juce::TextButton::textColourOffId, kCyan);
    analyzeButton.onClick = [this]() { audioProcessor.startAnalysis(); };
    addAndMakeVisible (analyzeButton);

    // A/B Toggle
    auto setupAB = [this](juce::TextButton& b, bool isB)
    {
        b.setClickingTogglesState (false);
        b.onClick = [this, isB]()
        {
            audioProcessor.selectSlot (isB);
            repaint();
        };
        addAndMakeVisible (b);
    };
    setupAB (slotAButton, false);
    setupAB (slotBButton, true);

    // Bypass Button
    bypassButton.setClickingTogglesState (true);
    bypassButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff15161e));
    bypassButton.setColour (juce::TextButton::buttonOnColourId, kRed);
    bypassButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff9a9ab0));
    bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible (bypassButton);

    bypassAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "bypass", bypassButton);

    // Auto-Tune Strip Controls
    tuneOnButton.setClickingTogglesState (true);
    tuneOnButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff15161e));
    tuneOnButton.setColour (juce::TextButton::buttonOnColourId, kEmerald);
    tuneOnButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff9a9ab0));
    tuneOnButton.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    addAndMakeVisible (tuneOnButton);
    tuneOnAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "tuneOn", tuneOnButton);

    const char* keys[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    for (int i = 0; i < 12; ++i)
        keyBox.addItem (keys[i], i + 1);
    keyBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff15161e));
    keyBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    addAndMakeVisible (keyBox);
    keyAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.apvts, "tuneKey", keyBox);

    scaleBox.addItem ("Chromatic", 1);
    scaleBox.addItem ("Major",     2);
    scaleBox.addItem ("Minor",     3);
    scaleBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff15161e));
    scaleBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    addAndMakeVisible (scaleBox);
    scaleAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.apvts, "tuneScale", scaleBox);

    retuneSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    retuneSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    retuneSlider.setColour (juce::Slider::thumbColourId, kEmerald);
    retuneSlider.setColour (juce::Slider::trackColourId, kEmerald);
    retuneSlider.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff1f2029));
    retuneSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    retuneSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffd0d2e0));
    addAndMakeVisible (retuneSlider);
    retuneAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, "retuneSpeed", retuneSlider);

    retuneLabel.setText ("RETUNE (ms)", juce::dontSendNotification);
    retuneLabel.setJustificationType (juce::Justification::centredRight);
    retuneLabel.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    retuneLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9a9ab0));
    addAndMakeVisible (retuneLabel);

    detectedNoteLabel.setText ("NOTE: --", juce::dontSendNotification);
    detectedNoteLabel.setJustificationType (juce::Justification::centredRight);
    detectedNoteLabel.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    detectedNoteLabel.setColour (juce::Label::textColourId, kEmerald);
    addAndMakeVisible (detectedNoteLabel);

    // Status Label
    statusLabel.setText ("READY  //  4x OVERSAMPLING + TD-PSOLA", juce::dontSendNotification);
    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff6e7085));
    addAndMakeVisible (statusLabel);

    auto setupSlider = [this](juce::Slider& s, juce::Label& l, const juce::String& name, juce::Colour accent)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        s.setColour (juce::Slider::rotarySliderFillColourId, accent);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffb8bad0));
        addAndMakeVisible (s);

        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, juce::Colour (0xffe2e4f0));
        addAndMakeVisible (l);
    };

    setupSlider (gainSlider,       gainLabel,       "AUTO GAIN",  kCyan);
    setupSlider (mudSlider,        mudLabel,        "DYN MUD",    kCyan);
    setupSlider (airSlider,        airLabel,        "AIR 10k",    kCyan);

    setupSlider (deEssSlider,      deEssLabel,      "DE-ESS",     kAmber);
    setupSlider (fastCompSlider,   fastCompLabel,   "FAST 1176",  kAmber);
    setupSlider (smoothCompSlider, smoothCompLabel, "SMOOTH 2A",  kAmber);

    setupSlider (warmthSlider,     warmthLabel,     "WARMTH 4x",  kViolet);
    setupSlider (spaceSlider,      spaceLabel,      "DUCK SPACE", kViolet);
    setupSlider (ceilingSlider,    ceilingLabel,    "CEILING",    kViolet);

    gainAttach       = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "inputGain",  gainSlider);
    mudAttach        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "mudCut",     mudSlider);
    airAttach        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "airBoost",   airSlider);
    deEssAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "deEss",      deEssSlider);
    fastCompAttach   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "fastComp",   fastCompSlider);
    smoothCompAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "smoothComp", smoothCompSlider);
    warmthAttach     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "warmth",     warmthSlider);
    spaceAttach      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "space",      spaceSlider);
    ceilingAttach    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (audioProcessor.apvts, "ceiling",    ceilingSlider);

    startTimerHz (30);
}

AutoVocalChainAudioProcessorEditor::~AutoVocalChainAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void AutoVocalChainAudioProcessorEditor::updateSpectrum()
{
    if (! audioProcessor.pullNextFFTBlock (fftData))
        return;

    window.multiplyWithWindowingTable (fftData.data(), AutoVocalChainAudioProcessor::fftSize);
    forwardFFT.performFrequencyOnlyForwardTransform (fftData.data());

    const float mindB = -80.0f;
    const float maxdB = 0.0f;
    const int halfFft = AutoVocalChainAudioProcessor::fftSize / 2;

    for (int i = 0; i < scopeSize; ++i)
    {
        float skewedX = 1.0f - std::exp (std::log (1.0f - static_cast<float> (i) / static_cast<float> (scopeSize)) * 0.24f);
        int bin = juce::jlimit (1, halfFft - 1, static_cast<int> (skewedX * static_cast<float> (halfFft)));

        float mag = fftData[static_cast<size_t> (bin)] / static_cast<float> (AutoVocalChainAudioProcessor::fftSize);
        float db  = juce::Decibels::gainToDecibels (mag, mindB);
        float norm = juce::jmap (juce::jlimit (mindB, maxdB, db), mindB, maxdB, 0.0f, 1.0f);

        scopeData[static_cast<size_t> (i)] = (norm > scopeData[static_cast<size_t> (i)])
            ? norm
            : scopeData[static_cast<size_t> (i)] * 0.85f + norm * 0.15f;
    }
}

void AutoVocalChainAudioProcessorEditor::drawSpectrumAnalyzer (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    g.setColour (juce::Colour (0xff0c0d12));
    g.fillRoundedRectangle (bounds, 12.0f);

    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (bounds, 12.0f, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.03f));
    for (int i = 1; i < 4; ++i)
    {
        float y = bounds.getY() + bounds.getHeight() * (static_cast<float> (i) / 4.0f);
        g.drawHorizontalLine (static_cast<int> (y), bounds.getX() + 10.0f, bounds.getRight() - 10.0f);
    }

    juce::Path spectrumPath;
    spectrumPath.startNewSubPath (bounds.getX() + 2.0f, bounds.getBottom() - 2.0f);

    for (int i = 0; i < scopeSize; ++i)
    {
        float x = bounds.getX() + 2.0f + (static_cast<float> (i) / static_cast<float> (scopeSize - 1)) * (bounds.getWidth() - 4.0f);
        float y = (bounds.getBottom() - 2.0f) - scopeData[static_cast<size_t> (i)] * (bounds.getHeight() - 14.0f);
        spectrumPath.lineTo (x, y);
    }

    juce::Path fillPath (spectrumPath);
    fillPath.lineTo (bounds.getRight() - 2.0f, bounds.getBottom() - 2.0f);
    fillPath.closeSubPath();

    juce::ColourGradient specGrad (kCyan.withAlpha (0.28f), bounds.getX(), bounds.getY(),
                                   kViolet.withAlpha (0.02f), bounds.getRight(), bounds.getBottom(), false);
    g.setGradientFill (specGrad);
    g.fillPath (fillPath);

    juce::ColourGradient lineGrad (kCyan, bounds.getX(), bounds.getCentreY(),
                                   kViolet, bounds.getRight(), bounds.getCentreY(), false);
    g.setGradientFill (lineGrad);
    g.strokePath (spectrumPath, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colour (0xff525468));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("80Hz HPF",      static_cast<int> (bounds.getX() + 14),        static_cast<int> (bounds.getY() + 8), 70, 14, juce::Justification::left);
    g.drawText ("300Hz MUD",     static_cast<int> (bounds.getX() + 130),       static_cast<int> (bounds.getY() + 8), 80, 14, juce::Justification::left);
    g.drawText ("6.5kHz DE-ESS", static_cast<int> (bounds.getCentreX() + 60),  static_cast<int> (bounds.getY() + 8), 95, 14, juce::Justification::left);
    g.drawText ("10kHz AIR",     static_cast<int> (bounds.getRight() - 88),    static_cast<int> (bounds.getY() + 8), 76, 14, juce::Justification::right);
}

void AutoVocalChainAudioProcessorEditor::drawGlassCard (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title, juce::Colour accent)
{
    juce::ColourGradient cardGrad (juce::Colour (0xff151620), bounds.getX(), bounds.getY(),
                                   juce::Colour (0xff101118), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (cardGrad);
    g.fillRoundedRectangle (bounds, 14.0f);

    g.setColour (accent.withAlpha (0.85f));
    g.fillRoundedRectangle (bounds.getX() + 18.0f, bounds.getY(), 36.0f, 2.5f, 1.25f);

    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (bounds, 14.0f, 1.0f);

    g.setColour (accent.withAlpha (0.90f));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (title, static_cast<int> (bounds.getX() + 18), static_cast<int> (bounds.getY() + 12), 200, 16, juce::Justification::left);
}

void AutoVocalChainAudioProcessorEditor::drawVerticalMeter (juce::Graphics& g, juce::Rectangle<float> bounds, float levelDb, bool clipped, const juce::String& label)
{
    g.setColour (juce::Colour (0xff0d0e14));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    auto ledBounds = bounds.withHeight (9.0f).reduced (5.0f, 3.0f);
    g.setColour (clipped ? kRed : juce::Colour (0xff1e202b));
    g.fillRoundedRectangle (ledBounds, 2.0f);

    auto barBounds = bounds.withTrimmedTop (14.0f).withTrimmedBottom (20.0f).reduced (6.0f, 0.0f);
    g.setColour (juce::Colour (0xff15161f));
    g.fillRoundedRectangle (barBounds, 3.0f);

    float norm = juce::jlimit (0.0f, 1.0f, (levelDb + 60.0f) / 60.0f);
    if (norm > 0.01f)
    {
        float h = barBounds.getHeight() * norm;
        auto fillRect = barBounds.withTop (barBounds.getBottom() - h);
        juce::ColourGradient meterGrad (kRed, fillRect.getX(), barBounds.getY(),
                                        kCyan, fillRect.getX(), barBounds.getBottom(), false);
        g.setGradientFill (meterGrad);
        g.fillRoundedRectangle (fillRect, 3.0f);
    }

    g.setColour (juce::Colour (0xff6e7085));
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.drawText (label, bounds.withTop (bounds.getBottom() - 18.0f).toNearestInt(), juce::Justification::centred);
}

void AutoVocalChainAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff09090d));
    juce::ColourGradient ambientGlow (kCyan.withAlpha (0.06f), getWidth() * 0.5f, 0.0f,
                                      juce::Colours::transparentBlack, getWidth() * 0.5f, 260.0f, true);
    g.setGradientFill (ambientGlow);
    g.fillRect (getLocalBounds());

    // Brand & Title
    g.setColour (kCyan);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("GUSTAVO AUDIO", 20, 12, 140, 14, juce::Justification::left);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("AUTO VOCAL CHAIN", 20, 24, 240, 26, juce::Justification::left);

    // Side Meters
    drawVerticalMeter (g, { 18.0f,  68.0f, 28.0f, 500.0f }, displayedInDb,  false,       "IN");
    drawVerticalMeter (g, { 814.0f, 68.0f, 28.0f, 500.0f }, displayedOutDb, outClipFlag, "OUT");

    // Auto-Tune Glass Strip
    juce::Rectangle<float> tuneStrip (60.0f, 68.0f, 740.0f, 44.0f);
    g.setColour (juce::Colour (0xff12141c));
    g.fillRoundedRectangle (tuneStrip, 12.0f);
    g.setColour (tuneOnButton.getToggleState() ? kEmerald.withAlpha (0.35f) : juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (tuneStrip, 12.0f, 1.0f);

    // Live FFT Spectrum
    drawSpectrumAnalyzer (g, { 60.0f, 124.0f, 740.0f, 118.0f });

    // 3 Glass Module Cards
    const float cardY = 256.0f;
    const float cardH = 312.0f;
    const float cardW = 238.0f;
    const float cardGap = 13.0f;

    drawGlassCard (g, { 60.0f,                         cardY, cardW, cardH }, "01 // TONE & CLEANUP", kCyan);
    drawGlassCard (g, { 60.0f + cardW + cardGap,       cardY, cardW, cardH }, "02 // DYNAMICS",       kAmber);
    drawGlassCard (g, { 60.0f + (cardW + cardGap) * 2, cardY, cardW, cardH }, "03 // COLOR & SPACE",  kViolet);

    // Gain Reduction Meter inside Dynamics card
    const float dynX = 60.0f + cardW + cardGap;
    const float grX = dynX + 18.0f;
    const float grY = cardY + cardH - 24.0f;
    const float grW = cardW - 36.0f;
    const float grH = 8.0f;

    g.setColour (juce::Colour (0xff0b0c10));
    g.fillRoundedRectangle (grX, grY, grW, grH, 4.0f);

    float grNorm = juce::jlimit (0.0f, 1.0f, std::abs (displayedGrDb) / 18.0f);
    if (grNorm > 0.005f)
    {
        float fillW = grW * grNorm;
        g.setColour (grNorm > 0.65f ? kRed : kAmber);
        g.fillRoundedRectangle (grX + (grW - fillW), grY, fillW, grH, 4.0f);
    }

    g.setColour (juce::Colour (0xff9a9ab0));
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("GAIN REDUCTION  " + juce::String (displayedGrDb, 1) + " dB",
                static_cast<int> (grX), static_cast<int> (grY - 16), static_cast<int> (grW), 14,
                juce::Justification::centred);

    // Active A/B styling
    bool isB = audioProcessor.isSlotBActive();
    slotAButton.setColour (juce::TextButton::buttonColourId, isB ? juce::Colour (0xff15161e) : kCyan.withAlpha (0.28f));
    slotAButton.setColour (juce::TextButton::textColourOffId, isB ? juce::Colour (0xff8a8ca0) : juce::Colours::white);
    slotBButton.setColour (juce::TextButton::buttonColourId, isB ? kCyan.withAlpha (0.28f) : juce::Colour (0xff15161e));
    slotBButton.setColour (juce::TextButton::textColourOffId, isB ? juce::Colours::white : juce::Colour (0xff8a8ca0));
}

void AutoVocalChainAudioProcessorEditor::resized()
{
    // Top Header Controls
    presetBox.setBounds     (280, 18, 130, 30);
    analyzeButton.setBounds (422, 18, 150, 30);
    slotAButton.setBounds   (584, 18, 34,  30);
    slotBButton.setBounds   (622, 18, 34,  30);
    bypassButton.setBounds  (668, 18, 86,  30);

    // Auto-Tune Strip
    tuneOnButton.setBounds      (72,  76, 105, 28);
    keyBox.setBounds            (188, 76, 72,  28);
    scaleBox.setBounds          (268, 76, 110, 28);
    retuneLabel.setBounds       (390, 76, 86,  28);
    retuneSlider.setBounds      (482, 76, 200, 28);
    detectedNoteLabel.setBounds (690, 76, 98,  28);

    // Bottom Status
    statusLabel.setBounds (520, 574, 280, 16);

   auto placeCardKnobs = [](int cardX, int cardY, int cardW,
                             juce::Label& l1, juce::Slider& s1,
                             juce::Label& l2, juce::Slider& s2,
                             juce::Label& l3, juce::Slider& s3)
    {
        const int heroW = 108;
        const int heroH = 92;
        const int subW  = 100;
        const int subH  = 86;

        l1.setBounds (cardX + (cardW - heroW) / 2, cardY + 32, heroW, 16);
        s1.setBounds (cardX + (cardW - heroW) / 2, cardY + 46, heroW, heroH);

        const int row2Y = cardY + 148;
        l2.setBounds (cardX + 14, row2Y, subW, 16);
        s2.setBounds (cardX + 14, row2Y + 14, subW, subH);

        l3.setBounds (cardX + cardW - subW - 14, row2Y, subW, 16);
        s3.setBounds (cardX + cardW - subW - 14, row2Y + 14, subW, subH);
    };
}

void AutoVocalChainAudioProcessorEditor::timerCallback()
{
    updateSpectrum();

    displayedGrDb = audioProcessor.currentGainReductionDb.load();

    float targetIn  = audioProcessor.inputLevelDb.load();
    float targetOut = audioProcessor.outputLevelDb.load();
    displayedInDb  = (targetIn  > displayedInDb)  ? targetIn  : displayedInDb  * 0.85f + targetIn  * 0.15f;
    displayedOutDb = (targetOut > displayedOutDb) ? targetOut : displayedOutDb * 0.85f + targetOut * 0.15f;
    outClipFlag    = audioProcessor.outputClipped.load();

    int midi = audioProcessor.detectedMidiNote.load();
    if (midi >= 0)
    {
        static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        int octave = (midi / 12) - 1;
        detectedNoteLabel.setText ("NOTE: " + juce::String (noteNames[midi % 12]) + juce::String (octave), juce::dontSendNotification);
    }
    else
    {
        detectedNoteLabel.setText ("NOTE: --", juce::dontSendNotification);
    }

    if (audioProcessor.isAnalyzing.load())
    {
        int pct = static_cast<int> (audioProcessor.analysisProgress.load() * 100.0f);
        analyzeButton.setButtonText ("ANALYZING " + juce::String (pct) + "%");
        statusLabel.setText ("LISTENING TO VOCAL...", juce::dontSendNotification);
    }
    else
    {
        analyzeButton.setButtonText ("ANALYZE VOCAL");
        if (bypassButton.getToggleState())
            statusLabel.setText ("BYPASSED (DRY SIGNAL)", juce::dontSendNotification);
        else
        {
            float rms = audioProcessor.lastMeasuredRmsDb.load();
            if (rms > -59.0f)
                statusLabel.setText ("INPUT RMS: " + juce::String (rms, 1) + " dB  //  4x OS", juce::dontSendNotification);
        }
    }

    repaint();
}