#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Model.h"

class Playbox final : public juce::AudioProcessor {
public:
    Playbox();
    const juce::String getName() const override { return "Playbox"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 23; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Playbox"; }
    void changeProgramName(int,const juce::String&) override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void prepareToPlay(double,int) override;
    void releaseResources() override {}
    void reset() override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    juce::AudioProcessorValueTreeState state;
    float value(int i) const { return raw[i]->load(); }
    std::atomic<float> meter[2]{};
    std::atomic<int> strikes[pb::pads]{};
    void audition(int pad,float velocity,float point=.5f,int action=pb::natural);
    void slide(int pad,float velocity,float point,float motion);

private:
    pb::Model engine;
    pb::Values values() const;
    std::array<std::atomic<float>*,pb::count> raw{};
    // One complete pointer snapshot per pad. An onset counter preserves a
    // brief click even if the button was released between audio callbacks.
    std::atomic<uint64_t> pointer[pb::pads]{};
    uint64_t lastPointer[pb::pads]{};
    float rate=48000;
    void readPointer(int);
};
