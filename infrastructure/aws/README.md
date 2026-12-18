# AWS EC2 infrastructure

The reference deployment uses Ubuntu on EC2 in us-east-2, with NGINX, Certbot and Mosquitto installed as system services. DNS must point to the instance's public address.

## Inbound security group

| TCP port | Source | Purpose |
|---|---|---|
| 22 | Trusted administrator IP /32 | SSH |
| 80 | Internet | HTTP redirect and certificate validation |
| 443 | Internet | HTTPS |
| 8883 | Trusted controller/backend public IPs /32 | MQTT over TLS |

Do not expose 1883 or PostgreSQL publicly. Update trusted IP rules when dynamic addresses change. The rules above describe the intended configuration, not an exported AWS security group.
