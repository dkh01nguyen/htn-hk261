"""Export stored telemetry/status to CSV.

Example:
  python export.py --node slave-022c --from 2026-11-24 --to 2026-11-30 --out esp32.csv
Dates are interpreted in --tz (default +07:00). --to as a bare date is inclusive (whole day).
"""
import argparse
import csv
import os
import sys
from datetime import datetime, timedelta, timezone

import db

COLS = ["received_at", "kind", "node_id", "seq", "uptime_s", "rssi", "label", "anomaly",
        "anomaly_event", "co2_ppm", "temperature_c", "humidity_rh", "valid_co2", "valid_th",
        "online", "ip", "fw", "label_name"]


def parse_tz(s):
    sign = -1 if s.startswith("-") else 1
    h, _, m = s.lstrip("+-").partition(":")
    return timezone(sign * timedelta(hours=int(h), minutes=int(m or 0)))


def parse_when(s, tz, end=False):
    if s is None:
        return None
    dateonly = len(s) == 10
    dt = datetime.fromisoformat(s.replace(" ", "T")).replace(tzinfo=tz)
    if dateonly and end:
        dt += timedelta(days=1)
    return dt.timestamp()


def export(con, node, start, end, tz, out, include_status=True):
    where, args = ["received_at >= ?", "received_at < ?"], [start or 0, end or 4e12]
    if node:
        where.append("node_id = ?")
        args.append(node)
    w = " AND ".join(where)
    rows = []
    for r in con.execute(f"SELECT * FROM telemetry WHERE {w}", args):
        rows.append((r["received_at"], "telemetry", dict(r)))
    if include_status:
        for r in con.execute(f"SELECT * FROM status WHERE {w}", args):
            rows.append((r["received_at"], "status", dict(r)))
    rows.sort(key=lambda x: x[0])
    wr = csv.writer(out)
    wr.writerow(COLS)
    for ts, kind, r in rows:
        r["received_at"] = datetime.fromtimestamp(ts, tz).isoformat(sep=" ", timespec="seconds")
        r["kind"] = kind
        if kind == "telemetry":
            lbl = db.coerce_label(r.get("label"))
            r["label"] = lbl if lbl is not None else r.get("label")
            r["label_name"] = db.label_name(lbl)
            anom = db.resolve_anomaly(r.get("anomaly"), lbl)
            r["anomaly"] = "" if anom is None else ("true" if anom else "false")
        wr.writerow(["" if r.get(c) is None else r.get(c) for c in COLS])
    return len(rows)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--db", default=os.getenv("DB_PATH", "/data/telemetry.db"))
    p.add_argument("--node", help="node id, e.g. slave-022c (default: all)")
    p.add_argument("--from", dest="start", help="start, YYYY-MM-DD[ HH:MM[:SS]] (default: earliest)")
    p.add_argument("--to", dest="end", help="end (default: latest)")
    p.add_argument("--tz", default=os.getenv("EXPORT_TZ", "+07:00"))
    p.add_argument("--out", default="-", help="CSV path or - for stdout")
    p.add_argument("--no-status", action="store_true")
    p.add_argument("--list-nodes", action="store_true")
    a = p.parse_args(argv)
    con = db.connect(a.db)
    if a.list_nodes:
        for r in con.execute("SELECT node_id, COUNT(*) n, MIN(received_at) a, MAX(received_at) b "
                             "FROM telemetry GROUP BY node_id"):
            tz = parse_tz(a.tz)
            f = lambda t: datetime.fromtimestamp(t, tz).isoformat(sep=" ", timespec="seconds")
            print(f"{r['node_id']}\t{r['n']} rows\t{f(r['a'])} .. {f(r['b'])}")
        return 0
    tz = parse_tz(a.tz)
    start, end = parse_when(a.start, tz), parse_when(a.end, tz, end=True)
    if a.out == "-":
        n = export(con, a.node, start, end, tz, sys.stdout, not a.no_status)
    else:
        with open(a.out, "w", newline="", encoding="utf-8") as f:
            n = export(con, a.node, start, end, tz, f, not a.no_status)
        print(f"exported {n} rows to {a.out}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
