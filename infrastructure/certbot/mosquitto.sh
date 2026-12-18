#!/bin/sh
set -eu

CERT_DIR="/etc/letsencrypt/live/example.com"
MQTT_DIR="/etc/mosquitto/certs"

if [ "${RENEWED_LINEAGE:-$CERT_DIR}" != "$CERT_DIR" ]; then
    exit 0
fi

install -o root -g mosquitto -m 640 \
    "$CERT_DIR/fullchain.pem" "$MQTT_DIR/fullchain.pem"

install -o root -g mosquitto -m 640 \
    "$CERT_DIR/privkey.pem" "$MQTT_DIR/privkey.pem"

systemctl kill -s HUP mosquitto.service
