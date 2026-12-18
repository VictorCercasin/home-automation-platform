from getpass import getpass

from sqlalchemy import select

from app.database import SessionLocal
from app.models import User
from app.services.security import hash_password


def create_admin():
    username = input("Username: ").strip()
    password = getpass("Password: ")
    confirmation = getpass("Confirm password: ")

    if not username or len(username) > 50:
        print("Invalid username.")
        return

    if password != confirmation:
        print("Passwords do not match.")
        return

    if len(password) < 5:
        print("Password must have at least 5 characters.")
        return

    with SessionLocal.begin() as session:
        existing_user = session.scalar(
            select(User).where(User.username == username)
        )

        if existing_user is not None:
            print("Username already exists.")
            return

        user = User(
            username=username,
            password_hash=hash_password(password),
            is_active=True,
            is_admin=True,
            can_activate_gate=True
        )

        session.add(user)

    print("Administrator created successfully.")


if __name__ == "__main__":
    create_admin()