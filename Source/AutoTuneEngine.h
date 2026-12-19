#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>
#include <cmath>

class AutoTuneEngine
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        minPeriod = std::max (20, static_cast<int> (sampleRate / 650.0));
        maxPeriod = std::min (1024, static_cast<int> (sampleRate / 75.0));

        inBuf.assign (bufSize, 0.0f);
        outBuf.assign (bufSize, 0.0f);
        yinDiff.assign (static_cast<size_t> (maxPeriod + 2), 0.0f);

        writePos = 0;
        outReadPos = 0;
        hopCounter = 0;
        samplesUntilGrain = 0.0f;
        detectedPeriod = static_cast<float> (sampleRate / 220.0);
        currentRatio = 1.0f;
        voicedBlend = 0.0f;
        isVoiced = false;
        lastDetectedMidi = -1;
    }

    // key: 0=C .. 11=B | scale: 0=Chromatic, 1=Major, 2=Minor | retuneMs: 0..100
    void processBuffer (juce::AudioBuffer<float>& buffer, bool enabled, int key, int scale, float retuneMs)
    {
        if (! enabled)
        {
            lastDetectedMidi = -1;
            return;
        }

        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        float retuneSec = juce::jmax (0.001f, retuneMs * 0.001f);
        float ratioCoeff = std::exp (-1.0f / (static_cast<float> (sampleRate) * retuneSec));

        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                mono += buffer.getSample (ch, i);
            mono /= static_cast<float> (juce::jmax (1, numChannels));

            inBuf[static_cast<size_t> (writePos)] = mono;

            if (++hopCounter >= 256)
            {
                hopCounter = 0;
                detectPitchYIN();
            }

            float targetRatio = 1.0f;
            if (isVoiced && detectedPeriod > 1.0f)
            {
                float freq = static_cast<float> (sampleRate) / detectedPeriod;
                float midiFloat = 69.0f + 12.0f * std::log2 (freq / 440.0f);
                int targetMidi = quantizeToScale (midiFloat, key, scale);
                lastDetectedMidi = targetMidi;

                float semitoneDiff = juce::jlimit (-6.0f, 6.0f, static_cast<float> (targetMidi) - midiFloat);
                targetRatio = std::pow (2.0f, semitoneDiff / 12.0f);
            }
            else
            {
                lastDetectedMidi = -1;
            }

            currentRatio = ratioCoeff * currentRatio + (1.0f - ratioCoeff) * targetRatio;

            float targetBlend = isVoiced ? 1.0f : 0.0f;
            voicedBlend += (targetBlend - voicedBlend) * 0.005f;

            samplesUntilGrain -= 1.0f;
            if (samplesUntilGrain <= 0.0f)
            {
                float Ta = juce::jlimit (static_cast<float> (minPeriod), static_cast<float> (maxPeriod), detectedPeriod);
                float Ts = Ta / juce::jlimit (0.5f, 2.0f, currentRatio);
                addPsolaGrain (static_cast<int> (std::round (Ta)));
                samplesUntilGrain += Ts;
            }

            float wet = outBuf[static_cast<size_t> (outReadPos)];
            outBuf[static_cast<size_t> (outReadPos)] = 0.0f;

            int dryPos = (writePos - maxPeriod + bufSize) & bufMask;
            float dry = inBuf[static_cast<size_t> (dryPos)];

            float outSample = dry * (1.0f - voicedBlend) + wet * voicedBlend;

            for (int ch = 0; ch < numChannels; ++ch)
                buffer.setSample (ch, i, outSample);

            writePos   = (writePos + 1) & bufMask;
            outReadPos = (outReadPos + 1) & bufMask;
        }
    }

    int getLastDetectedMidi() const { return lastDetectedMidi; }

private:
    static constexpr int bufSize = 4096;
    static constexpr int bufMask = bufSize - 1;

    double sampleRate = 44100.0;
    int minPeriod = 68;
    int maxPeriod = 588;

    std::vector<float> inBuf;
    std::vector<float> outBuf;
    std::vector<float> yinDiff;

    int writePos = 0;
    int outReadPos = 0;
    int hopCounter = 0;
    float samplesUntilGrain = 0.0f;
    float detectedPeriod = 200.0f;
    float currentRatio = 1.0f;
    float voicedBlend = 0.0f;
    bool isVoiced = false;
    int lastDetectedMidi = -1;

    void detectPitchYIN()
    {
        const int W = maxPeriod;
        float energy = 0.0f;
        for (int j = 0; j < W; ++j)
        {
            float s = inBuf[static_cast<size_t> ((writePos - W + j + bufSize) & bufMask)];
            energy += s * s;
        }
        if (std::sqrt (energy / static_cast<float> (W)) < 0.008f)
        {
            isVoiced = false;
            return;
        }

        yinDiff[0] = 0.0f;
        float runningSum = 0.0f;
        int bestTau = -1;
        constexpr float yinThreshold = 0.15f;

        for (int tau = 1; tau <= maxPeriod; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < W; ++j)
            {
                float s1 = inBuf[static_cast<size_t> ((writePos - W + j + bufSize) & bufMask)];
                float s2 = inBuf[static_cast<size_t> ((writePos - W + j - tau + bufSize) & bufMask)];
                float d = s1 - s2;
                sum += d * d;
            }
            runningSum += sum;
            yinDiff[static_cast<size_t> (tau)] = (runningSum > 1e-9f) ? (sum * static_cast<float> (tau) / runningSum) : 1.0f;

            if (tau >= minPeriod && yinDiff[static_cast<size_t> (tau)] < yinThreshold)
            {
                while (tau + 1 <= maxPeriod && yinDiff[static_cast<size_t> (tau + 1)] < yinDiff[static_cast<size_t> (tau)])
                    ++tau;
                bestTau = tau;
                break;
            }
        }

        if (bestTau > minPeriod && bestTau < maxPeriod)
        {
            float s0 = yinDiff[static_cast<size_t> (bestTau - 1)];
            float s1 = yinDiff[static_cast<size_t> (bestTau)];
            float s2 = yinDiff[static_cast<size_t> (bestTau + 1)];
            float denom = 2.0f * (2.0f * s1 - s2 - s0);
            float delta = (std::abs (denom) > 1e-6f) ? ((s2 - s0) / denom) : 0.0f;

            detectedPeriod = static_cast<float> (bestTau) + juce::jlimit (-0.5f, 0.5f, delta);
            isVoiced = true;
        }
        else
        {
            isVoiced = false;
        }
    }

    void addPsolaGrain (int period)
    {
        const int grainLen = period * 2;
        const int centerIn = (writePos - maxPeriod + bufSize) & bufMask;

        for (int n = 0; n < grainLen; ++n)
        {
            float win = 0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * static_cast<float> (n) / static_cast<float> (grainLen)));
            int inIdx  = (centerIn - period + n + bufSize) & bufMask;
            int outIdx = (outReadPos + n) & bufMask;
            outBuf[static_cast<size_t> (outIdx)] += inBuf[static_cast<size_t> (inIdx)] * win;
        }
    }

    int quantizeToScale (float midiFloat, int key, int scale) const
    {
        static constexpr std::array<int, 12> majorMask = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 };
        static constexpr std::array<int, 12> minorMask = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };

        int nearest = static_cast<int> (std::round (midiFloat));
        if (scale == 0)
            return nearest;

        const auto& mask = (scale == 1) ? majorMask : minorMask;
        int bestMidi = nearest;
        float bestDist = 999.0f;

        for (int offset = -3; offset <= 3; ++offset)
        {
            int cand = nearest + offset;
            int pc = ((cand - key) % 12 + 12) % 12;
            if (mask[static_cast<size_t> (pc)] == 1)
            {
                float dist = std::abs (static_cast<float> (cand) - midiFloat);
                if (dist < bestDist)
                {
                    bestDist = dist;
                    bestMidi = cand;
                }
            }
        }
        return bestMidi;
    }
};