from app.services.command_tracker import (
    register_command,
    update_command,
    get_command_status,
    remove_command,
)


import pytest

from app.services import command_tracker as tracker


@pytest.fixture(autouse=True)
def clear_commands():
    tracker.commands.clear()

    yield

    tracker.commands.clear()

def test_register_command():
    tracker.register_command("command-1")

    assert tracker.get_command_status("command-1") == "pending"


def test_update_command():
    tracker.register_command("command-1")
    tracker.update_command("command-1", "transmitted")

    assert tracker.get_command_status("command-1") == "transmitted"


def test_remove_command():
    tracker.register_command("command-1")
    tracker.remove_command("command-1")

    assert tracker.get_command_status("command-1") is None


def test_unknown_command():
    assert tracker.get_command_status("unknown") is None


def test_update_unknown_command():
    tracker.update_command("unknown", "transmitted")

    assert tracker.get_command_status("unknown") is None

def test_command_timeout(monkeypatch):
    tracker.register_command("command-1")

    created_at = tracker.commands["command-1"]["created_at"]

    monkeypatch.setattr(
        tracker.time,
        "monotonic",
        lambda: created_at + tracker.COMMAND_TIMEOUT + 1,
    )

    assert tracker.get_command_status("command-1") == "unconfirmed"


def test_command_expiration(monkeypatch):
    tracker.register_command("command-1")

    created_at = tracker.commands["command-1"]["created_at"]

    monkeypatch.setattr(
        tracker.time,
        "monotonic",
        lambda: created_at + tracker.RECORD_TTL + 1,
    )

    assert tracker.get_command_status("command-1") is None
    assert "command-1" not in tracker.commands

