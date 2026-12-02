# miotGarden telemetry collector

Subscribes to `miotGarden/+/telemetry` and `miotGarden/+/status` on `mosquitto_public` and stores them in SQLite (`/data/telemetry.db`, host: `/opt/docker/miotGarden/collector/data/`). All nodes are stored; select a slave at export time. Timestamps are collector receive time (the node has no RTC).

## Export CSV
```bash
docker exec miotgarden_collector python export.py --list-nodes
docker exec miotgarden_collector python export.py --node slave-022c --from 2026-11-24 --to 2026-11-30 --out /data/esp32.csv
# file appears in /opt/docker/miotGarden/collector/data/esp32.csv
```
`--from/--to` accept `YYYY-MM-DD[ HH:MM[:SS]]` in `--tz` (default `+07:00`; a bare `--to` date is inclusive). Omit them for earliest/latest, omit `--node` for all nodes, `--no-status` for telemetry only. Output rows (telemetry and status, sorted by time) have a `kind` column.

Env: `MQTT_HOST`, `MQTT_PORT`, `MQTT_USER`, `MQTT_PASSWORD`, `MQTT_BASE_TOPIC`, `DB_PATH`, `EXPORT_TZ`.
Tests: `cd collector && python3 -m unittest tests/test_collector.py`
