from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    mqtt_host: str
    mqtt_port: int = 8883
    mqtt_username: str
    mqtt_password: str
    mqtt_use_tls: bool = True
    mqtt_keepalive: int = 30
    db_host: str
    db_port: int = 5433
    db_name: str
    db_user: str
    db_password: str
    jwt_secret: str
    jwt_expiration_minutes: int = 15

    model_config = SettingsConfigDict(
        env_file=".env",
        env_file_encoding="utf-8"
    )




settings = Settings()