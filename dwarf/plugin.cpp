#include <lv2.h>
#include "double_tracker.hpp"
#include "stereo_field.hpp"
#include "output_stage.hpp"
#include "meters.hpp"
#define METER_URI "urn:plugarikehitys:double-tracker#meterFrame"
#define METER_COUNT (2+port::slots)
#define METER_PERIOD_MS 36
#include "meter_feed.h"
#include "instance_seed.hpp"
#include "state.h"
#include <cstdlib>
#include <new>
#include <cstring>

#if !defined(TRACKER_DEMO)
#include <atomic>
#if defined(__linux__)
#include <time.h>
#else
#include <chrono>
#endif
#endif

namespace dt {
#if defined(TRACKER_DEMO)
// One repeatable performance across web renders and parameter comparisons.
std::uint32_t nextVoiceSeed() noexcept { return 20261219u; }
#else
namespace {
// Use a different starting offset in separate plugin hosts. Initialise at
// module load, without a lazy local-static guard or a libstdc++ DSO on MOD.
std::uint32_t offset() noexcept {
#if defined(__linux__)
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC,&t);
    return static_cast<std::uint32_t>(t.tv_nsec) ^ (static_cast<std::uint32_t>(t.tv_sec)*0x9e3779b9u);
#else
    return static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
#endif
}
std::atomic<std::uint32_t> next{offset()};
}
std::uint32_t nextVoiceSeed() noexcept {
    // An odd stride visits all positive 31-bit LV2 atom:Int values.
    std::uint32_t seed;
    do {
        seed=next.fetch_add(0x5e3779b9u,std::memory_order_relaxed)&0x7fffffffu;
    } while (!seed);
    return seed;
}
#endif
} // namespace dt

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
    MeterFeed panel{};
    unsigned rate;
    std::uint32_t seed=dt::nextVoiceSeed();
    LV2_URID seedKey=0, atomInt=0;
    void setSeed(std::uint32_t value) noexcept {
        if (value && value!=seed) {
            seed=value;
            voice.reseed(seed);
        }
    }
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
        voice.reset(rate,seed,s.voice,dt::Tracking::adaptive);
        stereo.reset(rate,s.stereo);
        output.reset(rate,s.output);
        mix=s.mix;
        mono=s.mono;
        wet=fresh ? 1 : 0;
        resting=false;
    }
    template<bool metering>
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
        output.fadeDouble(dry,r,n,s.output);
        const bool moving=mix!=s.mix;
        const bool scaleSide=mix>.5 || s.mix>.5;
        const double sideGain=s.mix>.5 ? (1-s.mix)/s.mix : 1;
        for(unsigned i=0;i<n;++i) {
            if(moving)mix=approach(mix,s.mix,mixStep);
            const double d=std::max(-1e20,std::min(1e20,double(dry[i])));
            const double y=r[i];
            if(metering) {
                dryMeter[i]=static_cast<float>(std::min(1.,2*(1-mix))*d);
                extraMeter[i]=static_cast<float>(std::min(1.,2*mix)*y);
            }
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
            if(!metering) {
                std::copy_n(l,n,a);
                std::copy_n(r,n,b);
                return;
            }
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
            if(metering)meters.sample(rate,dryMeter[i],extraMeter[i],left,right);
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
        const bool wasActive=panel.active;
        meter_begin(&panel,n);
        if(wasActive && !panel.active)meters={};
        if(n && ports[port::in] && ports[port::out_l] && ports[port::out_r]) {
            const Settings s=read();
            for(unsigned pos=0;pos<n;) {
                const unsigned k=std::min(n-pos,block);
                const float* in=ports[port::in]+pos;
                float* left=ports[port::out_l]+pos;
                float* right=ports[port::out_r]+pos;
                if(panel.active)process<true>(in,left,right,k,s);
                else process<false>(in,left,right,k,s);
                pos+=k;
                fresh=false;
            }
        }
        if(!panel.managed || panel.due || !panel.active)meters.write(ports);
        if(panel.due) {
            float levels[METER_COUNT];
            meters.snapshot(levels);
            meter_send(&panel,levels);
        }
    }
};
LV2_Handle instantiate(const LV2_Descriptor*,double rate,const char*,const LV2_Feature* const* features) noexcept {
#if defined(TRACKER_DESKTOP)
    if (!(rate >= 44100 && rate <= 192000)) return nullptr;
#else
    if(rate!=44100 && rate!=48000)return nullptr;
#endif
    void* memory=std::malloc(sizeof(Tracker));
    if(!memory)return nullptr;
    auto* p=new(memory) Tracker(static_cast<unsigned>(rate));
    meter_init(&p->panel,rate,features);
    for (auto f=features; f && *f; ++f) {
        if (std::strcmp((*f)->URI,LV2_URID__map)) continue;
        const auto* map=static_cast<const LV2_URID_Map*>((*f)->data);
        if (map && map->map) {
            p->seedKey=map->map(map->handle,"urn:plugarikehitys:double-tracker#voiceSeed");
            p->atomInt=map->map(map->handle,LV2_ATOM__Int);
        }
        break;
    }
    return p;
}
void connect(LV2_Handle handle,uint32_t index,void* buffer) noexcept {
    auto* p=static_cast<Tracker*>(handle);
    if(index<port::count)p->ports[index]=static_cast<float*>(buffer);
    else if(index==port::count)p->panel.request=static_cast<const LV2_Atom_Sequence*>(buffer);
    else if(index==port::count+1)p->panel.notify=static_cast<LV2_Atom_Sequence*>(buffer);
}
void activate(LV2_Handle handle) noexcept {
    auto& t=*static_cast<Tracker*>(handle);
    t.resting=t.fresh=true;
    t.meters={};
    meter_reset(&t.panel);
}
void run(LV2_Handle handle,uint32_t n) noexcept { static_cast<Tracker*>(handle)->run(n); }
void cleanup(LV2_Handle handle) noexcept {
    static_cast<Tracker*>(handle)->~Tracker();
    std::free(handle);
}
// Save the starting seed, not the current positions of the three RNGs.
// State restoration is an instantiation-class operation (not threadSafeRestore).
LV2_State_Status saveSeed(LV2_Handle handle,LV2_State_Store_Function store,
                           LV2_State_Handle context,uint32_t,const LV2_Feature* const*) {
    const auto& t=*static_cast<Tracker*>(handle);
    if (!t.seedKey || !t.atomInt) return LV2_STATE_ERR_NO_FEATURE;
    const auto seed=static_cast<std::int32_t>(t.seed);
    return store(context,t.seedKey,&seed,sizeof(seed),t.atomInt,LV2_STATE_IS_POD|LV2_STATE_IS_PORTABLE);
}
LV2_State_Status restoreSeed(LV2_Handle handle,LV2_State_Retrieve_Function get,
                              LV2_State_Handle context,uint32_t,const LV2_Feature* const*) {
    auto& t=*static_cast<Tracker*>(handle);
    if (!t.seedKey || !t.atomInt) return LV2_STATE_ERR_NO_FEATURE;
    size_t bytes=0;
    uint32_t type=0,flags=0;
    const auto* data=get(context,t.seedKey,&bytes,&type,&flags);
    if (!data) return LV2_STATE_SUCCESS; // pre-seed board, retain this instance's seed
    std::int32_t seed=0;
    if (type!=t.atomInt || bytes!=sizeof(seed)) return LV2_STATE_ERR_BAD_TYPE;
    std::memcpy(&seed,data,sizeof(seed));
    if (seed<=0) return LV2_STATE_ERR_BAD_TYPE;
    t.setSeed(static_cast<std::uint32_t>(seed));
    return LV2_STATE_SUCCESS;
}
const void* extensions(const char* uri) {
    static const LV2_State_Interface state={saveSeed,restoreSeed};
    return uri && !std::strcmp(uri,LV2_STATE__interface) ? &state : nullptr;
}
const LV2_Descriptor descriptor={port::uri,instantiate,connect,activate,run,nullptr,cleanup,extensions};
}
#if defined(TRACKER_DESKTOP) || defined(TRACKER_DEMO)
void trackerSetSeed(LV2_Handle instance,std::uint32_t seed) noexcept {
    static_cast<Tracker*>(instance)->setSeed(seed);
}
#endif
#if defined(TRACKER_DESKTOP)
const LV2_Descriptor* trackerDescriptor(uint32_t index) {
#else
LV2_SYMBOL_EXPORT const LV2_Descriptor* lv2_descriptor(uint32_t index) {
#endif
    return index==0 ? &descriptor : nullptr;
}
