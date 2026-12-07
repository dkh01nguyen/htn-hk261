#include "../lib/SensorTask/Modbus.h"
#include "../lib/SensorTask/SensorTask.h"
#include "../lib/TelemetryTask/TelemetrySchedule.h"
#include "../lib/TelemetryTask/AnomalyState.h"
#include "../lib/GerberaTinyML/GerberaHistory.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main() {
    const SensorReadings startup;
    assert(!startup.co2Valid && !startup.thValid);
    assert(startup.co2SampledAtMs == 0 && startup.thSampledAtMs == 0);
    assert(!isSensorReadingFresh(0, 1000, 8000));
    assert(isSensorReadingFresh(1000, 5000, 8000));
    assert(!isSensorReadingFresh(1000, 9001, 8000));
    assert(isSensorReadingFresh(0xfffffff0u, 16, 32));
    // Sensor registers: humidity 68.2 %RH, temperature -12.3 C.
    float temperature = 0, humidity = 0, co2 = 0;
    assert(modbus::decodeTemperatureHumidity(0x02aa, 0xff85, temperature, humidity));
    assert(std::fabs(temperature + 12.3f) < 0.001f);
    assert(std::fabs(humidity - 68.2f) < 0.001f);

    assert(modbus::decodeCo2(50000, co2) && co2 == 50000);
    assert(!modbus::decodeCo2(50001, co2));
    assert(modbus::decodeTemperatureHumidity(0, 0xfe70, temperature, humidity));
    assert(temperature == -40 && humidity == 0);
    assert(modbus::decodeTemperatureHumidity(1000, 1250, temperature, humidity));
    assert(temperature == 125 && humidity == 100);
    assert(!modbus::decodeTemperatureHumidity(1001, 250, temperature, humidity));
    assert(!modbus::decodeTemperatureHumidity(500, 0xfe6f, temperature, humidity));
    assert(!modbus::decodeTemperatureHumidity(500, 1251, temperature, humidity));

    TelemetrySchedule schedule(0, 30000);
    assert(!schedule.periodicDue(29999));
    assert(schedule.periodicDue(30000));
    assert(!schedule.periodicDue(30000));
    // Anomaly checks/publications must not move the next periodic deadline.
    assert(!schedule.periodicDue(45000));
    assert(schedule.periodicDue(60000));
    assert(schedule.periodicDue(150001)); // Skip missed slots; no burst backlog.
    assert(!schedule.periodicDue(150002));
    assert(schedule.periodicDue(180000));
    TelemetrySchedule wrapped(0xfffffff0u, 30000);
    assert(!wrapped.periodicDue(29983));
    assert(wrapped.periodicDue(29984));

    AnomalyState anomaly;
    uint32_t handled = 0;
    assert(!anomaly.active && !anomaly.pendingAfter(handled));
    assert(anomaly.set(true) && anomaly.active && anomaly.pendingAfter(handled));
    assert(!anomaly.set(true) && anomaly.generation == 1); // No flood for held flag.
    assert(!anomaly.set(false) && !anomaly.active);
    assert(anomaly.pendingAfter(handled)); // Clearing offline must preserve event.
    const uint32_t inFlight = anomaly.generation;
    assert(anomaly.set(true)); // New event arrives while older snapshot is queued.
    handled = inFlight;
    assert(anomaly.pendingAfter(handled));
    handled = anomaly.generation;
    assert(!anomaly.pendingAfter(handled));
    assert(!anomaly.set(false));
    assert(anomaly.set(true) && anomaly.pendingAfter(handled));

    GerberaHistory history;
    float dCo2 = 0, dTemp = 0, dRh = 0;
    assert(!history.computeDiffs(1000, 400.0f, 25.0f, 60.0f, dCo2, dTemp, dRh));
    history.record(1000, 400.0f, 25.0f, 60.0f);
    history.record(5000, 410.0f, 26.0f, 62.0f); // Ignored (< 10s step)
    history.record(12000, 420.0f, 26.0f, 62.0f);
    assert(history.computeDiffs(12000, 420.0f, 26.0f, 62.0f, dCo2, dTemp, dRh));
    assert(std::fabs(dCo2 - 20.0f) < 0.001f); // Falls back to oldest before 5m
    history.record(301000, 450.0f, 27.0f, 65.0f);
    assert(history.computeDiffs(312000, 500.0f, 28.0f, 70.0f, dCo2, dTemp, dRh));
    assert(std::fabs(dCo2 - 80.0f) < 0.001f); // Uses sample at t=12000 (age 300s)
    assert(isDaytimeUtc(0)); // Unsynced SNTP defaults to daytime
    assert(isDaytimeUtc(1704067200)); // 00:00 UTC == 07:00 UTC+7 -> daytime
    assert(!isDaytimeUtc(1704110400)); // 12:00 UTC == 19:00 UTC+7 -> nighttime

    std::puts("Host checks passed: sensor decoding/ranges, periodic deadlines, wraparound and anomaly latching.");
}
