#pragma once
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "bleoodtune/Engine.h"
#include "bleoodtune/PluginParams.h"

class BleoodTuneProcessor : public juce::AudioProcessor
{
public:
    BleoodTuneProcessor();
    ~BleoodTuneProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BLEOODTUNE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // FL Studio saves/restores the plugin through these two calls (the whole parameter tree is stored).
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Read-outs for the editor (written on the audio thread, read on the UI thread).
    std::atomic<bool>  uiVoiced { false };
    std::atomic<int>   uiTargetNote { 69 };
    std::atomic<float> uiCents { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    bleood::PluginValues readValues() const;

    bleood::Engine engine;
    std::atomic<float>* pRetune   = nullptr;
    std::atomic<float>* pStrength = nullptr;
    std::atomic<float>* pHumanize = nullptr;
    std::atomic<float>* pFlex     = nullptr;
    std::atomic<float>* pGlide    = nullptr;
    std::atomic<float>* pTuneRef  = nullptr;
    std::atomic<float>* pMix      = nullptr;
    std::atomic<float>* pGate     = nullptr;
    std::atomic<float>* pKey      = nullptr;
    std::atomic<float>* pScale    = nullptr;
    std::atomic<float>* pBypass   = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BleoodTuneProcessor)
};
