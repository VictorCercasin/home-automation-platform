from contextlib import asynccontextmanager
from slowapi import _rate_limit_exceeded_handler
from slowapi.errors import RateLimitExceeded

from fastapi import FastAPI

from app.routers import devices, auth
from app.config import settings
from app.services.mqtt import create_mqtt_client


from app.services.rate_limiter import limiter


@asynccontextmanager
async def lifespan(app: FastAPI):
    # Startup
    client = create_mqtt_client()

    client.connect_async(
        settings.mqtt_host,
        settings.mqtt_port,
        settings.mqtt_keepalive
    )

    client.loop_start()

    app.state.mqtt_client = client

    try:
        yield
    finally:
        # Shutdown
        client.disconnect()
        client.loop_stop()


app = FastAPI(
    title="Home Control API",
    version="0.1.0",
    lifespan=lifespan
)
app.include_router(devices.router)
app.include_router(auth.router)

app.state.limiter = limiter

app.add_exception_handler(
    RateLimitExceeded,
    _rate_limit_exceeded_handler
)


@app.get("/health")
def health():
    return {
        "status": "ok",
        "mqtt_connected": app.state.mqtt_client.is_connected()
    }