"""Pytest suite for the miotGarden read-only FastAPI backend."""

from __future__ import annotations

import csv
import io
import json
import sqlite3
import sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

import pytest
from fastapi.testclient import TestClient

_WEB_DIR = Path(__file__).resolve().parents[2]
if str(_WEB_DIR) not in sys.path:
    sys.path.insert(0, str(_WEB_DIR))

from backend import db as db_mod
from backend.main import create_app


def _create_schema(conn: sqlite3.Connection) -> None:
    conn.execute("PRAGMA journal_mode = WAL")
    conn.execute(
        """
        CREATE TABLE telemetry (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            received_at TEXT NOT NULL,
            node_id TEXT NOT NULL,
            seq INTEGER,
            uptime_s INTEGER,
            rssi INTEGER,
            label INTEGER,
            anomaly INTEGER,
            anomaly_event INTEGER,
            co2_ppm REAL,
            temperature_c REAL,
            humidity_rh REAL,
            valid_co2 INTEGER,
            valid_th INTEGER,
            raw TEXT
        )
        """
    )
    conn.execute(
        """
        CREATE TABLE status (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            received_at TEXT NOT NULL,
            node_id TEXT NOT NULL,
            online INTEGER,
            ip TEXT,
            fw TEXT,
            retained INTEGER,
            raw TEXT
        )
        """
    )
    conn.commit()


def _seed_wal_db(db_path: Path, now: datetime) -> None:
    conn = sqlite3.connect(str(db_path))
    _create_schema(conn)

    # Station 1: slave-a1b2 (explicitly online, valid recent telemetry + older >24h point)
    t_old = (now - timedelta(days=3)).isoformat()
    t_2h = (now - timedelta(hours=2)).isoformat()
    t_1h = (now - timedelta(hours=1)).isoformat()
    t_30s = (now - timedelta(seconds=30)).isoformat()

    conn.execute(
        """
        INSERT INTO status (received_at, node_id, online, ip, fw, retained, raw)
        VALUES (?, 'slave-a1b2', 1, '192.168.1.45', '0.1.0', 1, '{}')
        """,
        (t_1h,),
    )
    telemetry_rows = [
        (t_old, "slave-a1b2", 1, 10, -70, 0, 0, 0, 9999.0, 99.0, 99.0, 1, 1, "{}"),
        (t_2h, "slave-a1b2", 10, 100, -60, 0, 0, 0, 500.0, 25.0, 60.0, 1, 1, "{}"),
        (t_1h, "slave-a1b2", 11, 200, -58, 0, 0, 1, 600.0, 27.0, 66.0, 1, 1, "{}"),
        # Invalid reading inside 24h should be excluded from min/max/avg
        (t_30s, "slave-a1b2", 12, 260, -55, 0, 0, 0, 700.0, 29.0, 72.0, 1, 1, "{}"),
    ]
    conn.executemany(
        """
        INSERT INTO telemetry (
            received_at, node_id, seq, uptime_s, rssi, label,
            anomaly, anomaly_event, co2_ppm, temperature_c,
            humidity_rh, valid_co2, valid_th, raw
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        """,
        telemetry_rows,
    )

    # Station 2: slave-c3d4 (no status row, telemetry 40s ago -> inferred online)
    t_40s = (now - timedelta(seconds=40)).isoformat()
    conn.execute(
        """
        INSERT INTO telemetry (
            received_at, node_id, seq, uptime_s, rssi, label,
            anomaly, anomaly_event, co2_ppm, temperature_c,
            humidity_rh, valid_co2, valid_th, raw
        ) VALUES (?, 'slave-c3d4', 5, 90, -62, 0, 0, 0, 450.0, 24.5, 58.0, 1, 1, '{}')
        """,
        (t_40s,),
    )

    # Station 3: slave-e5f6 (online then LWT offline without ip/fw, active anomaly + invalid CO2)
    t_3h = (now - timedelta(hours=3)).isoformat()
    t_5m = (now - timedelta(minutes=5)).isoformat()
    conn.execute(
        """
        INSERT INTO status (received_at, node_id, online, ip, fw, retained, raw)
        VALUES (?, 'slave-e5f6', 1, '192.168.1.99', '0.1.2', 1, '{}')
        """,
        (t_3h,),
    )
    conn.execute(
        """
        INSERT INTO status (received_at, node_id, online, ip, fw, retained, raw)
        VALUES (?, 'slave-e5f6', 0, NULL, NULL, 1, '{}')
        """,
        (t_5m,),
    )
    conn.execute(
        """
        INSERT INTO telemetry (
            received_at, node_id, seq, uptime_s, rssi, label,
            anomaly, anomaly_event, co2_ppm, temperature_c,
            humidity_rh, valid_co2, valid_th, raw
        ) VALUES (?, 'slave-e5f6', 7, 300, -78, 1, 1, 1, NULL, 31.2, 80.5, 0, 1, '{}')
        """,
        (t_5m,),
    )

    # Station 4: slave-g7h8 (no status row, telemetry 10 minutes ago -> inferred offline)
    t_10m = (now - timedelta(minutes=10)).isoformat()
    conn.execute(
        """
        INSERT INTO telemetry (
            received_at, node_id, seq, uptime_s, rssi, label,
            anomaly, anomaly_event, co2_ppm, temperature_c,
            humidity_rh, valid_co2, valid_th, raw
        ) VALUES (?, 'slave-g7h8', 2, 60, -68, 0, 0, 0, 520.0, 26.0, 62.0, 1, 0, '{}')
        """,
        (t_10m,),
    )

    conn.commit()
    conn.close()


@pytest.fixture
def missing_db_client(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> TestClient:
    monkeypatch.setenv("DB_PATH", str(tmp_path / "does_not_exist.db"))
    monkeypatch.delenv("CORS_ORIGINS", raising=False)
    monkeypatch.setenv("FRONTEND_DIST", str(tmp_path / "no_dist"))
    return TestClient(create_app())


@pytest.fixture
def wal_db_path(tmp_path: Path) -> Path:
    db_path = tmp_path / "telemetry.db"
    _seed_wal_db(db_path, datetime.now(timezone.utc))
    return db_path


@pytest.fixture
def seeded_client(wal_db_path: Path, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> TestClient:
    monkeypatch.setenv("DB_PATH", str(wal_db_path))
    monkeypatch.delenv("CORS_ORIGINS", raising=False)
    monkeypatch.setenv("FRONTEND_DIST", str(tmp_path / "no_dist"))
    return TestClient(create_app())


def test_missing_db_graceful(missing_db_client: TestClient) -> None:
    health = missing_db_client.get("/api/health")
    assert health.status_code == 200
    data = health.json()
    assert data["status"] == "ok"
    assert data["db_exists"] is False
    assert data["telemetry_count"] == 0
    assert data["station_count"] == 0

    overview = missing_db_client.get("/api/overview")
    assert overview.status_code == 200
    ov = overview.json()
    assert ov["summary"]["total_stations"] == 0
    assert ov["summary"]["total_records"] == 0
    assert ov["stations"] == []
    assert ov["recent_telemetry"] == []
    assert ov["recent_alerts"] == []

    stations = missing_db_client.get("/api/stations")
    assert stations.status_code == 200
    assert stations.json() == {"items": [], "total": 0}

    assert missing_db_client.get("/api/stations/slave-a1b2").status_code == 404
    assert missing_db_client.get("/api/alerts").json() == {"items": []}


def test_empty_db_without_tables_graceful(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    empty_db = tmp_path / "empty.db"
    sqlite3.connect(str(empty_db)).close()
    monkeypatch.setenv("DB_PATH", str(empty_db))
    monkeypatch.setenv("FRONTEND_DIST", str(tmp_path / "no_dist"))
    client = TestClient(create_app())

    health = client.get("/api/health")
    assert health.status_code == 200
    assert health.json()["db_exists"] is True
    assert health.json()["telemetry_count"] == 0
    assert health.json()["station_count"] == 0

    assert client.get("/api/overview").status_code == 200
    assert client.get("/api/stations").json() == {"items": [], "total": 0}
    assert client.get("/api/alerts").json() == {"items": []}


def test_readonly_pragma_enforced(wal_db_path: Path) -> None:
    conn = db_mod.open_readonly_connection(wal_db_path)
    assert conn is not None
    try:
        with pytest.raises(sqlite3.OperationalError):
            conn.execute("DELETE FROM telemetry")
    finally:
        conn.close()


def test_health_and_overview(seeded_client: TestClient) -> None:
    health = seeded_client.get("/api/health")
    assert health.status_code == 200
    h = health.json()
    assert h["db_exists"] is True
    assert h["telemetry_count"] == 7
    assert h["station_count"] == 4

    overview = seeded_client.get("/api/overview")
    assert overview.status_code == 200
    ov = overview.json()
    summary = ov["summary"]
    assert summary["total_stations"] == 4
    assert summary["online_stations"] == 2  # slave-a1b2 + slave-c3d4
    assert summary["offline_stations"] == 2  # slave-e5f6 + slave-g7h8
    assert summary["total_records"] == 7
    assert summary["active_anomalies"] == 1  # slave-e5f6
    assert summary["latest_received_at"] is not None

    by_id = {st["node_id"]: st for st in ov["stations"]}
    assert by_id["slave-a1b2"]["online"] is True
    assert by_id["slave-a1b2"]["has_alert"] is False
    assert by_id["slave-a1b2"]["record_count"] == 4
    assert by_id["slave-c3d4"]["online"] is True
    assert by_id["slave-e5f6"]["online"] is False
    assert by_id["slave-e5f6"]["ip"] == "192.168.1.99"
    assert by_id["slave-e5f6"]["fw"] == "0.1.2"
    assert by_id["slave-e5f6"]["has_alert"] is True
    assert by_id["slave-g7h8"]["online"] is False
    assert by_id["slave-g7h8"]["has_alert"] is True
    assert len(ov["recent_telemetry"]) == 7
    assert len(ov["recent_alerts"]) > 0


def test_stations_filter_and_sort(seeded_client: TestClient) -> None:
    res = seeded_client.get("/api/stations", params={"status": "online"})
    assert res.status_code == 200
    assert [s["node_id"] for s in res.json()["items"]] == ["slave-a1b2", "slave-c3d4"]

    res = seeded_client.get("/api/stations", params={"status": "offline"})
    assert [s["node_id"] for s in res.json()["items"]] == ["slave-e5f6", "slave-g7h8"]

    res = seeded_client.get("/api/stations", params={"status": "alert"})
    assert [s["node_id"] for s in res.json()["items"]] == ["slave-e5f6", "slave-g7h8"]

    res = seeded_client.get("/api/stations", params={"search": "192.168.1.99"})
    assert res.json()["total"] == 1
    assert res.json()["items"][0]["node_id"] == "slave-e5f6"

    # Sort by co2_ppm desc; slave-e5f6 has NULL co2_ppm so it stays last
    res = seeded_client.get(
        "/api/stations", params={"sort_by": "co2_ppm", "sort_dir": "desc"}
    )
    assert [s["node_id"] for s in res.json()["items"]] == [
        "slave-a1b2",
        "slave-g7h8",
        "slave-c3d4",
        "slave-e5f6",
    ]

    res = seeded_client.get(
        "/api/stations", params={"sort_by": "record_count", "sort_dir": "desc"}
    )
    assert res.json()["items"][0]["node_id"] == "slave-a1b2"


def test_station_detail_and_404(seeded_client: TestClient) -> None:
    detail = seeded_client.get("/api/stations/slave-a1b2")
    assert detail.status_code == 200
    d = detail.json()
    assert d["node_id"] == "slave-a1b2"
    stats = d["stats_24h"]
    # 3 rows in last 24h (500, 600, 700); 3-day-old 9999 row excluded
    assert stats["record_count_24h"] == 3
    assert stats["co2_min"] == 500.0
    assert stats["co2_max"] == 700.0
    assert stats["co2_avg"] == 600.0
    assert stats["temp_min"] == 25.0
    assert stats["temp_max"] == 29.0
    assert stats["temp_avg"] == 27.0
    assert stats["rh_min"] == 60.0
    assert stats["rh_max"] == 72.0
    assert stats["rh_avg"] == 66.0

    # Unknown station returns 404 across station endpoints
    assert seeded_client.get("/api/stations/unknown-node").status_code == 404
    assert seeded_client.get("/api/stations/unknown-node/telemetry").status_code == 404
    assert seeded_client.get("/api/stations/unknown-node/status").status_code == 404
    assert seeded_client.get("/api/stations/unknown-node/export").status_code == 404


def test_station_telemetry_downsampling(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    db_path = tmp_path / "dense.db"
    conn = sqlite3.connect(str(db_path))
    _create_schema(conn)
    base = datetime.now(timezone.utc) - timedelta(hours=2)
    rows = [
        (
            (base + timedelta(seconds=i * 30)).isoformat(),
            "slave-dense",
            i,
            i * 30,
            -60,
            0,
            0,
            0,
            400.0 + i,
            25.0,
            60.0,
            1,
            1,
            "{}",
        )
        for i in range(50)
    ]
    conn.executemany(
        """
        INSERT INTO telemetry (
            received_at, node_id, seq, uptime_s, rssi, label,
            anomaly, anomaly_event, co2_ppm, temperature_c,
            humidity_rh, valid_co2, valid_th, raw
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        """,
        rows,
    )
    conn.commit()
    conn.close()

    monkeypatch.setenv("DB_PATH", str(db_path))
    monkeypatch.setenv("FRONTEND_DIST", str(tmp_path / "no_dist"))
    client = TestClient(create_app())

    res = client.get(
        "/api/stations/slave-dense/telemetry", params={"range": "24h", "limit": 10}
    )
    assert res.status_code == 200
    payload = res.json()
    assert payload["count"] == 10
    pts = payload["points"]
    assert len(pts) == 10
    assert pts[0]["seq"] == 0
    assert pts[-1]["seq"] == 49
    seqs = [p["seq"] for p in pts]
    assert seqs == sorted(seqs)
    assert len(set(seqs)) == 10


def test_station_status_and_exports(seeded_client: TestClient) -> None:
    st_res = seeded_client.get("/api/stations/slave-e5f6/status")
    assert st_res.status_code == 200
    items = st_res.json()["items"]
    assert len(items) == 2
    assert items[0]["online"] is False
    assert items[1]["online"] is True

    # CSV export with +07:00 timezone and status included
    csv_res = seeded_client.get(
        "/api/stations/slave-a1b2/export",
        params={"format": "csv", "range": "all", "include_status": "true", "tz": "+07:00"},
    )
    assert csv_res.status_code == 200
    assert (
        csv_res.headers["content-disposition"]
        == 'attachment; filename="slave-a1b2-telemetry.csv"'
    )
    reader = list(csv.reader(io.StringIO(csv_res.text)))
    assert reader[0] == [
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
    ]
    # 4 telemetry rows + 1 status row
    assert len(reader) == 6
    assert any(row[1] == "status" and row[14] == "1" for row in reader[1:])
    telemetry_rows_csv = [row for row in reader[1:] if row[1] == "telemetry"]
    assert all(row[7] == "false" and row[17] == "OPTIMAL" for row in telemetry_rows_csv)
    assert all(row[0].endswith("+07:00") for row in reader[1:])

    # JSON export without status
    json_res = seeded_client.get(
        "/api/stations/slave-a1b2/export",
        params={"format": "json", "range": "24h", "include_status": "false", "tz": "+07:00"},
    )
    assert json_res.status_code == 200
    assert (
        json_res.headers["content-disposition"]
        == 'attachment; filename="slave-a1b2-telemetry.json"'
    )
    records = json.loads(json_res.text)
    assert len(records) == 3
    assert all(r["kind"] == "telemetry" for r in records)
    assert all(isinstance(r["label"], int) and r["label_name"] == "OPTIMAL" for r in records)
    assert all(r["anomaly"] is False for r in records)
    assert all(r["received_at"].endswith("+07:00") for r in records)


def test_alerts_and_unknown_api_404(seeded_client: TestClient) -> None:
    res = seeded_client.get("/api/alerts", params={"range": "24h"})
    assert res.status_code == 200
    codes = {item["code"] for item in res.json()["items"]}
    assert {"ANOMALY_ACTIVE", "ANOMALY_EVENT", "INVALID_CO2", "INVALID_TH", "NODE_OFFLINE"} <= codes

    filtered = seeded_client.get("/api/alerts", params={"node_id": "slave-e5f6"})
    assert filtered.status_code == 200
    assert all(item["node_id"] == "slave-e5f6" for item in filtered.json()["items"])

    unknown_api = seeded_client.get("/api/does-not-exist")
    assert unknown_api.status_code == 404
    assert unknown_api.json() == {"detail": "Not Found"}


def test_spa_serving_and_cors(
    wal_db_path: Path, tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    dist_dir = tmp_path / "dist"
    assets_dir = dist_dir / "assets"
    assets_dir.mkdir(parents=True)
    (dist_dir / "index.html").write_text("<html><body>miotGarden SPA</body></html>", encoding="utf-8")
    (dist_dir / "theme-init.js").write_text("console.log('theme');", encoding="utf-8")
    (assets_dir / "app.js").write_text("console.log('app');", encoding="utf-8")

    monkeypatch.setenv("DB_PATH", str(wal_db_path))
    monkeypatch.setenv("FRONTEND_DIST", str(dist_dir))
    monkeypatch.setenv("CORS_ORIGINS", "http://localhost:5173")

    client = TestClient(create_app())

    root_res = client.get("/")
    assert root_res.status_code == 200
    assert "miotGarden SPA" in root_res.text

    spa_res = client.get("/station/slave-a1b2")
    assert spa_res.status_code == 200
    assert "miotGarden SPA" in spa_res.text

    theme_res = client.get("/theme-init.js")
    assert theme_res.status_code == 200
    assert "console.log('theme')" in theme_res.text

    asset_res = client.get("/assets/app.js")
    assert asset_res.status_code == 200
    assert "console.log('app')" in asset_res.text

    # Unknown /api/* still returns JSON 404 instead of index.html
    api_404 = client.get("/api/nonexistent")
    assert api_404.status_code == 404
    assert api_404.json() == {"detail": "Not Found"}

    # CORS header returned when CORS_ORIGINS is configured
    cors_res = client.get("/api/health", headers={"Origin": "http://localhost:5173"})
    assert cors_res.status_code == 200
    assert cors_res.headers.get("access-control-allow-origin") == "http://localhost:5173"


def test_unix_epoch_timestamps_collector_schema(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    """Collector stores received_at as REAL unix epoch seconds; ensure sorting & range filters work."""
    db_path = tmp_path / "collector.db"
    conn = sqlite3.connect(str(db_path))
    conn.execute("PRAGMA journal_mode = WAL")
    conn.execute(
        """
        CREATE TABLE telemetry (
            id INTEGER PRIMARY KEY,
            received_at REAL NOT NULL,
            node_id TEXT NOT NULL,
            seq INTEGER, uptime_s REAL, rssi REAL, label REAL,
            anomaly INTEGER, anomaly_event INTEGER,
            co2_ppm REAL, temperature_c REAL, humidity_rh REAL,
            valid_co2 INTEGER, valid_th INTEGER,
            raw TEXT NOT NULL
        )
        """
    )
    conn.execute(
        """
        CREATE TABLE status (
            id INTEGER PRIMARY KEY,
            received_at REAL NOT NULL,
            node_id TEXT NOT NULL,
            online INTEGER, ip TEXT, fw TEXT, retained INTEGER,
            raw TEXT NOT NULL
        )
        """
    )
    now = datetime.now(timezone.utc)
    t_old = (now - timedelta(days=3)).timestamp()
    t_recent_1 = (now - timedelta(minutes=2)).timestamp()
    t_recent_2 = (now - timedelta(seconds=30)).timestamp()
    conn.execute(
        "INSERT INTO status(received_at,node_id,online,ip,fw,retained,raw) VALUES(?,?,?,?,?,?,?)",
        (t_recent_2, "slave-c99c", 1, "192.168.1.126", "0.1.0", 1, "{}"),
    )
    conn.execute(
        """INSERT INTO telemetry(received_at,node_id,seq,uptime_s,rssi,label,anomaly,anomaly_event,
           co2_ppm,temperature_c,humidity_rh,valid_co2,valid_th,raw)
           VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        (t_old, "slave-c99c", 0, 10.0, -50.0, 0.0, 0, 0, 999.0, 20.0, 50.0, 1, 1, "{}"),
    )
    conn.execute(
        """INSERT INTO telemetry(received_at,node_id,seq,uptime_s,rssi,label,anomaly,anomaly_event,
           co2_ppm,temperature_c,humidity_rh,valid_co2,valid_th,raw)
           VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        (t_recent_1, "slave-c99c", 1, 30.0, -35.0, 0.0, 0, 0, 1100.0, 24.0, 40.0, 1, 1, "{}"),
    )
    conn.execute(
        """INSERT INTO telemetry(received_at,node_id,seq,uptime_s,rssi,label,anomaly,anomaly_event,
           co2_ppm,temperature_c,humidity_rh,valid_co2,valid_th,raw)
           VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        (t_recent_2, "slave-c99c", 2, 60.0, -33.0, 0.0, 1, 1, 1200.0, 25.0, 42.0, 1, 1, "{}"),
    )
    conn.commit()
    conn.close()

    monkeypatch.setenv("DB_PATH", str(db_path))
    monkeypatch.setenv("FRONTEND_DIST", str(tmp_path / "no_dist"))
    client = TestClient(create_app())

    ov = client.get("/api/overview").json()
    assert ov["summary"]["total_stations"] == 1
    assert ov["summary"]["online_stations"] == 1
    assert ov["stations"][0]["latest"]["seq"] == 2

    detail = client.get("/api/stations/slave-c99c").json()
    assert detail["stats_24h"]["record_count_24h"] == 2
    assert detail["stats_24h"]["co2_avg"] == 1150.0

    tel = client.get("/api/stations/slave-c99c/telemetry", params={"range": "24h"}).json()
    assert tel["count"] == 2
    assert [p["seq"] for p in tel["points"]] == [1, 2]

    alerts = client.get("/api/alerts", params={"range": "24h"}).json()["items"]
    assert any(a["code"] == "ANOMALY_ACTIVE" for a in alerts)

    csv_res = client.get("/api/stations/slave-c99c/export", params={"format": "csv", "range": "24h"})
    assert csv_res.status_code == 200
    assert "slave-c99c" in csv_res.text


def test_tinyml_label_enum_and_anomaly_derivation(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    db_path = tmp_path / "tinyml.db"
    conn = sqlite3.connect(str(db_path))
    conn.execute("PRAGMA journal_mode = WAL")
    conn.execute(
        """
        CREATE TABLE telemetry (
            id INTEGER PRIMARY KEY,
            received_at REAL NOT NULL,
            node_id TEXT NOT NULL,
            seq INTEGER, uptime_s REAL, rssi REAL, label REAL,
            anomaly INTEGER, anomaly_event INTEGER,
            co2_ppm REAL, temperature_c REAL, humidity_rh REAL,
            valid_co2 INTEGER, valid_th INTEGER,
            raw TEXT NOT NULL
        )
        """
    )
    conn.execute(
        """
        CREATE TABLE status (
            id INTEGER PRIMARY KEY,
            received_at REAL NOT NULL,
            node_id TEXT NOT NULL,
            online INTEGER, ip TEXT, fw TEXT, retained INTEGER,
            raw TEXT NOT NULL
        )
        """
    )
    now_ts = datetime.now(timezone.utc).timestamp()
    rows = [
        (now_ts - 40, "node-0", 1, 30.0, -50.0, 0.0, None, 0, 500.0, 24.0, 60.0, 1, 1, "{}"),
        (now_ts - 30, "node-1", 1, 30.0, -52.0, 1.0, 1, 1, 600.0, 32.0, 55.0, 1, 1, "{}"),
        (now_ts - 20, "node-2", 1, 30.0, -54.0, 2.0, None, 0, 620.0, 25.0, 92.0, 1, 1, "{}"),
        (now_ts - 10, "node-3", 1, 30.0, -56.0, 3.0, None, 0, 310.0, 25.0, 60.0, 1, 1, "{}"),
        (now_ts - 5, "node-4", 1, 30.0, -58.0, 4.0, None, 0, 1800.0, 25.0, 60.0, 1, 1, "{}"),
    ]
    conn.executemany(
        """INSERT INTO telemetry(received_at,node_id,seq,uptime_s,rssi,label,anomaly,anomaly_event,
           co2_ppm,temperature_c,humidity_rh,valid_co2,valid_th,raw)
           VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""",
        rows,
    )
    conn.commit()
    conn.close()

    monkeypatch.setenv("DB_PATH", str(db_path))
    monkeypatch.setenv("FRONTEND_DIST", str(tmp_path / "no_dist"))
    client = TestClient(create_app())

    ov = client.get("/api/overview").json()
    assert ov["summary"]["active_anomalies"] == 4

    stations = client.get("/api/stations", params={"sort_by": "label", "sort_dir": "desc"}).json()["items"]
    assert [(st["latest"]["label"], st["latest"]["label_name"], st["latest"]["anomaly"]) for st in stations] == [
        (4, "CO2_EXCESS", True),
        (3, "CO2_STARVATION", True),
        (2, "FUNGAL_RISK", True),
        (1, "STOMATAL_CLOSURE", True),
        (0, "OPTIMAL", False),
    ]

    alerts = client.get("/api/alerts", params={"range": "24h"}).json()["items"]
    alert_labels = {a["details"]["label_name"] for a in alerts}
    assert {"STOMATAL_CLOSURE", "FUNGAL_RISK", "CO2_STARVATION", "CO2_EXCESS"} <= alert_labels
    node4_csv = client.get("/api/stations/node-4/export", params={"format": "csv"}).text
    assert ",4,true," in node4_csv
    assert ",CO2_EXCESS" in node4_csv
