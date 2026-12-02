"""Subscribe to <base>/+/telemetry and <base>/+/status and persist to SQLite."""
import logging
import os

import db

HOST = os.getenv("MQTT_HOST", "mosquitto_public")
PORT = int(os.getenv("MQTT_PORT", "1883"))
USER = os.getenv("MQTT_USER") or None
PASSWORD = os.getenv("MQTT_PASSWORD") or None
BASE = os.getenv("MQTT_BASE_TOPIC", "miotGarden")
DB_PATH = os.getenv("DB_PATH", "/data/telemetry.db")

log = logging.getLogger("collector")


def handle(con, topic, payload, retained):
    """Returns True if a row was stored. Pure function for tests."""
    parts = topic.split("/")
    if len(parts) != 3 or parts[0] != BASE or parts[2] not in ("telemetry", "status"):
        return False
    obj = db.parse(payload)
    if obj is None:
        log.warning("non-JSON payload on %s ignored", topic)
        return False
    node_id = parts[1]
    if parts[2] == "telemetry":
        return db.insert_telemetry(con, node_id, obj, payload)
    db.insert_status(con, node_id, obj, payload, retained)
    return True


def main():
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    import paho.mqtt.client as mqtt

    con = db.connect(DB_PATH)
    try:
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="miotGarden-collector")
    except AttributeError:  # paho 1.x
        client = mqtt.Client(client_id="miotGarden-collector")
    if USER:
        client.username_pw_set(USER, PASSWORD)

    def on_connect(c, *_):
        log.info("connected to %s:%s", HOST, PORT)
        c.subscribe([(f"{BASE}/+/telemetry", 1), (f"{BASE}/+/status", 1)])

    def on_message(c, _u, msg):
        try:
            handle(con, msg.topic, msg.payload.decode("utf-8", "replace"), msg.retain)
        except Exception:
            log.exception("failed handling %s", msg.topic)

    client.on_connect = on_connect
    client.on_message = on_message
    client.reconnect_delay_set(1, 30)
    client.connect(HOST, PORT, keepalive=60)
    client.loop_forever(retry_first_connection=True)


if __name__ == "__main__":
    main()
