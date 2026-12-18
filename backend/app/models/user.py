from datetime import datetime

from sqlalchemy import String, Boolean, DateTime, func, false, true
from sqlalchemy.orm import Mapped, mapped_column

from app.database import Base


class User(Base):
    __tablename__ = "users"

    id: Mapped[int] = mapped_column(
        primary_key=True
    )

    username: Mapped[str] = mapped_column(
        String(50),
        unique=True
    )

    password_hash: Mapped[str] = mapped_column(
        String(255)
    )

    is_active: Mapped[bool] = mapped_column(
        Boolean,
        server_default=true()
    )

    is_admin: Mapped[bool] = mapped_column(
        Boolean,
        server_default=false()
    )

    can_activate_gate: Mapped[bool] = mapped_column(
        Boolean,
        server_default=false()
    )

    created_at: Mapped[datetime] = mapped_column(
        DateTime(timezone=True),
        server_default=func.now()
    )