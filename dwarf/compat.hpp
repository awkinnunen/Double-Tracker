#pragma once
// The Bootlin GCC 6 libstdc++ predates std::clamp. The ARM build substitutes
// only qualified three-argument calls in temporary copies of the shared DSP.
template<class T> constexpr T dtClamp(T x,T lo,T hi) noexcept {
    return x < lo ? lo : x > hi ? hi : x;
}
