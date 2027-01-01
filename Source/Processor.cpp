#include "Processor.h"

using namespace juce;
static AudioProcessorValueTreeState::ParameterLayout layout() {
    AudioProcessorValueTreeState::ParameterLayout params;
    for(auto& s:pb::specs) {
        ParameterID id(s.id,1);
        if(s.options) {
            params.add(std::make_unique<AudioParameterChoice>(id,s.name,
                StringArray(s.options),int(s.initial)));
        } else {
            float step=String(s.unit)=="st"?.01f:String(s.unit)=="ct"?1.f:.1f;
            params.add(std::make_unique<AudioParameterFloat>(id,s.name,
                       NormalisableRange<float>(s.lo,s.hi,step),s.initial,
                       AudioParameterFloatAttributes().withLabel(s.unit)));
        }
    }
    return params;
}

Playbox::Playbox() : AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)),
    state(*this,nullptr,"Playbox",layout()) {
    for(int i=0;i<pb::count;++i) raw[i]=state.getRawParameterValue(pb::specs[i].id);
    for(int i=0;i<pb::pads;++i) { pending[i]=0; gate[i]=false; strikes[i]=0; }
    for(auto& m:meter) m=0;
}
bool Playbox::isBusesLayoutSupported(const BusesLayout& buses) const {
    auto out=buses.getMainOutputChannelSet();
    return out==AudioChannelSet::stereo() || out==AudioChannelSet::mono();
}
pb::Values Playbox::values() const {
    pb::Values v;
    for(int i=0;i<pb::count;++i) v[i]=value(i);
    return v;
}
void Playbox::prepareToPlay(double sr,int) {
    rate=float(sr);
    reset();
}
void Playbox::reset() {
    engine.prepare(rate,values());
    for(auto& held:down) held=false;
}
void Playbox::audition(int pad,float velocity) {
    gate[pad].store(velocity>0);
    if(velocity>0) pending[pad].store(velocity);
}
void Playbox::play(int note,float velocity) {
    engine.on(note,velocity);
    if(auto p=pb::padFor(note);p>=0) ++strikes[p];
}
void Playbox::processBlock(AudioBuffer<float>& audio,MidiBuffer& midi) {
    ScopedNoDenormals safe;
    engine.configure(values());
    for(int i=0;i<pb::pads;++i) {
        if(float velocity=pending[i].exchange(0);velocity>0) {
            play(pb::padNotes[i],velocity);
            down[i]=true;
        }
        if(down[i] && !gate[i]) {
            engine.off(pb::padNotes[i]);
            down[i]=false;
        }
    }
    if(audio.getNumChannels()==0) { midi.clear(); return; }
    auto* l=audio.getWritePointer(0);
    auto* r=audio.getNumChannels()>1?audio.getWritePointer(1):nullptr;
    int cursor=0;
    float peaks[2]{};
    auto renderTo=[&](int end) {
        for(;cursor<end;++cursor) {
            auto s=engine.tick();
            l[cursor]=r?s.l:.5f*(s.l+s.r);
            if(r) r[cursor]=s.r;
            peaks[0]=std::max(peaks[0],std::abs(s.l));
            peaks[1]=std::max(peaks[1],std::abs(s.r));
        }
    };
    for(auto e:midi) {
        if(e.numBytes>3) continue;
        renderTo(std::min(e.samplePosition,audio.getNumSamples()));
        auto msg=e.getMessage();
        if(msg.isNoteOn()) play(msg.getNoteNumber(),msg.getFloatVelocity());
        else if(msg.isNoteOff()) engine.off(msg.getNoteNumber());
        else if(msg.isAllSoundOff()) reset();
        else if(msg.isAllNotesOff()) engine.releaseAll();
    }
    renderTo(audio.getNumSamples());
    midi.clear();
    float fall=std::exp(-audio.getNumSamples()/(rate*.19f));
    for(int ch=0;ch<2;++ch) meter[ch]=std::max(peaks[ch],meter[ch].load()*fall);
}
void Playbox::getStateInformation(MemoryBlock& dest) {
    if(auto xml=state.copyState().createXml()) copyXmlToBinary(*xml,dest);
}
void Playbox::setStateInformation(const void* data,int bytes) {
    if(auto xml=getXmlFromBinary(data,bytes);xml && xml->hasTagName("Playbox"))
        state.replaceState(ValueTree::fromXml(*xml));
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Playbox; }
