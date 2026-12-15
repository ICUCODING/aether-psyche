#include "PluginEditor.h"
#include "PsycheShader.h"

using namespace juce::gl; // GL constants + function pointers (JUCE 8 puts them in juce::gl)

// Destination index (kModDestinationLabels order, PluginProcessor.h) ->
// APVTS parameter id. Index 0 = None. KEEP IN SYNC with the label list.
// (Sens is deliberately NOT a destination: it acts inside the audio-thread
// analysis, so editor-side modulation could not reach it coherently — it is
// still fully automatable as a normal parameter.)
static const char* const kDestParamIds[] = {
    "", "faces", "zoom", "warp", "tunnel", "spiral", "swirl", "bend",
    "tiles", "polar", "shear", "drift", "breathe", "morph", "ripple", "lens",
    "shake", "glitch", "flow", "hue", "sat", "contrast", "glow", "neon",
    "posterize", "mosaic", "grain", "vignette", "rot", "spin",
    "speed", "react", "reactSub", "reactMid", "reactHigh", "fluxAmt",
    "scAmt", "hueSpeed", "scan", "invert", "solarize"
};

const char* AetherAudioProcessorEditor::categoryId (int i)
{
    static const char* ids[kNumCategories] = { "catVisual", "catColour", "catAudio", "catMod" };
    return (i >= 0 && i < kNumCategories) ? ids[i] : "";
}
const char* AetherAudioProcessorEditor::categoryName (int i)
{
    static const char* names[kNumCategories] = { "Visual", "Colour", "Audio", "Modulation" };
    return (i >= 0 && i < kNumCategories) ? names[i] : "";
}

int AetherAudioProcessorEditor::categoryOf (const juce::String& id) const
{
    static const char* const visual[] = {
        "faces", "rot", "spin", "spiral", "swirl", "bend", "tiles", "polar", "zoom", "shear",
        "drift", "tunnel", "breathe", "morph", "ripple", "warp", "lens", "shake", "glitch", "flow"
    };
    static const char* const colour[] = {
        "hue", "hueSpeed", "sat", "contrast", "glow", "neon", "posterize", "invert",
        "solarize", "mosaic", "scan", "grain", "vignette"
    };
    static const char* const audio[] = {
        "react", "sens", "reactSub", "reactMid", "reactHigh", "fluxAmt", "scAmt"
    };
    static const char* const modulation[] = {
        "modA_dest", "modA_src", "modA_amt", "modB_dest", "modB_src", "modB_amt",
        "lfoA_dest", "lfoA_wave", "lfoA_sync", "lfoA_rate", "lfoA_depth",
        "lfoB_dest", "lfoB_wave", "lfoB_sync", "lfoB_rate", "lfoB_depth"
    };
    const char* const* lists[kNumCategories] = { visual, colour, audio, modulation };
    const int counts[kNumCategories] = { 20, 13, 7, 16 };
    for (int c = 0; c < kNumCategories; ++c)
        for (int i = 0; i < counts[c]; ++i)
            if (id == lists[c][i])
                return c;
    return -1;
}

float AetherAudioProcessorEditor::neutralFor (const juce::String& id) const
{
    // Identity values used while a parameter's category is switched off:
    // "no effect" for that group (flat kaleidoscope-free frame, ungraded
    // colour, no audio response). Speed/category toggles never land here.
    if (id == "faces") return 1.0f;
    if (id == "tiles" || id == "zoom") return 1.0f;
    if (id == "sat" || id == "contrast") return 1.0f;
    if (id == "reactSub" || id == "reactMid" || id == "reactHigh" || id == "fluxAmt" || id == "sens") return 1.0f;
    return 0.0f;
}

AetherAudioProcessorEditor::AetherAudioProcessorEditor (AetherAudioProcessor& p)
    : juce::AudioProcessorEditor (p), audioProcessor (p)
{
    openGLContext.setRenderer (this); // must be before attachTo()
    openGLContext.setContinuousRepainting (true); // JUCE 8: off by default — without it nothing swaps to screen after frame 1
    openGLContext.attachTo (*this);

    if (auto* peer = getPeer())
        peer->setCurrentRenderingEngine (0); // disable Direct2D if a peer already exists
    startTimerHz (4); // ...and keep retrying from the timer until it sticks

    setOpaque (true);
    setSize (980, 640);
    // (JUCE 8 OpenGLAppComponent repaints continuously by design — no setter.)

    topBar.addAndMakeVisible (titleLabel);
    titleLabel.setText ("AETHER PSYCHE  ·  drag visuals = hue  ·  double-click = clean view  ·  every knob automates in Live  ·  audio passes through untouched",
                        juce::dontSendNotification);
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.88f));
    titleLabel.setFont (juce::Font (juce::FontOptions (13.0f)));

    topBar.addAndMakeVisible (modeLabel);
    modeLabel.setText ("Generator", juce::dontSendNotification);
    modeLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.85f));
    modeLabel.setFont (juce::Font (juce::FontOptions (12.0f)));

    topBar.addAndMakeVisible (modeBox);
    modeBox.addItemList ({ "Plasma (domain-warp FBM)", "Tunnel (polar infinity)",
                           "Mandala (spiral polar)", "Cellular (Voronoi)",
                           "Flowfield (curl streams)", "Truchet (flipping tiles)" }, 1);
    modeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colours::white.withAlpha (0.85f));
    modeBox.setColour (juce::ComboBox::textColourId, juce::Colours::black);
    modeBox.setColour (juce::ComboBox::outlineColourId, juce::Colours::black.withAlpha (0.35f));
    modeBox.setSelectedId ((int) param ("mode") + 1, juce::dontSendNotification);
    modeBox.onChange = [this]
    {
        if (auto* prm = audioProcessor.apvts.getParameter ("mode"))
            prm->setValueNotifyingHost ((float) (modeBox.getSelectedId() - 1) / 5.0f);
    };
    addAndMakeVisible (topBar);

    paramViewport.setScrollBarsShown (true, true);
    paramViewport.setViewedComponent (&paramPanel, false);
    addAndMakeVisible (paramViewport);

    auto addParam = [this] (const char* id, const char* name, double min, double max, const char* category)
    {
        auto ps = std::make_unique<ParamSlider>();
        ps->id = id;
        ps->label = name;
        ps->category = category;
        ps->slider.setSliderStyle (juce::Slider::LinearHorizontal);
        ps->slider.setRange (min, max, 0.0);
        ps->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        ps->slider.setColour (juce::Slider::trackColourId, juce::Colours::black.withAlpha (0.32f));
        ps->slider.setColour (juce::Slider::thumbColourId, juce::Colours::black);
        ps->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            audioProcessor.apvts, id, ps->slider);
        ps->labelComp.setText (name, juce::dontSendNotification);
        ps->labelComp.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.88f));
        ps->labelComp.setFont (juce::Font (juce::FontOptions (11.0f)));
        paramPanel.addAndMakeVisible (ps->labelComp);
        paramPanel.addAndMakeVisible (ps->slider);
        paramSliders.push_back (std::move (ps));
    };

    auto addCombo = [this] (const char* id, const char* name, const char* const* items, int numItems, const char* category)
    {
        auto pc = std::make_unique<ParamCombo>();
        pc->id = id;
        pc->label = name;
        pc->category = category;
        juce::StringArray arr;
        for (int i = 0; i < numItems; ++i) arr.add (items[i]);
        pc->combo.addItemList (arr, 1); // items must exist before the attachment syncs selection
        pc->combo.setColour (juce::ComboBox::backgroundColourId, juce::Colours::white.withAlpha (0.82f));
        pc->combo.setColour (juce::ComboBox::textColourId, juce::Colours::black);
        pc->combo.setColour (juce::ComboBox::outlineColourId, juce::Colours::black.withAlpha (0.35f));
        pc->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            audioProcessor.apvts, id, pc->combo);
        pc->labelComp.setText (name, juce::dontSendNotification);
        pc->labelComp.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.88f));
        pc->labelComp.setFont (juce::Font (juce::FontOptions (11.0f)));
        paramPanel.addAndMakeVisible (pc->labelComp);
        paramPanel.addAndMakeVisible (pc->combo);
        paramCombos.push_back (std::move (pc));
    };

    // --- always-on ---
    addParam ("speed",    "Speed (always on)", 0.05, 3.0, "");

    // --- Visual category ---
    addParam ("faces",    "Faces",         1.0, 32.0, "Visual");
    addParam ("rot",      "Rotation",     -1.0,  1.0, "Visual");
    addParam ("spin",     "Face spin",    -2.0,  2.0, "Visual");
    addParam ("spiral",   "Spiral twist",  0.0,  3.0, "Visual");
    addParam ("swirl",    "Swirl",         0.0,  3.0, "Visual");
    addParam ("bend",     "Face bend",     0.0,  2.0, "Visual");
    addParam ("tiles",    "Tiling",        1.0,  6.0, "Visual");
    addParam ("polar",    "Polar warp",    0.0,  1.0, "Visual");
    addParam ("zoom",     "Base zoom",     0.25, 3.0, "Visual");
    addParam ("shear",    "Shear",        -1.0,  1.0, "Visual");
    addParam ("drift",    "Drift pan",     0.0,  1.0, "Visual");
    addParam ("tunnel",   "Tunnel depth",  0.0,  2.0, "Visual");
    addParam ("breathe",  "Breathe",       0.0,  2.0, "Visual");
    addParam ("morph",    "Liquid morph",  0.0,  2.0, "Visual");
    addParam ("ripple",   "Ripple",        0.0,  2.0, "Visual");
    addParam ("warp",     "Domain warp",   0.0,  2.0, "Visual");
    addParam ("lens",     "Lens",         -1.0,  1.0, "Visual");
    addParam ("shake",    "Flux shake",    0.0,  2.0, "Visual");
    addParam ("glitch",   "Glitch slices", 0.0,  2.0, "Visual");
    addParam ("flow",     "Flow melt",     0.0,  2.0, "Visual");

    // --- Colour category ---
    addParam ("hue",      "Hue shift",     0.0,  1.0, "Colour");
    addParam ("hueSpeed", "Hue cycle",    -1.0,  1.0, "Colour");
    addParam ("sat",      "Saturation",    0.0,  2.0, "Colour");
    addParam ("contrast", "Contrast",      0.5,  2.0, "Colour");
    addParam ("glow",     "Glow pulse",    0.0,  2.0, "Colour");
    addParam ("neon",     "Neon edges",    0.0,  2.0, "Colour");
    addParam ("posterize","Posterize",     0.0,  1.0, "Colour");
    addParam ("invert",   "Invert",        0.0,  1.0, "Colour");
    addParam ("solarize", "Solarize",      0.0,  1.0, "Colour");
    addParam ("mosaic",   "Mosaic",        0.0,  1.0, "Colour");
    addParam ("scan",     "Scanlines",     0.0,  1.0, "Colour");
    addParam ("grain",    "Film grain",    0.0,  1.0, "Colour");
    addParam ("vignette", "Vignette",      0.0,  1.0, "Colour");

    // --- Audio category ---
    addParam ("react",    "Audio react",   0.0,  2.0, "Audio");
    addParam ("sens",     "Audio sens",    0.2,  3.0, "Audio");
    addParam ("reactSub", "React sub",     0.0,  2.0, "Audio");
    addParam ("reactMid", "React mids",    0.0,  2.0, "Audio");
    addParam ("reactHigh","React highs",   0.0,  2.0, "Audio");
    addParam ("fluxAmt",  "Flux sens",     0.0,  2.0, "Audio");
    addParam ("scAmt",    "Sidechain drive", 0.0, 2.0, "Audio");

    // --- Modulation category: audio slots (any channel/bus feature -> any parameter) ---
    addCombo ("modA_dest", "Mod A ->",  kModDestinationLabels, kNumModDestinations, "Modulation");
    addCombo ("modA_src",  "Mod A from", kModSourceLabels, kNumModSources, "Modulation");
    addParam ("modA_amt",  "Mod A amount", -2.0, 2.0, "Modulation");
    addCombo ("modB_dest", "Mod B ->",  kModDestinationLabels, kNumModDestinations, "Modulation");
    addCombo ("modB_src",  "Mod B from", kModSourceLabels, kNumModSources, "Modulation");
    addParam ("modB_amt",  "Mod B amount", -2.0, 2.0, "Modulation");

    // --- Modulation category: internal LFO slots ---
    addCombo ("lfoA_dest", "LFO A ->",    kModDestinationLabels, kNumModDestinations, "Modulation");
    addCombo ("lfoA_wave", "LFO A wave",  kLfoWaveLabels, kNumLfoWaves, "Modulation");
    addCombo ("lfoA_sync", "LFO A sync",  kLfoSyncLabels, kNumLfoSyncs, "Modulation");
    addParam ("lfoA_rate", "LFO A rate Hz", 0.01, 20.0, "Modulation");
    addParam ("lfoA_depth","LFO A depth", -2.0, 2.0, "Modulation");
    addCombo ("lfoB_dest", "LFO B ->",    kModDestinationLabels, kNumModDestinations, "Modulation");
    addCombo ("lfoB_wave", "LFO B wave",  kLfoWaveLabels, kNumLfoWaves, "Modulation");
    addCombo ("lfoB_sync", "LFO B sync",  kLfoSyncLabels, kNumLfoSyncs, "Modulation");
    addParam ("lfoB_rate", "LFO B rate Hz", 0.01, 20.0, "Modulation");
    addParam ("lfoB_depth","LFO B depth", -2.0, 2.0, "Modulation");

    // --- Category on/off toggles (automatable parameters themselves) ---
    for (int c = 0; c < kNumCategories; ++c)
    {
        auto ct = std::make_unique<CatToggle>();
        ct->category = c;
        ct->button.setButtonText (juce::String (categoryName (c)) + " — ON");
        ct->button.setColour (juce::ToggleButton::textColourId, juce::Colours::black);
        ct->button.setColour (juce::ToggleButton::tickColourId, juce::Colours::black);
        ct->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            audioProcessor.apvts, categoryId (c), ct->button);
        paramPanel.addAndMakeVisible (ct->button);
        catToggles.push_back (std::move (ct));
    }

    // The first resized() ran from setSize() above, before any controls
    // existed; the host may never re-set this exact size, so lay out now.
    resized();
}

AetherAudioProcessorEditor::~AetherAudioProcessorEditor()
{
    openGLContext.detach(); // stop the GL thread before members are destroyed
}

void AetherAudioProcessorEditor::parentHierarchyChanged()
{
    juce::AudioProcessorEditor::parentHierarchyChanged();
    disableDirect2D();
}

void AetherAudioProcessorEditor::visibilityChanged()
{
    juce::AudioProcessorEditor::visibilityChanged();
    disableDirect2D();
}

void AetherAudioProcessorEditor::timerCallback()
{
    disableDirect2D();
    if (auto* peer = getPeer())
        if (peer->getCurrentRenderingEngine() == 0)
            stopTimer();
}

void AetherAudioProcessorEditor::newOpenGLContextCreated()
{
    shader = std::make_unique<juce::OpenGLShaderProgram> (openGLContext);
    shader->addVertexShader (psyche::vertexShader);
    shader->addFragmentShader (psyche::fragmentShader);
    if (! shader->link())
    {
        DBG ("Aether shader link failed: " << shader->getLastError());
        shader.reset();
        return;
    }

    // One big triangle covering the screen (no index buffer, no matrices).
    static const GLfloat verts[] = { -1.0f, -1.0f,  3.0f, -1.0f,  -1.0f, 3.0f };
    if (vbo != 0)
        juce::gl::glDeleteBuffers (1, &vbo);
    juce::gl::glGenBuffers (1, &vbo);
    juce::gl::glBindBuffer (GL_ARRAY_BUFFER, vbo);
    juce::gl::glBufferData (GL_ARRAY_BUFFER, sizeof (verts), verts, GL_STATIC_DRAW);
    juce::gl::glBindBuffer (GL_ARRAY_BUFFER, 0);
}

void AetherAudioProcessorEditor::openGLContextClosing()
{
    if (vbo != 0)
    {
        juce::gl::glDeleteBuffers (1, &vbo);
        vbo = 0;
    }
    shader.reset();
}

void AetherAudioProcessorEditor::updateLfos (double dtSecs)
{
    static const double quartersPerCycle[7] = { 0.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 }; // index: sync choice
    const char* tags[2] = { "lfoA", "lfoB" };
    for (int s = 0; s < 2; ++s)
    {
        const int sync = (int) param ((std::string (tags[s]) + "_sync").c_str());
        if (sync <= 0 || quartersPerCycle[sync] <= 0.0 || ! audioProcessor.isHostPlaying())
        {
            // Free-running fallback (also used whenever the transport is stopped).
            lfoPhase[s] += dtSecs * (double) param ((std::string (tags[s]) + "_rate").c_str());
        }
        // Synced phase itself is derived from the cached host PPQ in lfoOutput().
    }
}

float AetherAudioProcessorEditor::lfoOutput (int slot)
{
    static const double quartersPerCycle[7] = { 0.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
    const std::string tag = slot == 0 ? "lfoA" : "lfoB";
    const int wave = (int) param ((tag + "_wave").c_str());
    const int sync = (int) param ((tag + "_sync").c_str());

    double cycles = lfoPhase[slot];
    if (sync > 0 && sync < 7 && quartersPerCycle[sync] > 0.0 && audioProcessor.isHostPlaying())
        cycles = audioProcessor.getHostPpq() / quartersPerCycle[sync];

    const double frac = cycles - std::floor (cycles);
    switch (wave)
    {
        case 1: return (float) (frac < 0.5 ? -1.0 + 4.0 * frac : 3.0 - 4.0 * frac);      // triangle
        case 2: return frac < 0.5 ? 1.0f : -1.0f;                                        // square
        case 3: return (float) (2.0 * frac - 1.0);                                       // saw
        case 4:                                                                          // smooth random
        {
            auto hashN = [] (double n) noexcept
            {
                const double v = std::sin (n * 127.1) * 43758.5453;
                return v - std::floor (v);
            };
            const double idx = std::floor (cycles);
            const double fr = cycles - idx;
            const double sm = fr * fr * (3.0 - 2.0 * fr);
            return (float) ((hashN (idx) + (hashN (idx + 1.0) - hashN (idx)) * sm) * 2.0 - 1.0);
        }
        default: return (float) std::sin (cycles * juce::MathConstants<double>::twoPi); // sine
    }
}

float AetherAudioProcessorEditor::effParam (const char* id)
{
    const juce::String target (id);
    const int cat = categoryOf (target);
    if (cat >= 0 && ! categoryOn (cat))
        return neutralFor (target); // whole category bypassed: identity value

    float v = param (id);
    auto* prm = audioProcessor.apvts.getParameter (id);
    if (prm == nullptr)
        return v;
    const auto range = prm->getNormalisableRange();
    const float span = range.end - range.start;
    if (span <= 0.0f)
        return v;

    if (categoryOn (3)) // Modulation category gates both slot families
    {
        // Audio modulation slots: (feature - 0.5) * amount * span/2, feature ~0..1.
        const char* modTags[2] = { "modA", "modB" };
        for (int s = 0; s < 2; ++s)
        {
            const std::string tag = modTags[s];
            const int dest = (int) param ((tag + "_dest").c_str());
            if (dest > 0 && dest < kNumModDestinations && target == kDestParamIds[dest])
            {
                const float amt = param ((tag + "_amt").c_str());
                const float feat = audioProcessor.getModFeature ((int) param ((tag + "_src").c_str()));
                v += (feat - 0.5f) * amt * span * 0.5f;
            }
        }
        // LFO slots: bipolar output * depth * span/2.
        const char* lfoTags[2] = { "lfoA", "lfoB" };
        for (int s = 0; s < 2; ++s)
        {
            const std::string tag = lfoTags[s];
            const int dest = (int) param ((tag + "_dest").c_str());
            if (dest > 0 && dest < kNumModDestinations && target == kDestParamIds[dest])
            {
                const float depth = param ((tag + "_depth").c_str());
                v += lfoOutput (s) * depth * span * 0.5f;
            }
        }
    }
    return juce::jlimit (range.start, range.end, v);
}

void AetherAudioProcessorEditor::refreshCategories()
{
    for (int c = 0; c < kNumCategories; ++c)
    {
        const int on = categoryOn (c) ? 1 : 0;
        if (catCache[c] == on)
            continue;
        catCache[c] = on;
        const juce::String cname (categoryName (c));
        for (auto& ps : paramSliders)
            if (ps->category == cname)
            {
                ps->slider.setEnabled (on != 0);
                ps->labelComp.setEnabled (on != 0);
            }
        for (auto& pc : paramCombos)
            if (pc->category == cname)
            {
                pc->combo.setEnabled (on != 0);
                pc->labelComp.setEnabled (on != 0);
            }
        for (auto& ct : catToggles)
            if (ct->category == c)
                ct->button.setButtonText (cname + (on ? " — ON" : " — OFF (all parameters in this group bypassed)"));
    }
}

void AetherAudioProcessorEditor::renderOpenGL()
{
    auto& ctx = openGLContext; // public member on JUCE 8 OpenGLAppComponent
    const float scale = (float) ctx.getRenderingScale();
    juce::gl::glViewport (0, 0,
                               (GLsizei) juce::roundToInt (getWidth()  * scale),
                               (GLsizei) juce::roundToInt (getHeight() * scale));
    juce::OpenGLHelpers::clear (juce::Colours::black);

    if (shader == nullptr || vbo == 0)
        return;

    shader->use();
    juce::OpenGLShaderProgram::Attribute attr (*shader, "position");
    const bool haveAttr = (GLint) attr.attributeID >= 0;
    if (haveAttr)
    {
        juce::gl::glBindBuffer (GL_ARRAY_BUFFER, vbo);
        juce::gl::glEnableVertexAttribArray (attr.attributeID);
        juce::gl::glVertexAttribPointer (attr.attributeID, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    }

    refreshCategories(); // keep dimming/toggle text in sync even when the host automates a category switch

    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    double dt = now - lastRenderSecs;
    lastRenderSecs = now;
    if (dt < 0.0) dt = 0.0;
    if (dt > 0.25) dt = 0.25;
    updateLfos (dt);
    simTimeSecs += dt * (double) effParam ("speed");
    const float t = (float) simTimeSecs;
    const float react = effParam ("react");
    const float scAmt = effParam ("scAmt");

    shader->setUniform ("uTime",     t);
    shader->setUniform ("uRes",      (float) getWidth() * scale, (float) getHeight() * scale);
    shader->setUniform ("uMode",     (int) param ("mode"));
    shader->setUniform ("uFaces",    (int) effParam ("faces"));
    shader->setUniform ("uWarp",     effParam ("warp"));
    shader->setUniform ("uTunnel",   effParam ("tunnel"));
    shader->setUniform ("uSpiral",   effParam ("spiral"));
    shader->setUniform ("uHueSpeed", effParam ("hueSpeed"));
    shader->setUniform ("uGlow",     effParam ("glow"));
    shader->setUniform ("uReact",    react);
    shader->setUniform ("uHue",      hueDrag + effParam ("hue"));
    shader->setUniform ("uZoom",     effParam ("zoom"));
    shader->setUniform ("uShear",    effParam ("shear"));
    shader->setUniform ("uSwirl",    effParam ("swirl"));
    shader->setUniform ("uBend",     effParam ("bend"));
    shader->setUniform ("uDrift",    effParam ("drift"));
    shader->setUniform ("uFlow",     effParam ("flow"));
    shader->setUniform ("uRot",      effParam ("rot"));
    shader->setUniform ("uSpin",     effParam ("spin"));
    shader->setUniform ("uTiles",    effParam ("tiles"));
    shader->setUniform ("uPolar",    effParam ("polar"));
    shader->setUniform ("uBreathe",  effParam ("breathe"));
    shader->setUniform ("uMorph",    effParam ("morph"));
    shader->setUniform ("uRipple",   effParam ("ripple"));
    shader->setUniform ("uLens",     effParam ("lens"));
    shader->setUniform ("uShake",    effParam ("shake"));
    shader->setUniform ("uGlitch",   effParam ("glitch"));
    shader->setUniform ("uSat",      effParam ("sat"));
    shader->setUniform ("uContrast", effParam ("contrast"));
    shader->setUniform ("uPosterize",effParam ("posterize"));
    shader->setUniform ("uInvert",   effParam ("invert"));
    shader->setUniform ("uSolarize", effParam ("solarize"));
    shader->setUniform ("uNeon",     effParam ("neon"));
    shader->setUniform ("uMosaic",   effParam ("mosaic"));
    shader->setUniform ("uScan",     effParam ("scan"));
    shader->setUniform ("uGrain",    effParam ("grain"));
    shader->setUniform ("uVignette", effParam ("vignette"));

    const float rSub = react * effParam ("reactSub"), rMid = react * effParam ("reactMid"), rHigh = react * effParam ("reactHigh");
    const float fAmt = effParam ("fluxAmt");
    shader->setUniform ("uSubPulse", (audioProcessor.getSubPulse()  + audioProcessor.getScSubPulse()  * scAmt) * rSub);
    shader->setUniform ("uFluxLow",  (audioProcessor.getFluxLow()   + audioProcessor.getScFluxLow()   * scAmt) * rSub  * fAmt);
    shader->setUniform ("uFluxMid",  (audioProcessor.getFluxMid()   + audioProcessor.getScFluxMid()   * scAmt) * rMid  * fAmt);
    shader->setUniform ("uFluxHigh", (audioProcessor.getFluxHigh()  + audioProcessor.getScFluxHigh()  * scAmt) * rHigh * fAmt);
    shader->setUniform ("uBass",     (audioProcessor.getBass()      + audioProcessor.getScBass()      * scAmt) * rSub);
    shader->setUniform ("uMid",      (audioProcessor.getMid()       + audioProcessor.getScMid()       * scAmt) * rMid);
    shader->setUniform ("uHigh",     (audioProcessor.getHigh()      + audioProcessor.getScHigh()      * scAmt) * rHigh);
    shader->setUniform ("uFlux",     (audioProcessor.getFlux()      + audioProcessor.getScFlux()      * scAmt) * react * fAmt);

    juce::gl::glDrawArrays (GL_TRIANGLES, 0, 3);
    if (haveAttr)
        juce::gl::glDisableVertexAttribArray (attr.attributeID);
    juce::gl::glBindBuffer (GL_ARRAY_BUFFER, 0);
    shader->release();
}

void AetherAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    topBar.setBounds (bounds.removeFromTop (68));
    titleLabel.setBounds (12, 4, topBar.getWidth() - 24, 20);
    modeLabel.setBounds (12, 26, 240, 16);
    modeBox.setBounds (12, 42, 280, 22);

    const int viewportH = juce::jlimit (140, 320, getHeight() / 3);
    paramViewport.setBounds (bounds.removeFromBottom (viewportH).reduced (8, 4));

    const int panelW = paramViewport.getWidth();
    const int cols = panelW >= 720 ? 3 : 2;
    const int colW = panelW / cols;
    const int rowH = 40;
    paramPanel.setSize (panelW, 8192); // generous height; trimmed after placement below

    int col = 0;
    int y = 6;
    auto placeCell = [&] (juce::Label& label, juce::Component& control)
    {
        if (col >= cols) { col = 0; y += rowH; }
        juce::Rectangle<int> cell (col * colW + 6, y + 2, colW - 12, rowH - 6);
        label.setBounds (cell.removeFromTop (15));
        control.setBounds (cell);
        ++col;
    };
    auto endRow = [&] { if (col > 0) { col = 0; y += rowH; } };

    // Always-on controls first (Speed), then each category under its toggle header.
    for (auto& ps : paramSliders) if (ps->category.isEmpty()) placeCell (ps->labelComp, ps->slider);
    for (auto& pc : paramCombos)  if (pc->category.isEmpty()) placeCell (pc->labelComp, pc->combo);
    endRow();

    for (int c = 0; c < kNumCategories; ++c)
    {
        for (auto& ct : catToggles)
            if (ct->category == c)
                ct->button.setBounds (8, y, panelW - 16, 20);
        y += 24;
        const juce::String cname (categoryName (c));
        for (auto& ps : paramSliders) if (ps->category == cname) placeCell (ps->labelComp, ps->slider);
        for (auto& pc : paramCombos)  if (pc->category == cname) placeCell (pc->labelComp, pc->combo);
        endRow();
    }
    paramPanel.setSize (panelW, y + 6);
}

void AetherAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (! uiVisible || e.y < paramViewport.getY())
        lastMouseX = e.getMouseDownX();
}

void AetherAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! uiVisible || e.y < paramViewport.getY())
    {
        hueDrag += (float) (e.getMouseDownX() - lastMouseX) * 0.0005f + (float) e.getDistanceFromDragStartX() * 0.00002f;
        lastMouseX = e.getMouseDownX();
    }
}

void AetherAudioProcessorEditor::mouseDoubleClick (const juce::MouseEvent&)
{
    setUiVisible (! uiVisible); // clean view: every label/slider/combo hidden
}
