#include "Model.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace pb;
void check(bool ok,const char* message) {
    if(!ok) { std::fprintf(stderr,"Failed: %s\n",message); std::exit(1); }
}
// A hot 11 kHz sine at 48 kHz produces a third harmonic above
// Nyquist. Measure its fold at 15 kHz over an integer number of periods.
void testOversampling() {
    for(int depth=0;depth<=3;++depth) {
        Shaper shaper;
        double fx=0,fy=0,tx=0,ty=0;
        for(int i=0;i<9600;++i) {
            double phase=6.283185307179586*11000*i/48000;
            float y=shaper.run(float(3*std::sin(phase)),0,0,depth);
            if(i<4800) continue;
            fx+=y*std::cos(phase); fy+=y*std::sin(phase);
            tx+=y*std::cos(3*phase); ty+=y*std::sin(3*phase);
        }
        double fundamental=std::hypot(fx,fy);
        double alias=std::hypot(tx,ty)/fundamental;
        std::printf("%dx third-harmonic fold %.1f dBc\n",1<<depth,20*std::log10(alias));
        check(fundamental/2400>1.2 && fundamental/2400<1.22,"passband amplitude");
        check(depth==0?alias>.2:alias<.0001,"oversampling rejection");
    }
}
// Compare spectral shape independently of level. A gain change alone
// leaves the ratio of difference energy to signal energy unchanged.
struct Reading { double rms, brightness, band; };
Reading measure(Model& m,int samples,double hz=0) {
    double energy=0, delta=0, previous=0, re=0, im=0;
    for(int i=0;i<samples;++i) {
        auto frame=m.tick();
        double y=.5*(frame.l+frame.r);
        energy+=y*y;
        delta+=(y-previous)*(y-previous);
        previous=y;
        double phase=tau*hz*i/48000;
        re+=y*std::cos(phase);
        im+=y*std::sin(phase);
    }
    return {std::sqrt(energy/samples),std::sqrt(delta/(energy+1.e-30)),std::hypot(re,im)/samples};
}
void testPlaying(Model& m) {
    auto v=defaults();
    v[drift]=v[variance]=0;
    auto strikeAt=[&](int note,float vel,float x,float hz=0) {
        m.prepare(48000,v);
        m.on(note,vel,x);
        return measure(m,6000,hz);
    };
    for(int note=36;note<=55;++note) {
        auto soft=strikeAt(note,.2f,.38f), loud=strikeAt(note,.97f,.38f);
        check(loud.rms>3*soft.rms,"velocity dynamics");
        if(note<=49) {
            check(loud.brightness>soft.brightness*1.08,"velocity timbre");
            auto a=strikeAt(note,.8f,.08f), b=strikeAt(note,.8f,.97f);
            check(std::abs(a.brightness-b.brightness)>.04*a.brightness,"position timbre");
        }
    }
    v[sensitivity]=0;
    check(strikeAt(37,.1f,.4f).rms==strikeAt(37,1.f,.4f).rms,"fixed velocity");
    v[sensitivity]=100;
    for(int t=0;tools[t];++t) {
        v[exciter]=float(t);
        check(strikeAt(37,.8f,.38f).rms>.005,"exciter audible");
    }
    v[exciter]=felt;
    auto soft=strikeAt(37,.8f,.38f);
    v[exciter]=pick;
    check(strikeAt(37,.8f,.38f).brightness>2*soft.brightness,"felt vs pick");
    v[exciter]=standard;

    // Move within the same held note. The old implementation ignored this.
    m.prepare(48000,v);
    m.on(42,.8f,.02f);
    auto coarse=measure(m,24000);
    m.move(6,.8f,.98f,0);
    auto fine=measure(m,24000);
    check(fine.brightness>coarse.brightness*2,"sandpaper gradient");
    m.move(6,.2f,.98f,0);
    measure(m,4800);
    check(measure(m,12000).rms<.4*fine.rms,"live pointer pressure");
    m.off(42,true);
    measure(m,48000);
    check(measure(m,4800).rms<1.e-5,"drag release");

    m.prepare(48000,v);
    m.controller(2,74,0);
    m.on(42,.8f,-1,natural,2);
    coarse=measure(m,24000);
    m.controller(2,74,1);
    fine=measure(m,24000);
    check(fine.brightness>2*coarse.brightness,"MIDI position during scrape");
    m.controller(2,1,1);
    check(measure(m,24000).rms>1.2*fine.rms,"scrape motion");
    m.aftertouch(2,42,.15f);
    measure(m,4800);
    check(measure(m,12000).rms<.45*fine.rms,"poly pressure");

    for(int i=0;i<2;++i) {
        int note=37+i, index=clip1+3*i;
        v[clip1]=v[clip2]=bare;
        auto dry=strikeAt(note,.8f,.42f,892);
        auto other=strikeAt(75-note,.8f,.42f);
        for(int kind=1;clips[kind];++kind) {
            v[index]=float(kind);
            check(std::abs(strikeAt(note,.8f,.42f).rms-dry.rms)>1.e-6,"rod attachment responds");
        }
        v[index]=bell;
        auto wet=strikeAt(note,.8f,.42f,892);
        check(wet.band>dry.band*5,"independent bell resonance");
        check(measure(m,12000,892).band>.002,"attached object rings");
        check(strikeAt(75-note,.8f,.42f).rms==other.rms,"rod clips independent");
        v[index+1]=12;
        check(strikeAt(note,.8f,.42f,1784).band>wet.band*.35,"clip pitch");
        v[index+1]=0;
    }
}
int main() {
    testOversampling();
    auto m=std::make_unique<Model>();
    testPlaying(*m);
    auto v=defaults();
    auto render=[&](int frames) {
        double power=0;
        for(int i=0;i<frames;++i) {
            auto s=m->tick();
            check(std::isfinite(s.l+s.r) && std::abs(s.l)<=1 && std::abs(s.r)<=1,"unsafe output");
            power+=s.l*s.l+s.r*s.r;
        }
        return std::sqrt(power/(2*frames));
    };
    for(int note=36;note<=60;++note) {
        m->prepare(48000,v);
        check(render(128)==0,"idle");
        if(note>55 && note<60) continue;
        m->on(note,.82f);
        double attack=render(4800),tail=render(19200);
        m->off(note);
        std::printf("note %d attack %.5f sustain %.5f\n",note,attack,tail);
        check(attack>.0005 && attack<.4,"pad level");
        if(note==50 || note==51 || note==42 || note==55)
            check(tail>.001,"held gesture");
        check(render(48000*5)>=0 && render(4800)<.0005,"note-off tail");
    }
    for(int obj=0;objects[obj];++obj) {
        v[slotA]=float(obj);
        m->prepare(44100,v);
        m->on(48,1);
        double a=render(11025);
        std::printf("object %s %.6f\n",objects[obj],a);
        check(obj==0?a==0:a>.001,"attachment");
    }
    for(float rate:{22050.f,44100.f,48000.f,96000.f,192000.f}) {
        m->prepare(rate,defaults());
        for(int k=0;k<40;++k) {
            for(int p=0;p<count;++p) v[p]=(k+p)%3?specs[p].hi:specs[p].lo;
            v[quality]=k%4; v[gesture]=k%6;
            m->configure(v);
            for(int n=36;n<=55;++n) m->on(n,.9f);
            m->on(60+k,1);
            render(768);
            m->releaseAll();
        }
    }
    v=defaults();
    v[width]=0;
    m->prepare(48000,v);
    m->on(36,1);
    for(int i=0;i<8000;++i) { auto s=m->tick(); check(s.l==s.r,"mono mix"); }
    v[width]=100; v[coupling]=0;
    m->prepare(48000,v);
    m->on(48,1);
    for(int i=0;i<8000;++i) check(m->tick().l==0,"side isolation");
    m->prepare(48000,v);
    m->on(40,1);
    for(int i=0;i<8000;++i) check(m->tick().r==0,"centre isolation");
    return 0;
}
