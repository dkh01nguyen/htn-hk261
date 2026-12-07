#ifndef MIOT_GERBERA_HISTORY_H
#define MIOT_GERBERA_HISTORY_H

#include <cstddef>
#include <cstdint>
#include <ctime>

// Ring buffer of sensor snapshots for 5-minute differential features.
class GerberaHistory {
 public:
  static constexpr uint32_t kWindowMs = 300000;     // 5 minutes
  static constexpr uint32_t kSampleStepMs = 10000;  // 10 seconds between stored points
  static constexpr size_t kCapacity = 32;           // > 300s / 10s

  void record(uint32_t nowMs, float co2, float temp, float rh) {
    if (count_ > 0 && static_cast<uint32_t>(nowMs - lastTsMs_) < kSampleStepMs) {
      return;
    }
    samples_[head_] = {nowMs, co2, temp, rh};
    head_ = (head_ + 1) % kCapacity;
    if (count_ < kCapacity) {
      ++count_;
    }
    lastTsMs_ = nowMs;
  }

  bool computeDiffs(uint32_t nowMs, float curCo2, float curTemp, float curRh,
                    float& co2Diff, float& tempDiff, float& rhDiff) const {
    if (count_ == 0) {
      co2Diff = 0.0f;
      tempDiff = 0.0f;
      rhDiff = 0.0f;
      return false;
    }

    const size_t oldestIdx = (head_ + kCapacity - count_) % kCapacity;
    size_t bestIdx = oldestIdx;
    for (size_t i = 0; i < count_; ++i) {
      const size_t idx = (oldestIdx + i) % kCapacity;
      const uint32_t age = static_cast<uint32_t>(nowMs - samples_[idx].tsMs);
      if (age >= kWindowMs) {
        bestIdx = idx;
      } else {
        break;
      }
    }

    const Sample& ref = samples_[bestIdx];
    co2Diff = curCo2 - ref.co2;
    tempDiff = curTemp - ref.temp;
    rhDiff = curRh - ref.rh;
    return true;
  }

 private:
  struct Sample {
    uint32_t tsMs = 0;
    float co2 = 0.0f;
    float temp = 0.0f;
    float rh = 0.0f;
  };

  Sample samples_[kCapacity]{};
  size_t head_ = 0;
  size_t count_ = 0;
  uint32_t lastTsMs_ = 0;
};

// Returns true for local daytime [06:00, 18:00), defaulting to true before SNTP sync.
inline bool isDaytimeUtc(time_t utcNow, int tzOffsetHours = 7) {
  if (utcNow < 1704067200) {
    return true;
  }
  const time_t local = utcNow + static_cast<time_t>(tzOffsetHours) * 3600;
  struct tm tmLocal {};
  gmtime_r(&local, &tmLocal);
  return tmLocal.tm_hour >= 6 && tmLocal.tm_hour < 18;
}

#endif  // MIOT_GERBERA_HISTORY_H
