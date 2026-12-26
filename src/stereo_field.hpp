#pragma once

#include <cstddef>

namespace dt {

// Local listening controls. The input pair is the unmodified B output.
struct StereoControls {
    float bassHz = 200;           // 0 = full bypass of the crossover, or 40..400
    float bodyPercent = 200;      // 0..300, 100 is neutral
    bool mono = false;            // monitor after processing
    bool reference = false;       // temporarily hear B with both controls bypassed
};

class StereoField {
public:
    bool reset(unsigned sampleRate, StereoControls initial = {}) noexcept;
    // May run in place over (dry, double) after DoubleTracker::process.
    // Output buffers must be distinct. Set controls on block boundaries.
    void process(const float* dry, const float* extra, float* left, float* right,
                 std::size_t n, StereoControls controls) noexcept;

private:
    struct Svf {
        double s1 = 0, s2 = 0;
        double band(double x, double g, double k, double a, double& high) noexcept;
    };
    struct Slew {
        double value = 0, target = 0;
        double tick(double coeff) noexcept;
    };
    void set(StereoControls controls) noexcept;

    Svf phase_, high1_, high2_, body_;
    Slew cross_, active_, amount_, monitor_, processed_;
    double warp_ = 0, bodyG_ = 0, bodyA_ = 0, lastCut_ = 0;
    double freqSlew_ = 0, mixSlew_ = 0;
};

} // namespace dt
