#include "EffectsChain.h"

#include <algorithm>
#include <cmath>

namespace fd2
{

namespace
{
    constexpr double kTwoPi = 6.28318530717958647692;
    constexpr double kPi = 3.14159265358979323846;

    inline float readDelayLinear (const std::vector<float>& buf, int writePos, float delaySamples) noexcept
    {
        const int size = (int) buf.size();
        if (size <= 1)
            return 0.0f;

        const float clamped = std::clamp (delaySamples, 1.0f, (float) (size - 2));
        float readPos = (float) writePos - clamped;
        if (readPos < 0.0f)
            readPos += (float) size;

        const int i0 = (int) readPos;
        const int i1 = (i0 + 1) < size ? (i0 + 1) : 0;
        const float frac = readPos - (float) i0;
        return buf[(size_t) i0] + frac * (buf[(size_t) i1] - buf[(size_t) i0]);
    }

    inline float onePoleCoeff (float cutoffHz, double sr) noexcept
    {
        const float fc = std::clamp (cutoffHz, 10.0f, (float) (0.45 * sr));
        return 1.0f - std::exp ((float) (-kTwoPi * fc / sr));
    }

    inline float flushDenormal (float v) noexcept
    {
        return std::abs (v) < 1.0e-20f ? 0.0f : v;
    }
} // namespace

void EffectsChain::prepare (double sr, int maxBlockSize)
{
    sampleRate = sr > 0.0 ? sr : 44100.0;

    // Chorus: up to 80 ms buffer
    const int chorusSamples = std::max (64, (int) std::ceil (sampleRate * 0.08) + 8);
    chorusBufL.assign ((size_t) chorusSamples, 0.0f);
    chorusBufR.assign ((size_t) chorusSamples, 0.0f);

    // Delay: up to 1.6 s buffer
    const int delaySamples = std::max (64, (int) std::ceil (sampleRate * 1.6) + 8);
    delayBufL.assign ((size_t) delaySamples, 0.0f);
    delayBufR.assign ((size_t) delaySamples, 0.0f);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) std::max (1, maxBlockSize);
    spec.numChannels = 2;
    reverb.prepare (spec);

    reset();
}

void EffectsChain::reset()
{
    distLp.fill (0.0f);
    distDcX.fill (0.0f);
    distDcY.fill (0.0f);
    crushHold.fill (0.0f);
    crushPhase = 0.0f;

    std::fill (chorusBufL.begin(), chorusBufL.end(), 0.0f);
    std::fill (chorusBufR.begin(), chorusBufR.end(), 0.0f);
    chorusWrite = 0;
    chorusPhase = 0.0;
    chorusFb.fill (0.0f);
    chorusHp.fill (0.0f);

    for (auto& ch : phaserZ)
        ch.fill (0.0f);
    phaserFb.fill (0.0f);
    phaserPhase = 0.0;

    std::fill (delayBufL.begin(), delayBufL.end(), 0.0f);
    std::fill (delayBufR.begin(), delayBufR.end(), 0.0f);
    delayWrite = 0;
    smoothedDelaySamples = (float) (0.35 * sampleRate);
    delayLp.fill (0.0f);
    delayHp.fill (0.0f);

    reverb.reset();
}

void EffectsChain::process (float* left, float* right, int numSamples, const FxSettings& fx)
{
    if (numSamples <= 0)
        return;

    processDistortion (left, right, numSamples, fx);
    processChorus (left, right, numSamples, fx);
    processPhaser (left, right, numSamples, fx);
    processDelay (left, right, numSamples, fx);
    processReverb (left, right, numSamples, fx);

    if (std::abs (fx.stereoWidth - 1.0f) > 0.0005f)
    {
        const float w = fx.stereoWidth;
        for (int i = 0; i < numSamples; ++i)
        {
            const float mid = 0.5f * (left[i] + right[i]);
            const float side = 0.5f * (left[i] - right[i]) * w;
            left[i] = mid + side;
            right[i] = mid - side;
        }
    }
}

void EffectsChain::processDistortion (float* left, float* right, int numSamples, const FxSettings& fx)
{
    if (fx.distMode <= 0 || fx.distMix <= 0.0005f)
        return;

    const float driveNorm = std::clamp (fx.distDrive, 0.0f, 1.0f);
    const float drive = 1.0f + driveNorm * 19.0f;
    const float mix = std::clamp (fx.distMix, 0.0f, 1.0f);
    const float toneHz = 600.0f * std::pow (30.0f, std::clamp (fx.distTone, 0.0f, 1.0f));
    const float lpAlpha = onePoleCoeff (toneHz, sampleRate);
    const float dcR = 1.0f - (float) (kTwoPi * 12.0 / sampleRate);

    // Precompute normalization factors per mode
    const float softNorm = 1.0f / std::tanh (drive);
    const float hardNorm = 1.0f / (1.0f + 0.35f * driveNorm);
    const float foldGain = 1.0f + driveNorm * 6.0f;
    const float crushStep = 1.0f + driveNorm * driveNorm * 28.0f;
    const float quantLevels = std::pow (2.0f, 14.0f - driveNorm * 11.5f); // 14 bits down to 2.5 bits

    auto shape = [&] (float x, int ch) -> float
    {
        float y = x;
        switch (fx.distMode)
        {
            case 1: // Soft Clip
                y = std::tanh (x * drive) * softNorm;
                break;

            case 2: // Hard Clip
                y = std::clamp (x * drive, -1.0f, 1.0f) * hardNorm;
                break;

            case 3: // Tube (asymmetric warm saturation + DC block)
            {
                const float biased = x * (1.0f + driveNorm * 10.0f) + 0.18f * driveNorm;
                const float sat = biased >= 0.0f ? std::tanh (biased) : std::tanh (biased * 0.75f) / 0.75f;
                const float dcOut = sat - distDcX[(size_t) ch] + dcR * distDcY[(size_t) ch];
                distDcX[(size_t) ch] = sat;
                distDcY[(size_t) ch] = flushDenormal (dcOut);
                y = dcOut * 0.85f;
                break;
            }

            case 4: // Wavefold
                y = std::sin (x * foldGain * (float) (kPi * 0.5));
                break;

            case 5: // Bitcrush (sample-and-hold + quantization)
            {
                const float held = crushHold[(size_t) ch];
                y = std::round (held * quantLevels) / quantLevels;
                break;
            }

            case 6: // Rectify (full-wave octave grit + DC block)
            {
                const float driven = std::tanh (x * (1.0f + driveNorm * 8.0f));
                const float rect = std::abs (driven) * 1.4f - 0.35f;
                const float dcOut = rect - distDcX[(size_t) ch] + dcR * distDcY[(size_t) ch];
                distDcX[(size_t) ch] = rect;
                distDcY[(size_t) ch] = flushDenormal (dcOut);
                y = dcOut;
                break;
            }

            default:
                break;
        }

        distLp[(size_t) ch] = flushDenormal (distLp[(size_t) ch] + lpAlpha * (y - distLp[(size_t) ch]));
        return distLp[(size_t) ch];
    };

    for (int i = 0; i < numSamples; ++i)
    {
        if (fx.distMode == 5)
        {
            crushPhase += 1.0f;
            if (crushPhase >= crushStep)
            {
                crushPhase -= crushStep;
                crushHold[0] = left[i];
                crushHold[1] = right[i];
            }
        }

        const float dryL = left[i], dryR = right[i];
        const float wetL = shape (dryL, 0);
        const float wetR = shape (dryR, 1);

        left[i] = dryL + mix * (wetL - dryL);
        right[i] = dryR + mix * (wetR - dryR);
    }
}

void EffectsChain::processChorus (float* left, float* right, int numSamples, const FxSettings& fx)
{
    if (fx.chorusMix <= 0.0005f || chorusBufL.empty())
        return;

    const int bufSize = (int) chorusBufL.size();
    const float mix = std::clamp (fx.chorusMix, 0.0f, 1.0f);
    const float depth = std::clamp (fx.chorusDepth, 0.0f, 1.0f);
    const float fb = std::clamp (fx.chorusFeedback, 0.0f, 0.75f);
    const float baseMs = std::clamp (fx.chorusDelayMs, 2.0f, 25.0f);
    const float modMs = std::min (baseMs * 0.45f, 6.0f) * depth;

    const float baseSamples = baseMs * 0.001f * (float) sampleRate;
    const float modSamples = modMs * 0.001f * (float) sampleRate;
    const double phaseInc = std::clamp ((double) fx.chorusRate, 0.05, 8.0) / sampleRate;
    const float hpAlpha = onePoleCoeff (120.0f, sampleRate);

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i];
        const float inR = right[i];

        // Write input + feedback into delay lines
        chorusBufL[(size_t) chorusWrite] = std::tanh (inL + chorusFb[0] * fb);
        chorusBufR[(size_t) chorusWrite] = std::tanh (inR + chorusFb[1] * fb);

        // Quadrature LFO phases for lush 4-voice stereo spread
        const double p = chorusPhase * kTwoPi;
        const float s0 = (float) std::sin (p);
        const float s1 = (float) std::cos (p);

        const float tapL1 = readDelayLinear (chorusBufL, chorusWrite, baseSamples + modSamples * s0);
        const float tapL2 = readDelayLinear (chorusBufL, chorusWrite, baseSamples * 1.35f - modSamples * s1);
        const float tapR1 = readDelayLinear (chorusBufR, chorusWrite, baseSamples + modSamples * s1);
        const float tapR2 = readDelayLinear (chorusBufR, chorusWrite, baseSamples * 1.35f + modSamples * s0);

        float wetL = 0.5f * (tapL1 + tapL2);
        float wetR = 0.5f * (tapR1 + tapR2);

        // High-pass the wet signal to keep bass tight
        chorusHp[0] = flushDenormal (chorusHp[0] + hpAlpha * (wetL - chorusHp[0]));
        chorusHp[1] = flushDenormal (chorusHp[1] + hpAlpha * (wetR - chorusHp[1]));
        wetL -= chorusHp[0];
        wetR -= chorusHp[1];

        chorusFb[0] = flushDenormal (wetL);
        chorusFb[1] = flushDenormal (wetR);

        left[i] = inL * (1.0f - 0.5f * mix) + wetL * mix;
        right[i] = inR * (1.0f - 0.5f * mix) + wetR * mix;

        if (++chorusWrite >= bufSize)
            chorusWrite = 0;

        chorusPhase += phaseInc;
        if (chorusPhase >= 1.0)
            chorusPhase -= 1.0;
    }
}

void EffectsChain::processPhaser (float* left, float* right, int numSamples, const FxSettings& fx)
{
    if (fx.phaserMix <= 0.0005f)
        return;

    const float mix = std::clamp (fx.phaserMix, 0.0f, 1.0f);
    const float depth = std::clamp (fx.phaserDepth, 0.0f, 1.0f);
    const float fb = std::clamp (fx.phaserFeedback, -0.85f, 0.85f);
    const float centerHz = std::clamp (fx.phaserFreq, 100.0f, 4000.0f);
    const double phaseInc = std::clamp ((double) fx.phaserRate, 0.05, 8.0) / sampleRate;

    auto runAllpass = [&] (float input, float coeff, int ch) -> float
    {
        float y = input;
        auto& z = phaserZ[(size_t) ch];
        for (int s = 0; s < kPhaserStages; ++s)
        {
            const float out = coeff * y + z[(size_t) s];
            z[(size_t) s] = flushDenormal (y - coeff * out);
            y = out;
        }
        return y;
    };

    float coeffL = 0.0f, coeffR = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        if ((i & 7) == 0)
        {
            const double p = phaserPhase * kTwoPi;
            const float lfoL = (float) std::sin (p);
            const float lfoR = (float) std::cos (p); // 90 deg stereo offset

            const float fcL = std::clamp (centerHz * std::pow (2.0f, lfoL * depth * 2.5f), 40.0f, (float) (0.42 * sampleRate));
            const float fcR = std::clamp (centerHz * std::pow (2.0f, lfoR * depth * 2.5f), 40.0f, (float) (0.42 * sampleRate));

            const float tL = std::tan ((float) (kPi * fcL / sampleRate));
            const float tR = std::tan ((float) (kPi * fcR / sampleRate));
            coeffL = (tL - 1.0f) / (tL + 1.0f);
            coeffR = (tR - 1.0f) / (tR + 1.0f);
        }

        const float inL = left[i];
        const float inR = right[i];

        const float apL = runAllpass (std::tanh (inL + phaserFb[0] * fb), coeffL, 0);
        const float apR = runAllpass (std::tanh (inR + phaserFb[1] * fb), coeffR, 1);

        phaserFb[0] = flushDenormal (apL);
        phaserFb[1] = flushDenormal (apR);

        // Classic phaser notch: dry + allpass cancel at 180-degree phase shift frequencies
        left[i] = inL * (1.0f - 0.5f * mix) + apL * (0.5f * mix);
        right[i] = inR * (1.0f - 0.5f * mix) + apR * (0.5f * mix);

        phaserPhase += phaseInc;
        if (phaserPhase >= 1.0)
            phaserPhase -= 1.0;
    }
}

void EffectsChain::processDelay (float* left, float* right, int numSamples, const FxSettings& fx)
{
    if (fx.delayMix <= 0.0005f || delayBufL.empty())
        return;

    const int bufSize = (int) delayBufL.size();
    const float mix = std::clamp (fx.delayMix, 0.0f, 1.0f);
    const float fb = std::clamp (fx.delayFeedback, 0.0f, 0.90f);
    const float targetSamples = std::clamp (fx.delayTimeMs * 0.001f * (float) sampleRate, 1.0f, (float) (bufSize - 2));
    const float smoothAlpha = onePoleCoeff (12.0f, sampleRate);
    const float toneHz = 400.0f * std::pow (45.0f, std::clamp (fx.delayTone, 0.0f, 1.0f));
    const float lpAlpha = onePoleCoeff (toneHz, sampleRate);
    const float hpAlpha = onePoleCoeff (60.0f, sampleRate);

    for (int i = 0; i < numSamples; ++i)
    {
        smoothedDelaySamples += smoothAlpha * (targetSamples - smoothedDelaySamples);

        const float tapL = readDelayLinear (delayBufL, delayWrite, smoothedDelaySamples);
        const float tapR = readDelayLinear (delayBufR, delayWrite, smoothedDelaySamples);

        // Damp feedback with tone LP and subtle HP
        delayLp[0] = flushDenormal (delayLp[0] + lpAlpha * (tapL - delayLp[0]));
        delayLp[1] = flushDenormal (delayLp[1] + lpAlpha * (tapR - delayLp[1]));
        delayHp[0] = flushDenormal (delayHp[0] + hpAlpha * (delayLp[0] - delayHp[0]));
        delayHp[1] = flushDenormal (delayHp[1] + hpAlpha * (delayLp[1] - delayHp[1]));

        const float dampL = delayLp[0] - delayHp[0];
        const float dampR = delayLp[1] - delayHp[1];

        const float inL = left[i];
        const float inR = right[i];

        if (fx.delayPingPong)
        {
            const float mono = 0.5f * (inL + inR);
            delayBufL[(size_t) delayWrite] = std::tanh (mono + dampR * fb);
            delayBufR[(size_t) delayWrite] = std::tanh (dampL * fb);
        }
        else
        {
            delayBufL[(size_t) delayWrite] = std::tanh (inL + dampL * fb);
            delayBufR[(size_t) delayWrite] = std::tanh (inR + dampR * fb);
        }

        left[i] = inL + mix * (tapL - inL * 0.35f);
        right[i] = inR + mix * (tapR - inR * 0.35f);

        if (++delayWrite >= bufSize)
            delayWrite = 0;
    }
}

void EffectsChain::processReverb (float* left, float* right, int numSamples, const FxSettings& fx)
{
    if (fx.reverbMix <= 0.0005f)
        return;

    const float mix = std::clamp (fx.reverbMix, 0.0f, 1.0f);
    juce::dsp::Reverb::Parameters p;
    p.roomSize = std::clamp (fx.reverbSize, 0.0f, 1.0f);
    p.damping = std::clamp (fx.reverbDamp, 0.0f, 1.0f);
    p.width = std::clamp (fx.reverbWidth, 0.0f, 1.0f);
    p.wetLevel = mix * 0.65f;
    p.dryLevel = 1.0f - 0.35f * mix;
    p.freezeMode = 0.0f;
    reverb.setParameters (p);

    float* channels[2] = { left, right };
    juce::dsp::AudioBlock<float> block (channels, 2, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> context (block);
    reverb.process (context);
}

} // namespace fd2
