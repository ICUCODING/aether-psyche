#include "PluginProcessor.h"
#include "PluginEditor.h"

AetherAudioProcessor::AetherAudioProcessor()
    : juce::AudioProcessor (BusesProperties()
          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false) // bus 1: optional, host-routed
          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true))
{
}

void AetherAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    sampleRateHz = sampleRate;
    roll.assign ((size_t) fftSize, 0.0f);
    scRoll.assign ((size_t) fftSize, 0.0f);
    rollPos = 0;
    scRollPos = 0;
    samplesSinceFft = 0;
    samplesSinceScFft = 0;
}

void AetherAudioProcessor::releaseResources()
{
    roll.clear();
    scRoll.clear();
}

void AetherAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalSamples = buffer.getNumSamples();
    auto numCh = buffer.getNumChannels();
    if (numCh == 0 || totalSamples == 0 || (int) roll.size() != fftSize)
        return; // pass-through: buffer is NEVER written to

    // Host transport, read here (audio thread) as JUCE requires, cached for the editor/LFO sync.
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            hostPlaying.store (pos->getIsPlaying() ? 1 : 0, std::memory_order_relaxed);
            if (auto ppq = pos->getPpqPosition()) hostPpq.store (ppq.getValue(), std::memory_order_relaxed);
            if (auto bpm = pos->getBpm()) hostBpm.store (bpm.getValue(), std::memory_order_relaxed);
        }
    }

    // Channel indices in the process-block buffer for each bus/channel.
    // getChannelIndexInProcessBlockBuffer returns -1 for absent channels.
    auto chanIdx = [this] (int bus, int ch) { return getChannelIndexInProcessBlockBuffer (true, bus, ch); };
    const int mL = chanIdx (0, 0), mR = chanIdx (0, 1);
    const int sL = (getBusCount (true) > 1) ? chanIdx (1, 0) : -1;
    const int sR = (getBusCount (true) > 1) ? chanIdx (1, 1) : -1;
    const bool hasSc = (sL >= 0 && sL < numCh);
    sidechainPresent.store (hasSc ? 1 : 0, std::memory_order_relaxed);
    const float mainDiv = (mR >= 0 && mR < numCh && mR != mL) ? 0.5f : 1.0f;
    const float scDiv = (sR >= 0 && sR < numCh && sR != sL) ? 0.5f : 1.0f;
    const bool scReady = (int) scRoll.size() == fftSize;

    auto followEnv = [] (float& env, float& envFlux, float& prevAbs, float x) noexcept
    {
        const float a = std::abs (x);
        env += (a - env) * (a > env ? 0.12f : 0.0016f); // ~fast attack, ~200 ms-scale release at 48 kHz
        const float d = a - prevAbs;
        prevAbs = a;
        const float target = d > 0.0f ? d * 9.0f : 0.0f;
        envFlux += (target - envFlux) * (target > envFlux ? 0.25f : 0.01f);
    };

    for (int i = 0; i < totalSamples; ++i)
    {
        const float ml = (mL >= 0 && mL < numCh) ? buffer.getSample (mL, i) : 0.0f;
        const float mr = (mR >= 0 && mR < numCh) ? buffer.getSample (mR, i) : ml;
        roll [(size_t) rollPos] = (ml + mr) * mainDiv;
        rollPos = (rollPos + 1) % fftSize;
        ++samplesSinceFft;
        followEnv (envMlF, envFluxMlF, prevAbsMl, ml);
        followEnv (envMrF, envFluxMrF, prevAbsMr, mr);

        if (hasSc && scReady)
        {
            const float sl = buffer.getSample (sL, i);
            const float sr = (sR >= 0 && sR < numCh) ? buffer.getSample (sR, i) : sl;
            scRoll [(size_t) scRollPos] = (sl + sr) * scDiv;
            scRollPos = (scRollPos + 1) % fftSize;
            ++samplesSinceScFft;
            followEnv (envSlF, envFluxSlF, prevAbsSl, sl);
            followEnv (envSrF, envFluxSrF, prevAbsSr, sr);
        }
    }
    envML.store (envMlF, std::memory_order_relaxed);
    envMR.store (envMrF, std::memory_order_relaxed);
    envSL.store (envSlF, std::memory_order_relaxed);
    envSR.store (envSrF, std::memory_order_relaxed);

    if (samplesSinceFft >= 512)
    {
        samplesSinceFft = 0;
        analyse();
    }
    if (hasSc && scReady && samplesSinceScFft >= 512)
    {
        samplesSinceScFft = 0;
        analyseSidechain();
    }
}

// Shared band/flux maths for a Hann-windowed roll buffer. Writes into the
// supplied atomics; peaks/prevSpec are per-source state (audio thread only).
namespace
{
void analyseRoll (const std::vector<float>& rollBuf, int rollPosIn,
                  juce::dsp::FFT& fftObj, std::array<float, (size_t) (2 * 2048)>& data,
                  double sampleRateHz, float sens,
                  float& peakB, float& peakM, float& peakH,
                  std::array<float, 32>& prevSpec,
                  std::atomic<float>& outBass, std::atomic<float>& outMid, std::atomic<float>& outHigh,
                  std::atomic<float>& outSub, std::atomic<float>& outFlux,
                  std::atomic<float>& outFluxL, std::atomic<float>& outFluxM, std::atomic<float>& outFluxH,
                  std::atomic<float>& outTone,
                  float* spectrumOut /*optional, main bus only*/)
{
    constexpr int fftSizeLocal = 2048;
    constexpr int specBinsLocal = fftSizeLocal / 2;
    data.fill (0.0f);
    const double twoPi = juce::MathConstants<double>::twoPi;
    for (int i = 0; i < fftSizeLocal; ++i)
    {
        const int idx = (rollPosIn + i) % fftSizeLocal;
        const double w = 0.5 - 0.5 * std::cos (twoPi * (double) i / (double) (fftSizeLocal - 1));
        data[(size_t) i] = rollBuf[(size_t) idx] * (float) w;
    }
    fftObj.performFrequencyOnlyForwardTransform (data.data());

    if (spectrumOut != nullptr)
        for (int i = 0; i < specBinsLocal; ++i) spectrumOut[i] = data[(size_t) i];

    const double binHz = sampleRateHz / (double) fftSizeLocal;
    auto bandRaw = [&data, binHz] (double lo, double hi)
    {
        const int a = juce::jmax (1, (int) (lo / binHz));
        const int b = juce::jmin (specBinsLocal - 1, (int) (hi / binHz));
        if (b <= a) return 0.0f;
        double s = 0.0;
        for (int k = a; k < b; ++k) s += data[(size_t) k];
        return (float) (s / (double) (b - a));
    };

    const float rawB = bandRaw (20.0, 250.0);
    const float rawM = bandRaw (250.0, 2000.0);
    const float rawH = bandRaw (2000.0, 12000.0);

    peakB = juce::jmax (peakB * 0.995f, rawB);
    peakM = juce::jmax (peakM * 0.995f, rawM);
    peakH = juce::jmax (peakH * 0.995f, rawH);

    auto norm = [] (float raw, float peak) noexcept
    {
        return peak > 1.0e-9f ? juce::jlimit (0.0f, 1.2f, std::sqrt (raw / peak)) : 0.0f;
    };
    auto asymTo = [] (std::atomic<float>& target, float value, float atk, float rel) noexcept
    {
        const float cur = target.load (std::memory_order_relaxed);
        target.store (cur + (value - cur) * (value > cur ? atk : rel), std::memory_order_relaxed);
    };

    asymTo (outBass, juce::jlimit (0.0f, 1.35f, norm (rawB, peakB) * sens), 0.50f, 0.16f);
    asymTo (outMid,  juce::jlimit (0.0f, 1.35f, norm (rawM, peakM) * sens), 0.42f, 0.18f);
    asymTo (outHigh, juce::jlimit (0.0f, 1.35f, norm (rawH, peakH) * sens), 0.38f, 0.20f);
    asymTo (outSub,  juce::jlimit (0.0f, 1.35f, norm (bandRaw (20.0, 120.0), peakB) * sens * 1.15f), 0.60f, 0.09f);

    std::array<float, 32> spec32 {};
    for (int i = 0; i < 32; ++i)
    {
        const double f = 20.0 * std::pow (800.0, (double) i / 31.0);
        const int ctr = (int) (f / binHz);
        const int half = juce::jmax (1, (int) (ctr * 0.18));
        const int a = juce::jmax (1, ctr - half), b = juce::jmin (specBinsLocal - 1, ctr + half);
        double sm = 0.0;
        for (int k = a; k <= b; ++k) sm += data[(size_t) k];
        spec32[(size_t) i] = juce::jlimit (0.0f, 1.2f, (float) (sm / (double) juce::jmax (1, b - a + 1) / (peakB + 1.0e-9f)));
    }
    auto fluxBand = [&spec32, &prevSpec] (int a, int b)
    {
        double sm = 0.0;
        for (int i = a; i < b; ++i) sm += juce::jmax (0.0f, spec32[(size_t) i] - prevSpec[(size_t) i]);
        return (float) juce::jlimit (0.0, 1.3, (sm / (double) (b - a)) / 0.16);
    };
    const float fL = fluxBand (0, 8), fM = fluxBand (8, 20), fH = fluxBand (20, 32);
    prevSpec = spec32;
    asymTo (outFluxL, fL, 0.55f, 0.14f);
    asymTo (outFluxM, fM, 0.50f, 0.15f);
    asymTo (outFluxH, fH, 0.55f, 0.16f);
    asymTo (outFlux, (fL + fM + fH) / 3.0f, 0.55f, 0.13f);

    // Key tracker: dominant peak 200 Hz-4 kHz on a log scale, smoothed harder
    // when the peak is confident (crest = peak/mean). Feeds Mod sources
    // "Main/Sidechain Tone (key)" — e.g. Tone -> Hue makes colour follow pitch.
    {
        const int m0 = juce::jmax (1, (int) (200.0 / binHz));
        const int m1 = juce::jmin (specBinsLocal - 1, (int) (4000.0 / binHz));
        float pkV = 0.0f, sum = 0.0f;
        int pkI = -1;
        for (int i = m0; i <= m1; ++i)
        {
            const float v = data[(size_t) i];
            if (v > pkV) { pkV = v; pkI = i; }
            sum += v;
        }
        const float avg = sum / (float) juce::jmax (1, m1 - m0 + 1);
        if (pkI > 0 && avg > 1.0e-4f)
        {
            const float crest = juce::jlimit (0.0f, 1.0f, ((pkV / avg) - 1.0f) / 2.5f);
            const float target = juce::jlimit (0.0f, 1.0f,
                (float) (std::log2 ((double) pkI * binHz / 200.0) / std::log2 (20.0)));
            const float cur = outTone.load (std::memory_order_relaxed);
            outTone.store (cur + (target - cur) * (0.03f + 0.14f * crest), std::memory_order_relaxed);
        }
    }
}
} // namespace

void AetherAudioProcessor::analyse()
{
    const int writeIdx = 1 - specFront.load (std::memory_order_relaxed);
    auto& dest = (writeIdx == 0 ? specA : specB);
    analyseRoll (roll, rollPos, fft, fftData, sampleRateHz, paramVal ("sens"),
                 peakBass, peakMid, peakHigh, prevSpec,
                 bass, mid, high, subPulse, flux, fluxLow, fluxMid, fluxHigh,
                 toneMain, dest.data());
    specFront.store (writeIdx, std::memory_order_relaxed);
    lastBassRaw = bass.load (std::memory_order_relaxed); // state parity only
}

void AetherAudioProcessor::analyseSidechain()
{
    analyseRoll (scRoll, scRollPos, fft, scFftData, sampleRateHz, paramVal ("sens"),
                 scPeakBass, scPeakMid, scPeakHigh, scPrevSpec,
                 scBass, scMid, scHigh, scSubPulse, scFlux, scFluxLow, scFluxMid, scFluxHigh,
                 toneSc, nullptr);
}

float AetherAudioProcessor::getModFeature (int sourceIndex) const noexcept
{
    auto envFeat = [] (float env) noexcept { return juce::jlimit (0.0f, 1.3f, std::sqrt (std::max (0.0f, env)) * 1.6f); };
    switch (sourceIndex)
    {
        case 0: return bass.load (std::memory_order_relaxed);
        case 1: return mid.load (std::memory_order_relaxed);
        case 2: return high.load (std::memory_order_relaxed);
        case 3: return subPulse.load (std::memory_order_relaxed);
        case 4: return flux.load (std::memory_order_relaxed);
        case 5: return fluxLow.load (std::memory_order_relaxed);
        case 6: return fluxMid.load (std::memory_order_relaxed);
        case 7: return fluxHigh.load (std::memory_order_relaxed);
        case 8: return envFeat (envML.load (std::memory_order_relaxed));
        case 9: return envFeat (envMR.load (std::memory_order_relaxed));
        case 10: return scBass.load (std::memory_order_relaxed);
        case 11: return scMid.load (std::memory_order_relaxed);
        case 12: return scHigh.load (std::memory_order_relaxed);
        case 13: return scSubPulse.load (std::memory_order_relaxed);
        case 14: return scFlux.load (std::memory_order_relaxed);
        case 15: return scFluxLow.load (std::memory_order_relaxed);
        case 16: return scFluxMid.load (std::memory_order_relaxed);
        case 17: return scFluxHigh.load (std::memory_order_relaxed);
        case 18: return envFeat (envSL.load (std::memory_order_relaxed));
        case 19: return envFeat (envSR.load (std::memory_order_relaxed));
        case 20: return juce::jlimit (0.0f, 1.3f, std::abs (envFeat (envML.load (std::memory_order_relaxed))
                                                          - envFeat (envMR.load (std::memory_order_relaxed))));
        case 21: return juce::jlimit (0.0f, 1.3f, std::abs (envFeat (envSL.load (std::memory_order_relaxed))
                                                          - envFeat (envSR.load (std::memory_order_relaxed))));
        case 22: return toneMain.load (std::memory_order_relaxed);
        case 23: return toneSc.load (std::memory_order_relaxed);
        default: return 0.0f;
    }
}

juce::AudioProcessorEditor* AetherAudioProcessor::createEditor()
{
    return new AetherAudioProcessorEditor (*this);
}

void AetherAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AetherAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

// The one and only entry point JUCE needs.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AetherAudioProcessor();
}
