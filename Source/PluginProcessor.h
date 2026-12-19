#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "AutoTuneEngine.h"

class AutoVocalChainAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int fftOrder = 10;
    static constexpr int fftSize  = 1 << fftOrder;

    AutoVocalChainAudioProcessor();
    ~AutoVocalChainAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void startAnalysis();
    void applyPreset (int presetId);
    void selectSlot (bool useSlotB);
    bool isSlotBActive() const { return activeSlotB; }
    bool pullNextFFTBlock (std::array<float, fftSize * 2>& dest);

    juce::AudioProcessorValueTreeState apvts;

    // Telemetry Atomics
    std::atomic<bool>  isAnalyzing { false };
    std::atomic<float> analysisProgress { 0.0f };
    std::atomic<float> lastMeasuredRmsDb { -60.0f };
    std::atomic<float> currentGainReductionDb { 0.0f };
    std::atomic<float> inputLevelDb  { -60.0f };
    std::atomic<float> outputLevelDb { -60.0f };
    std::atomic<bool>  outputClipped { false };
    std::atomic<int>   detectedMidiNote { -1 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateAirFilter (float airDb);
    void pushNextSampleIntoFifo (float sample) noexcept;

    // Auto-Tune (TD-PSOLA)
    AutoTuneEngine autoTune;

    // Core DSP Chain
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> highPassFilter;
    juce::dsp::Gain<float> autoGain;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> airFilter;

    // Dynamic Mud Cut (300Hz)
    std::array<juce::dsp::IIR::Filter<float>, 2> mudBandFilter;
    std::array<float, 2> mudEnv { 0.0f, 0.0f };
    float mudAttackCoeff = 0.0f;
    float mudReleaseCoeff = 0.0f;

    // De-Esser (6.5kHz)
    std::array<juce::dsp::IIR::Filter<float>, 2> deEssFilter;
    std::array<float, 2> deEssEnv { 0.0f, 0.0f };
    float deEssAttackCoeff = 0.0f;
    float deEssReleaseCoeff = 0.0f;

    // Dual Compression
    juce::dsp::Compressor<float> fastComp;
    juce::dsp::Compressor<float> smoothComp;

    // 4x Oversampling for Warmth
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    // Abbey Road Filtered Ducking Reverb
    juce::dsp::Reverb reverb;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> reverbHpf;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> reverbLpf;
    juce::AudioBuffer<float> wetBuffer;
    float duckEnv = 0.0f;
    float duckAttackCoeff = 0.0f;
    float duckReleaseCoeff = 0.0f;

    // Output Limiter
    juce::dsp::Limiter<float> limiter;

    // Analysis Filters
    juce::dsp::IIR::Filter<float> analyzeMudFilter;
    juce::dsp::IIR::Filter<float> analyzeMidFilter;
    juce::dsp::IIR::Filter<float> analyzeAirFilter;

    double currentSampleRate = 44100.0;
    float lastAirDb = 999.0f;
    float smoothedGrDb = 0.0f;

    // Analysis Accumulators
    double sumSquares = 0.0;
    double mudEnergy = 0.0;
    double midEnergy = 0.0;
    double airEnergy = 0.0;
    int64_t analyzedSamples = 0;
    int64_t targetAnalysisSamples = 0;

    // A/B State Storage
    juce::ValueTree slotAState;
    juce::ValueTree slotBState;
    bool activeSlotB = false;

    // FFT FIFO
    std::array<float, fftSize> fifo {};
    std::array<float, fftSize * 2> fftData {};
    int fifoIndex = 0;
    std::atomic<bool> nextFFTBlockReady { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoVocalChainAudioProcessor)
};