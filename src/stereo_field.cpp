#include "stereo_field.hpp"

#include <algorithm>
#include <cmath>

namespace dt {
namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double butter = 1.4142135623730950488;
constexpr double bodyHz = 250, bodyK = 1; // Q = 1

double clean(double x) noexcept {
    return std::abs(x)<1e-26 ? 0 : x;
}
double sample(float x) noexcept {
    return std::isfinite(x) ? std::clamp(double(x),-1e20,1e20) : 0.;
}
} // namespace

// Trapezoidal state variable filter. Two integrator states remain valid
// when the corner frequency changes during a sustained note.
double StereoField::Svf::band(double x, double g, double k, double a, double& high) noexcept {
    high = (x - (k + g)*s1 - s2)*a;
    const double bp = g*high + s1;
    s1 = clean(bp + g*high);
    s2 = clean(s2 + 2*g*bp);
    return bp;
}

double StereoField::Slew::tick(double coeff) noexcept {
    const double d = target - value;
    value = std::abs(d)<1e-10 ? target : value + coeff*d;
    return value;
}

void StereoField::set(StereoControls p) noexcept {
    const bool enabled = std::isfinite(p.bassHz) && p.bassHz>0;
    // Keep the last valid crossover running through Off and reference.
    const double cut = enabled ? std::clamp(double(p.bassHz),40.,400.) : lastCut_;
    if (cut != lastCut_ || cross_.target == 0) {
        lastCut_ = cut;
        cross_.target = std::tan(warp_ * cut);
    }
    active_.target = enabled ? 1 : 0;
    amount_.target = std::isfinite(p.bodyPercent) ? std::clamp(.01*p.bodyPercent,0.,3.)-1 : 0;
    monitor_.target = p.mono ? 0 : 1;
    processed_.target = p.reference ? 0 : 1;
}

bool StereoField::reset(unsigned rate, StereoControls initial) noexcept {
    *this = StereoField{};
#if defined(TRACKER_DESKTOP)
    if (!(rate >= 44100 && rate <= 192000)) return false;
#else
    if (rate!=44100 && rate!=48000) return false;
#endif
    warp_ = pi / rate;
    bodyG_ = std::tan(warp_*bodyHz);
    bodyA_ = 1/(1+bodyG_*(bodyK+bodyG_));
    freqSlew_ = 1-std::exp(-1/(.012*rate));
    mixSlew_ = 1-std::exp(-1/(.005*rate));
    lastCut_ = StereoControls{}.bassHz;
    set(initial);
    for (Slew* param : {&cross_,&active_,&amount_,&monitor_,&processed_})
        param->value = param->target;
    return true;
}

void StereoField::process(const float* dry, const float* extra, float* left, float* right,
                          std::size_t n, StereoControls controls) noexcept {
    if (!n || !warp_) return;
    set(controls);
    // All five slews snap to their exact targets. On a settled block the
    // filter integrators still run, but their coefficients are constant.
    const bool settled = cross_.value==cross_.target && active_.value==active_.target
        && amount_.value==amount_.target && processed_.value==processed_.target
        && monitor_.value==monitor_.target;
    double g=cross_.value, on=active_.value, width=amount_.value;
    double mix=processed_.value, stereo=monitor_.value;
    double a=1/(1+g*(butter+g));
    for (std::size_t i=0; i<n; ++i) {
        const double x=sample(dry[i]), y=sample(extra[i]);
        const double side=.5*(x-y);
        if (!settled) {
            g=cross_.tick(freqSlew_);
            a=1/(1+g*(butter+g));
            on=active_.tick(mixSlew_);
            width=amount_.tick(freqSlew_);
            mix=processed_.tick(mixSlew_);
            stereo=monitor_.tick(mixSlew_);
        }

        // AP2 = LP4 + HP4, both branches matched at the same frequency.
        // On the left this is AP2(x). On the right subtract HP4(x-y)
        // to get LP4(x) + HP4(y). Only dry contributes to the common low.
        double unused, h1, h2;
        const double ap=x - 2*butter*phase_.band(x,g,butter,a,unused);
        high1_.band(side,g,butter,a,h1);
        high2_.band(h1,g,butter,a,h2);
        const double upperSide=side + on*(h2-side);
        const double delta=bodyK*body_.band(upperSide,bodyG_,bodyK,bodyA_,unused);
        if (stereo==1 && (mix==0 || (on==0 && width==0))) {
            left[i]=static_cast<float>(x);
            right[i]=static_cast<float>(y);
            continue;
        }
        const double mid=.5*(x+y) + mix*on*(ap-h2-.5*(x+y));
        const double outSide=stereo*(side + mix*(upperSide-side + width*delta));
        left[i]=static_cast<float>(mid+outSide);
        right[i]=static_cast<float>(mid-outSide);
    }
}

} // namespace dt
