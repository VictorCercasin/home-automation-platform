# Home Automation Platform

**English** | [Português (Brasil)](README.pt-BR.md)

A cloud-connected home automation platform integrating a Python backend, MQTT messaging and embedded RF control. Built to remotely operate existing fans, lights and a gate without exposing the residential controller directly to the internet.

> **Status:** working development prototype. The broker and TLS infrastructure run on AWS EC2; the API and database currently run locally. The web frontend and production API deployment are planned.

## Architecture

```mermaid
flowchart LR
    Client[API client] -->|HTTP / JWT| API[FastAPI]
    API --> DB[(PostgreSQL)]
    API <-->|MQTT / TLS| Broker[Mosquitto on EC2]
    Broker <-->|MQTT / TLS| ESP[ESP8266]
    ESP --> RF[CC1101 / 433 MHz]
    RF --> Devices[Fans, lights, gate]
```

The controller establishes an outbound connection to the broker, avoiding inbound port forwarding on the home network. NGINX and Certbot provide HTTPS infrastructure on EC2; reverse proxying to FastAPI is a future deployment step.

## Engineering highlights

| Area | Implementation |
|---|---|
| Backend | FastAPI, Pydantic validation, SQLAlchemy, PostgreSQL 18 and Alembic migrations |
| Messaging | MQTT command correlation using UUIDs, expiration, asynchronous responses and retained availability |
| Security | Argon2id password hashing, JWT authentication, gate-specific authorization, login rate limiting, TLS and topic ACLs |
| Infrastructure | AWS EC2, Ubuntu, Mosquitto, NGINX, Let's Encrypt and certificate renewal hook |
| Embedded | ESP8266, Arduino C++, CC1101 RF transmission, OTA updates and bounded duplicate suppression |

## How a command works

1. An authenticated client submits a device command to FastAPI.
2. The API registers a command ID and publishes a non-retained MQTT message with an expiration timestamp, returning HTTP 202.
3. The controller validates the command and transmits the RF signal.
4. A correlated MQTT response updates the backend's command tracker.
5. The client queries the command status independently of the original request.

A `transmitted` response confirms RF transmission, **not physical device state**. Missing acknowledgments become `unconfirmed`; gate commands must not be automatically retried. MQTT delivery is not an exactly-once execution guarantee.

## API overview

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/health` | API and broker connection health |
| POST | `/auth/login` | Obtain access token |
| GET | `/auth/me` | Current user and permissions |
| POST | `/devices/commands` | Submit room command |
| GET | `/devices/commands/{command_id}` | Query command result |
| GET | `/devices/controller/status` | Cached controller availability |
| POST | `/devices/gate/activate` | Gate command with additional permission |
| POST | `/devices/ping` | Diagnostic ping |

Device endpoints require a bearer token. Interactive API documentation is available at `/docs` on the development server.

## Repository layout

```text
backend/          FastAPI application, migrations and database Compose configuration
firmware/         ESP8266 controller and configuration template
infrastructure/   Broker, NGINX, certificate hook and AWS setup notes
docs/             Architecture, protocol, security and roadmap
```

## Local development

Prerequisites: Python 3.14 (development version used), Docker with Compose, and access to a configured MQTT broker. Run from the repository root using PowerShell:

```powershell
cd backend
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install -r requirements.txt
Copy-Item .env.example .env
Copy-Item .env.postgres.example .env.postgres
```

Set broker credentials, database credentials and a unique JWT secret in the private environment files. Keep `DB_PASSWORD` and `POSTGRES_PASSWORD` consistent. Generate a secret with `python -c "import secrets; print(secrets.token_urlsafe(48))"`.

```powershell
docker compose up -d
alembic upgrade head
python -m app.scripts.create_admin
uvicorn app.main:app --reload
```

Open `http://127.0.0.1:8000/docs`. The database uses host port 5433. Use a single API worker while command tracking remains in memory.

For firmware, copy `secrets.example.h` to `secrets.h` in the sketch directory and configure Wi-Fi, MQTT, OTA and RF parameters for your hardware. Build with the ESP8266 Arduino toolchain and the required libraries. See [infrastructure setup](infrastructure/README.md) for broker provisioning. Never commit credentials or private keys.

## Trade-offs and current limitations

- In-memory command tracking and rate limiting simplify the prototype but do not support shared state across workers or restarts.
- RF devices provide no physical state feedback; passive MQTT availability is not proof of command execution.
- Legacy local HTTP control bypasses API authentication and must be secured or removed before production use.
- Refresh sessions, persistent audit records, automated tests, frontend and production deployment remain pending.

## Technical documentation

- [Architecture](docs/architecture.md)
- [MQTT protocol](docs/mqtt-protocol.md)
- [Security model](docs/security.md)
- [Roadmap](docs/roadmap.md)
- [Infrastructure](infrastructure/README.md)

## Next milestones

Automated tests and hardware regression checks; refresh-token rotation and revocation; command auditing; authenticated frontend; firmware hardening; HTTPS API deployment and CI. Infrastructure-as-code and distributed command state are potential later improvements, driven by operational needs rather than technology count.
