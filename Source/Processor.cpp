#include "Processor.h"

using namespace juce;
static AudioProcessorValueTreeState::ParameterLayout layout() {
    AudioProcessorValueTreeState::ParameterLayout params;
    for(int i=0;i<pb::count;++i) {
        const auto& s=pb::specs[i];
        // Preserve the ordering of v1.0 parameters in AU automation lanes.
        ParameterID id(s.id,i<pb::exciter?1:2);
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
    for(int i=0;i<pb::pads;++i) { pointer[i]=0; strikes[i]=0; }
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
    for(int i=0;i<pb::pads;++i) lastPointer[i]=pointer[i].load();
}
namespace {
constexpr uint64_t attackStep=1ULL<<40, downFlag=1ULL<<39;
constexpr uint64_t pointMask=(1ULL<<36)-1;
uint64_t packContact(float velocity,float point,float motion) {
    auto encode=[](float f) { return uint64_t(jlimit(0.f,1.f,f)*4095.f+.5f); };
    return encode(velocity) | (encode(point)<<12) | (encode(motion)<<24);
}
}
void Playbox::audition(int pad,float velocity,float point,int action) {
    auto previous=pointer[pad].load();
    if(velocity<=0) pointer[pad].store(previous & ~downFlag);
    else {
        auto onset=(previous & ~(attackStep-1))+attackStep;
        pointer[pad].store(onset | downFlag | (uint64_t(action)<<36) | packContact(velocity,point,0));
    }
}
void Playbox::slide(int pad,float velocity,float point,float motion) {
    auto previous=pointer[pad].load();
    pointer[pad].store((previous & ~pointMask) | packContact(velocity,point,motion));
}
void Playbox::readPointer(int pad) {
    auto stateNow=pointer[pad].load();
    if(stateNow==lastPointer[pad]) return;
    bool onset=(stateNow>>40)!=(lastPointer[pad]>>40);
    lastPointer[pad]=stateNow;
    auto channel=[stateNow](int shift){ return float((stateNow>>shift)&4095)/4095.f; };
    int note=pb::padNotes[pad];
    if(onset) {
        engine.on(note,channel(0),channel(12),int((stateNow>>36)&7));
        ++strikes[pad];
    }
    if(stateNow & downFlag) engine.move(pad,channel(0),channel(12),channel(24));
    else engine.off(note,true);
}
void Playbox::processBlock(AudioBuffer<float>& audio,MidiBuffer& midi) {
    ScopedNoDenormals safe;
    engine.configure(values());
    for(int i=0;i<pb::pads;++i) readPointer(i);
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
        int ch=msg.getChannel();
        if(ch<1 || ch>16) continue;
        if(msg.isNoteOn()) {
            int note=msg.getNoteNumber();
            engine.on(note,msg.getFloatVelocity(),-1,pb::natural,ch);
            if(auto p=pb::padFor(note);p>=0) ++strikes[p];
        }
        else if(msg.isNoteOff()) engine.off(msg.getNoteNumber(),false,ch);
        else if(msg.isAftertouch()) engine.aftertouch(ch,msg.getNoteNumber(),msg.getAfterTouchValue()/127.f);
        else if(msg.isChannelPressure()) engine.aftertouch(ch,-1,msg.getChannelPressureValue()/127.f);
        else if(msg.isAllSoundOff()) reset();
        else if(msg.isAllNotesOff()) engine.releaseAll();
        else if(msg.isController()) engine.controller(ch,msg.getControllerNumber(),msg.getControllerValue()/127.f);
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
