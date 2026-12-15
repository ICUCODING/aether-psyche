#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// Editor = OpenGL psychedelic stage (full-bleed) with a calm, light control
// layer on top: pastel-rainbow gradient panels, black text, and category
// sections (Visual / Colour / Audio / Modulation), each with an on/off
// toggle. ALL parameters are visible (scrollable panel) and automatable in
// the host; turning a category off pins its parameters to identity values
// and dims its controls. The shader is fed *effective* values:
// base (automated) -> category bypass -> Mod A/B audio modulation ->
// LFO A/B modulation (free or tempo-synced), clamped to range.
// NB: GL context attached to the editor itself (JUCE 8 pattern): JUCE paints
// the component hierarchy AFTER renderOpenGL(), so controls sit above the
// fullscreen psychedelic triangle. (A GL-attached child canvas floats its
// native window over siblings and hides the UI — tried and reverted.)
class AetherAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         private juce::OpenGLRenderer,
                                         private juce::Timer
{
public:
    explicit AetherAudioProcessorEditor (AetherAudioProcessor&);
    ~AetherAudioProcessorEditor() override;

    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    void timerCallback() override; // retries disableDirect2D() until the peer reports engine 0
    void disableDirect2D()
    {
        // Windows: Direct2D peer presentation paints black over GL content.
        // (The peer usually doesn't exist in the constructor, hence the
        // hierarchy/visibility hooks above as well as the ctor attempt.)
        if (auto* peer = getPeer())
            peer->setCurrentRenderingEngine (0);
    }
    void resized() override;

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override; // double-click visuals: hide ALL text/controls (clean view)

private:
    // Light pastel-rainbow panel background (black text sits on this).
    struct RainbowPanel final : public juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds();
            juce::ColourGradient grad (juce::Colour (0xffe9c9), 0.0f, 0.0f,
                                        juce::Colour (0xffd6e8), (float) b.getWidth(), 0.0f, false);
            grad.addColour (0.25, juce::Colour (0xfff3c9));
            grad.addColour (0.50, juce::Colour (0xffd9d2));
            grad.addColour (0.75, juce::Colour (0xd9e8ff));
            grad.addColour (1.00, juce::Colour (0xffe3f1));
            g.setGradientFill (grad);
            g.fillRect (b);
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.drawRect (b, 1);

        }
    };

    // Categories, in panel order. Index: 0 Visual, 1 Colour, 2 Audio, 3 Modulation.
    static constexpr int kNumCategories = 4;
    static const char* categoryId (int i);       // APVTS id, defined in .cpp
    static const char* categoryName (int i);     // display name

    struct ParamSlider
    {
        juce::String id, label, category; // category "" = always-on (Speed)
        juce::Slider slider;
        juce::Label labelComp;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct ParamCombo
    {
        juce::String id, label, category;
        juce::ComboBox combo;
        juce::Label labelComp;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };
    struct CatToggle
    {
        int category = 0;
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    AetherAudioProcessor& audioProcessor;
    juce::OpenGLContext openGLContext;
    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    GLuint vbo = 0;

    RainbowPanel topBar;
    juce::Viewport paramViewport;
    RainbowPanel paramPanel;
    std::vector<std::unique_ptr<ParamSlider>> paramSliders;
    std::vector<std::unique_ptr<ParamCombo>> paramCombos;
    std::vector<std::unique_ptr<CatToggle>> catToggles;
    juce::ComboBox modeBox;
    juce::Label modeLabel;
    juce::Label titleLabel;

    bool uiVisible = true;
    void setUiVisible (bool v)
    {
        uiVisible = v;
        topBar.setVisible (v);
        paramViewport.setVisible (v);
    }

    double startTimeSecs = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    double lastRenderSecs = startTimeSecs;
    double simTimeSecs = 0.0;   // integrated clock: automating Speed no longer jumps the picture
    double lfoPhase[2] = { 0.0, 0.0 }; // free-running LFO phase (cycles)
    float hueDrag = 0.0f;
    int lastMouseX = 0;
    int catCache[kNumCategories] = { -1, -1, -1, -1 }; // last-applied category states

    float param (const char* id) const noexcept
    {
        if (auto* p = audioProcessor.apvts.getRawParameterValue (id))
            return p->load (std::memory_order_relaxed);
        return 0.0f;
    }

    bool categoryOn (int cat) const noexcept { return param (categoryId (cat)) > 0.5f; }
    int categoryOf (const juce::String& id) const;   // -1 = always-on
    float neutralFor (const juce::String& id) const; // identity value when its category is off
    void refreshCategories();                        // dim controls of off categories (called per frame)

    // Base value + category bypass + audio-mod + LFO-mod, clamped to range.
    float effParam (const char* id);
    float lfoOutput (int slot);
    void updateLfos (double dtSecs);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AetherAudioProcessorEditor)
};
