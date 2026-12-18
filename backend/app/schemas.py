from typing import Literal

from pydantic import BaseModel


class RFCommand(BaseModel):
    room: Literal["quartovic", "quartomae", "sala"]
    command: Literal[
        "luz",
        "liga",
        "baixo",
        "cima",
        "oscila",
        "vel0",
        "vel1",
        "vel2",
        "vel3",
        "vel4",
        "vel5",
        "vel6"
    ]


class LoginRequest(BaseModel):
    username: str
    password: str


class TokenResponse(BaseModel):
    access_token: str
    token_type: Literal["bearer"] = "bearer"
