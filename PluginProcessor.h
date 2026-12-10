#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>

struct PresetData
{
    juce::String name;
    juce::String category;
    float macro = 0.75f;
    float headShadow = 0.35f;
    float attack = 0.50f;
    float concrete = 0.30f;
    float resonance = 0.25f;
    float tape = 0.35f;
    float drift = 0.25f;
    float sat = 0.30f;
    int seqMode = 0; // 0: FWD, 1: REV, 2: PING-PONG, 3: RANDOM
    int rateIdx = 2; // 0:1/32, 1:1/16, 2:1/8, 3:1/4, 4:1/2, 5:1/1
    float swing = 0.0f;
    std::array<int, 6> stepChan { 0, 1, 0, 0, 0, 1 }; // 0: L, 1: R, 2: OFF
    std::array<float, 6> stepMs { 1.0f, 2.8f, 0.5f, 0.5f, 1.0f, 2.0f };
};

class OkrainaAudioProcessor : public juce::AudioProcessor
{
public:
    OkrainaAudioProcessor();
    ~OkrainaAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "okraina"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.35; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPresetIndex; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void applyPreset (int index);
    void triggerRandom();
    void triggerMutate();
    void swapChannels();
    void shiftPattern (int dir);
    void resetAll();

    const std::vector<PresetData>& getPresets() const { return presets; }
    juce::AudioProcessorValueTreeState apvts;

    // Lock-free telemetry for UI
    std::atomic<int> activeStepAtomic { 0 };
    std::atomic<float> currentDelayLAtomic { 0.5f };
    std::atomic<float> currentDelayRAtomic { 1.0f };
    std::atomic<float> correlationAtomic { 0.86f };
    std::atomic<float> rmsLevelAtomic { 0.0f };
    std::atomic<bool> phaseGuardTriggeredAtomic { false };

    static constexpr int scopeSize = 256;
    std::array<std::atomic<float>, scopeSize> scopeL;
    std::array<std::atomic<float>, scopeSize> scopeR;
    std::atomic<int> scopeWritePos { 0 };

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void buildPresets();

    std::vector<PresetData> presets;
    int currentPresetIndex = 0;

    double currentSampleRate = 44100.0;
    static constexpr int maxDelaySamples = 192000;
    std::vector<double> delayBufferL;
    std::vector<double> delayBufferR;
    int writeIndex = 0;

    // DSP states
    double phaseAcc = 0.0;
    double wowPhase = 0.0;
    double flutterPhase = 0.0;
    int currentStep = 0;
    int pingPongDir = 1;

    // Filters & Envelopes
    double shadowStateL = 0.0, shadowStateR = 0.0;
    double subStateL = 0.0, subStateR = 0.0;
    double dcInL = 0.0, dcOutL = 0.0, dcInR = 0.0, dcOutR = 0.0;
    double ap1L = 0.0, ap2L = 0.0, ap1R = 0.0, ap2R = 0.0;
    double envFast = 0.0, envSlow = 0.0;
    double smoothedDelayL = 0.0, smoothedDelayR = 0.0;
    double smoothMacro = 0.75, smoothShadow = 0.35, smoothAttack = 0.5;
    double smoothConcrete = 0.3, smoothRes = 0.25, smoothTape = 0.35;
    double smoothDrift = 0.25, smoothSat = 0.3;

    double readDelayHermite (const std::vector<double>& buffer, double delaySamples) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OkrainaAudioProcessor)
};
