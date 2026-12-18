from typing import Annotated

from fastapi import Depends, HTTPException
from fastapi.security import HTTPBearer, HTTPAuthorizationCredentials

from app.database import SessionLocal
from app.models import User
from app.services.security import decode_access_token


bearer_scheme = HTTPBearer(auto_error=False)





def get_current_user(
    credentials: Annotated[
        HTTPAuthorizationCredentials | None,
        Depends(bearer_scheme)
    ]
) -> User:

    unauthorized = HTTPException(
        status_code=401,
        detail="Invalid or expired credentials",
        headers={"WWW-Authenticate": "Bearer"}
    )

    if credentials is None:
        raise unauthorized

    user_id = decode_access_token(credentials.credentials)

    if user_id is None:
        raise unauthorized

    with SessionLocal() as session:
        user = session.get(User, user_id)

        if user is None or not user.is_active:
            raise unauthorized

        return user


def require_gate_permission(
    user: Annotated[User, Depends(get_current_user)]
) -> User:

    if not user.can_activate_gate:
        raise HTTPException(
            status_code=403,
            detail="Gate activation permission required"
        )

    return user
