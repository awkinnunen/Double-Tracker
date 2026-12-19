#include <lv2.h>
#include "double_tracker.hpp"
#include "stereo_field.hpp"
#include "output_stage.hpp"
#include "meters.hpp"
#include <cstdlib>
#include <new>

namespace {
constexpr unsigned block=128;
struct Settings {
    dt::Controls voice;
    dt::StereoControls stereo;
    dt::OutputControls output;
    double mix, mono;
    bool enabled;
};
double approach(double v,double target,double step) noexcept {
    return v < target ? std::min(target,v+step) : std::max(target,v-step);
}

struct Tracker {
    float* ports[port::count]{};
    dt::DoubleTracker voice;
    dt::StereoField stereo;
    dt::OutputStage output;
    Meters meters;
    unsigned rate;
    double fadeStep, mixStep, mix=0, wet=0, mono=0;
    bool resting=true, fresh=true;
    float dry[block],l[block],r[block];
    double side[block];
    float dryMeter[block], extraMeter[block];

    explicit Tracker(unsigned hz) noexcept : rate(hz), fadeStep(1./(.008*hz)), mixStep(1./(.020*hz)) {}
    float control(unsigned i) const noexcept {
        const float v=ports[i]?*ports[i]:port::initial[i];
        return std::isfinite(v) ? std::max(port::minimum[i],std::min(port::maximum[i],v)) : port::initial[i];
    }
    Settings read() const noexcept {
        namespace p=port;
        return {{control(p::timing),control(p::variation),control(p::detune),control(p::touch)},
                {control(p::bass_hz),control(p::body_width),false,false},
                {control(p::width),control(p::hf_hz),control(p::hf_fix),control(p::output),true,false},
                control(p::mix)*.01,control(p::mono_check)>=.5f?1.:0.,control(p::enabled)>=.5f};
    }
    void start(const Settings& s) noexcept {
        // Reset on the first non-empty run, when even late port values are valid.
        voice.reset(rate,20261219u,s.voice,dt::Tracking::adaptive);
        stereo.reset(rate,s.stereo);
        output.reset(rate,s.output);
        mix=s.mix;
        mono=s.mono;
        wet=fresh ? 1 : 0;
        resting=false;
    }
    void process(const float* x,float* a,float* b,unsigned n,const Settings& s) noexcept {
        if(resting && !s.enabled) {
            for(unsigned i=0;i<n;++i) {
                const float v=std::isfinite(x[i])?x[i]:0.f;
                a[i]=b[i]=v;
            }
            return;
        }
        if(resting) start(s);
        voice.process(x,dry,r,n,s.voice);
        const bool moving=mix!=s.mix;
        const bool scaleSide=mix>.5 || s.mix>.5;
        const double sideGain=s.mix>.5 ? (1-s.mix)/s.mix : 1;
        for(unsigned i=0;i<n;++i) {
            if(moving)mix=approach(mix,s.mix,mixStep);
            const double d=std::max(-1e20,std::min(1e20,double(dry[i])));
            const double y=r[i];
            dryMeter[i]=static_cast<float>(std::min(1.,2*(1-mix))*d);
            extraMeter[i]=static_cast<float>(std::min(1.,2*mix)*y);
            // Interpolate the high-band Mid via StereoField's difference path.
            // Dry stays the sole low-band source. The Side ramps to zero at
            // both ends. At 50% the listening render goes through unchanged.
            if(mix!=.5)r[i]=static_cast<float>(d+2*mix*(y-d));
            if(moving && scaleSide)side[i]=mix>.5 ? (1-mix)/mix : 1;
        }
        stereo.process(dry,r,l,r,n,s.stereo);
        // At and below half mix the Side is already at its final gain.
        if(scaleSide) {
            for(unsigned i=0;i<n;++i) {
                const double scale=moving?side[i]:sideGain;
                if(scale==1)continue;
                const double m=.5*(double(l[i])+r[i]);
                const double v=.5*(double(l[i])-r[i])*scale;
                l[i]=static_cast<float>(m+v);
                r[i]=static_cast<float>(m-v);
            }
        }
        output.process(dry,l,r,n,s.output);
        if(s.enabled && wet==1 && mono==0 && s.mono==0) {
            for(unsigned i=0;i<n;++i) {
                meters.sample(rate,dryMeter[i],extraMeter[i],l[i],r[i]);
                a[i]=l[i];
                b[i]=r[i];
            }
            return;
        }
        for(unsigned i=0;i<n;++i) {
            wet=approach(wet,s.enabled?1.:0.,fadeStep);
            mono=approach(mono,s.mono,fadeStep);
            const float left=wet==1?l[i]:static_cast<float>((1-wet)*dry[i]+wet*l[i]);
            const float right=wet==1?r[i]:static_cast<float>((1-wet)*dry[i]+wet*r[i]);
            meters.sample(rate,dryMeter[i],extraMeter[i],left,right);
            if(mono==0 || wet==0) { a[i]=left; b[i]=right; }
            else {
                const double m=.5*(double(left)+right);
                const double v=.5*(double(left)-right)*(1-mono);
                a[i]=static_cast<float>(m+v);
                b[i]=static_cast<float>(m-v);
            }
        }
        if(!s.enabled && wet==0) {
            resting=true;
            meters={};
        }
    }
    void run(unsigned n) noexcept {
        if(n && ports[port::in] && ports[port::out_l] && ports[port::out_r]) {
            const Settings s=read();
            for(unsigned pos=0;pos<n;) {
                const unsigned k=std::min(n-pos,block);
                process(ports[port::in]+pos,ports[port::out_l]+pos,ports[port::out_r]+pos,k,s);
                pos+=k;
                fresh=false;
            }
        }
        meters.write(ports);
    }
};
LV2_Handle instantiate(const LV2_Descriptor*,double rate,const char*,const LV2_Feature* const*) noexcept {
#if defined(TRACKER_DESKTOP)
    if (!(rate >= 44100 && rate <= 192000)) return nullptr;
#else
    if(rate!=44100 && rate!=48000)return nullptr;
#endif
    void* memory=std::malloc(sizeof(Tracker));
    return memory ? new(memory) Tracker(static_cast<unsigned>(rate)) : nullptr;
}
void connect(LV2_Handle handle,uint32_t index,void* buffer) noexcept {
    if(index<port::count)static_cast<Tracker*>(handle)->ports[index]=static_cast<float*>(buffer);
}
void activate(LV2_Handle handle) noexcept {
    auto& t=*static_cast<Tracker*>(handle);
    t.resting=t.fresh=true;
    t.meters={};
}
void run(LV2_Handle handle,uint32_t n) noexcept { static_cast<Tracker*>(handle)->run(n); }
void cleanup(LV2_Handle handle) noexcept {
    static_cast<Tracker*>(handle)->~Tracker();
    std::free(handle);
}
const LV2_Descriptor descriptor={port::uri,instantiate,connect,activate,run,nullptr,cleanup,nullptr};
}
#if defined(TRACKER_DESKTOP)
const LV2_Descriptor* trackerDescriptor(uint32_t index) {
#else
LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t index) {
#endif
    return index==0 ? &descriptor : nullptr;
}
