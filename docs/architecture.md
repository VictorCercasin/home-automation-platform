# Architecture

## Current deployment

FastAPI runs on a development workstation alongside a PostgreSQL 18 Docker container. Mosquitto and NGINX run on an AWS EC2 Ubuntu instance. An ESP8266 on the residential network connects outbound to the broker over TLS and transmits RF commands through a CC1101 module. NGINX currently serves static content; it does not yet proxy the API.

```mermaid
flowchart TD
  Client[API client] --> API[FastAPI - development host]
  API --> DB[(PostgreSQL)]
  API <-->|MQTT over TLS| Broker[Mosquitto - EC2]
  Broker <-->|MQTT over TLS| ESP[ESP8266]
  ESP --> RF[CC1101 - 433 MHz]
  RF --> Devices[Fans, lights and gate]
```

## Responsibilities

- FastAPI validates requests, authenticates users, enforces gate permissions and tracks commands.
- PostgreSQL stores user accounts; SQLAlchemy and Alembic manage persistence and schema evolution.
- Mosquitto routes commands, responses and availability messages using topic ACLs.
- Firmware validates command IDs, paths and expiration, limits RF transmission and maintains local HTTP and OTA functionality.
- Certbot renews TLS certificates; a deployment hook copies certificates to Mosquitto and reloads it.

## Command lifecycle

An authenticated client submits a command. The API registers a UUID in memory and queues a non-retained MQTT message, returning HTTP 202. Firmware validates the message, transmits RF and publishes a response. The MQTT callback updates the tracked command. Clients query the command endpoint for its result. A transmission acknowledgement does not establish physical device state.

## Trade-offs

MQTT decouples the HTTP request from device execution and avoids inbound residential port forwarding. In-memory tracking simplifies the prototype but requires a single API worker and loses state on restart. RF control lacks physical feedback. Local HTTP provides fallback control but currently bypasses API authentication. Synchronous firmware reconnect attempts may temporarily affect responsiveness.

## Target deployment (planned)

A browser frontend will access FastAPI through NGINX over HTTPS. FastAPI and PostgreSQL will move to a private server-side deployment; the API can use the broker's loopback listener when colocated. The controller continues to connect over TLS. Frontend polling initially reads cached availability and command status rather than generating additional MQTT requests.
