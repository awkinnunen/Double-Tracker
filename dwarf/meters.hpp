#pragma once
#include "ports.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

// One 24-bit integer fits exactly in an LV2 float. Each slot contains three
// time-aligned 6 ms peak pairs, newest in the low byte. Only the completed
// slot, cursor and correlation change every 18 ms. No GUI clock in the DSP.
class Meters {
    struct Energy {
        double ll=0,rr=0,lr=0;
        void add(double l,double r) noexcept { ll+=l*l; rr+=r*r; lr+=l*r; }
    };
    Energy current_{},window_[5]{};
    unsigned phase_=0,bin_=0,next_=0;
    float dry_=0,extra_=0;
    std::uint32_t packet_=0;
    float history_[port::slots]{}, correlation_=0;
    unsigned cursor_=0;
    static unsigned code(float p) noexcept {
        // Square-root compression gives quiet plucks more than one division.
        return static_cast<unsigned>(std::sqrt(std::min(p,1.f))*15.f+.5f);
    }
public:
    void sample(unsigned rate,float dry,float extra,float left,float right) noexcept {
        dry_=std::max(dry_,std::abs(dry));
        extra_=std::max(extra_,std::abs(extra));
        current_.add(left,right);
        phase_+=1000;
        if (phase_<rate*6) return;
        phase_-=rate*6;
        packet_=(packet_<<8) | (code(dry_)<<4) | code(extra_);
        dry_=extra_=0;
        if (++bin_!=3) return;
        bin_=0;
        window_[next_%5]=current_;
        current_={};
        Energy sum{};
        for (auto e:window_) { sum.ll+=e.ll; sum.rr+=e.rr; sum.lr+=e.lr; }
        const double denom=std::sqrt(sum.ll*sum.rr);
        correlation_=denom>1e-14 ? static_cast<float>(std::max(-1.,std::min(1.,sum.lr/denom))) : 0;
        const unsigned slot=next_;
        history_[slot]=static_cast<float>(packet_);
        next_=(next_+1)%port::slots;
        // Do not generate continuous monitor traffic during silence.
        bool live=packet_!=0;
        for(float p:history_)live=live||p!=0;
        if(live)cursor_=next_;
        packet_=0;
    }
    void snapshot(float* v) const noexcept {
        v[0]=correlation_;
        v[1]=static_cast<float>(cursor_);
        std::copy_n(history_,port::slots,v+2);
    }
    void write(float* const* ports) const noexcept {
        if(auto* p=ports[port::correlation])*p=correlation_;
        if(auto* p=ports[port::head])*p=static_cast<float>(cursor_);
        for(unsigned j=0;j<port::slots;++j)
            if(auto* p=ports[port::trace_0+j])*p=history_[j];
    }
};
