#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    using juce::ParameterID;
    constexpr int kParamVersion = 1;
}

juce::AudioProcessorValueTreeState::ParameterLayout BleoodTuneProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const bleood::FloatSpec& s)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            ParameterID { s.id, kParamVersion },
            s.name,
            juce::NormalisableRange<float> (s.min, s.max, s.step, s.skew),
            s.def,
            juce::AudioParameterFloatAttributes().withLabel (s.unit)));
    };

    juce::StringArray keys, scales;
    for (auto* k : bleood::spec::kKeyNames)   keys.add (k);
    for (auto* s : bleood::spec::kScaleNames) scales.add (s);

    layout.add (std::make_unique<juce::AudioParameterChoice> (ParameterID { bleood::spec::kKeyId, kParamVersion },   "Key",   keys,   0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (ParameterID { bleood::spec::kScaleId, kParamVersion }, "Scale", scales, 0));
    addFloat (bleood::spec::kRetune);
    addFloat (bleood::spec::kStrength);
    addFloat (bleood::spec::kHumanize);
    addFloat (bleood::spec::kFlex);
    addFloat (bleood::spec::kGlide);
    addFloat (bleood::spec::kTuneRef);
    addFloat (bleood::spec::kMix);
    addFloat (bleood::spec::kGate);
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { bleood::spec::kBypassId, kParamVersion }, "Bypass", false));
    return layout;
}

BleoodTuneProcessor::BleoodTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BLEOODTUNE", createLayout())
{
    pRetune   = apvts.getRawParameterValue (bleood::spec::kRetune.id);
    pStrength = apvts.getRawParameterValue (bleood::spec::kStrength.id);
    pHumanize = apvts.getRawParameterValue (bleood::spec::kHumanize.id);
    pFlex     = apvts.getRawParameterValue (bleood::spec::kFlex.id);
    pGlide    = apvts.getRawParameterValue (bleood::spec::kGlide.id);
    pTuneRef  = apvts.getRawParameterValue (bleood::spec::kTuneRef.id);
    pMix      = apvts.getRawParameterValue (bleood::spec::kMix.id);
    pGate     = apvts.getRawParameterValue (bleood::spec::kGate.id);
    pKey      = apvts.getRawParameterValue (bleood::spec::kKeyId);
    pScale    = apvts.getRawParameterValue (bleood::spec::kScaleId);
    pBypass   = apvts.getRawParameterValue (bleood::spec::kBypassId);
}

bleood::PluginValues BleoodTuneProcessor::readValues() const
{
    bleood::PluginValues v;
    v.retune   = pRetune->load();
    v.strength = pStrength->load();
    v.humanize = pHumanize->load();
    v.flex     = pFlex->load();
    v.glide    = pGlide->load();
    v.tuneRef  = pTuneRef->load();
    v.mix      = pMix->load();
    v.gate     = pGate->load();
    v.key      = (int) pKey->load();
    v.scale    = (int) pScale->load();
    v.bypass   = pBypass->load() > 0.5f;
    return v;
}

void BleoodTuneProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    engine.setParams (bleood::toEngine (readValues()));   // so the smoothers start at the current settings
    engine.prepare (sampleRate);
    setLatencySamples (engine.latencySamples());           // host delay compensation (FL Studio PDC)
}

void BleoodTuneProcessor::reset()
{
    engine.reset();
}

bool BleoodTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void BleoodTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (buffer.getNumChannels() < 1 || numSamples < 1)
        return;

    engine.setParams (bleood::toEngine (readValues()));

    float* left  = buffer.getWritePointer (0);
    float* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (left, right, numSamples);

    const auto& c = engine.lastControl();
    uiVoiced.store (c.voiced);
    uiTargetNote.store (c.targetNote);
    uiCents.store (c.centsCorr);
}

juce::AudioProcessorEditor* BleoodTuneProcessor::createEditor()
{
    return new BleoodTuneEditor (*this);
}

void BleoodTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BleoodTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BleoodTuneProcessor();
}
