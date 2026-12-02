"""SQLite storage for miotGarden telemetry/status (stdlib only)."""
import json
import sqlite3
import time

SCHEMA = """
CREATE TABLE IF NOT EXISTS telemetry (
  id INTEGER PRIMARY KEY,
  received_at REAL NOT NULL,          -- unix epoch (UTC), collector receive time
  node_id TEXT NOT NULL,
  seq INTEGER, uptime_s REAL, rssi REAL, label REAL,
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


def insert_telemetry(con, node_id, payload, raw, ts=None):
    s = payload.get("sensors") or {}
    v = payload.get("valid") or {}
    cur = con.execute(
        """INSERT INTO telemetry(received_at,node_id,seq,uptime_s,rssi,label,
           anomaly,anomaly_event,co2_ppm,temperature_c,humidity_rh,valid_co2,valid_th,raw)
           VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        (ts or time.time(), node_id, payload.get("seq"), payload.get("uptime_s"),
         payload.get("rssi"), payload.get("label"), _b(payload.get("anomaly")),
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
