from fastapi import APIRouter, Request, HTTPException, Depends

from app.dependencies import get_current_user,require_gate_permission
from app.schemas import RFCommand
from app.services.mqtt import publish_rf_command, get_controller_status, publish_ping
from app.services.command_tracker import get_command_status

router = APIRouter(
    prefix="/devices",
    tags=["Devices"],
    dependencies=[Depends(get_current_user)]
)


@router.post("/ping", status_code=202)
def ping(request: Request):
    client = request.app.state.mqtt_client

    if not publish_ping(client):
        raise HTTPException(
            status_code=503,
            detail="MQTT broker unavailable"
        )

    return {"status": "accepted"}


@router.post("/commands", status_code=202)
def send_command(command: RFCommand, request: Request):
    client = request.app.state.mqtt_client

    path = f"/{command.room}/{command.command}"

    command_id = publish_rf_command(client, path)

    if command_id is None:
        raise HTTPException(
            status_code=503,
            detail="MQTT broker unavailable"
        )

    return {
        "status": "accepted",
        "command_id": command_id
    }

@router.get("/commands/{command_id}")
def get_command(command_id: str):
    status = get_command_status(command_id)

    if status is None:
        raise HTTPException(
            status_code=404,
            detail="Command not found"
        )

    return {
        "command_id": command_id,
        "status": status
    }

@router.post(
    "/gate/activate",
    status_code=202,
    dependencies=[Depends(require_gate_permission)]
)
def activate_gate(request: Request):
    client = request.app.state.mqtt_client

    command_id = publish_rf_command(
        client,
        "/device/activate"
    )

    if command_id is None:
        raise HTTPException(
            status_code=503,
            detail="MQTT broker unavailable"
        )

    return {
        "status": "accepted",
        "command_id": command_id
    }


@router.get("/controller/status")
def controller_availability(request: Request):
    client = request.app.state.mqtt_client

    return {
        "status": (
            get_controller_status()
            if client.is_connected()
            else "unknown"
        )
    }