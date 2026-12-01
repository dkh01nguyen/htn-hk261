#ifndef MIOT_ANOMALY_STATE_H
#define MIOT_ANOMALY_STATE_H

#include <cstdint>

// Caller protects this state when sharing it across tasks.
struct AnomalyState {
  bool active = false;
  uint32_t generation = 0;

  bool set(bool detected) {
    const bool rising = detected && !active;
    if (rising) {
      ++generation;
    }
    active = detected;
    return rising;
  }

  bool pendingAfter(uint32_t handledGeneration) const {
    return generation != handledGeneration;
  }
};

#endif  // MIOT_ANOMALY_STATE_H
