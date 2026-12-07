"""SQLite storage for miotGarden telemetry/status (stdlib only)."""
from enum import IntEnum
import json
import sqlite3
import time


class TelemetryLabel(IntEnum):
    """Canonical TinyML physiological microclimate classes (matches GerberaAlertClass)."""

    OPTIMAL = 0
    STOMATAL_CLOSURE = 1
    FUNGAL_RISK = 2
    CO2_STARVATION = 3
    CO2_EXCESS = 4


SCHEMA = """
CREATE TABLE IF NOT EXISTS telemetry (
  id INTEGER PRIMARY KEY,
  received_at REAL NOT NULL,          -- unix epoch (UTC), collector receive time
  node_id TEXT NOT NULL,
  seq INTEGER, uptime_s REAL, rssi REAL, label INTEGER,
  anomaly INTEGER, anomaly_event INTEGER,
  co2_ppm REAL, temperature_c REAL, humidity_rh REAL,
  valid_co2 INTEGER, valid_th INTEGER,
  raw TEXT NOT NULL
);
DROP INDEX IF EXISTS ux_telemetry_dedupe;
CREATE INDEX IF NOT EXISTS ix_telemetry_node_time ON telemetry(node_id, received_at);
CREATE TABLE IF NOT EXISTS status (
  id INTEGER PRIMARY KEY,
  received_at REAL NOT NULL,
  node_id TEXT NOT NULL,
  online INTEGER, ip TEXT, fw TEXT, retained INTEGER,
  raw TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS ix_status_node_time ON status(node_id, received_at);
"""


def connect(path):
    con = sqlite3.connect(path, timeout=30)
    con.row_factory = sqlite3.Row
    con.execute("PRAGMA journal_mode=WAL")
    con.executescript(SCHEMA)
    return con


def _b(v):
    return None if v is None else int(bool(v))


def coerce_label(v):
    """Coerce label to integer TelemetryLabel (0..4) or None if missing/invalid."""
    if v is None or isinstance(v, bool):
        return None
    try:
        iv = int(round(float(v)))
        return int(TelemetryLabel(iv))
    except (ValueError, TypeError):
        return None


def label_name(v):
    """Return canonical TelemetryLabel enum name (e.g. OPTIMAL) or None."""
    label = coerce_label(v)
    return TelemetryLabel(label).name if label is not None else None


def resolve_anomaly(raw_anomaly, label):
    """Return 0/1 anomaly flag, deriving from label != OPTIMAL when omitted."""
    flag = _b(raw_anomaly)
    if flag is not None:
        return flag
    if label is not None:
        return int(label != TelemetryLabel.OPTIMAL)
    return None


def insert_telemetry(con, node_id, payload, raw, ts=None):
    s = payload.get("sensors") or {}
    v = payload.get("valid") or {}
    label = coerce_label(payload.get("label"))
    anomaly = resolve_anomaly(payload.get("anomaly"), label)
    cur = con.execute(
        """INSERT INTO telemetry(received_at,node_id,seq,uptime_s,rssi,label,
           anomaly,anomaly_event,co2_ppm,temperature_c,humidity_rh,valid_co2,valid_th,raw)
           VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        (ts or time.time(), node_id, payload.get("seq"), payload.get("uptime_s"),
         payload.get("rssi"), label, anomaly,
         _b(payload.get("anomaly_event")), s.get("co2_ppm"), s.get("temperature_c"),
         s.get("humidity_rh"), _b(v.get("co2")), _b(v.get("th")), raw))
    con.commit()
    return cur.rowcount == 1


def insert_status(con, node_id, payload, raw, retained, ts=None):
    con.execute(
        "INSERT INTO status(received_at,node_id,online,ip,fw,retained,raw) VALUES(?,?,?,?,?,?,?)",
        (ts or time.time(), node_id, _b(payload.get("online")), payload.get("ip"),
         payload.get("fw"), _b(retained), raw))
    con.commit()


def parse(raw):
    try:
        obj = json.loads(raw)
        return obj if isinstance(obj, dict) else None
    except (ValueError, TypeError):
        return None
