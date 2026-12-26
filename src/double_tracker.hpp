#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace dt {

// Choose once at reset. Original is retained for repeatable A/B comparisons.
enum class Tracking { original, adaptive };

// Units and ranges follow the listening experiment. No host port assumptions.
struct Controls {
    float timingMs = 14;       // 10..23
    float variationMs = 5;     // 0..7
    float detuneCt = 4;        // 0..9
    float touchPercent = 60;   // 0..130
};

// For the local test host. Inspect on the processing thread between calls.
struct Diagnostics {
    std::uint64_t hits = 0, fades = 0, deferredHits = 0, guardErrors = 0;
    std::uint64_t linkedHits = 0;
    unsigned decisionSamples = 0;
    float lastTouch = 0;
    float lastTargetMs = 0, lastSpreadScale = 0;
    double minReadSamples = 2048, maxReadSamples = 0;
    double maxDriftSamples = 0, maxSpeedError = 0, maxSpeedChange = 0;
};

class DoubleTracker {
public:
    // Call before audio starts. All storage belongs to this instance.
    bool reset(unsigned sampleRate, std::uint32_t seed, Controls initial,
               Tracking tracking = Tracking::original) noexcept;

    // Change the future random draws without flushing a sounding note.
    void reseed(std::uint32_t seed) noexcept;

    // Apply controls at the first sample. A zero-length call does nothing.
    // Input may alias either output. For n > 0 supply both outputs, distinct.
    void process(const float* input, float* dry, float* extra,
                 std::size_t n, Controls controls) noexcept;
    const Diagnostics& diagnostics() const noexcept { return stats_; }

private:
    struct Head {
        double base = 0, drift = 0;
        double delay() const noexcept { return base + drift; }
    };
    struct Gesture {
        float gain = 1, attack = 0, brightness = 0, slew = 0;
    };
#if defined(TRACKER_DESKTOP)
    static constexpr unsigned capacity = 8192; // up to 192 kHz
#else
    static constexpr unsigned capacity = 2048;
#endif
    std::array<float, capacity> ring_{};
    unsigned write_ = 0;
    double ms_ = 0;
    Controls params_{};
    Diagnostics stats_{};
    std::uint32_t timingRng_ = 1, pitchRng_ = 1, touchRng_ = 1;

    float low_ = 0, peak_ = 0, floor_ = 0;
    float lowCoeff_ = 0, peakRelease_ = 0, floorCoeff_ = 0;
    // Measure both the level of the preceding attack and the longer-term
    // playing level. Neither envelope is applied to the dry or wet audio.
    struct Dynamics {
        float recent = 0, release = 0, previous = 0, candidate = 0;
        float edgeLow = 0, edgePeak = 0, edgeBed = 0, edgeRelease = 0;
        float noise = 0, body = 0, bedCoeff = 0;
        unsigned elapsed = 0, quiet = 0;
        bool pending = false, linked = false;
    } dynamics_;
    bool adaptive_ = false;
    unsigned age_ = 0, rate_ = 0;
    unsigned muteFrames_ = 0, attackFrames_ = 0, levelFrames_ = 0, refractory_ = 0;
    double driftLimit_ = 0;
    float memory_ = 0, offset_ = 0;
    Head head_{}, old_{};
    double fade_ = 1, fadeStep_ = 0;
    bool pending_ = false, centre_ = false;

    float pitchTarget_ = 0, bodyPitch_ = 0;
    unsigned untilWander_ = 0;
    double speed_ = 0, attackCoeff_ = 0, sustainCoeff_ = 0;
    double pitchGoal_ = 0, pitchStep_ = 0;
    double lastSpeed_ = 0;

    Gesture touch_{}, goal_{};
    float touchDepth_ = 0, toneLow_ = 0, effort_ = 0;
    float touchCoeff_ = 0, accentRelease_ = 0;
    unsigned touchWait_ = 0, accentHold_ = 0;

    bool detect(float sample, bool fixed) noexcept;
    void onHit() noexcept;
    void changeHead(bool hit) noexcept;
    double pitchSpeed() noexcept;
    double advance(Head& head, double speed) noexcept;
    float read(double delay) noexcept;
    float articulate(float sample) noexcept;
};

} // namespace dt
