#include "output_stage.hpp"
#include <algorithm>
#include <cmath>

namespace dt {
namespace {
constexpr double k=1.4142135623730950488;
double clean(double x) noexcept { return std::abs(x)<1e-26 ? 0. : x; }
double safe(float x) noexcept {
    return std::isfinite(x) ? std::clamp(double(x),-1e20,1e20) : 0.;
}
void ease(double& value,double goal,double coeff) noexcept {
    double d=goal-value;
    value=std::abs(d)<1e-10 ? goal : value+coeff*d;
}
}

// RBJ-compatible high shelf (S=1), factored into a trapezoidal state
// variable filter. A = 10^(dB/40), g = sqrt(A)*tan(pi*fc/fs).
double OutputStage::Shelf::tick(double input,double g,double a) noexcept {
    const double hp=(input-(k+g)*i1-i2)/(1+g*(k+g));
    const double bp=g*hp+i1;
    i1=clean(bp+g*hp);
    i2=clean(i2+2*g*bp);
    return input+(a-1)*((a+1)*hp+k*bp);
}

void OutputStage::set(OutputControls p) noexcept {
    const bool off=!std::isfinite(p.hfHz) || p.hfHz>=20000;
    const double hz=off ? (lastHz_>0 ? lastHz_ : OutputControls{}.hfHz) : std::clamp(double(p.hfHz),2000.,16000.);
    const double fix=off ? 0. : std::clamp(safe(p.hfDb),0.,12.);
    const double output=std::clamp(safe(p.outputDb),-12.,6.);
    if (hz!=lastHz_) {
        target_.corner=std::tan(hz*warp_);
        lastHz_=hz;
    }
    if (fix!=lastFix_) {
        target_.root=std::exp(fix*(2.302585092994046/80));
        lastFix_=fix;
    }
    if (output!=lastOutput_) {
        target_.gain=std::exp(output*(2.302585092994046/20));
        lastOutput_=output;
    }
    target_.width=std::isfinite(p.width) ? std::clamp(.01*p.width,0.,1.5) : 1;
    target_.wet=p.active ? 1 : 0;
    target_.stereo=p.mono ? 0 : 1;
}

bool OutputStage::reset(unsigned rate,OutputControls p) noexcept {
    *this=OutputStage{};
#if defined(TRACKER_DESKTOP)
    if (!(rate >= 44100 && rate <= 192000)) return false;
#else
    if (rate!=44100 && rate!=48000) return false;
#endif
    warp_=3.14159265358979323846/rate;
    speed_=1-std::exp(-1/(.012*rate));
    switchSpeed_=1-std::exp(-1/(.005*rate));
    set(p);
    current_=target_;
    return true;
}

void OutputStage::process(const float* dry,float* left,float* right,std::size_t n,
                          OutputControls controls) noexcept {
    if (!n || !warp_) return;
    set(controls);
    auto& p=current_;
    const bool settled=p.width==target_.width && p.corner==target_.corner
        && p.root==target_.root && p.gain==target_.gain
        && p.wet==target_.wet && p.stereo==target_.stereo;
    // Use the same divisions and rounding as the moving filters. In
    // particular, avoid replacing the high-pass divisions with reciprocals.
    double a=p.root*p.root, invA=1/a, midG=p.corner*p.root, sideG=p.corner/p.root;
    // Settled stereo has no dry contribution. Keep the two high-pass
    // histories running, using exactly the same gains and coefficients.
    if (settled && p.wet==1 && p.stereo==1 &&
        (p.root!=1 || p.width!=1 || p.gain!=1)) {
        const double gain=p.gain, width=p.width;
        for (std::size_t i=0;i<n;++i) {
            const double l=safe(left[i]), r=safe(right[i]);
            const double mid=gain*mid_.tick(.5*(l+r),midG,a);
            const double side=gain*side_.tick(.5*(l-r)*width,sideG,invA);
            left[i]=static_cast<float>(mid+side);
            right[i]=static_cast<float>(mid-side);
        }
        return;
    }
    for (std::size_t i=0;i<n;++i) {
        if (!settled) {
            ease(p.width,target_.width,speed_);
            ease(p.corner,target_.corner,speed_);
            ease(p.root,target_.root,speed_);
            ease(p.gain,target_.gain,speed_);
            ease(p.wet,target_.wet,switchSpeed_);
            ease(p.stereo,target_.stereo,switchSpeed_);
            a=p.root*p.root;
            invA=1/a;
            midG=p.corner*p.root;
            sideG=p.corner/p.root;
        }
        const double x=safe(dry[i]),l=safe(left[i]),r=safe(right[i]);
        const double m=mid_.tick(.5*(l+r),midG,a);
        const double s=side_.tick(.5*(l-r)*p.width,sideG,invA);
        // Keep both filters warm even during a true dry bypass.
        if (p.wet==0) {
            left[i]=right[i]=static_cast<float>(x);
        } else if (p.wet==1 && p.stereo==1 && p.root==1 && p.width==1 && p.gain==1) {
            left[i]=static_cast<float>(l);
            right[i]=static_cast<float>(r);
        } else {
            const double mid=(1-p.wet)*x+p.wet*p.gain*m;
            const double side=p.wet*p.stereo*p.gain*s;
            left[i]=static_cast<float>(mid+side);
            right[i]=static_cast<float>(mid-side);
        }
    }
}
} // namespace dt
