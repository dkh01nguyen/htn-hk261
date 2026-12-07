import io, json, os, sys, unittest
sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import db, collector, export

T = json.dumps({"node_id": "slave-022c", "seq": 1, "uptime_s": 30, "rssi": -60, "label": 0,
                "anomaly": False, "anomaly_event": False,
                "sensors": {"co2_ppm": 600, "temperature_c": 27.5, "humidity_rh": None},
                "valid": {"co2": True, "th": False}})


class T1(unittest.TestCase):
    def setUp(self):
        self.con = db.connect(":memory:")

    def test_store_reboot_and_export(self):
        self.assertTrue(collector.handle(self.con, "miotGarden/slave-022c/telemetry", T, False))
        # Same (node_id, seq, uptime_s) after device reboot must also be stored.
        self.assertTrue(collector.handle(self.con, "miotGarden/slave-022c/telemetry", T, False))
        self.assertEqual(self.con.execute("select count(*) from telemetry").fetchone()[0], 2)
        collector.handle(self.con, "miotGarden/slave-022c/status", '{"online":false}', True)
        collector.handle(self.con, "miotGarden/other/telemetry", T.replace("1,", "2,", 1), False)
        self.assertFalse(collector.handle(self.con, "miotGarden/slave-022c/telemetry", "garbage", False))
        out = io.StringIO()
        n = export.export(self.con, "slave-022c", None, None, export.parse_tz("+07:00"), out)
        self.assertEqual(n, 3)
        lines = out.getvalue().strip().splitlines()
        header = lines[0].split(",")
        self.assertEqual(header[0], "received_at")
        self.assertIn("label_name", header)
        self.assertIn("co2_ppm", header)
        self.assertIn("600.0", lines[1])
        self.assertIn(",0,false,", lines[1])
        self.assertIn(",OPTIMAL", lines[1])

    def test_label_enum_and_anomaly_derivation(self):
        payload = json.dumps({
            "node_id": "slave-ml",
            "seq": 5,
            "uptime_s": 120,
            "rssi": -55,
            "label": 2.0,  # FUNGAL_RISK without explicit anomaly boolean
            "sensors": {"co2_ppm": 650, "temperature_c": 26.0, "humidity_rh": 92.0},
            "valid": {"co2": True, "th": True},
        })
        self.assertTrue(collector.handle(self.con, "miotGarden/slave-ml/telemetry", payload, False))
        row = self.con.execute("SELECT label, anomaly FROM telemetry WHERE node_id = 'slave-ml'").fetchone()
        self.assertEqual(row["label"], int(db.TelemetryLabel.FUNGAL_RISK))
        self.assertEqual(row["anomaly"], 1)

        out = io.StringIO()
        n = export.export(self.con, "slave-ml", None, None, export.parse_tz("+07:00"), out)
        self.assertEqual(n, 1)
        cols = out.getvalue().strip().splitlines()[1].split(",")
        self.assertEqual(cols[6], "2")
        self.assertEqual(cols[7], "true")
        self.assertEqual(cols[17], "FUNGAL_RISK")

    def test_window(self):
        db.insert_telemetry(self.con, "n", json.loads(T), T, ts=1000)
        out = io.StringIO()
        tz = export.parse_tz("+00:00")
        self.assertEqual(export.export(self.con, "n", 2000, None, tz, out), 0)
        self.assertEqual(export.export(self.con, "n", 0, 2000, tz, io.StringIO()), 1)


if __name__ == "__main__":
    unittest.main()
