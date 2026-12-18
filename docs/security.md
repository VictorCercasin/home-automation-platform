# Security model

## Implemented controls

- Argon2id password hashing and generic login errors, with dummy-hash verification for unknown users.
- HS256 JWT access tokens with expiration (configured default 15 minutes). Protected routes verify the token and look up an active user. Gate activation requires an additional explicit permission.
- Login rate limiting: five requests per minute per remote address, using process-local storage.
- MQTT authentication and topic ACLs separating controller and backend identities. External MQTT uses TLS; plaintext MQTT is bound to loopback. Firmware validates the broker certificate using a trusted CA and synchronized clock.
- Non-retained RF commands, expiration, allowlisted paths, bounded duplicate suppression and transmission rate limiting.
- Credentials, private keys and RF codes belong in local ignored configuration files, not Git. Example files contain placeholders.

## Limitations and deployment requirements

This is a development prototype, not a production security guarantee. The legacy local HTTP interface bypasses API authentication and must be removed or secured before production. OTA must remain restricted to trusted networks. RF transmissions do not provide physical confirmation and may be susceptible to replay at the radio layer.

Before public API deployment: rotate any exposed credentials, enforce strong account passwords, keep PostgreSQL private, configure HTTPS reverse proxy and trusted proxy headers, add edge rate limiting, review command authorization and ownership, add audit records and test authentication and failure paths. Current command tracking and rate limiting are process-local; multiple workers require shared state or a different architecture. Refresh-token rotation and revocation are planned, not implemented. Do not expose local HTTP or OTA via residential port forwarding.

MQTT TLS authenticates the broker, while MQTT usernames/passwords authenticate clients; mutual TLS is not configured. AWS security groups should restrict SSH and external MQTT to authorized source addresses. Verify actual rules before deployment. Keep OS packages and certificates current.
