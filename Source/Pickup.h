#pragma once
#include "Controls.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pb {
inline constexpr float tau = 6.28318530718f;
inline float db(float d) { return std::exp2(d / 6.0206f); }
inline float pole(float hz,float sr) { return 1-std::exp(-tau*hz/sr); }
struct Random {
    uint32_t seed = 123456789;
    float next() {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        return float(seed >> 8) / 8388608.f - 1;
    }
};

// Two complementary allpass branches of a polyphase half-band IIR.
// Each interpolation and decimation stage has independent memory.
struct HalfBand {
    struct Branch {
        float z[4]{};
        float pass(float x, const float* a) {
            for(int i=0;i<4;++i) {
                float y = a[i]*x + z[i];
                z[i] = x - a[i]*y;
                x = y;
            }
            return x;
        }
    } even, odd;
    // Phase-matched to half a sample up to 90% of the base Nyquist limit.
    static constexpr float a[] = {0.03341370f,0.25849872f,0.55571855f,0.81883651f};
    static constexpr float b[] = {0.12606468f,0.40771706f,0.69317973f,0.93857574f};
};
struct Shaper {
    HalfBand up[3], down[3];
    float run(float x,float offset,float zero,int depth) {
        if(depth==0) return std::tanh(x+offset)-zero;
        int k=depth-1;
        float e=run(up[k].even.pass(x,HalfBand::a),offset,zero,k);
        float o=run(up[k].odd.pass(x,HalfBand::b),offset,zero,k);
        return 0.5f*(down[k].odd.pass(e,HalfBand::b)+down[k].even.pass(o,HalfBand::a));
    }
};

struct Pickup {
    Shaper shapes[4];
    Random noise;
    float dc=0, low=0, bp=0, lp=0, supply=0, blocker=0, wander=0;
    float g=0, hp=0, slow=0, sag=0, smoothing=0;
    float gain=0, boost=0, tilt=0, dirt=0, volts=0, offset=0, floor=0, mismatch=0;
    float targets[8]{};
    int active=0, next=0, fade=0;
    void prepare(float sr,uint32_t seed) {
        *this=Pickup{};
        noise.seed=seed;
        g=std::tan(0.5f*tau*std::min(4600.f/sr,0.4f));
        hp=pole(32,sr);
        slow=pole(0.42f,sr);
        sag=pole(9,sr);
        smoothing=pole(24,sr);
    }
    void configure(const Values& v, bool isSide, float sr, bool init) {
        targets[0]=db(v[isSide?side:centre]-25);
        targets[1]=v[piezo]*0.013f;
        targets[2]=pole(1100*std::exp2(v[tone]*0.042f),sr);
        targets[3]=db(v[drive]);
        targets[4]=(v[battery]-5)*0.25f;
        targets[5]=0.007f*v[bias];
        targets[6]=0.001f*std::pow(0.01f*v[hiss],3.f);
        targets[7]=v[drift]*0.01f;
        if(init) {
            gain=targets[0]; boost=targets[1]; tilt=targets[2]; dirt=targets[3];
            volts=targets[4]; offset=targets[5]; floor=targets[6]; mismatch=targets[7];
            active=next=int(v[quality]);
        } else if(!fade && int(v[quality])!=active) {
            next=int(v[quality]);
            shapes[next]={};
            fade=256;
        }
    }
    float tick(float x) {
        auto smooth=[this](float& y,int k){ y+=smoothing*(targets[k]-y); };
        smooth(gain,0); smooth(boost,1); smooth(tilt,2); smooth(dirt,3);
        smooth(volts,4); smooth(offset,5); smooth(floor,6); smooth(mismatch,7);

        // Capacitive coupling and the contact disc's resonant peak.
        dc+=hp*(x-dc); x-=dc;
        float high=(x-lp-(g+0.48f)*bp)/(1+g*(g+0.48f));
        float band=g*high+bp;
        bp=band+g*high;
        lp+=2*g*band;
        low+=tilt*(x+boost*band-low);

        wander+=slow*(noise.next()-wander);
        float driftAmount=mismatch*std::clamp(180*wander,-1.f,1.f);
        float input=(low+floor*noise.next())*gain*(1+0.13f*driftAmount);
        supply+=sag*(std::min(std::abs(input),1.f)-supply);
        float rail=(0.24f+0.76f*volts)/(1+supply*(2.2f-2*volts));
        float biasV=offset+0.18f*driftAmount;
        float zero=std::tanh(biasV);
        float driven=input*dirt/rail;
        float y=shapes[active].run(driven,biasV,zero,active);
        if(fade) {
            float other=shapes[next].run(driven,biasV,zero,next);
            y+=(other-y)*(1-fade/256.f);
            if(!--fade) active=next;
        }
        y*=rail/std::sqrt(dirt);
        blocker+=hp*0.4f*(y-blocker);
        return y-blocker;
    }
};
}
