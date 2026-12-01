#include "../lib/SensorTask/Modbus.h"
#include "../lib/SensorTask/SensorTask.h"
#include "../lib/TelemetryTask/TelemetrySchedule.h"
#include "../lib/TelemetryTask/AnomalyState.h"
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
    std::puts("Host checks passed: sensor decoding/ranges, periodic deadlines, wraparound and anomaly latching.");
}
