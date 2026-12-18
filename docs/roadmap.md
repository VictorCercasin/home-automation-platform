# Roadmap

## Implemented in the development prototype

- ESP8266 RF control, local HTTP and OTA.
- EC2 Mosquitto with TLS, authentication, ACLs and certificate renewal hook.
- FastAPI command submission, asynchronous response tracking and passive availability monitoring.
- PostgreSQL user model and Alembic migration.
- Password hashing, JWT authentication, gate-specific permission and login rate limiting.
- Monorepo layout and configuration templates.

## Next milestones

1. Add automated API, authentication, authorization and command lifecycle tests; verify refactored firmware on hardware.
2. Implement persistent refresh sessions with token rotation and revocation; add command audit and ownership checks.
3. Build a frontend with authentication, availability display, command polling and explicit gate confirmation.
4. Remove or secure legacy HTTP control; optimize firmware memory and reconnect behavior.
5. Deploy the API behind NGINX HTTPS, isolate the database, harden proxy and network settings, and run end-to-end tests.
6. Add CI, reproducible deployment instructions and an automatic AWS security-group IP updater with narrowly scoped permissions.

Shared command state, distributed rate limiting and infrastructure-as-code are potential follow-up improvements, not prerequisites for the single-worker prototype.
