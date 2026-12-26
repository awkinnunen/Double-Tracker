#include "double_tracker.hpp"

#include <algorithm>
#include <cmath>

namespace dt {
namespace {

float clean(float x) noexcept {
    return std::abs(x) < 1e-25f ? 0.f : x;
}

Controls bounded(Controls c) noexcept {
    auto limit = [](float x, float lo, float hi) {
        return std::isfinite(x) ? std::clamp(x, lo, hi) : lo;
    };
    return {limit(c.timingMs, 10, 23), limit(c.variationMs, 0, 7),
            limit(c.detuneCt, 0, 9), limit(c.touchPercent, 0, 130)};
}

// Three separate, deterministic xorshift32 streams. No shared generator.
float draw(std::uint32_t& s) noexcept {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return static_cast<float>(s >> 8) * (1.f / 8388608.f) - 1.f;
}

double smooth(double t) noexcept {
    return t * t * (3 - 2 * t);
}

float gain(float db) noexcept {
    return std::exp(db * 0.115129255f);
}

} // namespace

void DoubleTracker::reseed(std::uint32_t seed) noexcept {
    auto stream = [seed](std::uint32_t salt) {
        const auto s = seed ^ salt;
        return s ? s : 1u;
    };
    timingRng_ = stream(0);
    pitchRng_ = stream(0x9e3779b9u);
    touchRng_ = stream(0xf356917eu);
}

bool DoubleTracker::reset(unsigned rate, std::uint32_t seed, Controls initial,
                          Tracking tracking) noexcept {
    *this = DoubleTracker{};
#if defined(TRACKER_DESKTOP)
    if (!(rate >= 44100 && rate <= 192000)) return false;
#else
    if (rate != 44100 && rate != 48000) return false;
#endif
    ms_ = rate / 1000.;
    // age_ and quiet count whole frames. Preserve the old strict '< ms'
    // boundaries at fractional frame counts (in particular at 44.1 kHz).
    rate_ = rate;
    muteFrames_ = static_cast<unsigned>(std::ceil(16 * ms_));
    attackFrames_ = static_cast<unsigned>(std::ceil(22 * ms_));
    levelFrames_ = static_cast<unsigned>(std::ceil(23 * ms_));
    refractory_ = static_cast<unsigned>(std::ceil(45 * ms_));
    driftLimit_ = 1.3 * ms_;
    params_ = bounded(initial);
    reseed(seed);
    auto lag = [this](double tauMs) { return 1 - std::exp(-1 / (ms_ * tauMs)); };
    lowCoeff_ = static_cast<float>(lag(0.20));
    peakRelease_ = static_cast<float>(1 - lag(23));
    floorCoeff_ = static_cast<float>(lag(12));
    adaptive_ = tracking == Tracking::adaptive;
    dynamics_.release = static_cast<float>(1 - lag(590));
    dynamics_.edgeRelease = static_cast<float>(1 - lag(14));
    dynamics_.bedCoeff = static_cast<float>(lag(.85));
    dynamics_.noise = .002f; // Short start-up floor before the noise estimate settles.
    attackCoeff_ = lag(6);
    sustainCoeff_ = lag(43);
    accentRelease_ = static_cast<float>(1 - lag(33));
    touchCoeff_ = static_cast<float>(lag(5));
    touchDepth_ = params_.touchPercent * .01f;
    head_.base = params_.timingMs * ms_;
    age_ = rate;
    return true;
}

bool DoubleTracker::detect(float x, bool fixed) noexcept {
    // Emphasise the pluck, but leave weight for a round, dark attack.
    // A peak hold with exponential release spans the valleys of low notes.
    low_ = clean(low_ + lowCoeff_ * (x - low_));
    const float energy = std::abs(x - low_) + .20f * std::abs(x);
    peak_ = clean(std::max(energy, peak_ * peakRelease_));
    floor_ = clean(floor_ + floorCoeff_ * (peak_ - floor_));
    const bool rising = energy >= peak_ && energy > 2.15f * floor_;
    if (!adaptive_) return !fixed && age_ >= refractory_ && rising && energy > .0085f;

    // A second high-pass branch can reveal a short muted pick above a
    // still-ringing fundamental. Its threshold follows its own noise bed.
    auto& d = dynamics_;
    const float hp = x - low_;
    d.edgeLow = clean(d.edgeLow + lowCoeff_ * (hp - d.edgeLow));
    const float edge = std::abs(hp - d.edgeLow);
    d.edgePeak = clean(std::max(edge, d.edgePeak * d.edgeRelease));
    d.edgeBed = clean(d.edgeBed + floorCoeff_ * (d.edgePeak - d.edgeBed));
    const float level = std::max(energy, .36f * std::abs(x));
    d.recent = clean(std::max(level, d.recent * d.release));
    // A real gap can be much shorter than the envelope release needed for
    // a low open string. Clear only the short-term masks after a mute.
    d.noise = clean(d.noise + d.bedCoeff * (edge - d.noise));
    d.body = clean(d.body + d.bedCoeff * (std::abs(low_) - d.body));
    const bool background = d.noise < .00065f && d.body < d.noise;
    if (background || level < std::max(.000018f, .003f * d.recent)) {
        // A short valley of a quiet low E can resemble noise for over 12 ms.
        if (d.quiet < muteFrames_) ++d.quiet;
        if (d.quiet >= muteFrames_) {
            const float bed = 2.1f * d.noise;
            peak_ = std::min(peak_, bed);
            floor_ = std::min(floor_, bed);
            d.edgePeak = std::min(d.edgePeak, bed);
            d.edgeBed = std::min(d.edgeBed, bed);
        }
    } else {
        d.quiet = 0;
    }
    if (age_ < levelFrames_) d.previous = std::max(d.previous, level);
    if (fixed) {
        d.pending = false;
        return false;
    }
    if (!d.pending) {
        // Neither onset test can pass while both peak holds are decaying.
        if (age_ < refractory_ || (!rising && edge < d.edgePeak)) return false;
        const float minimum = std::max({.00085f, .060f * d.recent, 5.f * d.noise});
        // A ringing low string can dominate the full-band floor. In that
        // case require a new edge relative to the much quieter upper band.
        const bool ringing = floor_ > 12.f * d.edgeBed;
        const float edgeMin = ringing ? std::max(.00085f, .010f * d.recent) : minimum;
        const bool pick = edge >= d.edgePeak && edge > std::max(edgeMin, 3.8f * d.edgeBed);
        if (!pick && !(rising && energy > minimum)) return false;
        d.elapsed = 0;
        d.candidate = level;
        d.pending = true;
    } else {
        ++d.elapsed;
        d.candidate = std::max(d.candidate, level);
    }

    // Hearing a stroke and moving the tap are separate decisions. Give a
    // soft onset a little time to grow, entirely inside the existing delay.
    // A following quiet phrase establishes its own reference immediately.
    const double gap = (age_ - d.elapsed) / ms_;
    const double recovery = smooth(std::clamp((gap - 145.) / 325., 0., 1.));
    const double boundary = .66 * (1 - recovery) * d.previous;
    const double earliest = std::min(head_.delay(), (params_.timingMs - params_.variationMs) * ms_);
    const double available = std::min(3.5 * ms_, earliest - 2.2 * ms_);
    if (d.candidate < boundary && d.elapsed < available) return false;
    d.linked = d.candidate < boundary;
    d.previous = d.candidate;
    d.pending = false;
    stats_.decisionSamples = d.elapsed;
    return true;
}

void DoubleTracker::onHit() noexcept {
    // Correlated timing errors. Short intervals reduce their range.
    const double t = std::clamp((age_ / ms_ - 45) / 155, 0., 1.);
    stats_.lastSpreadScale = static_cast<float>(.22 + .78 * smooth(t));
    const float next = std::clamp(.52f * memory_ + .88f * draw(timingRng_), -1.f, 1.f);
    ++stats_.hits;
    age_ = 0;
    if (dynamics_.linked) {
        ++stats_.linkedHits;
        stats_.lastSpreadScale = 0;
        stats_.lastTargetMs = static_cast<float>(head_.base / ms_);
    } else {
        memory_ = next;
        offset_ = memory_ * stats_.lastSpreadScale;
        changeHead(true);
    }

    effort_ = draw(touchRng_);
    // Re-articulate the wet path when its transient arrives, not at dry onset.
    touchWait_ = static_cast<unsigned>(std::max(1., head_.delay() - stats_.decisionSamples - 2 * ms_));
    // Keep the ongoing pitch trajectory under a light intervening stroke.
    if (dynamics_.linked) return;
    pitchTarget_ = .83f * draw(pitchRng_) + .17f * effort_;
    bodyPitch_ = .82f * draw(pitchRng_);
    untilWander_ = static_cast<unsigned>(ms_ * (360 + 145 * draw(pitchRng_)));
}

void DoubleTracker::changeHead(bool hit) noexcept {
    const double requested = (params_.timingMs + params_.variationMs * offset_) * ms_;
    const Head next{requested, (hit || centre_) ? 0. : head_.drift};
    // Reserve room for the delayed attack and the interpolator on BOTH taps.
    const double budget = std::min(head_.delay(), next.delay()) - ms_ - 3 - stats_.decisionSamples;
    if (hit && (fade_ < 1 || budget < ms_)) {
        // An automation fade is already audible, or we are too close to the
        // write head. Keep that trajectory. Never open a third tap.
        ++stats_.deferredHits;
        if (fade_ < 1) {
            const double left = std::min(old_.delay(), head_.delay()) - ms_ - 3 - stats_.decisionSamples;
            if (left >= ms_) fadeStep_ = std::max(fadeStep_, (1 - fade_) / left);
        }
    } else {
        if (std::abs(next.delay() - head_.delay()) > 1e-8) {
            old_ = head_;
            fade_ = 0;
            fadeStep_ = 1 / (hit ? std::min(5.5 * ms_, budget) : 14 * ms_);
            ++stats_.fades;
        }
        head_ = next;
        pending_ = centre_ = false;
    }
    stats_.lastTargetMs = static_cast<float>(head_.base / ms_);
}

double DoubleTracker::pitchSpeed() noexcept {
    if (stats_.hits == 0) return 0;
    if (--untilWander_ == 0) {
        bodyPitch_ = .42f * draw(pitchRng_);
        untilWander_ = static_cast<unsigned>(ms_ * (415 + 205 * draw(pitchRng_)));
    }
    const bool attack = !dynamics_.linked && age_ < attackFrames_;
    const double goal = (attack ? pitchTarget_ : bodyPitch_) * params_.detuneCt;
    // exp2(cents / 1200) - 1 to third order, |cents| <= 9.
    // Recompute only on a new gesture, attack/sustain change or automation.
    // The trajectory itself still advances every sample.
    if (goal != pitchGoal_) {
        pitchGoal_ = goal;
        const double a = goal * (0.6931471805599453 / 1200);
        pitchStep_ = a * (1 + a * (.5 + a / 6));
    }
    speed_ += (attack ? attackCoeff_ : sustainCoeff_) * (pitchStep_ - speed_);
    if (std::abs(speed_) < 1e-15) speed_ = 0;
    return speed_;
}

double DoubleTracker::advance(Head& h, double speed) noexcept {
    // Positive pitch reads faster. Ease outward motion to zero near either
    // drift limit. Inward motion always remains possible, even on a long note.
    const double outward = speed > 0 ? -h.drift : h.drift;
    if (outward > .5 * driftLimit_)
        speed *= 1 - smooth(std::min(1., 2 * (outward / driftLimit_) - 1));
    h.drift -= speed;
    stats_.maxDriftSamples = std::max(stats_.maxDriftSamples, std::abs(h.drift));
    stats_.maxSpeedError = std::max(stats_.maxSpeedError, std::abs(speed));
    return speed;
}

float DoubleTracker::read(double delay) noexcept {
    // Four-point cubic Hermite on samples ordered from recent to older.
    stats_.minReadSamples = std::min(stats_.minReadSamples, delay);
    stats_.maxReadSamples = std::max(stats_.maxReadSamples, delay);
    if (!(delay >= 2 && delay <= capacity - 3)) {
        ++stats_.guardErrors;
        return 0;
    }
    const auto whole = static_cast<unsigned>(delay);
    const float f = static_cast<float>(delay - whole);
    const unsigned i = write_ - whole;
    const float b = ring_[i & (capacity - 1)];
    if (f == 0) return b;
    const float a = ring_[(i + 1) & (capacity - 1)];
    const float c = ring_[(i - 1) & (capacity - 1)];
    const float d = ring_[(i - 2) & (capacity - 1)];
    return b + .5f * f * (c - a + f * (2*a - 5*b + 4*c - d + f * (3*(b-c) + d-a)));
}

float DoubleTracker::articulate(float x) noexcept {
    if (touchWait_ && --touchWait_ == 0) {
        // Actual pick energy contributes to a mostly independent gesture.
        const float strength = std::clamp((peak_ - .13f) * 5, -1.f, 1.f);
        float u = .90f * effort_ + .10f * strength;
        if (adaptive_) {
            const auto& d = dynamics_;
            const float ratio = std::min(1.f, d.previous / std::max(.0001f, d.recent));
            const float weight = d.linked ? .25f * ratio : ratio;
            // Softer strokes receive less random accent and a softer edge.
            // No gate: every sample still travels through the delay.
            u = (.30f + .42f * weight) * effort_ + .73f * weight - .45f;
        }
        stats_.lastTouch = u;
        goal_.gain = gain(1.2f * u);
        goal_.attack = gain(2.5f * u) - 1;
        goal_.brightness = gain(2.f * u) - 1;
        // Softer notes settle more slowly. Keep the start of the note intact.
        goal_.slew = static_cast<float>(1 / (ms_ * (2.75 - 2.25 * u)));
        accentHold_ = static_cast<unsigned>(20 * ms_);
    }
    if (accentHold_) --accentHold_;
    else goal_.attack = clean(goal_.attack * accentRelease_);

    auto ease = [this](float& y, float target) {
        y = clean(y + goal_.slew * (target - y));
    };
    ease(touch_.gain, goal_.gain);
    ease(touch_.attack, goal_.attack);
    ease(touch_.brightness, goal_.brightness);
    const float depth = params_.touchPercent * .01f;
    touchDepth_ += touchCoeff_ * (depth - touchDepth_);
    if (std::abs(depth - touchDepth_) < 1e-5f) touchDepth_ = depth;
    toneLow_ = clean(toneLow_ + lowCoeff_ * (x - toneLow_));
    const float coloured = x + touch_.brightness * (x - toneLow_);
    const float y = coloured * touch_.gain * (1 + touch_.attack);
    return clean(x + touchDepth_ * (y - x));
}

void DoubleTracker::process(const float* input, float* dry, float* extra,
                            std::size_t n, Controls controls) noexcept {
    if (!n || !ms_) return;
    const auto p = bounded(controls);
    if (p.detuneCt == 0 && params_.detuneCt != 0) centre_ = true;
    if (p.timingMs != params_.timingMs || p.variationMs != params_.variationMs || centre_)
        pending_ = true;
    params_ = p;
    const bool fixed = p.variationMs == 0 && p.detuneCt == 0 && p.touchPercent == 0;

    for (std::size_t i = 0; i < n; ++i) {
        const float in = std::isfinite(input[i]) ? input[i] : 0;
        dry[i] = in;
        // Preserve the dry path even if a broken source emits extreme finite
        // values. Keep arithmetic in the wet interpolator away from overflow.
        const float x = clean(std::clamp(in, -1e20f, 1e20f));
        ring_[write_] = x;
        // Keep the envelope warm across automation. In fixed mode it cannot
        // trigger a gesture or affect the delay.
        if (detect(x, fixed)) onHit();
        // Coalesce automation, and keep it out of the just-delayed pluck.
        if (pending_ && fade_ >= 1 && age_ > 33 * ms_) changeHead(false);

        const double velocity = pitchSpeed();
        float y = read(head_.delay());
        const double v = advance(head_, p.detuneCt == 0 && !centre_ ? 0 : velocity);
        if (fade_ < 1) {
            const float previous = read(old_.delay());
            advance(old_, velocity);
            y = previous + static_cast<float>(smooth(fade_)) * (y - previous);
            fade_ = std::min(1., fade_ + fadeStep_);
        } else {
            // Differentiate motion only on the same head, never across a splice.
            stats_.maxSpeedChange = std::max(stats_.maxSpeedChange, std::abs(v - lastSpeed_));
        }
        lastSpeed_ = v;
        extra[i] = articulate(y);
        write_ = (write_ + 1) & (capacity - 1);
        if (age_ < rate_) ++age_;
    }
}

} // namespace dt
