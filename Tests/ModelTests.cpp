#include "Model.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace pb;
void check(bool ok,const char* message) {
    if(!ok) { std::fprintf(stderr,"Failed: %s\n",message); std::exit(1); }
}
int main() {
    auto m=std::make_unique<Model>();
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
    for(int note=36;note<=56;++note) {
        m->prepare(48000,v);
        check(render(128)==0,"idle");
        if(note==56) note=60;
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
