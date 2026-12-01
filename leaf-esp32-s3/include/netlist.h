#ifndef MIOT_NETLIST_H
#define MIOT_NETLIST_H

// ESP32-S3 N16R8: keep GPIO35..37 reserved for Octal PSRAM.
#define MIOT_RS485_RX_PIN 16
#define MIOT_RS485_TX_PIN 17
// -1: auto-direction transceiver; use GPIO4 for a module with tied DE/RE.
#define MIOT_RS485_DE_PIN -1

#endif  // MIOT_NETLIST_H
