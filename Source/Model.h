#pragma once
#include "Pickup.h"

namespace pb {
// Each mode is a damped rotation. Retuning changes its angular velocity
// without rescaling its stored energy or resetting its phase.
struct Mode {
    float a=0,b=0,x=0,y=0,weight=0,radius=0,angle=0;
    void bend(float scale) {
        a=radius*std::cos(angle*scale);
        b=radius*std::sin(angle*scale);
    }
    void tune(float hz,float t60,float w,float sr) {
        radius=std::exp(-6.907755f/(sr*t60));
        angle=tau*hz/sr;
        bend(1);
        weight=w*std::clamp(10.f*(0.48f-hz/sr),0.f,1.f);
    }
    float tick(float force) {
        float nx=a*x-b*y+force*weight;
        y=b*x+a*y;
        x=nx;
        return y;
    }
};

// A lossy delay loop with a cascade of group-delay sections spreads a
// sharp impact into repeated chirps. Only spring objects need a loop.
struct Spring {
    std::array<float,16384> line{};
    float stages[20]{}, dark=0, feedback=0, loss=0;
    int head=0, length=0;
    void tune(float sr,float fundamental,float life) {
        length=std::clamp(int(sr*3.5f/fundamental),20,int(line.size()));
        feedback=std::exp(-6.907755f*length/(sr*life));
        loss=pole(7200,sr);
    }
    float tick(float input) {
        float x=line[head];
        for(int i=0;i<20;++i) {
            float k=0.49f+0.021f*i;
            float out=stages[i]-k*x;
            stages[i]=x+k*out;
            x=out;
        }
        dark+=loss*(x-dark);
        line[head]=input+feedback*dark;
        if(++head>=length) head=0;
        return x;
    }
};
enum Material { wood, steel, coil, grit, tine, elastic, string, bead, bristle, stick };
struct Profile { Material type; float hz, life, stretch; };
inline constexpr Profile attachments[] = {
    {wood,180,.3,0}, {coil,74,2.2,.12}, {coil,206,1.7,.16},
    {steel,148,2.7,.24}, {coil,137,1.35,.055}, {coil,55,2,.09},
    {coil,91,4.6,.035}, {tine,313,.88,.14}, {elastic,119,.64,.006},
    {elastic,64,.85,.002}, {string,237,2.7,.002}, {coil,358,.9,.073},
    {coil,174,2.5,.029}, {bristle,662,.14,.05}, {bead,1130,.21,.12},
    {stick,440,.36,.16}, {bead,735,.13,.32}
};
inline constexpr Profile surfaces[] = {
    {wood,161,.28,0}, {steel,356,4.1,0}, {steel,521,3.5,.014},
    {coil,68,3.2,.041}, {coil,109,2.7,.076}, {coil,158,2.1,.11},
    {grit,735,.052,0}, {tine,261.626,1.8,0}, {tine,293.665,1.7,.01},
    {tine,329.628,1.55,.02}, {tine,392,1.48,0}, {tine,440,1.42,.012}
};
inline float ratio(Material type,int i,float stretch) {
    constexpr float bar[]={1,2.756f,5.404f,8.93f,13.34f,18.64f,24.82f,31.9f,39.7f,48,57,67};
    constexpr float reed[]={1,5.97f,16.43f,24.5f,28.1f,31,35,41,49,53,57,63};
    constexpr float box[]={1,1.49f,2.24f,2.89f,3.72f,5.28f,6.6f,8.27f,10.9f,13.2f,16.9f,22.3f};
    float n=float(i+1);
    switch(type) {
        case steel: case stick: return bar[i]*(1+stretch*i);
        case tine: return reed[i]*(1+stretch*i);
        case coil: return n*std::sqrt(1+stretch*i*i);
        case string: case elastic: return n*(1+stretch*i*i);
        default: return box[i]*(1+stretch*i);
    }
}

struct Voice {
    std::array<Mode,12> modes{};
    Random rng;
    Profile profile{};
    int note=-1,pad=0,action=0,remaining=0,object=0;
    bool held=false;
    float variation=0,hitPosition=0,amplitude=0,impulse=0,attack=0;
    float gritEnv=0,sustain=0,forceLP=0,colour=0,last=0;
    float grainRate=0,roughness=0,rebound=0,interval=0;
    int untilBounce=0;
    float force=0;
    float bendDepth=0,bendRate=0,bendPhase=0,bendDecay=0;
    int bendCounter=0;
    void configure(const Values& v,float sr, Spring* loop) {
        float pitch=v[tune]+variation*0.36f;
        float life=profile.life*std::exp2((v[decay]-46)*0.028f+variation*0.35f);
        float tight=0.6f;
        if(pad>=12) {
            pitch+=v[pad==12?pitchA:pitchB];
            tight=v[pad==12?clampA:clampB]*.01f;
            pitch+=3*(tight-.5f);
            life*=1.5f-tight;
        }
        if(pad>=7 && pad<=11 && note<60) pitch+=v[tine1+pad-7]*.01f;
        float root=profile.hz*std::exp2(pitch/12);
        float pos=std::clamp(.05f+.0044f*v[position]+hitPosition,.03f,.49f);
        float hard=v[hardness]*.01f;
        float bright=0.26f+hard*.9f;
        if(action==pluck) bright*=.58f;
        colour=pole(620+hard*hard*17000,sr);
        roughness=v[friction]*.01f;
        grainRate=(profile.type==bristle?2100.f:5400.f)*(.13f+roughness)/sr;
        for(int i=0;i<int(modes.size());++i) {
            float r=ratio(profile.type,i,profile.stretch);
            float weight=std::sin(0.5f*tau*pos*(i+1))/(1+i*.57f/bright);
            if(i==0) weight=.75f+.25f*weight;
            if(profile.type==coil) weight*=i==0?.43f:1.25f;
            modes[i].tune(root*r,life/(1+.16f*i+.028f*(r-1)),weight,sr);
        }
        if(loop && profile.type==coil) loop->tune(sr,root,life);
        remaining=int(sr*std::min(22.f,life*1.4f+0.45f));
    }
    void trigger(int n,int p,float velocity,const Values& v,float sr,Spring* loop) {
        pad=p; note=n;
        object=p>=12?int(v[p==12?slotA:slotB]):0;
        profile=p>=12?attachments[object]:surfaces[p];
        if(n>=60) profile.hz=440*std::exp2((n-69)/12.f);
        action=int(v[gesture]);
        if(n==50 || n==51) action=bow;
        if(n>=52 && n<=54) action=whip;
        if(n==55) { action=scrape; profile.type=bristle; }
        if(action==natural) {
            switch(profile.type) {
                case tine: case coil: case elastic: case string: action=pluck; break;
                case grit: case bristle: action=scrape; break;
                default: action=strike;
            }
        }
        float spread=v[variance]*.01f;
        variation=spread*rng.next();
        hitPosition=spread*.19f*rng.next();
        amplitude=velocity*(.55f+.45f*velocity)*(1+spread*.24f*rng.next());
        held=true;
        configure(v,sr,loop);
        // Tension relaxes after a pull. Loose springs also oscillate
        // across their equilibrium length, periodically bending the modes.
        bool wobble=object==shortSpring || object==longSpring;
        bendDepth=amplitude*(wobble?.16f:action==whip?.21f:profile.type==elastic?.11f:0);
        bendRate=wobble?tau*(object==longSpring?3.4f:6.8f)*32/sr:0;
        bendPhase=0;
        bendCounter=0;
        bendDecay=std::exp(-32*(wobble?2.f:18.f)/sr);
        impulse=amplitude*(action==bow?.025f:action==scrape?.12f:action==whip?1.35f:1.f);
        gritEnv=impulse;
        rebound=profile.type==bead?.83f:action==whip?.62f:0;
        interval=sr*(profile.type==bead?.092f:.044f);
        untilBounce=int(interval);
    }
    float tick(float sr,float fast,float slow,float release,Spring* loop) {
        if(remaining<=0) { force=0; return 0; }
        if(!held || (action!=bow && action!=scrape)) --remaining;
        if(bendDepth>0 && bendCounter--==0) {
            bendCounter=31;
            if(bendDepth<.00003f) bendDepth=0;
            float scale=1+bendDepth*std::cos(bendPhase);
            for(auto& m:modes) m.bend(scale);
            bendPhase+=bendRate;
            bendDepth*=bendDecay;
        }
        float rand=rng.next();
        if(rebound>.025f && --untilBounce<=0) {
            impulse+=amplitude*rebound;
            gritEnv+=impulse;
            rebound*=profile.type==bead?.78f:.46f;
            interval*=.82f;
            untilBounce=int(interval*(1+.17f*rand));
        }
        float input=impulse;
        impulse=0;
        input+=gritEnv*rand*(action==pluck?.034f:action==whip?.15f:.072f);
        gritEnv*=action==whip?slow:fast;
        bool continuous=(action==bow || action==scrape);
        sustain+=release*((held && continuous?amplitude:0)-sustain);
        if(action==scrape) {
            if(rand<grainRate*2-1) input+=sustain*rng.next()*(.13f+.18f*roughness);
        } else if(action==bow) {
            // Velocity-dependent friction supplies energy to low modes,
            // with bounded feedback as the surface starts to slip.
            float slip=modes[0].x+.22f*modes[1].x;
            input+=sustain*(.008f*rand+(.00018f+.00065f*roughness)*std::tanh(5*slip))
                   *48000/sr;
        }
        forceLP+=colour*(input-forceLP);
        force=forceLP;
        float sum=0;
        for(auto& m:modes) sum+=m.tick(force);
        if(profile.type==coil && loop)
            sum=.64f*sum+loop->tick(force+.025f*sum)*1.9f;
        if(profile.type==bristle || profile.type==grit)
            sum=.46f*sum+force*1.7f;
        last=sum;
        return sum;
    }
};

class Model {
    // 14 dedicated surfaces plus eight voices for chromatic keyboard play.
    std::array<Voice,pads+8> voices{};
    std::array<Spring,5> springs{};
    Mode body[12]{};
    Pickup left,right;
    Values controls=defaults();
    unsigned rotate=0;
    float sr=48000,fast=0,slow=0,release=0,volume=0,spread=0,mix=0,target=0;
    Spring* spring(int i) {
        if(i>=3 && i<=5) return &springs[i-3];
        if(i==12 || i==13) return &springs[i-9];
        return nullptr;
    }
public:
    void prepare(float rate,const Values& v) {
        sr=std::clamp(rate,8000.f,768000.f);
        fast=1-pole(105,sr); slow=1-pole(11,sr); release=pole(25,sr);
        rotate=0;
        for(int i=0;i<int(voices.size());++i) {
            voices[i]=Voice{};
            voices[i].rng.seed+=i*19391;
        }
        for(auto& springLine:springs) springLine={};
        for(auto& mode:body) mode={};
        left.prepare(sr,851903); right.prepare(sr,70159);
        configure(v,true);
    }
    void configure(const Values& v,bool init=false) {
        if(!init && v==controls) return;
        bool retune=init;
        for(int i=tune;i<=clampB;++i) if(v[i]!=controls[i]) retune=true;
        controls=v;
        left.configure(v,false,sr,init); right.configure(v,true,sr,init);
        target=v[level]<=-60?0:db(v[level]);
        if(init) { volume=target; spread=v[width]*.01f; mix=v[coupling]*.01f; }
        if(!retune) return;
        for(int i=0;i<int(voices.size());++i) {
            auto& voice=voices[i];
            if((i==12 || i==13) && voice.object!=int(v[i==12?slotA:slotB])) {
                voice=Voice{};
                voice.object=int(v[i==12?slotA:slotB]);
                *spring(i)={};
            }
            if(voice.remaining>0) voice.configure(v,sr,spring(i));
        }
        float load=0;
        if(v[slotA]) load+=.0006f*v[clampA];
        if(v[slotB]) load+=.0006f*v[clampB];
        for(int i=0;i<12;++i)
            body[i].tune(129*ratio(wood,i,0)*std::exp2(v[tune]/24)/(1+load),
                         (.29f+.003f*v[decay])/(1+.32f*i+2*load),.32f/(1+i*.24f),sr);
    }
    void on(int n,float vel) {
        int p=padFor(n);
        if(p<0 || (p>=12 && controls[p==12?slotA:slotB]==empty)) return;
        int i=n>=60?pads+(rotate++ % 8):p;
        auto& voice=voices[i];
        if(n>=60 || voice.remaining<=0) {
            auto old=voice.rng;
            voice=Voice{};
            voice.rng=old;
            if(auto* s=spring(i)) *s={};
        }
        voice.trigger(n,p,vel,controls,sr,spring(i));
    }
    void off(int n) {
        for(auto& voice:voices) if(voice.note==n) voice.held=false;
    }
    void releaseAll() { for(auto& voice:voices) voice.held=false; }
    struct Frame { float l,r; };
    Frame tick() {
        float main=0,rail=0,transfer=0;
        for(int i=0;i<int(voices.size());++i) {
            auto& v=voices[i];
            if(v.remaining<=0) continue;
            float before=v.last;
            float s=v.tick(sr,fast,slow,release,spring(i));
            bool mount=i==12 || i==13;
            float bridge=mount?.18f+.0082f*controls[i==12?clampA:clampB]:1.f;
            transfer+=bridge*(v.force+.011f*(s-before));
            if(mount) rail+=s*(.6f+.4f*bridge);
            else main+=s;
        }
        float a=0,b=0;
        for(int i=0;i<12;++i) {
            float motion=body[i].tick(transfer);
            a+=motion*(i%3==1?-.5f:1.f);
            b+=motion*(i%3==0?-.6f:.82f);
        }
        mix+=release*(.01f*controls[coupling]-mix);
        spread+=release*(.01f*controls[width]-spread);
        volume+=release*(target-volume);
        float x=left.tick(.49f*(main+mix*(a+.21f*rail)));
        float y=right.tick(.49f*(rail+mix*(b+.44f*main)));
        float mid=(x+y)*.5f, difference=(x-y)*.5f*spread;
        return {std::clamp(volume*(mid+difference),-1.f,1.f),
                std::clamp(volume*(mid-difference),-1.f,1.f)};
    }
};
}
