import os

os.environ.update({
    "MQTT_HOST": "localhost",
    "MQTT_PORT": "1883",
    "MQTT_USERNAME": "test_user",
    "MQTT_PASSWORD": "test_password",
    "MQTT_USE_TLS": "false",
    "MQTT_KEEPALIVE": "30",
    "DB_HOST": "127.0.0.1",
    "DB_PORT": "5434",
    "DB_NAME": "home_control_test",
    "DB_USER": "test_user",
    "DB_PASSWORD": "test_password",
    "JWT_SECRET": "test-only-secret-not-for-production-use",
    "JWT_EXPIRATION_MINUTES": "15",
})