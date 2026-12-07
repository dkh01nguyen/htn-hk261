"""Read-only SQLite queries and domain transformations for miotGarden API."""

from __future__ import annotations

import csv
from enum import IntEnum
import io
import re
import sqlite3
from datetime import datetime, timedelta, timezone
from typing import Any

from .db import get_existing_tables


class TelemetryLabel(IntEnum):
    """Canonical TinyML physiological microclimate classes (matches GerberaAlertClass)."""

    OPTIMAL = 0
    STOMATAL_CLOSURE = 1
    FUNGAL_RISK = 2
    CO2_STARVATION = 3
    CO2_EXCESS = 4


RANGE_DELTAS: dict[str, timedelta | None] = {
    "1h": timedelta(hours=1),
    "6h": timedelta(hours=6),
    "24h": timedelta(hours=24),
    "7d": timedelta(days=7),
    "30d": timedelta(days=30),
    "all": None,
}

CSV_COLUMNS: tuple[str, ...] = (
    "received_at",
    "kind",
    "node_id",
    "seq",
    "uptime_s",
    "rssi",
    "label",
    "anomaly",
    "anomaly_event",
    "co2_ppm",
    "temperature_c",
    "humidity_rh",
    "valid_co2",
    "valid_th",
    "online",
    "ip",
    "fw",
    "label_name",
)

_TZ_PATTERN = re.compile(r"^([+-])(\d{1,2})(?::?(\d{2}))?$")


def parse_timestamp(value: Any) -> datetime | None:
    """Parse an ISO-8601 string or epoch number into a UTC-aware datetime."""
    if value is None or isinstance(value, bool):
        return None
    if isinstance(value, (int, float)):
        return datetime.fromtimestamp(float(value), tz=timezone.utc)
    if isinstance(value, str):
        text = value.strip()
        if not text:
            return None
        try:
            dt = datetime.fromisoformat(text)
            if dt.tzinfo is None:
                return dt.replace(tzinfo=timezone.utc)
            return dt.astimezone(timezone.utc)
        except ValueError:
            try:
                return datetime.fromtimestamp(float(text), tz=timezone.utc)
            except ValueError:
                return None
    return None


def parse_tz_offset(tz_str: str) -> timezone:
    """Parse a timezone offset string such as '+07:00', '-05:00', or 'Z'."""
    raw = tz_str.strip()
    if raw.upper() in ("Z", "UTC", "+00:00", "-00:00", "+0000", "0"):
        return timezone.utc

    match = _TZ_PATTERN.match(raw)
    if not match:
        raise ValueError(f"Invalid timezone offset: {tz_str!r}")

    sign = 1 if match.group(1) == "+" else -1
    hours = int(match.group(2))
    minutes = int(match.group(3) or "0")
    if hours > 23 or minutes > 59:
        raise ValueError(f"Timezone offset out of range: {tz_str!r}")

    return timezone(sign * timedelta(hours=hours, minutes=minutes))


def format_timestamp_tz(value: Any, tz: timezone) -> str | None:
    """Format a stored timestamp into the requested fixed-offset ISO-8601 string."""
    if value is None:
        return None
    dt = parse_timestamp(value)
    if dt is None:
        return str(value)
    return dt.astimezone(tz).isoformat()


def _to_bool(value: Any) -> bool | None:
    if value is None:
        return None
    return bool(value)


def _to_csv_bool(value: Any) -> str:
    if value is None:
        return ""
    return "1" if bool(value) else "0"


def _to_csv_bool_tf(value: Any) -> str:
    if value is None:
        return ""
    return "true" if bool(value) else "false"


def _to_csv_val(value: Any) -> str:
    if value is None:
        return ""
    return str(value)


def _normalize_label(value: Any) -> int | None:
    if value is None or isinstance(value, bool):
        return None
    try:
        iv = int(round(float(value)))
        return int(TelemetryLabel(iv))
    except (ValueError, TypeError):
        return None


def _label_name(label: int | None) -> str | None:
    if label is None:
        return None
    try:
        return TelemetryLabel(label).name
    except ValueError:
        return None


def _resolve_anomaly(raw_anomaly: Any, label: int | None) -> bool | None:
    flag = _to_bool(raw_anomaly)
    if flag is not None:
        return flag
    if label is not None:
        return label != TelemetryLabel.OPTIMAL
    return None


def _serialize_telemetry_row(row: sqlite3.Row) -> dict[str, Any]:
    label = _normalize_label(row["label"])
    return {
        "id": row["id"],
        "received_at": row["received_at"],
        "node_id": row["node_id"],
        "seq": row["seq"],
        "uptime_s": row["uptime_s"],
        "rssi": row["rssi"],
        "label": label,
        "label_name": _label_name(label),
        "anomaly": _resolve_anomaly(row["anomaly"], label),
        "anomaly_event": _to_bool(row["anomaly_event"]),
        "co2_ppm": row["co2_ppm"],
        "temperature_c": row["temperature_c"],
        "humidity_rh": row["humidity_rh"],
        "valid_co2": _to_bool(row["valid_co2"]),
        "valid_th": _to_bool(row["valid_th"]),
    }


def _serialize_latest_telemetry(row: sqlite3.Row | None) -> dict[str, Any] | None:
    if row is None:
        return None
    label = _normalize_label(row["label"])
    return {
        "seq": row["seq"],
        "uptime_s": row["uptime_s"],
        "rssi": row["rssi"],
        "label": label,
        "label_name": _label_name(label),
        "anomaly": _resolve_anomaly(row["anomaly"], label),
        "anomaly_event": _to_bool(row["anomaly_event"]),
        "co2_ppm": row["co2_ppm"],
        "temperature_c": row["temperature_c"],
        "humidity_rh": row["humidity_rh"],
        "valid_co2": _to_bool(row["valid_co2"]),
        "valid_th": _to_bool(row["valid_th"]),
        "received_at": row["received_at"],
    }


def _serialize_status_row(row: sqlite3.Row) -> dict[str, Any]:
    return {
        "id": row["id"],
        "received_at": row["received_at"],
        "node_id": row["node_id"],
        "online": _to_bool(row["online"]),
        "ip": row["ip"],
        "fw": row["fw"],
        "retained": _to_bool(row["retained"]),
    }


def _resolve_time_bounds(
    range_key: str,
    from_ts: str | None,
    to_ts: str | None,
    now: datetime,
) -> tuple[datetime | None, datetime | None]:
    if range_key not in RANGE_DELTAS:
        raise ValueError(f"Unsupported range: {range_key!r}")

    start_dt: datetime | None = None
    end_dt: datetime | None = None

    if from_ts is not None and from_ts.strip():
        start_dt = parse_timestamp(from_ts)
        if start_dt is None:
            raise ValueError(f"Invalid 'from' timestamp: {from_ts!r}")
    if to_ts is not None and to_ts.strip():
        end_dt = parse_timestamp(to_ts)
        if end_dt is None:
            raise ValueError(f"Invalid 'to' timestamp: {to_ts!r}")

    if start_dt is None and end_dt is None:
        delta = RANGE_DELTAS[range_key]
        if delta is not None:
            start_dt = now - delta

    return start_dt, end_dt


def _sql_unix_ts(column: str) -> str:
    """Convert numeric epoch or ISO-8601 text SQLite column to Unix epoch seconds."""
    return (
        f"CASE WHEN typeof({column}) IN ('integer', 'real') THEN CAST({column} AS REAL) "
        f"ELSE (julianday({column}) - 2440587.5) * 86400.0 END"
    )


def _build_time_where(
    column: str,
    start_dt: datetime | None,
    end_dt: datetime | None,
) -> tuple[list[str], list[Any]]:
    clauses: list[str] = []
    params: list[Any] = []
    ts_expr = _sql_unix_ts(column)
    if start_dt is not None:
        clauses.append(f"{ts_expr} >= ?")
        params.append(start_dt.timestamp())
    if end_dt is not None:
        clauses.append(f"{ts_expr} <= ?")
        params.append(end_dt.timestamp())
    return clauses, params


def _pick_newer_timestamp(ts_a: str | None, ts_b: str | None) -> str | None:
    if ts_a is None:
        return ts_b
    if ts_b is None:
        return ts_a
    dt_a = parse_timestamp(ts_a)
    dt_b = parse_timestamp(ts_b)
    if dt_a is None:
        return ts_b
    if dt_b is None:
        return ts_a
    return ts_a if dt_a >= dt_b else ts_b


def _build_station_summaries(
    conn: sqlite3.Connection | None,
    now: datetime,
) -> list[dict[str, Any]]:
    if conn is None:
        return []

    tables = get_existing_tables(conn)
    has_telemetry = "telemetry" in tables
    has_status = "status" in tables

    record_counts: dict[str, int] = {}
    latest_telemetry: dict[str, sqlite3.Row] = {}
    latest_status: dict[str, sqlite3.Row] = {}
    fallback_ip: dict[str, str] = {}
    fallback_fw: dict[str, str] = {}

    if has_telemetry:
        for row in conn.execute(
            """
            SELECT node_id, COUNT(*) AS cnt
            FROM telemetry
            WHERE node_id IS NOT NULL AND node_id != ''
            GROUP BY node_id
            """
        ):
            record_counts[str(row["node_id"])] = int(row["cnt"])

        for row in conn.execute(
            """
            SELECT id, received_at, node_id, seq, uptime_s, rssi, label,
                   anomaly, anomaly_event, co2_ppm, temperature_c,
                   humidity_rh, valid_co2, valid_th
            FROM (
                SELECT *,
                       ROW_NUMBER() OVER (
                           PARTITION BY node_id
                           ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
                       ) AS rn
                FROM telemetry
                WHERE node_id IS NOT NULL AND node_id != ''
            )
            WHERE rn = 1
            """
        ):
            latest_telemetry[str(row["node_id"])] = row

    if has_status:
        for row in conn.execute(
            """
            SELECT id, received_at, node_id, online, ip, fw, retained
            FROM (
                SELECT *,
                       ROW_NUMBER() OVER (
                           PARTITION BY node_id
                           ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
                       ) AS rn
                FROM status
                WHERE node_id IS NOT NULL AND node_id != ''
            )
            WHERE rn = 1
            """
        ):
            latest_status[str(row["node_id"])] = row

        for row in conn.execute(
            """
            SELECT node_id, ip
            FROM (
                SELECT node_id, ip,
                       ROW_NUMBER() OVER (
                           PARTITION BY node_id
                           ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
                       ) AS rn
                FROM status
                WHERE node_id IS NOT NULL AND node_id != ''
                  AND ip IS NOT NULL AND ip != ''
            )
            WHERE rn = 1
            """
        ):
            fallback_ip[str(row["node_id"])] = str(row["ip"])

        for row in conn.execute(
            """
            SELECT node_id, fw
            FROM (
                SELECT node_id, fw,
                       ROW_NUMBER() OVER (
                           PARTITION BY node_id
                           ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
                       ) AS rn
                FROM status
                WHERE node_id IS NOT NULL AND node_id != ''
                  AND fw IS NOT NULL AND fw != ''
            )
            WHERE rn = 1
            """
        ):
            fallback_fw[str(row["node_id"])] = str(row["fw"])

    node_ids = sorted(set(record_counts) | set(latest_telemetry) | set(latest_status))
    summaries: list[dict[str, Any]] = []

    for node_id in node_ids:
        tel_row = latest_telemetry.get(node_id)
        st_row = latest_status.get(node_id)

        if st_row is not None and st_row["online"] is not None:
            online = bool(st_row["online"] == 1)
        elif tel_row is not None:
            tel_dt = parse_timestamp(tel_row["received_at"])
            online = tel_dt is not None and (now - tel_dt).total_seconds() <= 120
        else:
            online = False

        ip = (st_row["ip"] if st_row and st_row["ip"] else None) or fallback_ip.get(node_id)
        fw = (st_row["fw"] if st_row and st_row["fw"] else None) or fallback_fw.get(node_id)
        last_seen_at = _pick_newer_timestamp(
            tel_row["received_at"] if tel_row is not None else None,
            st_row["received_at"] if st_row is not None else None,
        )

        has_alert = not online
        if tel_row is not None:
            tel_label = _normalize_label(tel_row["label"])
            tel_anomaly = _resolve_anomaly(tel_row["anomaly"], tel_label)
            if (
                tel_anomaly is True
                or tel_row["anomaly_event"] == 1
                or (tel_label is not None and tel_label != TelemetryLabel.OPTIMAL)
                or tel_row["valid_co2"] == 0
                or tel_row["valid_th"] == 0
            ):
                has_alert = True

        summaries.append(
            {
                "node_id": node_id,
                "online": online,
                "ip": ip,
                "fw": fw,
                "last_seen_at": last_seen_at,
                "record_count": record_counts.get(node_id, 0),
                "has_alert": has_alert,
                "latest": _serialize_latest_telemetry(tel_row),
            }
        )

    return summaries


def station_exists(conn: sqlite3.Connection | None, node_id: str) -> bool:
    """Return True if node_id appears in either telemetry or status."""
    if conn is None or not node_id:
        return False
    tables = get_existing_tables(conn)
    if "telemetry" in tables:
        row = conn.execute(
            "SELECT 1 FROM telemetry WHERE node_id = ? LIMIT 1", (node_id,)
        ).fetchone()
        if row is not None:
            return True
    if "status" in tables:
        row = conn.execute(
            "SELECT 1 FROM status WHERE node_id = ? LIMIT 1", (node_id,)
        ).fetchone()
        if row is not None:
            return True
    return False


def get_health(conn: sqlite3.Connection | None, db_path: str) -> dict[str, Any]:
    """Return database health status and aggregate counts."""
    db_exists = conn is not None
    telemetry_count = 0
    station_count = 0

    if conn is not None:
        tables = get_existing_tables(conn)
        node_ids: set[str] = set()
        if "telemetry" in tables:
            row = conn.execute("SELECT COUNT(*) AS cnt FROM telemetry").fetchone()
            telemetry_count = int(row["cnt"]) if row is not None else 0
            for r in conn.execute(
                "SELECT DISTINCT node_id FROM telemetry WHERE node_id IS NOT NULL AND node_id != ''"
            ):
                node_ids.add(str(r["node_id"]))
        if "status" in tables:
            for r in conn.execute(
                "SELECT DISTINCT node_id FROM status WHERE node_id IS NOT NULL AND node_id != ''"
            ):
                node_ids.add(str(r["node_id"]))
        station_count = len(node_ids)

    return {
        "status": "ok",
        "db_exists": db_exists,
        "db_path": db_path,
        "telemetry_count": telemetry_count,
        "station_count": station_count,
    }


def get_overview(
    conn: sqlite3.Connection | None,
    now: datetime | None = None,
) -> dict[str, Any]:
    """Return system-wide summary, stations, recent telemetry, and recent alerts."""
    ref_now = now or datetime.now(timezone.utc)
    stations = _build_station_summaries(conn, ref_now)
    total_stations = len(stations)
    online_stations = sum(1 for st in stations if st["online"])
    offline_stations = total_stations - online_stations
    total_records = sum(int(st["record_count"]) for st in stations)
    active_anomalies = sum(
        1 for st in stations if st["latest"] is not None and st["latest"]["anomaly"] is True
    )

    latest_received_at: str | None = None
    for st in stations:
        latest_received_at = _pick_newer_timestamp(latest_received_at, st["last_seen_at"])

    recent_telemetry: list[dict[str, Any]] = []
    if conn is not None and "telemetry" in get_existing_tables(conn):
        rows = conn.execute(
            """
            SELECT id, received_at, node_id, seq, uptime_s, rssi, label,
                   anomaly, anomaly_event, co2_ppm, temperature_c,
                   humidity_rh, valid_co2, valid_th
            FROM telemetry
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
            LIMIT 50
            """
        ).fetchall()
        recent_telemetry = [_serialize_telemetry_row(r) for r in rows]

    recent_alerts = get_alerts(conn, range_key="24h", node_id=None, limit=20, now=ref_now)

    return {
        "summary": {
            "total_stations": total_stations,
            "online_stations": online_stations,
            "offline_stations": offline_stations,
            "total_records": total_records,
            "active_anomalies": active_anomalies,
            "latest_received_at": latest_received_at,
        },
        "stations": stations,
        "recent_telemetry": recent_telemetry,
        "recent_alerts": recent_alerts,
    }


def get_stations(
    conn: sqlite3.Connection | None,
    search: str = "",
    status: str = "all",
    sort_by: str = "node_id",
    sort_dir: str = "asc",
    now: datetime | None = None,
) -> dict[str, Any]:
    """Filter and sort stations according to query criteria."""
    ref_now = now or datetime.now(timezone.utc)
    items = _build_station_summaries(conn, ref_now)

    needle = search.strip().lower()
    if needle:
        items = [
            st
            for st in items
            if needle in st["node_id"].lower()
            or (st["ip"] and needle in st["ip"].lower())
            or (st["fw"] and needle in st["fw"].lower())
        ]

    if status == "online":
        items = [st for st in items if st["online"]]
    elif status == "offline":
        items = [st for st in items if not st["online"]]
    elif status == "alert":
        items = [st for st in items if st["has_alert"]]

    reverse = sort_dir == "desc"

    def _sort_value(station: dict[str, Any]) -> Any:
        latest = station["latest"] or {}
        if sort_by == "node_id":
            return station["node_id"].lower()
        if sort_by == "last_seen_at":
            return parse_timestamp(station["last_seen_at"])
        if sort_by == "record_count":
            return station["record_count"]
        return latest.get(sort_by)

    # Keep None values at the bottom regardless of asc/desc while tie-breaking by node_id.
    non_null = [st for st in items if _sort_value(st) is not None]
    with_null = [st for st in items if _sort_value(st) is None]

    non_null.sort(key=lambda st: st["node_id"].lower())
    non_null.sort(key=_sort_value, reverse=reverse)
    with_null.sort(key=lambda st: st["node_id"].lower())

    sorted_items = non_null + with_null
    return {"items": sorted_items, "total": len(sorted_items)}


def get_station_detail(
    conn: sqlite3.Connection | None,
    node_id: str,
    now: datetime | None = None,
) -> dict[str, Any] | None:
    """Return a single StationSummary plus 24-hour telemetry statistics."""
    ref_now = now or datetime.now(timezone.utc)
    stations = _build_station_summaries(conn, ref_now)
    target = next((st for st in stations if st["node_id"] == node_id), None)
    if target is None:
        return None

    stats_24h: dict[str, Any] = {
        "record_count_24h": 0,
        "co2_min": None,
        "co2_max": None,
        "co2_avg": None,
        "temp_min": None,
        "temp_max": None,
        "temp_avg": None,
        "rh_min": None,
        "rh_max": None,
        "rh_avg": None,
    }

    if conn is not None and "telemetry" in get_existing_tables(conn):
        cutoff_ts = (ref_now - timedelta(hours=24)).timestamp()
        ts_expr = _sql_unix_ts("received_at")
        row = conn.execute(
            f"""
            SELECT
                COUNT(*) AS record_count_24h,
                MIN(CASE WHEN (valid_co2 = 1 OR valid_co2 IS NULL) THEN co2_ppm END) AS co2_min,
                MAX(CASE WHEN (valid_co2 = 1 OR valid_co2 IS NULL) THEN co2_ppm END) AS co2_max,
                AVG(CASE WHEN (valid_co2 = 1 OR valid_co2 IS NULL) THEN co2_ppm END) AS co2_avg,
                MIN(CASE WHEN (valid_th = 1 OR valid_th IS NULL) THEN temperature_c END) AS temp_min,
                MAX(CASE WHEN (valid_th = 1 OR valid_th IS NULL) THEN temperature_c END) AS temp_max,
                AVG(CASE WHEN (valid_th = 1 OR valid_th IS NULL) THEN temperature_c END) AS temp_avg,
                MIN(CASE WHEN (valid_th = 1 OR valid_th IS NULL) THEN humidity_rh END) AS rh_min,
                MAX(CASE WHEN (valid_th = 1 OR valid_th IS NULL) THEN humidity_rh END) AS rh_max,
                AVG(CASE WHEN (valid_th = 1 OR valid_th IS NULL) THEN humidity_rh END) AS rh_avg
            FROM telemetry
            WHERE node_id = ?
              AND {ts_expr} >= ?
            """,
            (node_id, cutoff_ts),
        ).fetchone()
        if row is not None:
            stats_24h = {
                "record_count_24h": int(row["record_count_24h"] or 0),
                "co2_min": row["co2_min"],
                "co2_max": row["co2_max"],
                "co2_avg": round(float(row["co2_avg"]), 2) if row["co2_avg"] is not None else None,
                "temp_min": row["temp_min"],
                "temp_max": row["temp_max"],
                "temp_avg": round(float(row["temp_avg"]), 2) if row["temp_avg"] is not None else None,
                "rh_min": row["rh_min"],
                "rh_max": row["rh_max"],
                "rh_avg": round(float(row["rh_avg"]), 2) if row["rh_avg"] is not None else None,
            }

    return {**target, "stats_24h": stats_24h}


def downsample_points(points: list[dict[str, Any]], limit: int) -> list[dict[str, Any]]:
    """Evenly downsample ordered points to at most limit, keeping first and last."""
    n = len(points)
    if n <= limit:
        return points
    if limit <= 0:
        return []
    if limit == 1:
        return [points[0]]
    indices = [round(i * (n - 1) / (limit - 1)) for i in range(limit)]
    return [points[idx] for idx in indices]


def get_station_telemetry(
    conn: sqlite3.Connection | None,
    node_id: str,
    range_key: str = "24h",
    from_ts: str | None = None,
    to_ts: str | None = None,
    limit: int = 1000,
    now: datetime | None = None,
) -> dict[str, Any] | None:
    """Return chronological telemetry points for a station, downsampled if needed."""
    if not station_exists(conn, node_id):
        return None

    ref_now = now or datetime.now(timezone.utc)
    start_dt, end_dt = _resolve_time_bounds(range_key, from_ts, to_ts, ref_now)

    points: list[dict[str, Any]] = []
    if conn is not None and "telemetry" in get_existing_tables(conn):
        clauses = ["node_id = ?"]
        params: list[Any] = [node_id]
        t_clauses, t_params = _build_time_where("received_at", start_dt, end_dt)
        clauses.extend(t_clauses)
        params.extend(t_params)
        where_sql = " AND ".join(clauses)

        rows = conn.execute(
            f"""
            SELECT id, received_at, node_id, seq, uptime_s, rssi, label,
                   anomaly, anomaly_event, co2_ppm, temperature_c,
                   humidity_rh, valid_co2, valid_th
            FROM telemetry
            WHERE {where_sql}
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) ASC, id ASC
            """,
            params,
        ).fetchall()
        points = downsample_points([_serialize_telemetry_row(r) for r in rows], limit)

    return {
        "node_id": node_id,
        "range": range_key,
        "count": len(points),
        "points": points,
    }


def get_station_status(
    conn: sqlite3.Connection | None,
    node_id: str,
    limit: int = 100,
) -> dict[str, Any] | None:
    """Return status events for a station ordered newest first."""
    if not station_exists(conn, node_id):
        return None

    items: list[dict[str, Any]] = []
    if conn is not None and "status" in get_existing_tables(conn):
        rows = conn.execute(
            """
            SELECT id, received_at, node_id, online, ip, fw, retained
            FROM status
            WHERE node_id = ?
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
            LIMIT ?
            """,
            (node_id, limit),
        ).fetchall()
        items = [_serialize_status_row(r) for r in rows]

    return {"node_id": node_id, "items": items}


def export_station_data(
    conn: sqlite3.Connection | None,
    node_id: str,
    export_format: str = "csv",
    range_key: str = "24h",
    from_ts: str | None = None,
    to_ts: str | None = None,
    include_status: bool = True,
    tz_str: str = "+07:00",
    now: datetime | None = None,
) -> tuple[str, list[dict[str, Any]]] | None:
    """Build export payload (CSV string or JSON record list) for a station."""
    if not station_exists(conn, node_id):
        return None

    tz = parse_tz_offset(tz_str)
    ref_now = now or datetime.now(timezone.utc)
    start_dt, end_dt = _resolve_time_bounds(range_key, from_ts, to_ts, ref_now)
    tables = get_existing_tables(conn)

    combined: list[tuple[datetime, int, int, dict[str, Any]]] = []
    epoch_min = datetime.min.replace(tzinfo=timezone.utc)

    if conn is not None and "telemetry" in tables:
        clauses = ["node_id = ?"]
        params: list[Any] = [node_id]
        t_clauses, t_params = _build_time_where("received_at", start_dt, end_dt)
        clauses.extend(t_clauses)
        params.extend(t_params)
        rows = conn.execute(
            f"""
            SELECT id, received_at, node_id, seq, uptime_s, rssi, label,
                   anomaly, anomaly_event, co2_ppm, temperature_c,
                   humidity_rh, valid_co2, valid_th
            FROM telemetry
            WHERE {' AND '.join(clauses)}
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) ASC, id ASC
            """,
            params,
        ).fetchall()

        for row in rows:
            dt = parse_timestamp(row["received_at"]) or epoch_min
            label = _normalize_label(row["label"])
            label_name = _label_name(label)
            anomaly = _resolve_anomaly(row["anomaly"], label)
            record = {
                "received_at": format_timestamp_tz(row["received_at"], tz),
                "kind": "telemetry",
                "node_id": row["node_id"],
                "seq": row["seq"],
                "uptime_s": row["uptime_s"],
                "rssi": row["rssi"],
                "label": label,
                "label_name": label_name,
                "anomaly": anomaly,
                "anomaly_event": _to_bool(row["anomaly_event"]),
                "co2_ppm": row["co2_ppm"],
                "temperature_c": row["temperature_c"],
                "humidity_rh": row["humidity_rh"],
                "valid_co2": _to_bool(row["valid_co2"]),
                "valid_th": _to_bool(row["valid_th"]),
                "online": None,
                "ip": None,
                "fw": None,
            }
            combined.append((dt, 0, int(row["id"]), record))

    if include_status and conn is not None and "status" in tables:
        clauses = ["node_id = ?"]
        params = [node_id]
        t_clauses, t_params = _build_time_where("received_at", start_dt, end_dt)
        clauses.extend(t_clauses)
        params.extend(t_params)
        rows = conn.execute(
            f"""
            SELECT id, received_at, node_id, online, ip, fw
            FROM status
            WHERE {' AND '.join(clauses)}
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) ASC, id ASC
            """,
            params,
        ).fetchall()

        for row in rows:
            dt = parse_timestamp(row["received_at"]) or epoch_min
            record = {
                "received_at": format_timestamp_tz(row["received_at"], tz),
                "kind": "status",
                "node_id": row["node_id"],
                "seq": None,
                "uptime_s": None,
                "rssi": None,
                "label": None,
                "label_name": None,
                "anomaly": None,
                "anomaly_event": None,
                "co2_ppm": None,
                "temperature_c": None,
                "humidity_rh": None,
                "valid_co2": None,
                "valid_th": None,
                "online": _to_bool(row["online"]),
                "ip": row["ip"],
                "fw": row["fw"],
            }
            combined.append((dt, 1, int(row["id"]), record))

    combined.sort(key=lambda item: (item[0], item[1], item[2]))
    records = [item[3] for item in combined]

    if export_format == "json":
        return ("json", records)

    buf = io.StringIO()
    writer = csv.writer(buf, lineterminator="\n")
    writer.writerow(CSV_COLUMNS)
    for rec in records:
        writer.writerow(
            [
                _to_csv_val(rec["received_at"]),
                _to_csv_val(rec["kind"]),
                _to_csv_val(rec["node_id"]),
                _to_csv_val(rec["seq"]),
                _to_csv_val(rec["uptime_s"]),
                _to_csv_val(rec["rssi"]),
                _to_csv_val(rec["label"]),
                _to_csv_bool_tf(rec["anomaly"]),
                _to_csv_bool(rec["anomaly_event"]),
                _to_csv_val(rec["co2_ppm"]),
                _to_csv_val(rec["temperature_c"]),
                _to_csv_val(rec["humidity_rh"]),
                _to_csv_bool(rec["valid_co2"]),
                _to_csv_bool(rec["valid_th"]),
                _to_csv_bool(rec["online"]),
                _to_csv_val(rec["ip"]),
                _to_csv_val(rec["fw"]),
                _to_csv_val(rec.get("label_name")),
            ]
        )
    return ("csv", [{"csv": buf.getvalue()}])


def get_alerts(
    conn: sqlite3.Connection | None,
    range_key: str = "24h",
    node_id: str | None = None,
    limit: int = 100,
    now: datetime | None = None,
) -> list[dict[str, Any]]:
    """Derive hardware/connectivity alerts from telemetry and status events."""
    if conn is None:
        return []

    ref_now = now or datetime.now(timezone.utc)
    start_dt, end_dt = _resolve_time_bounds(range_key, None, None, ref_now)
    tables = get_existing_tables(conn)
    epoch_min = datetime.min.replace(tzinfo=timezone.utc)
    events: list[tuple[datetime, int, dict[str, Any]]] = []

    if "telemetry" in tables:
        clauses = ["(anomaly = 1 OR anomaly_event = 1 OR CAST(ROUND(label) AS INTEGER) IN (1, 2, 3, 4) OR valid_co2 = 0 OR valid_th = 0)"]
        params: list[Any] = []
        if node_id:
            clauses.append("node_id = ?")
            params.append(node_id)
        t_clauses, t_params = _build_time_where("received_at", start_dt, end_dt)
        clauses.extend(t_clauses)
        params.extend(t_params)

        rows = conn.execute(
            f"""
            SELECT id, received_at, node_id, seq, rssi, label, anomaly, anomaly_event,
                   co2_ppm, temperature_c, humidity_rh, valid_co2, valid_th
            FROM telemetry
            WHERE {' AND '.join(clauses)}
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
            LIMIT ?
            """,
            [*params, limit * 2],
        ).fetchall()

        for row in rows:
            dt = parse_timestamp(row["received_at"]) or epoch_min
            label = _normalize_label(row["label"])
            label_name = _label_name(label)
            anomaly = _resolve_anomaly(row["anomaly"], label)
            details = {
                "seq": row["seq"],
                "rssi": row["rssi"],
                "label": label,
                "label_name": label_name,
                "anomaly": anomaly,
                "co2_ppm": row["co2_ppm"],
                "temperature_c": row["temperature_c"],
                "humidity_rh": row["humidity_rh"],
            }
            row_id = int(row["id"])
            if anomaly is True:
                msg = (
                    f"Anomaly detected: {label_name} (label {label})"
                    if label is not None and label != TelemetryLabel.OPTIMAL
                    else "Anomaly detected on sensor node"
                )
                events.append(
                    (
                        dt,
                        row_id,
                        {
                            "id": f"tel-{row_id}-anomaly",
                            "node_id": row["node_id"],
                            "severity": "critical",
                            "code": "ANOMALY_ACTIVE",
                            "message": msg,
                            "received_at": row["received_at"],
                            "details": details,
                        },
                    )
                )
            elif row["anomaly_event"] == 1:
                events.append(
                    (
                        dt,
                        row_id,
                        {
                            "id": f"tel-{row_id}-anomaly-event",
                            "node_id": row["node_id"],
                            "severity": "warning",
                            "code": "ANOMALY_EVENT",
                            "message": "Anomaly event triggered since previous sample",
                            "received_at": row["received_at"],
                            "details": details,
                        },
                    )
                )

            if row["valid_co2"] == 0:
                events.append(
                    (
                        dt,
                        row_id,
                        {
                            "id": f"tel-{row_id}-valid-co2",
                            "node_id": row["node_id"],
                            "severity": "warning",
                            "code": "INVALID_CO2",
                            "message": "CO2 sensor reading is invalid or stale",
                            "received_at": row["received_at"],
                            "details": details,
                        },
                    )
                )

            if row["valid_th"] == 0:
                events.append(
                    (
                        dt,
                        row_id,
                        {
                            "id": f"tel-{row_id}-valid-th",
                            "node_id": row["node_id"],
                            "severity": "warning",
                            "code": "INVALID_TH",
                            "message": "Temperature/humidity sensor reading is invalid or stale",
                            "received_at": row["received_at"],
                            "details": details,
                        },
                    )
                )

    if "status" in tables:
        clauses = ["online = 0"]
        params = []
        if node_id:
            clauses.append("node_id = ?")
            params.append(node_id)
        t_clauses, t_params = _build_time_where("received_at", start_dt, end_dt)
        clauses.extend(t_clauses)
        params.extend(t_params)

        rows = conn.execute(
            f"""
            SELECT id, received_at, node_id, online, ip, fw, retained
            FROM status
            WHERE {' AND '.join(clauses)}
            ORDER BY COALESCE(CASE WHEN typeof(received_at) IN ('integer', 'real') THEN CAST(received_at AS REAL) ELSE (julianday(received_at) - 2440587.5) * 86400.0 END, 0) DESC, id DESC
            LIMIT ?
            """,
            [*params, limit],
        ).fetchall()

        for row in rows:
            dt = parse_timestamp(row["received_at"]) or epoch_min
            row_id = int(row["id"])
            events.append(
                (
                    dt,
                    row_id,
                    {
                        "id": f"st-{row_id}-offline",
                        "node_id": row["node_id"],
                        "severity": "critical",
                        "code": "NODE_OFFLINE",
                        "message": "Station reported offline",
                        "received_at": row["received_at"],
                        "details": {
                            "ip": row["ip"],
                            "fw": row["fw"],
                            "retained": _to_bool(row["retained"]),
                        },
                    },
                )
            )

    events.sort(key=lambda item: (item[0], item[1]), reverse=True)
    return [item[2] for item in events[:limit]]
