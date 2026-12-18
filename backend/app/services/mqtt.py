import ssl
import json
import time
import paho.mqtt.client as mqtt

from threading import Lock
from uuid import uuid4
from app.config import settings
from app.services.command_tracker import (
    register_command,
    update_command,
    remove_command
)

controller_status = "unknown"
status_lock = Lock()


def set_controller_status(status: str):
    global controller_status

    with status_lock:
        controller_status = status


def get_controller_status() -> str:
    with status_lock:
        return controller_status

def publish_rf_command(
    client: mqtt.Client,
    path: str
) -> str | None:

    if not client.is_connected():
        return None

    command_id = str(uuid4())

    payload = {
        "action": "rf",
        "command_id": command_id,
        "path": path,
        "expires_at": int(time.time()) + 20
    }

    register_command(command_id)

    result = client.publish(
        topic="home/controller/commands",
        payload=json.dumps(payload),
        qos=1,
        retain=False
    )

    if result.rc != mqtt.MQTT_ERR_SUCCESS:
        remove_command(command_id)
        return None

    return command_id


def on_disconnect(
    client,
    userdata,
    disconnect_flags,
    reason_code,
    properties
):
    set_controller_status("unknown")

    print(f"Disconnected from MQTT broker: {reason_code}")


def on_connect(client, userdata, flags, reason_code, properties):
    set_controller_status("unknown")
    if reason_code == 0:
        print("Successfully connected to MQTT broker")

        client.subscribe([
            ("home/controller/responses", 1),
            ("home/controller/status", 1)
        ])
    else:
        print(f"Connection failed: {reason_code}")

def on_message(client, userdata, message):
    topic = message.topic
    payload = message.payload.decode("utf-8", errors="replace")

    print(f"MQTT message received: {topic}")
    print(f"Payload: {payload}")

    if topic == "home/controller/status":
        if payload in ("online", "offline"):
            set_controller_status(payload)

        return

    if topic != "home/controller/responses":
        return

    try:
        response = json.loads(payload)
    except json.JSONDecodeError:
        return

    if not isinstance(response, dict):
        return

    command_id = response.get("command_id")
    status = response.get("status")

    if isinstance(command_id, str) and isinstance(status, str):
        update_command(command_id, status)


def create_mqtt_client() -> mqtt.Client:
    client = mqtt.Client(
        mqtt.CallbackAPIVersion.VERSION2
    )

    client.username_pw_set(
        settings.mqtt_username,
        settings.mqtt_password
    )

    if settings.mqtt_use_tls:
        client.tls_set_context(ssl.create_default_context())

    client.on_connect = on_connect
    client.on_message = on_message
    client.on_disconnect = on_disconnect

    return client


def publish_ping(client: mqtt.Client) -> bool:
    if not client.is_connected():
        return False

    result = client.publish(
        topic="home/controller/commands",
        payload='{"action": "ping"}',
        qos=1,
        retain=False
    )

    return result.rc == mqtt.MQTT_ERR_SUCCESS


if __name__ == "__main__":
    client = create_mqtt_client()

    client.connect(
        settings.mqtt_host,
        settings.mqtt_port,
        settings.mqtt_keepalive
    )

    try:
        client.loop_forever()
    except KeyboardInterrupt:
        client.disconnect()