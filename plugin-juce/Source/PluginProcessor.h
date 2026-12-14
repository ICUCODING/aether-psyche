#pragma once
#include <JuceHeader.h>

// Aether Psyche — visualiser-only effect for Ableton Live 12 (VST3/AU).
// Audio passes through BIT-IDENTICAL (this processor never writes to the buffer);
// it only *listens*:
//   main input  (stereo, bus 0)  -> mono mix -> 2048-pt FFT -> bass/mid/high +
//                                   sub pulse + per-band spectral flux
//   sidechain   (stereo, bus 1)  -> same analysis on a second track's signal
//   per-channel envelopes        -> Main L/R and Sidechain L/R amplitude+flux
//                                   followers, routable to parameters (see
//                                   getModFeature) — different audio channels
//                                   can drive different visual parameters.
// Every visual/audio/modulation parameter is an APVTS parameter, so in Live
// they all appear as automatable device knobs: envelope automation, MIDI
// mapping, and Live 12's built-in modulators (LFO / Random / Shaped /
// Velocity / Expression Control) can target any of them. Two internal
// modulation slots ("Mod A/B": audio feature -> parameter) and two internal
// LFO slots ("LFO A/B": free-running or tempo-synced -> parameter) are also
// plain automatable parameters, applied in the editor on top of the base
// (automated) value.
// Threading: heavy work (FFT) happens on the audio thread at most every 512
// samples; the editor thread only reads atomics (lock-free). Host transport
// (PPQ/bpm/playing) is read on the audio thread in processBlock and cached
// into atomics — JUCE requires getPlayHead()->getPosition() on the audio thread.

// Modulation destination ids, in choice order (index 0 = None). The editor's
// destination->parameter-id mapping MUST match this order. Keep in sync.
inline const char* const kModDestinationLabels[] = {
    "None", "Faces", "Zoom", "Warp", "Tunnel", "Spiral", "Swirl", "Bend",
    "Tiles", "Polar", "Shear", "Drift", "Breathe", "Morph", "Ripple", "Lens",
    "Shake", "Glitch", "Flow", "Hue", "Sat", "Contrast", "Glow", "Neon",
    "Posterize", "Mosaic", "Grain", "Vignette", "Rot", "Spin",
    // appended in V6.1 (indices stable for saved state): every remaining
    // editor-side parameter, so modulation can reach them too.
    "Speed", "React", "React sub", "React mid", "React high", "Flux sens",
    "Sidechain drive", "HueSpeed", "Scan", "Invert", "Solarize"
};
inline constexpr int kNumModDestinations = 41;

// Modulation source ids, in choice order. getModFeature() implements them.
inline const char* const kModSourceLabels[] = {
    "Main Bass", "Main Mid", "Main High", "Main Sub pulse", "Main Flux",
    "Main Flux low", "Main Flux mid", "Main Flux high",
    "Main L env", "Main R env",
    "Sidechain Bass", "Sidechain Mid", "Sidechain High", "Sidechain Sub pulse",
    "Sidechain Flux", "Sidechain Flux low", "Sidechain Flux mid",
    "Sidechain Flux high", "Sidechain L env", "Sidechain R env",
    "Main L-R diff", "Sidechain L-R diff",
    "Main Tone (key)", "Sidechain Tone (key)"
};
inline constexpr int kNumModSources = 24;

inline const char* const kLfoWaveLabels[] = { "Sine", "Triangle", "Square", "Saw", "Smooth random" };
inline constexpr int kNumLfoWaves = 5;

// 0 = Free (Hz rate), then tempo-synced divisions (quarters per cycle in the editor).
inline const char* const kLfoSyncLabels[] = { "Free", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" };
inline constexpr int kNumLfoSyncs = 7;

class AetherAudioProcessor final : public juce::AudioProcessor
{
public:
    AetherAudioProcessor();
    ~AetherAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Aether Psychedelic Visualiser"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Main bus must be mono/stereo in==out. The sidechain bus (input bus 1)
    // may be disabled/mono/stereo — processBlock guards every access, so any
    // sidechain layout the host negotiates is safe.
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
        return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }

    juce::AudioProcessorValueTreeState apvts { *this, nullptr, "Parameters", createParameterLayout() };

    // Lock-free reads for the editor (plain atomic loads, safe from any thread).
    float getBass()  const noexcept { return bass.load (std::memory_order_relaxed); }
    float getMid()   const noexcept { return mid.load  (std::memory_order_relaxed); }
    float getHigh()  const noexcept { return high.load (std::memory_order_relaxed); }
    float getFlux()  const noexcept { return flux.load (std::memory_order_relaxed); }
    float getSubPulse()  const noexcept { return subPulse.load (std::memory_order_relaxed); }
    float getFluxLow()   const noexcept { return fluxLow.load  (std::memory_order_relaxed); }
    float getFluxMid()   const noexcept { return fluxMid.load  (std::memory_order_relaxed); }
    float getFluxHigh()  const noexcept { return fluxHigh.load (std::memory_order_relaxed); }

    float getScBass()  const noexcept { return scBass.load (std::memory_order_relaxed); }
    float getScMid()   const noexcept { return scMid.load  (std::memory_order_relaxed); }
    float getScHigh()  const noexcept { return scHigh.load (std::memory_order_relaxed); }
    float getScFlux()  const noexcept { return scFlux.load (std::memory_order_relaxed); }
    float getScSubPulse() const noexcept { return scSubPulse.load (std::memory_order_relaxed); }
    float getScFluxLow()  const noexcept { return scFluxLow.load  (std::memory_order_relaxed); }
    float getScFluxMid()  const noexcept { return scFluxMid.load  (std::memory_order_relaxed); }
    float getScFluxHigh() const noexcept { return scFluxHigh.load (std::memory_order_relaxed); }

    // Dominant tonal peak position 0..1 (200 Hz-4 kHz log scale, confidence-smoothed):
    // a "key" tracker — route Main/Tone -> Hue and colour follows the music's pitch.
    float getToneMain() const noexcept { return toneMain.load (std::memory_order_relaxed); }
    float getToneSc() const noexcept { return toneSc.load (std::memory_order_relaxed); }

    bool hasSidechain() const noexcept { return sidechainPresent.load (std::memory_order_relaxed) != 0; }
    double getHostPpq() const noexcept { return hostPpq.load (std::memory_order_relaxed); }
    double getHostBpm() const noexcept { return hostBpm.load (std::memory_order_relaxed); }
    bool isHostPlaying() const noexcept { return hostPlaying.load (std::memory_order_relaxed) != 0; }

    // Normalised modulation features for the Mod A/B slots (choice order =
    // kModSourceLabels). Values land roughly in 0..1.3 (bands/flux) or 0..1
    // (envelopes, scaled). Defined in PluginProcessor.cpp.
    float getModFeature (int sourceIndex) const noexcept;

    // Copies the latest main spectrum (linear bins) into out[0..n). n is clamped to 1024.
    void getSpectrum (float* out, int n) const
    {
        auto& src = (specFront.load (std::memory_order_relaxed) == 0 ? specA : specB);
        const int count = juce::jmin (n, specBins);
        for (int i = 0; i < count; ++i) out[i] = src[(size_t) i];
        for (int i = count; i < n; ++i) out[i] = 0.0f;
    }

private:
    static juce::StringArray labelsToArray (const char* const* labels, int count)
    {
        juce::StringArray arr;
        for (int i = 0; i < count; ++i) arr.add (labels[i]);
        return arr;
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        using FloatParam = juce::AudioParameterFloat;
        using IntParam   = juce::AudioParameterInt;
        using ChoiceParam = juce::AudioParameterChoice;
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        auto F = [&layout] (const char* id, const char* name, float lo, float hi, float def)
        {
            layout.add (std::make_unique<FloatParam> (juce::ParameterID { id, 1 }, name,
                                                      juce::NormalisableRange<float> (lo, hi), def));
        };

        // ---- Visual parameters (every one automatable / modulatable in Live) ----
        layout.add (std::make_unique<IntParam>   (juce::ParameterID { "faces",   1 }, "Faces", 1, 32, 8));
        layout.add (std::make_unique<IntParam>   (juce::ParameterID { "mode",    1 }, "Generator: 0 Plasma, 1 Tunnel, 2 Mandala, 3 Cellular, 4 Flowfield, 5 Truchet", 0, 5, 0));
        F ("rot",     "Rotation",        -1.0f, 1.0f, 0.08f);
        F ("spin",    "Face spin",       -2.0f, 2.0f, 0.0f);
        F ("bend",    "Face bend",        0.0f, 2.0f, 0.0f);
        F ("swirl",   "Swirl",            0.0f, 3.0f, 0.4f);
        F ("spiral",  "Spiral twist",     0.0f, 3.0f, 1.2f);
        F ("tiles",   "Tiling / repeat",  1.0f, 6.0f, 1.0f);
        F ("polar",   "Polar warp",       0.0f, 1.0f, 0.0f);
        F ("zoom",    "Base zoom",        0.25f, 3.0f, 1.0f);
        F ("shear",   "Shear / skew",    -1.0f, 1.0f, 0.0f);
        F ("drift",   "Slow drift pan",   0.0f, 1.0f, 0.0f);
        F ("tunnel",  "Tunnel depth",     0.0f, 2.0f, 0.6f);
        F ("breathe", "Breathe (bass pump)", 0.0f, 2.0f, 0.3f);
        F ("morph",   "Liquid morph",     0.0f, 2.0f, 0.8f);
        F ("ripple",  "Ripple",           0.0f, 2.0f, 0.4f);
        F ("warp",    "Domain warp",      0.0f, 2.0f, 0.8f);
        F ("lens",    "Lens barrel/pincushion", -1.0f, 1.0f, 0.0f);
        F ("shake",   "Flux shake",       0.0f, 2.0f, 0.0f);
        F ("glitch",  "Glitch slices",    0.0f, 2.0f, 0.0f);
        F ("flow",    "Flow-field melt",  0.0f, 2.0f, 0.0f);
        F ("hue",     "Hue shift",        0.0f, 1.0f, 0.0f);
        F ("hueSpeed","Hue cycle",       -1.0f, 1.0f, 0.05f);
        F ("sat",     "Saturation",       0.0f, 2.0f, 1.05f);
        F ("contrast","Contrast",         0.5f, 2.0f, 1.02f);
        F ("glow",    "Glow pulse",       0.0f, 2.0f, 0.35f);
        F ("neon",    "Neon edges",       0.0f, 2.0f, 0.3f);
        F ("posterize","Posterize",       0.0f, 1.0f, 0.0f);
        F ("invert",  "Invert",           0.0f, 1.0f, 0.0f);
        F ("solarize","Solarize",         0.0f, 1.0f, 0.0f);
        F ("mosaic",  "Mosaic / pixelate",0.0f, 1.0f, 0.0f);
        F ("scan",    "Scanlines / CRT",  0.0f, 1.0f, 0.0f);
        F ("grain",   "Film grain",       0.0f, 1.0f, 0.08f);
        F ("vignette","Vignette",         0.0f, 1.0f, 0.3f);
        // NOTE: no "feedback" parameter here (older builds had a dead one):
        // the JUCE editor shader is stateless/single-pass, so trail feedback
        // exists only in the HTML app.

        // ---- Audio reactivity / routing ----
        F ("speed",   "Speed",            0.05f, 3.0f, 1.0f);
        F ("react",   "Audio reactivity", 0.0f, 2.0f, 1.0f);
        F ("sens",    "Audio sensitivity",0.2f, 3.0f, 1.0f);
        F ("reactSub","React sub-bass",   0.0f, 2.0f, 1.0f);
        F ("reactMid","React mids",       0.0f, 2.0f, 1.0f);
        F ("reactHigh","React highs",     0.0f, 2.0f, 1.0f);
        F ("fluxAmt", "Spectral-flux sensitivity", 0.0f, 2.0f, 1.0f);
        F ("scAmt",   "Sidechain drive (into core uniforms)", 0.0f, 2.0f, 0.0f);

        // ---- Audio modulation slots: feature (any channel/bus) -> parameter ----
        layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { "modA_dest", 1 }, "Mod A destination",
                                                   labelsToArray (kModDestinationLabels, kNumModDestinations), 0));
        layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { "modA_src", 1 }, "Mod A source",
                                                   labelsToArray (kModSourceLabels, kNumModSources), 0));
        F ("modA_amt", "Mod A amount", -2.0f, 2.0f, 0.0f);
        layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { "modB_dest", 1 }, "Mod B destination",
                                                   labelsToArray (kModDestinationLabels, kNumModDestinations), 0));
        layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { "modB_src", 1 }, "Mod B source",
                                                   labelsToArray (kModSourceLabels, kNumModSources), 8));
        F ("modB_amt", "Mod B amount", -2.0f, 2.0f, 0.0f);

        // ---- Internal LFO slots (free-running Hz, or tempo-synced to the host) ----
        auto addLfo = [&layout, &F] (const char* tag, const char* label)
        {
            juce::String t (tag);
            layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { t + "_dest", 1 }, label + juce::String (" destination"),
                                                       labelsToArray (kModDestinationLabels, kNumModDestinations), 0));
            F ((t + "_rate").toRawUTF8(), (label + juce::String (" rate (Hz, free mode)")).toRawUTF8(), 0.01f, 20.0f, 0.5f);
            F ((t + "_depth").toRawUTF8(), (label + juce::String (" depth")).toRawUTF8(), -2.0f, 2.0f, 0.0f);
            layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { t + "_wave", 1 }, label + juce::String (" waveform"),
                                                       labelsToArray (kLfoWaveLabels, kNumLfoWaves), 0));
            layout.add (std::make_unique<ChoiceParam> (juce::ParameterID { t + "_sync", 1 }, label + juce::String (" sync"),
                                                       labelsToArray (kLfoSyncLabels, kNumLfoSyncs), 0));
        };
        addLfo ("lfoA", "LFO A");
        addLfo ("lfoB", "LFO B");

        // ---- Category on/off switches (themselves automatable parameters).
        // Off = the whole category's parameters sit at identity values and
        // the editor dims their controls. Categories: Visual / Colour /
        // Audio / Modulation.
        layout.add (std::make_unique<IntParam> (juce::ParameterID { "catVisual",    1 }, "Category Visual on/off",    0, 1, 1));
        layout.add (std::make_unique<IntParam> (juce::ParameterID { "catColour",    1 }, "Category Colour on/off",    0, 1, 1));
        layout.add (std::make_unique<IntParam> (juce::ParameterID { "catAudio",     1 }, "Category Audio on/off",     0, 1, 1));
        layout.add (std::make_unique<IntParam> (juce::ParameterID { "catMod",       1 }, "Category Modulation on/off", 0, 1, 1));
        return layout;
    }

    void analyse();          // main input FFT (audio thread only)
    void analyseSidechain(); // sidechain FFT (audio thread only)
    float paramVal (const char* id) const noexcept
    {
        if (auto* p = apvts.getRawParameterValue (id))
            return p->load (std::memory_order_relaxed);
        return 0.0f;
    }

    static constexpr int fftOrder = 11;                 // 2048-point FFT
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int specBins = fftSize / 2;

    juce::dsp::FFT fft { fftOrder };
    std::array<float, (size_t) (2 * fftSize)> fftData {};
    std::vector<float> roll;                            // main mono mix, chronological circular buffer
    int rollPos = 0;
    int samplesSinceFft = 0;
    double sampleRateHz = 44100.0;
    std::array<float, 32> prevSpec {}; // previous 32-bin log spectrum (audio thread only, for flux)

    std::array<float, (size_t) (2 * fftSize)> scFftData {};
    std::vector<float> scRoll;                          // sidechain mono mix
    int scRollPos = 0;
    int samplesSinceScFft = 0;
    std::array<float, 32> scPrevSpec {};

    // Peak-normalised band tracking (audio thread only) — makes the visual
    // insensitive to the FFT's absolute scaling and to source level.
    float peakBass = 1.0e-6f, peakMid = 1.0e-6f, peakHigh = 1.0e-6f, lastBassRaw = 0.0f;
    float scPeakBass = 1.0e-6f, scPeakMid = 1.0e-6f, scPeakHigh = 1.0e-6f;

    std::array<float, (size_t) specBins> specA {}, specB {};
    std::atomic<int> specFront { 0 };

    std::atomic<float> bass { 0.0f }, mid { 0.0f }, high { 0.0f }, flux { 0.0f };
    std::atomic<float> subPulse { 0.0f }, fluxLow { 0.0f }, fluxMid { 0.0f }, fluxHigh { 0.0f };
    std::atomic<float> scBass { 0.0f }, scMid { 0.0f }, scHigh { 0.0f }, scFlux { 0.0f };
    std::atomic<float> scSubPulse { 0.0f }, scFluxLow { 0.0f }, scFluxMid { 0.0f }, scFluxHigh { 0.0f };
    std::atomic<float> toneMain { 0.5f }, toneSc { 0.5f };

    // Per-channel envelope followers (audio-thread state, mirrored to atomics):
    // env = smoothed |x|, envFlux = smoothed positive derivative of |x|.
    float envMlF = 0.0f, envMrF = 0.0f, envSlF = 0.0f, envSrF = 0.0f;
    float envFluxMlF = 0.0f, envFluxMrF = 0.0f, envFluxSlF = 0.0f, envFluxSrF = 0.0f;
    float prevAbsMl = 0.0f, prevAbsMr = 0.0f, prevAbsSl = 0.0f, prevAbsSr = 0.0f;
    std::atomic<float> envML { 0.0f }, envMR { 0.0f }, envSL { 0.0f }, envSR { 0.0f };

    std::atomic<int> sidechainPresent { 0 };
    std::atomic<double> hostPpq { 0.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> hostPlaying { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AetherAudioProcessor)
};
