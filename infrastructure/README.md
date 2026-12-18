# Infrastructure configuration

These templates represent the existing package-based EC2 deployment, not a complete automated installer. Replace example.com with your domain in the NGINX configuration and certificate hook (including the actual certificate lineage name if different).

Prerequisites: Ubuntu, Mosquitto, NGINX, Certbot with NGINX integration, DNS and security group configuration (see aws/README.md).

- Obtain a Let's Encrypt certificate using an HTTP-only NGINX site first. The supplied HTTPS site requires the certificate and Certbot-generated TLS option files to exist. Avoid duplicate default listeners; validate with nginx -t before reload.
- Create the Mosquitto password file using mosquitto_passwd -c for esp_controller, then mosquitto_passwd without -c for home_backend. Choose unique strong passwords. Never commit the password file.
- Install acl.example as /etc/mosquitto/acl. Set both ACL and password file ownership to root:mosquitto and mode 640.
- Review mosquitto.conf and install the listener configuration in /etc/mosquitto/conf.d/. Create /etc/mosquitto/certs with owner root:mosquitto and mode 750. Copy the certificate and private key from the actual certificate lineage with owner root:mosquitto and mode 640 before starting the TLS listener.
- Install the adapted mosquitto.sh in /etc/letsencrypt/renewal-hooks/deploy/ with owner root:root and mode 750. The hook copies renewed certificates and signals the running broker to reload. Verify certificate renewal and MQTT connectivity after deployment.

The local MQTT listener binds only to loopback. Both listeners require username/password authentication and enforce the ACL. The external listener uses TLS with server authentication, not mutual TLS.

The NGINX configuration currently serves static files; it does not yet reverse proxy the FastAPI application. Never commit real credentials, private keys or certificate renewal account data.
