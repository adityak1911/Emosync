// Copy this file to broker_secrets.h and fill it in. broker_secrets.h is ignored by Git, so the
// real login never reaches the public repository. The bot uses these values whenever no broker
// has been saved over Bluetooth.
#pragma once
#define BROKER_DEFAULT_HOST "your-broker.example.com"
#define BROKER_DEFAULT_PORT 8883
#define BROKER_DEFAULT_USER "vhost:username"
#define BROKER_DEFAULT_PASS "password"
