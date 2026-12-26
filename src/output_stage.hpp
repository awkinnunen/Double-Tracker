#pragma once
#include <cstddef>

namespace dt {

// Process the voice difference first and set width/output after StereoField.
struct OutputControls {
    float width = 65;       // % of the existing Side, 0..150
    float hfHz = 5500;      // 2000..16000 or 20000 = Off
    float hfFade = 9;       // Stored 0..12: 0..100% of the upper double removed
    float outputDb = 0;     // -12..+6
    bool active = true;
    bool mono = false;
};

class OutputStage {
public:
    bool reset(unsigned rate, OutputControls initial = {}) noexcept;
    void fadeDouble(const float* dry, float* extra, std::size_t n,
                    OutputControls controls) noexcept;
    // In place on distinct L/R buffers. Keep the original mono input for bypass.
    void process(const float* dry, float* left, float* right, std::size_t n,
                 OutputControls controls) noexcept;

private:
    double i1_=0, i2_=0;
    struct Params {
        double width=1, corner=0, root=1, gain=1, wet=1, stereo=1;
    } current_, target_;
    double warp_=0, speed_=0, switchSpeed_=0, lastHz_=0;
    double lastOutput_=0, lastFix_=0;
    void set(OutputControls p) noexcept;
};
} // namespace dt
