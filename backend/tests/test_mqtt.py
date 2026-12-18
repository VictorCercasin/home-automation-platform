import json
import time
import pytest

import paho.mqtt.client as mqtt

from unittest.mock import MagicMock
from app.services import command_tracker as tracker
from app.services.mqtt import publish_rf_command, publish_ping


@pytest.fixture
def mqtt_client():
    client = MagicMock(spec=mqtt.Client)

    client.is_connected.return_value = True
    client.publish.return_value.rc = mqtt.MQTT_ERR_SUCCESS

    return client


@pytest.fixture(autouse=True)
def clear_commands():
    tracker.commands.clear()

    yield

    tracker.commands.clear()

def test_publish_rf_command_disconnected(mqtt_client):
    mqtt_client.is_connected.return_value = False

    result = publish_rf_command(mqtt_client, "/sala/luz")

    assert result is None
    assert not tracker.commands

    mqtt_client.publish.assert_not_called()


def test_publish_rf_command_success(mqtt_client):
    command_id = publish_rf_command(mqtt_client, "/sala/luz")

    assert command_id is not None
    assert tracker.get_command_status(command_id) == "pending"

    mqtt_client.publish.assert_called_once()


def test_publish_rf_command_failure(mqtt_client):
    mqtt_client.publish.return_value.rc = mqtt.MQTT_ERR_NO_CONN

    result = publish_rf_command(mqtt_client, "/sala/luz")

    assert result is None
    assert not tracker.commands

def test_publish_rf_command_payload(mqtt_client):
    before = int(time.time())

    command_id = publish_rf_command(mqtt_client, "/sala/luz")

    after = int(time.time())

    kwargs = mqtt_client.publish.call_args.kwargs
    payload = json.loads(kwargs["payload"])

    assert payload["action"] == "rf"
    assert payload["command_id"] == command_id
    assert payload["path"] == "/sala/luz"
    assert before + 20 <= payload["expires_at"] <= after + 20

    assert kwargs["topic"] == "home/controller/commands"
    assert kwargs["qos"] == 1
    assert kwargs["retain"] is False

def test_publish_ping_disconnected(mqtt_client):
    mqtt_client.is_connected.return_value = False

    assert publish_ping(mqtt_client) is False

    mqtt_client.publish.assert_not_called()


def test_publish_ping_success(mqtt_client):
    assert publish_ping(mqtt_client) is True

    mqtt_client.publish.assert_called_once_with(
        topic="home/controller/commands",
        payload='{"action": "ping"}',
        qos=1,
        retain=False,
    )


def test_publish_ping_failure(mqtt_client):
    mqtt_client.publish.return_value.rc = mqtt.MQTT_ERR_NO_CONN

    assert publish_ping(mqtt_client) is False

