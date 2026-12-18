# MQTT protocol

| Topic | Publisher | Subscriber | Retained |
|---|---|---|---|
| `home/controller/commands` | Backend | Controller | No |
| `home/controller/responses` | Controller | Backend | No |
| `home/controller/status` | Controller / broker will | Backend | Yes |

The backend publishes commands at QoS 1 and requests QoS 1 subscriptions. Firmware uses PubSubClient, whose ordinary outgoing publications use QoS 0; requesting QoS 1 on the backend subscription does not upgrade those messages. Delivery and execution are not exactly-once guarantees.

## RF command

```json
{"action":"rf","command_id":"550e8400-e29b-41d4-a716-446655440000","path":"/quartovic/vel3","expires_at":1893456020}
```

The timestamp is illustrative: the backend generates a fresh Unix timestamp in seconds, 20 seconds ahead of its current clock. Firmware requires a synchronized clock, a valid ID, an allowed path and a bounded validity window. It records accepted IDs before transmission in a bounded volatile cache, preventing repeat execution within that boot and validity window. It rejects commands when rate-limited or the cache is full.

Example response:

```json
{"command_id":"550e8400-e29b-41d4-a716-446655440000","status":"transmitted"}
```

Other RF response statuses include `duplicate` and `rejected` (with a reason). Malformed requests may receive a response without a command ID. Ping uses `{"action":"ping"}` and returns `{"status":"pong"}`; it is not tracked as an RF command.

## HTTP interface

| Method and path | Purpose |
|---|---|
| POST /devices/commands | Submit room and command |
| POST /devices/gate/activate | Submit gate command with additional permission |
| GET /devices/commands/{command_id} | Retrieve tracked result |
| GET /devices/controller/status | Read cached availability |
| POST /devices/ping | Diagnostic ping |

All device routes require authentication. HTTP 202 means local publication acceptance, not device delivery. Broker unavailability or immediate publication failure returns 503. Tracking starts at `pending`; after 25 seconds without a response the query returns `unconfirmed`. Records expire after 300 seconds and missing records return 404. Late responses can update existing records. Duplicate responses may overwrite earlier results in the current implementation. Do not automatically retry gate commands.

Availability is `online`, `offline` or `unknown`. The controller publishes retained status and configures a last will; the backend resets its cache on broker disconnect/reconnect. Availability is not a guarantee of immediate command execution.
