#ifndef FOREST_FRONTIER_SRC_MUSIC_MIX_HPP_
#define FOREST_FRONTIER_SRC_MUSIC_MIX_HPP_

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace frontier {
// Pure envelope calculation; audio devices and stream updates stay on the main
// thread. Retargeting starts from current gains, including rapid mode changes.
class MusicMix {
 public:
  static constexpr float kFadeSeconds = 1.5f;
  void Tick(int desired, float dt) {
    if (desired < 0 || desired > 3 || !std::isfinite(dt) || dt < 0) {
      return;
    }
    if (desired != desired_) {
      desired_ = desired;
      start_ = gains_;
      elapsed_ = 0;
    }
    elapsed_ = std::min(kFadeSeconds, elapsed_ + dt);
    const float fraction = elapsed_ / kFadeSeconds;
    for (size_t i = 0; i < gains_.size(); ++i) {
      const float target = desired_ == static_cast<int>(i) + 1 ? 1.f : 0.f;
      gains_[i] = start_[i] * (1 - fraction) + target * fraction;
    }
  }
  const std::array<float, 3>& Gains() const {
    return gains_;
  }

 private:
  int desired_{-1};
  float elapsed_{};
  std::array<float, 3> gains_{};
  std::array<float, 3> start_{};
};
}  // namespace frontier

#endif  // FOREST_FRONTIER_SRC_MUSIC_MIX_HPP_
