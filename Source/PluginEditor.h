#pragma once
#include "PluginProcessor.h"

class ModernGlassLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        auto radius = juce::jmin (width, height) * 0.41f;
        auto centreX = x + width * 0.5f;
        auto centreY = y + height * 0.5f;
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        juce::Path bgArc;
        bgArc.addCentredArc (centreX, centreY, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (juce::Colour (0xff1f2029));
        g.strokePath (bgArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path valArc;
        valArc.addCentredArc (centreX, centreY, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (accent.withAlpha (0.20f));
        g.strokePath (valArc, juce::PathStrokeType (8.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (accent);
        g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float innerR = radius * 0.72f;
        juce::ColourGradient dialGrad (juce::Colour (0xff23242e), centreX, centreY - innerR,
                                       juce::Colour (0xff111218), centreX, centreY + innerR, false);
        g.setGradientFill (dialGrad);
        g.fillEllipse (centreX - innerR, centreY - innerR, innerR * 2.0f, innerR * 2.0f);

        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawEllipse (centreX - innerR, centreY - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -innerR * 0.82f, 3.0f, innerR * 0.34f, 1.5f);
        pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centreX, centreY));
        g.setColour (juce::Colours::white);
        g.fillPath (pointer);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto corner = bounds.getHeight() * 0.5f;

        auto col = backgroundColour;
        if (shouldDrawButtonAsDown)             col = col.brighter (0.15f);
        else if (shouldDrawButtonAsHighlighted) col = col.brighter (0.08f);

        g.setColour (col);
        g.fillRoundedRectangle (bounds, corner);

        g.setColour (juce::Colours::white.withAlpha (button.getToggleState() ? 0.25f : 0.10f));
        g.drawRoundedRectangle (bounds, corner, 1.0f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
        float corner = bounds.getHeight() * 0.5f;

        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (bounds, corner);

        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (bounds, corner, 1.0f);

        juce::Path arrow;
        float cx = bounds.getRight() - 16.0f;
        float cy = bounds.getCentreY();
        arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
        arrow.lineTo (cx, cy + 2.5f);
        arrow.lineTo (cx + 4.0f, cy - 2.0f);
        g.setColour (juce::Colour (0xff9a9ab0));
        g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

class AutoVocalChainAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit AutoVocalChainAudioProcessorEditor (AutoVocalChainAudioProcessor&);
    ~AutoVocalChainAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateSpectrum();
    void drawVerticalMeter (juce::Graphics& g, juce::Rectangle<float> bounds, float levelDb, bool clipped, const juce::String& label);
    void drawSpectrumAnalyzer (juce::Graphics& g, juce::Rectangle<float> bounds);
    void drawGlassCard (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title, juce::Colour accent);

    AutoVocalChainAudioProcessor& audioProcessor;
    ModernGlassLookAndFeel glassLnf;

    // Header Controls
    juce::ComboBox presetBox;
    juce::TextButton analyzeButton { "ANALYZE VOCAL" };
    juce::TextButton slotAButton   { "A" };
    juce::TextButton slotBButton   { "B" };
    juce::TextButton bypassButton  { "BYPASS" };
    juce::Label statusLabel;

    // Auto-Tune Strip Controls
    juce::TextButton tuneOnButton { "AUTO-TUNE" };
    juce::ComboBox keyBox;
    juce::ComboBox scaleBox;
    juce::Slider retuneSlider;
    juce::Label retuneLabel;
    juce::Label detectedNoteLabel;

    // Knobs & Labels
    juce::Slider gainSlider, mudSlider, airSlider;
    juce::Slider deEssSlider, fastCompSlider, smoothCompSlider;
    juce::Slider warmthSlider, spaceSlider, ceilingSlider;

    juce::Label gainLabel, mudLabel, airLabel;
    juce::Label deEssLabel, fastCompLabel, smoothCompLabel;
    juce::Label warmthLabel, spaceLabel, ceilingLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttach, tuneOnAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttach, scaleAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        retuneAttach,
        gainAttach, mudAttach, airAttach,
        deEssAttach, fastCompAttach, smoothCompAttach,
        warmthAttach, spaceAttach, ceilingAttach;

    // FFT Engine
    juce::dsp::FFT forwardFFT { AutoVocalChainAudioProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window {
        AutoVocalChainAudioProcessor::fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, AutoVocalChainAudioProcessor::fftSize * 2> fftData {};
    static constexpr int scopeSize = 128;
    std::array<float, scopeSize> scopeData {};

    // Smoothed Meters
    float displayedGrDb  = 0.0f;
    float displayedInDb  = -60.0f;
    float displayedOutDb = -60.0f;
    bool  outClipFlag    = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoVocalChainAudioProcessorEditor)
};