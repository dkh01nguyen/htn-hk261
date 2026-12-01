#ifndef MIOT_TELEMETRY_SCHEDULE_H
#define MIOT_TELEMETRY_SCHEDULE_H

#include <cstdint>

// Advances the periodic deadline independently of anomaly publications.
class TelemetrySchedule {
public:
  TelemetrySchedule(uint32_t started, uint32_t interval)
      : lastDue_(started), interval_(interval) {}

  bool periodicDue(uint32_t now) {
    const uint32_t elapsed = now - lastDue_;
    if (elapsed < interval_) {
      return false;
    }
    lastDue_ += (elapsed / interval_) * interval_;
    return true;
  }

private:
  uint32_t lastDue_;
  uint32_t interval_;
};

#endif  // MIOT_TELEMETRY_SCHEDULE_H
