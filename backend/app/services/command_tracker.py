import time
from threading import Lock


commands: dict[str, dict] = {}
lock = Lock()

COMMAND_TIMEOUT = 25
RECORD_TTL = 300


def register_command(command_id: str):
    with lock:
        now = time.monotonic()

        expired = [
            key
            for key, value in commands.items()
            if now - value["created_at"] > RECORD_TTL
        ]

        for key in expired:
            del commands[key]

        commands[command_id] = {
            "status": "pending",
            "created_at": now
        }


def update_command(command_id: str, status: str):
    with lock:
        if command_id in commands:
            commands[command_id]["status"] = status


def remove_command(command_id: str):
    with lock:
        commands.pop(command_id, None)


def get_command_status(command_id: str) -> str | None:
    with lock:
        command = commands.get(command_id)

        if command is None:
            return None

        elapsed = time.monotonic() - command["created_at"]

        if elapsed > RECORD_TTL:
            del commands[command_id]
            return None

        if command["status"] == "pending":
            if elapsed > COMMAND_TIMEOUT:
                return "unconfirmed"

        return command["status"]