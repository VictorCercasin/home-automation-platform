from app.services.security import (
    hash_password,
    verify_password,
    create_access_token,
    decode_access_token,
)
from datetime import datetime, timedelta, timezone

import jwt
import pytest

from app.config import settings


def test_environment_isolation():
    assert settings.jwt_secret == "test-only-secret-not-for-production-use"
    assert settings.db_name == "home_control_test"
    assert settings.mqtt_host == "localhost"

@pytest.mark.parametrize("user_id", ["0", "-1", "abc", "1.5", ""])
def test_invalid_user_id(user_id):
    token = create_access_token(user_id)

    assert decode_access_token(token) is None

@pytest.mark.parametrize("missing_claim", ["sub", "iat", "exp"])
def test_missing_required_claim(missing_claim):
    now = datetime.now(timezone.utc)

    payload = {
        "sub": "42",
        "iat": now,
        "exp": now + timedelta(minutes=15),
    }

    del payload[missing_claim]

    token = jwt.encode(
        payload,
        settings.jwt_secret,
        algorithm="HS256",
    )

    assert decode_access_token(token) is None


def test_expired_access_token(monkeypatch):
    monkeypatch.setattr(settings, "jwt_expiration_minutes", -1)

    token = create_access_token(42)

    assert decode_access_token(token) is None



def test_hash_password():
    password = "test-password"
    hashed = hash_password(password)

    assert hashed != password
    assert hashed.startswith("$argon2id$")


def test_verify_correct_password():
    password = "test-password"
    hashed = hash_password(password)

    assert verify_password(password, hashed) is True


def test_verify_incorrect_password():
    hashed = hash_password("test-password")

    assert verify_password("wrong-password", hashed) is False


def test_password_hashes_are_unique():
    password = "test-password"

    assert hash_password(password) != hash_password(password)



def test_access_token_roundtrip():
    user_id = 42

    token = create_access_token(user_id)

    assert decode_access_token(token) == user_id


def test_invalid_access_token():
    assert decode_access_token("invalid-token") is None


def test_tampered_access_token():
    token = create_access_token(42)

    header, payload, signature = token.split(".")

    replacement = "A" if signature[0] != "A" else "B"
    tampered_signature = replacement + signature[1:]

    tampered_token = f"{header}.{payload}.{tampered_signature}"

    assert decode_access_token(tampered_token) is None