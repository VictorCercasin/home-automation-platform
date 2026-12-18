from fastapi import APIRouter, HTTPException, Response, Depends, Request
from sqlalchemy import select
from typing import Annotated

from app.dependencies import get_current_user
from app.services.rate_limiter import limiter
from app.database import SessionLocal
from app.models import User
from app.schemas import LoginRequest, TokenResponse

from app.services.security import (
    hash_password,
    verify_password,
    create_access_token
)


router = APIRouter(
    prefix="/auth",
    tags=["Authentication"]
)

@router.get("/me")
def get_me(
    user: Annotated[User, Depends(get_current_user)]
):
    return {
        "id": user.id,
        "username": user.username,
        "is_admin": user.is_admin,
        "can_activate_gate": user.can_activate_gate
    }



DUMMY_HASH = hash_password("unused-dummy-password")


@router.post("/login", response_model=TokenResponse)
@limiter.limit("5/minute")
def login(
    request: Request,
    credentials: LoginRequest,
    response: Response
):

    with SessionLocal() as session:
        user = session.scalar(
            select(User).where(
                User.username == credentials.username
            )
        )

        password_valid = verify_password(
            credentials.password,
            user.password_hash if user else DUMMY_HASH
        )

        if not user or not password_valid or not user.is_active:
            raise HTTPException(
                status_code=401,
                detail="Invalid credentials"
            )

        token = create_access_token(user.id)

        response.headers["Cache-Control"] = "no-store"

        return TokenResponse(access_token=token)