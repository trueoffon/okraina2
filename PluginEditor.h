#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class TransparentKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override;
};

class OkrainaAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit OkrainaAudioProcessorEditor (OkrainaAudioProcessor&);
    ~OkrainaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider& s, const juce::String& tip, bool isMaster = false);
    void setupToggle (juce::ToggleButton& b, const juce::String& tip);
    void setupActionBtn (juce::TextButton& b, const juce::String& tip);
    void updatePresetLabel();

    OkrainaAudioProcessor& audioProcessor;
    juce::Image bgImage;
    TransparentKnobLookAndFeel knobLAF;
    juce::TooltipWindow tooltipWindow { this, 350 };

    // Top bar controls
    juce::TextButton prevPresetBtn { "<" }, nextPresetBtn { ">" };
    juce::Label presetNameLabel;
    juce::TextButton randomBtn { "" }, mutateBtn { "" }, swapBtn { "" };
    juce::TextButton shiftLeftBtn { "" }, shiftRightBtn { "" }, resetBtn { "" };

    // Main knobs
    juce::Slider macroKnob, headShadowKnob, attackKnob, concreteKnob, resonanceKnob, tapeKnob, driftKnob, satKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> macroAtt, shadowAtt, attackAtt, concreteAtt, resAtt, tapeAtt, driftAtt, satAtt;

    // Right toggles
    juce::ToggleButton phaseRBtn, monoBtn, deltaBtn, clipperBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> phaseRAtt, monoAtt, deltaAtt, clipperAtt;

    // 6-step sequencer controls
    std::array<juce::TextButton, 6> stepNumBtns;
    std::array<juce::TextButton, 6> stepChanBtns;
    std::array<juce::Slider, 6> stepSliders;
    std::array<juce::Label, 6> stepMsLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> stepSliderAtts;

    int scopeMode = 0;
    float smoothRms = 0.0f;
    float smoothCorr = 0.86f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OkrainaAudioProcessorEditor)
};
