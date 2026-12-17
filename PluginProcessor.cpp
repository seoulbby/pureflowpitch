#include "PluginProcessor.h"

juce::AudioProcessorValueTreeState::ParameterLayout PureProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
               juce::NormalisableRange<float> (0.f, 1.f), def));
    };
    add ("silk", "SILK", 0.f);
    add ("crush", "CRUSH", 0.f);
    add ("bloom", "BLOOM", 0.f);
    add ("master", "MASTER", 0.8f);
    return l;
}

PureProcessor::PureProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", layout()) {}

void PureProcessor::prepareToPlay (double sr, int)
{
    reverb.setSampleRate (sr);
    reverb.reset();
    lp[0] = lp[1] = 0.f;
}

void PureProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const float silk  = *apvts.getRawParameterValue ("silk");
    const float crush = *apvts.getRawParameterValue ("crush");
    const float bloom = *apvts.getRawParameterValue ("bloom");
    const float master = *apvts.getRawParameterValue ("master");
    const int n = buf.getNumSamples();
    const int chs = juce::jmin (2, buf.getNumChannels());

    const float a = 1.f - 0.85f * silk;           // lowpass coefficient
    const float levels = std::pow (2.f, 16.f - 14.f * crush); // 16 bit -> 2 bit
    for (int c = 0; c < chs; ++c)
    {
        auto* d = buf.getWritePointer (c);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            if (silk > 0.f)
            {
                lp[c] += a * (x - lp[c]);
                float s = std::tanh (lp[c] * (1.f + 2.f * silk));
                x = (1.f - silk) * x + silk * s;
            }
            if (crush > 0.f)
                x = std::round (x * levels) / levels;
            d[i] = x;
        }
    }
    if (bloom > 0.f && chs == 2)
    {
        juce::Reverb::Parameters p;
        p.roomSize = 0.4f + 0.5f * bloom; p.damping = 0.5f; p.width = 1.f;
        p.wetLevel = 0.5f * bloom; p.dryLevel = 1.f; p.freezeMode = 0.f;
        reverb.setParameters (p);
        reverb.processStereo (buf.getWritePointer (0), buf.getWritePointer (1), n);
    }
    buf.applyGain (master * 1.25f);
}

void PureProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void PureProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PureProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PureProcessor(); }
