import pytest

from fastapi import HTTPException

from app.dependencies import require_gate_permission
from app.models.user import User


@pytest.mark.parametrize("is_admin", [True, False])
def test_gate_permission_granted(is_admin):
    user = User(
        id=1,
        username="test_user",
        is_active=True,
        is_admin=is_admin,
        can_activate_gate=True,
    )

    assert require_gate_permission(user) is user


@pytest.mark.parametrize("is_admin", [True, False])
def test_gate_permission_denied(is_admin):
    user = User(
        id=1,
        username="test_user",
        is_active=True,
        is_admin=is_admin,
        can_activate_gate=False,
    )

    with pytest.raises(HTTPException) as exc:
        require_gate_permission(user)

    assert exc.value.status_code == 403