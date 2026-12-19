#include "PluginProcessor.h"
#include "PluginEditor.h"

AutoVocalChainAudioProcessor::AutoVocalChainAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
    slotAState = apvts.copyState();
    slotBState = apvts.copyState();
}

juce::AudioProcessorValueTreeState::ParameterLayout AutoVocalChainAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterBool>   ("bypass", "Bypass", false));

    // Auto-Tune Parameters
    params.push_back (std::make_unique<juce::AudioParameterBool>   ("tuneOn", "Auto-Tune", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("tuneKey", "Key",
        juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("tuneScale", "Scale",
        juce::StringArray { "Chromatic", "Major", "Minor" }, 2));
    params.push_back (std::make_unique<juce::AudioParameterFloat>  ("retuneSpeed", "Retune ms",
        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 12.0f));

    // Module 1: Tone & Cleanup
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "inputGain", "Auto Gain", juce::NormalisableRange<float> (-18.0f, 24.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "mudCut", "Dyn Mud", juce::NormalisableRange<float> (-9.0f, 0.0f, 0.1f), -2.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "airBoost", "Air 10kHz", juce::NormalisableRange<float> (-3.0f, 6.0f, 0.1f), 1.5f));

    // Module 2: Dynamics
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "deEss", "De-Ess", juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 35.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "fastComp", "Fast Comp", juce::NormalisableRange<float> (-36.0f, 0.0f, 0.1f), -16.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "smoothComp", "Smooth Comp", juce::NormalisableRange<float> (-36.0f, 0.0f, 0.1f), -20.0f));

    // Module 3: Color, Space & Output
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "warmth", "Warmth 4x", juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "space", "Space Duck", juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 22.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        "ceiling", "Ceiling", juce::NormalisableRange<float> (-6.0f, 0.0f, 0.1f), -1.0f));

    return { params.begin(), params.end() };
}

void AutoVocalChainAudioProcessor::selectSlot (bool useSlotB)
{
    if (useSlotB == activeSlotB)
        return;

    if (activeSlotB)
        slotBState = apvts.copyState();
    else
        slotAState = apvts.copyState();

    activeSlotB = useSlotB;
    apvts.replaceState (activeSlotB ? slotBState.createCopy() : slotAState.createCopy());
}

void AutoVocalChainAudioProcessor::applyPreset (int presetId)
{
    auto setParam = [this](const juce::String& id, float val)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (val));
    };

    if (presetId == 2) // Rap Dry
    {
        setParam ("mudCut",     -3.0f);
        setParam ("airBoost",    2.5f);
        setParam ("deEss",      40.0f);
        setParam ("fastComp",  -18.0f);
        setParam ("smoothComp",-22.0f);
        setParam ("warmth",     35.0f);
        setParam ("space",      12.0f);
        setParam ("ceiling",    -1.0f);
    }
    else if (presetId == 3) // R&B Lush
    {
        setParam ("mudCut",     -2.0f);
        setParam ("airBoost",    2.0f);
        setParam ("deEss",      45.0f);
        setParam ("fastComp",  -14.0f);
        setParam ("smoothComp",-24.0f);
        setParam ("warmth",     40.0f);
        setParam ("space",      48.0f);
        setParam ("ceiling",    -1.0f);
    }
    else if (presetId == 4) // Trap Air
    {
        setParam ("mudCut",     -4.5f);
        setParam ("airBoost",    4.0f);
        setParam ("deEss",      55.0f);
        setParam ("fastComp",  -20.0f);
        setParam ("smoothComp",-22.0f);
        setParam ("warmth",     30.0f);
        setParam ("space",      30.0f);
        setParam ("ceiling",    -0.8f);
    }
}

bool AutoVocalChainAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void AutoVocalChainAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    autoTune.prepare (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32> (getTotalNumOutputChannels());

    highPassFilter.prepare (spec);
    *highPassFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 80.0f);

    autoGain.prepare (spec);
    autoGain.setRampDurationSeconds (0.05);

    airFilter.prepare (spec);
    lastAirDb = 999.0f;
    updateAirFilter (1.5f);

    // Dynamic Mud Cut (300Hz)
    auto mudCoeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, 300.0f, 1.1f);
    for (auto& f : mudBandFilter)
    {
        f.reset();
        f.coefficients = mudCoeffs;
    }
    mudEnv = { 0.0f, 0.0f };
    mudAttackCoeff  = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.010f));
    mudReleaseCoeff = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.120f));

    // De-Esser (6.5kHz)
    auto deEssCoeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, 6500.0f, 1.8f);
    for (auto& f : deEssFilter)
    {
        f.reset();
        f.coefficients = deEssCoeffs;
    }
    deEssEnv = { 0.0f, 0.0f };
    deEssAttackCoeff  = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.001f));
    deEssReleaseCoeff = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.040f));

    // Dual Compression
    fastComp.prepare (spec);
    fastComp.setRatio (6.0f);
    fastComp.setAttack (2.0f);
    fastComp.setRelease (40.0f);

    smoothComp.prepare (spec);
    smoothComp.setRatio (2.5f);
    smoothComp.setAttack (20.0f);
    smoothComp.setRelease (180.0f);

    // 4x Oversampling
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        spec.numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampling->initProcessing (spec.maximumBlockSize);
    setLatencySamples (static_cast<int> (oversampling->getLatencyInSamples()));

    // Abbey Road Filtered Ducking Reverb
    reverb.prepare (spec);
    juce::dsp::Reverb::Parameters revParams;
    revParams.roomSize   = 0.65f;
    revParams.damping    = 0.55f;
    revParams.wetLevel   = 1.0f;
    revParams.dryLevel   = 0.0f;
    revParams.width      = 1.0f;
    revParams.freezeMode = 0.0f;
    reverb.setParameters (revParams);

    reverbHpf.prepare (spec);
    *reverbHpf.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 250.0f);
    reverbLpf.prepare (spec);
    *reverbLpf.state = *juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 6000.0f);

    wetBuffer.setSize (static_cast<int> (spec.numChannels), samplesPerBlock);
    duckEnv = 0.0f;
    duckAttackCoeff  = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.005f));
    duckReleaseCoeff = std::exp (-1.0f / (static_cast<float> (sampleRate) * 0.160f));

    // Limiter
    limiter.prepare (spec);
    limiter.setRelease (50.0f);

    // Analysis Filters
    analyzeMudFilter.reset();
    analyzeMidFilter.reset();
    analyzeAirFilter.reset();
    analyzeMudFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, 300.0f, 1.2f);
    analyzeMidFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (sampleRate, 1500.0f, 1.0f);
    analyzeAirFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 8000.0f);

    smoothedGrDb = 0.0f;
    currentGainReductionDb.store (0.0f);
    inputLevelDb.store (-60.0f);
    outputLevelDb.store (-60.0f);
    outputClipped.store (false);
    detectedMidiNote.store (-1);
    fifoIndex = 0;
}

void AutoVocalChainAudioProcessor::updateAirFilter (float airDb)
{
    if (std::abs (airDb - lastAirDb) > 0.05f)
    {
        *airFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (
            currentSampleRate, 10000.0f, 0.7f, juce::Decibels::decibelsToGain (airDb));
        lastAirDb = airDb;
    }
}

void AutoVocalChainAudioProcessor::pushNextSampleIntoFifo (float sample) noexcept
{
    if (fifoIndex == fftSize)
    {
        if (! nextFFTBlockReady.load())
        {
            std::fill (fftData.begin(), fftData.end(), 0.0f);
            std::copy (fifo.begin(), fifo.end(), fftData.begin());
            nextFFTBlockReady.store (true);
        }
        fifoIndex = 0;
    }
    fifo[static_cast<size_t> (fifoIndex++)] = sample;
}

bool AutoVocalChainAudioProcessor::pullNextFFTBlock (std::array<float, fftSize * 2>& dest)
{
    if (! nextFFTBlockReady.load())
        return false;

    dest = fftData;
    nextFFTBlockReady.store (false);
    return true;
}

void AutoVocalChainAudioProcessor::startAnalysis()
{
    sumSquares = 0.0;
    mudEnergy = 0.0;
    midEnergy = 0.0;
    airEnergy = 0.0;
    analyzedSamples = 0;
    targetAnalysisSamples = static_cast<int64_t> (currentSampleRate * 5.0);
    analysisProgress.store (0.0f);
    isAnalyzing.store (true);
}

void AutoVocalChainAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    const int chCount = juce::jmin (numChannels, 2);

    float inPeak = buffer.getMagnitude (0, numSamples);
    inputLevelDb.store (juce::Decibels::gainToDecibels (inPeak, -60.0f));

    // 1. 5-Second Analysis Mode
    if (isAnalyzing.load())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float s = buffer.getSample (ch, i);
                sumSquares += static_cast<double> (s) * s;
                mono += s;
            }
            mono /= static_cast<float> (juce::jmax (1, numChannels));

            float mudS = analyzeMudFilter.processSample (mono);
            float midS = analyzeMidFilter.processSample (mono);
            float airS = analyzeAirFilter.processSample (mono);

            mudEnergy += static_cast<double> (mudS) * mudS;
            midEnergy += static_cast<double> (midS) * midS;
            airEnergy += static_cast<double> (airS) * airS;
        }

        analyzedSamples += numSamples;
        analysisProgress.store (juce::jlimit (0.0f, 1.0f,
            static_cast<float> (analyzedSamples) / static_cast<float> (targetAnalysisSamples)));

        if (analyzedSamples >= targetAnalysisSamples)
        {
            isAnalyzing.store (false);

            double meanSquare = sumSquares / (static_cast<double> (analyzedSamples) * numChannels);
            float rmsDb = juce::Decibels::gainToDecibels (static_cast<float> (std::sqrt (meanSquare)), -60.0f);
            lastMeasuredRmsDb.store (rmsDb);

            float neededGain = juce::jlimit (-18.0f, 24.0f, -18.0f - rmsDb);

            float mudDb = juce::Decibels::gainToDecibels (static_cast<float> (std::sqrt (mudEnergy / analyzedSamples)), -60.0f);
            float midDb = juce::Decibels::gainToDecibels (static_cast<float> (std::sqrt (midEnergy / analyzedSamples)), -60.0f);
            float airDb = juce::Decibels::gainToDecibels (static_cast<float> (std::sqrt (airEnergy / analyzedSamples)), -60.0f);

            float targetMudCut   = juce::jlimit (-7.0f, 0.0f, -(mudDb - midDb) * 0.55f);
            float targetAirBoost = juce::jlimit (0.0f, 4.5f, ((midDb - 14.0f) - airDb) * 0.35f);

            juce::MessageManager::callAsync ([this, neededGain, targetMudCut, targetAirBoost]()
            {
                auto setParam = [this](const juce::String& id, float val)
                {
                    if (auto* p = apvts.getParameter (id))
                        p->setValueNotifyingHost (p->convertTo0to1 (val));
                };

                setParam ("inputGain",  neededGain);
                setParam ("mudCut",     targetMudCut);
                setParam ("airBoost",   targetAirBoost);
                setParam ("fastComp",   -16.0f);
                setParam ("smoothComp", -20.0f);
            });
        }
    }

    // Bypass Check
    if (apvts.getRawParameterValue ("bypass")->load() > 0.5f)
    {
        smoothedGrDb = 0.0f;
        currentGainReductionDb.store (0.0f);
        detectedMidiNote.store (-1);
        outputLevelDb.store (inputLevelDb.load());
        outputClipped.store (inPeak >= 0.99f);

        for (int i = 0; i < numSamples; ++i)
            pushNextSampleIntoFifo (buffer.getSample (0, i));
        return;
    }

    // 2. Read Parameters
    bool  tuneOn      = apvts.getRawParameterValue ("tuneOn")->load() > 0.5f;
    int   tuneKey     = static_cast<int> (apvts.getRawParameterValue ("tuneKey")->load());
    int   tuneScale   = static_cast<int> (apvts.getRawParameterValue ("tuneScale")->load());
    float retuneSpeed = apvts.getRawParameterValue ("retuneSpeed")->load();

    float gainVal   = apvts.getRawParameterValue ("inputGain")->load();
    float mudCutDb  = apvts.getRawParameterValue ("mudCut")->load();
    float airVal    = apvts.getRawParameterValue ("airBoost")->load();
    float deEssAmt  = apvts.getRawParameterValue ("deEss")->load() / 100.0f;
    float fastVal   = apvts.getRawParameterValue ("fastComp")->load();
    float smoothVal = apvts.getRawParameterValue ("smoothComp")->load();
    float warmthAmt = apvts.getRawParameterValue ("warmth")->load() / 100.0f;
    float spaceAmt  = apvts.getRawParameterValue ("space")->load() / 100.0f;
    float ceilVal   = apvts.getRawParameterValue ("ceiling")->load();

    autoGain.setGainDecibels (gainVal);
    updateAirFilter (airVal);
    fastComp.setThreshold (fastVal);
    smoothComp.setThreshold (smoothVal);
    limiter.setThreshold (ceilVal);

    // 3. HPF -> Auto-Tune (TD-PSOLA) -> Auto-Gain -> Air Shelf
    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    highPassFilter.process (context);

    autoTune.processBuffer (buffer, tuneOn, tuneKey, tuneScale, retuneSpeed);
    detectedMidiNote.store (autoTune.getLastDetectedMidi());

    autoGain.process (context);
    airFilter.process (context);

    // 4. Dynamic Mud Cut (300Hz split-band)
    if (mudCutDb < -0.1f)
    {
        float maxCutDepth = 1.0f - juce::Decibels::decibelsToGain (mudCutDb);
        float mudThresh = juce::Decibels::decibelsToGain (-28.0f);

        for (int ch = 0; ch < chCount; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i];
                float mud = mudBandFilter[ch].processSample (x);
                float absMud = std::abs (mud);

                float coeff = (absMud > mudEnv[ch]) ? mudAttackCoeff : mudReleaseCoeff;
                mudEnv[ch] = coeff * mudEnv[ch] + (1.0f - coeff) * absMud;

                if (mudEnv[ch] > mudThresh)
                {
                    float over = juce::jlimit (0.0f, 1.0f, (mudEnv[ch] - mudThresh) / (mudEnv[ch] + 1e-6f));
                    data[i] = x - (mud * over * maxCutDepth);
                }
            }
        }
    }

    // 5. De-Esser (6.5kHz split-band)
    if (deEssAmt > 0.01f)
    {
        float threshLin = juce::Decibels::decibelsToGain (-10.0f - (deEssAmt * 22.0f));

        for (int ch = 0; ch < chCount; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i];
                float sib = deEssFilter[ch].processSample (x);
                float absSib = std::abs (sib);

                float coeff = (absSib > deEssEnv[ch]) ? deEssAttackCoeff : deEssReleaseCoeff;
                deEssEnv[ch] = coeff * deEssEnv[ch] + (1.0f - coeff) * absSib;

                if (deEssEnv[ch] > threshLin)
                {
                    float over = (deEssEnv[ch] - threshLin) / (deEssEnv[ch] + 1e-6f);
                    float reduction = juce::jlimit (0.0f, 0.85f, over * deEssAmt * 1.4f);
                    data[i] = x - (sib * reduction);
                }
            }
        }
    }

    // 6. Dual Compression + Auto-Makeup Gain + GR Metering
    float preCompPeak = buffer.getMagnitude (0, numSamples);
    fastComp.process (context);
    smoothComp.process (context);
    float postCompPeak = buffer.getMagnitude (0, numSamples);

    float instantGrDb = 0.0f;
    if (preCompPeak > 1e-4f && postCompPeak < preCompPeak)
        instantGrDb = juce::Decibels::gainToDecibels (postCompPeak / preCompPeak);

    float smoothFactor = (instantGrDb < smoothedGrDb) ? 0.45f : 0.12f;
    smoothedGrDb += smoothFactor * (instantGrDb - smoothedGrDb);
    currentGainReductionDb.store (smoothedGrDb);

    float makeupDb = juce::jlimit (0.0f, 8.0f, std::abs (smoothedGrDb) * 0.6f);
    if (makeupDb > 0.05f)
        buffer.applyGain (juce::Decibels::decibelsToGain (makeupDb));

    // 7. 4x Oversampled Warmth (Saturation)
    if (warmthAmt > 0.01f && oversampling != nullptr)
    {
        auto osBlock = oversampling->processSamplesUp (block);
        float drive = 1.0f + (warmthAmt * 3.8f);
        float norm  = 1.0f / std::tanh (drive);

        const size_t osCh = osBlock.getNumChannels();
        const size_t osSamples = osBlock.getNumSamples();

        for (size_t ch = 0; ch < osCh; ++ch)
        {
            float* data = osBlock.getChannelPointer (ch);
            for (size_t i = 0; i < osSamples; ++i)
                data[i] = std::tanh (data[i] * drive) * norm;
        }
        oversampling->processSamplesDown (block);
    }

    // 8. Abbey Road Filtered Ducking Reverb
    if (spaceAmt > 0.01f && wetBuffer.getNumSamples() >= numSamples)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            wetBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        juce::dsp::AudioBlock<float> wetBlock (wetBuffer.getArrayOfWritePointers(),
                                               static_cast<size_t> (numChannels),
                                               static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> wetContext (wetBlock);

        reverbHpf.process (wetContext);
        reverbLpf.process (wetContext);
        reverb.process (wetContext);

        float wetMix = spaceAmt * 0.45f;

        for (int i = 0; i < numSamples; ++i)
        {
            float dryPeak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                dryPeak = juce::jmax (dryPeak, std::abs (buffer.getSample (ch, i)));

            float coeff = (dryPeak > duckEnv) ? duckAttackCoeff : duckReleaseCoeff;
            duckEnv = coeff * duckEnv + (1.0f - coeff) * dryPeak;

            float duckGain = 1.0f / (1.0f + duckEnv * 14.0f);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float dry = buffer.getSample (ch, i);
                float wet = wetBuffer.getSample (ch, i);
                buffer.setSample (ch, i, dry + (wet * wetMix * duckGain));
            }
        }
    }

    // 9. Output Limiter
    limiter.process (context);

    // Output Meter + FFT Push
    float outPeak = buffer.getMagnitude (0, numSamples);
    outputLevelDb.store (juce::Decibels::gainToDecibels (outPeak, -60.0f));
    outputClipped.store (outPeak >= 0.99f);

    for (int i = 0; i < numSamples; ++i)
    {
        float mono = (numChannels > 1)
            ? 0.5f * (buffer.getSample (0, i) + buffer.getSample (1, i))
            : buffer.getSample (0, i);
        pushNextSampleIntoFifo (mono);
    }
}

void AutoVocalChainAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AutoVocalChainAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AutoVocalChainAudioProcessor::createEditor()
{
    return new AutoVocalChainAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AutoVocalChainAudioProcessor();
}