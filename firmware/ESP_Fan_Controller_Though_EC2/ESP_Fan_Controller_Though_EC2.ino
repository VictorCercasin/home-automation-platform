// ESP Fan Controller - OTA v3.1 + MQTT/TLS + flash-hosted HTML
// Requires ESP8266 Arduino core, PubSubClient, ArduinoJson 7.x and existing RF libraries.
// Keep mqtt_ca.h in the same sketch directory. Set MQTT_PASSWORD before upload.
// Private configuration is supplied by secrets.h (not version controlled).

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ArduinoOTA.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <RCSwitch.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>  // ArduinoJson 7.x
#include <time.h>
#include <string.h>
#include "mqtt_ca.h"  // Existing tab: ISRG Root X1, ROOT_CA

// MQTT configuration

const uint16_t MQTT_PORT = 8883;

const char* MQTT_COMMANDS = "home/controller/commands";
const char* MQTT_RESPONSES = "home/controller/responses";
const char* MQTT_STATUS = "home/controller/status";

BearSSL::X509List mqttCertificate(ROOT_CA);
BearSSL::WiFiClientSecure secureClient;
PubSubClient mqttClient(secureClient);

const unsigned long MQTT_RETRY_MS = 30000;
const unsigned long RF_MIN_INTERVAL_MS = 500;
const unsigned long MAX_COMMAND_TTL = 30;  // seconds
const time_t MIN_VALID_TIME = 1735689600;  // 2025-01-01 UTC
bool otaInProgress = false;
bool mqttReady = false;
bool attemptedMQTT = false;
unsigned long lastMQTTAttempt = 0;
bool transmittedRF = false;
unsigned long lastRF = 0;

// Recent remote command IDs; RAM only (not preserved across reboot).
struct SeenCommand {
    char id[49];
    time_t expiresAt;
};
SeenCommand seenCommands[16] = {};

RCSwitch transmissor = RCSwitch();
ESP8266WebServer server(80);

// Estrutura para armazenar códigos de cada cômodo
struct CodigosComodo {
    unsigned long luz, liga, baixo, oscila, cima;
    unsigned long vel1, vel2, vel3, vel4, vel5, vel6, vel0;
    unsigned long timer1h, timer2h, timer3h;
    int protocolo, pulseLength, bitLength;
};

#include "secrets.h"

// One allowlist for both local HTTP and remote MQTT commands.
// A null room denotes the existing additional RF device.
struct RFCommand {
    const char* path;
    CodigosComodo* room;
    unsigned long code;
    const char* description;
};

const RFCommand* findRFCommand(const char* path);
void transmitRF(const RFCommand& command);
void setupRoutes();
void handleHome();
void handleEscritorio();
void handleQuartoVic();
void handleQuartoMae();
void handleSala();

const RFCommand rfCommands[] = {
    {"/escritorio/luz", &escritorio, escritorio.luz, "Escritório - Luz"},
    {"/escritorio/liga", &escritorio, escritorio.liga, "Escritório - Liga"},
    {"/escritorio/baixo", &escritorio, escritorio.baixo, "Escritório - Baixo"},
    {"/escritorio/cima", &escritorio, escritorio.cima, "Escritório - Cima"},
    {"/escritorio/oscila", &escritorio, escritorio.oscila, "Escritório - Oscila"},
    {"/escritorio/vel1", &escritorio, escritorio.vel1, "Escritório - Vel 1"},
    {"/escritorio/vel2", &escritorio, escritorio.vel2, "Escritório - Vel 2"},
    {"/escritorio/vel3", &escritorio, escritorio.vel3, "Escritório - Vel 3"},
    {"/escritorio/vel4", &escritorio, escritorio.vel4, "Escritório - Vel 4"},
    {"/escritorio/vel5", &escritorio, escritorio.vel5, "Escritório - Vel 5"},
    {"/escritorio/vel6", &escritorio, escritorio.vel6, "Escritório - Vel 6"},
    {"/escritorio/vel0", &escritorio, escritorio.vel0, "Escritório - Desligar"},
    {"/quartovic/luz", &quartoVic, quartoVic.luz, "Quarto Casal❤️ - Luz"},
    {"/quartovic/liga", &quartoVic, quartoVic.liga, "Quarto Casal❤️ - Liga"},
    {"/quartovic/baixo", &quartoVic, quartoVic.baixo, "Quarto Casal❤️ - Baixo"},
    {"/quartovic/cima", &quartoVic, quartoVic.cima, "Quarto Casal❤️ - Cima"},
    {"/quartovic/oscila", &quartoVic, quartoVic.oscila, "Quarto Casal❤️ - Oscila"},
    {"/quartovic/vel1", &quartoVic, quartoVic.vel1, "Quarto Casal❤️ - Vel 1"},
    {"/quartovic/vel2", &quartoVic, quartoVic.vel2, "Quarto Casal❤️ - Vel 2"},
    {"/quartovic/vel3", &quartoVic, quartoVic.vel3, "Quarto Casal❤️ - Vel 3"},
    {"/quartovic/vel4", &quartoVic, quartoVic.vel4, "Quarto Casal❤️ - Vel 4"},
    {"/quartovic/vel5", &quartoVic, quartoVic.vel5, "Quarto Casal❤️ - Vel 5"},
    {"/quartovic/vel6", &quartoVic, quartoVic.vel6, "Quarto Casal❤️ - Vel 6"},
    {"/quartovic/vel0", &quartoVic, quartoVic.vel0, "Quarto Casal❤️ - Desligar"},
    {"/quartomae/luz", &quartoMae, quartoMae.luz, "Escritório - Luz"},
    {"/quartomae/liga", &quartoMae, quartoMae.liga, "Escritório - Liga"},
    {"/quartomae/baixo", &quartoMae, quartoMae.baixo, "Escritório - Baixo"},
    {"/quartomae/cima", &quartoMae, quartoMae.cima, "Escritório - Cima"},
    {"/quartomae/oscila", &quartoMae, quartoMae.oscila, "Escritório - Oscila"},
    {"/quartomae/vel1", &quartoMae, quartoMae.vel1, "Escritório - Vel 1"},
    {"/quartomae/vel2", &quartoMae, quartoMae.vel2, "Escritório - Vel 2"},
    {"/quartomae/vel3", &quartoMae, quartoMae.vel3, "Escritório - Vel 3"},
    {"/quartomae/vel4", &quartoMae, quartoMae.vel4, "Escritório - Vel 4"},
    {"/quartomae/vel5", &quartoMae, quartoMae.vel5, "Escritório - Vel 5"},
    {"/quartomae/vel6", &quartoMae, quartoMae.vel6, "Escritório - Vel 6"},
    {"/quartomae/vel0", &quartoMae, quartoMae.vel0, "Escritório - Desligar"},
    {"/sala/luz", &sala, sala.luz, "Sala - Luz"},
    {"/sala/liga", &sala, sala.liga, "Sala - Liga"},
    {"/sala/baixo", &sala, sala.baixo, "Sala - Baixo"},
    {"/sala/cima", &sala, sala.cima, "Sala - Cima"},
    {"/sala/oscila", &sala, sala.oscila, "Sala - Oscila"},
    {"/sala/vel1", &sala, sala.vel1, "Sala - Vel 1"},
    {"/sala/vel2", &sala, sala.vel2, "Sala - Vel 2"},
    {"/sala/vel3", &sala, sala.vel3, "Sala - Vel 3"},
    {"/sala/vel4", &sala, sala.vel4, "Sala - Vel 4"},
    {"/sala/vel5", &sala, sala.vel5, "Sala - Vel 5"},
    {"/sala/vel6", &sala, sala.vel6, "Sala - Vel 6"},
    {"/sala/vel0", &sala, sala.vel0, "Sala - Desligar"},
    {"/device/activate", nullptr, DEVICE_CODE, "Dispositivo RF ativado"}
};

const RFCommand* findRFCommand(const char* path) {
    if (!path) return nullptr;
    for (const auto& command : rfCommands) {
        if (strcmp(command.path, path) == 0) return &command;
    }
    return nullptr;
}

// Shared RF transmission; no HTTP response or MQTT logic here.
void transmitRF(const RFCommand& command) {
    if (command.room) {
        transmissor.setProtocol(command.room->protocolo);
        transmissor.setPulseLength(command.room->pulseLength);
        transmissor.send(command.code, command.room->bitLength);
    } else {
        transmissor.setProtocol(6);
        transmissor.setPulseLength(535);
        transmissor.send(command.code, 28);
    }
    lastRF = millis();
    transmittedRF = true;
    Serial.printf("RF: %s | Codigo: %lu\n", command.description, command.code);
}

bool clockReady() {
    return time(nullptr) >= MIN_VALID_TIME;
}

bool validCommandId(const char* id) {
    if (!id) return false;
    size_t n = strlen(id);
    if (n == 0 || n > 48) return false;
    for (size_t i = 0; i < n; i++) {
        char c = id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    return true;
}

void publishResponse(const char* id, const char* status, const char* reason) {
    JsonDocument response;
    if (validCommandId(id)) response["command_id"] = id;
    response["status"] = status;
    if (reason) response["reason"] = reason;
    char buffer[192];
    size_t n = serializeJson(response, buffer, sizeof(buffer));
    if (!mqttClient.publish(MQTT_RESPONSES, reinterpret_cast<const uint8_t*>(buffer), n, false)) {
        Serial.println("MQTT: response not sent");
    }
}

// Incoming format:
// {"action":"ping"}
// {"action":"rf","command_id":"unique-id","path":"/quartovic/vel3","expires_at":UNIX_SECONDS}
// Send commands without the retain flag; RF commands need a fresh expiry and unique ID.
void onMQTTMessage(char* topic, byte* payload, unsigned int length) {
    if (strcmp(topic, MQTT_COMMANDS) != 0 || otaInProgress) return;
    if (length == 0 || length > 384) {
        publishResponse(nullptr, "rejected", "invalid_length");
        return;
    }
    JsonDocument doc;
    DeserializationError error = deserializeJson(
        doc, reinterpret_cast<const char*>(payload), length,
        DeserializationOption::NestingLimit(2));
    if (error || !doc.is<JsonObject>()) {
        publishResponse(nullptr, "rejected", "invalid_json");
        return;
    }
    const char* action = doc["action"] | "";
    const char* id = doc["command_id"] | "";

    if (strcmp(action, "ping") == 0) {
        Serial.println("MQTT: ping received");
        publishResponse(id, "pong", nullptr);
        return;
    }
    if (strcmp(action, "rf") != 0 || !validCommandId(id)) {
        publishResponse(nullptr, "rejected", "invalid_action_or_id");
        return;
    }
    if (!clockReady() || !doc["expires_at"].is<unsigned long>()) {
        publishResponse(id, "rejected", "invalid_expiry_or_clock");
        return;
    }
    unsigned long now = static_cast<unsigned long>(time(nullptr));
    unsigned long expires = doc["expires_at"].as<unsigned long>();
    if (expires <= now || expires - now > MAX_COMMAND_TTL) {
        publishResponse(id, "rejected", "expired_or_excessive_ttl");
        return;
    }
    const RFCommand* command = findRFCommand(doc["path"] | "");
    if (!command) {
        publishResponse(id, "rejected", "unknown_path");
        return;
    }
    // Do not evict unexpired IDs: reject when the bounded cache is full.
    SeenCommand* freeSlot = nullptr;
    for (auto& seen : seenCommands) {
        if (seen.expiresAt <= static_cast<time_t>(now)) {
            if (!freeSlot) freeSlot = &seen;
        } else if (strcmp(seen.id, id) == 0) {
            publishResponse(id, "duplicate", nullptr);
            return;
        }
    }
    if (!freeSlot || (transmittedRF && millis() - lastRF < RF_MIN_INTERVAL_MS)) {
        publishResponse(id, "rejected", "rate_limited");
        return;
    }
    // Record the ID before transmitting, so retransmissions cannot repeat it
    // within the current boot and its validity window.
    strcpy(freeSlot->id, id);
    freeSlot->expiresAt = static_cast<time_t>(expires);
    transmitRF(*command);
    publishResponse(id, "transmitted", nullptr);  // not proof that the appliance acted
}

void configureMQTT() {
    // SNTP is asynchronous; MQTT waits for a plausible clock before TLS.
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    secureClient.setTrustAnchors(&mqttCertificate);
    secureClient.setBufferSizes(4096, 512);  // MFLN verified on the broker
    secureClient.setTimeout(5000);  // ESP8266 stream/TLS I/O timeout in ms
    mqttClient.setServer(MQTT_HOST, MQTT_PORT);
    mqttClient.setCallback(onMQTTMessage);
    mqttClient.setKeepAlive(30);
    mqttClient.setSocketTimeout(5);  // MQTT socket timeout in seconds
    mqttReady = mqttClient.setBufferSize(512);
    if (!mqttReady) Serial.println("MQTT: buffer allocation failed; local mode only");
}

void pauseMQTTForOTA() {
    otaInProgress = true;
    if (mqttClient.connected()) {
        mqttClient.publish(MQTT_STATUS, "offline", true);
        mqttClient.disconnect();
    }
    secureClient.stop();
}

void maintainMQTT() {
    if (otaInProgress || !mqttReady || WiFi.status() != WL_CONNECTED) return;
    if (mqttClient.connected()) {
        mqttClient.loop();
        return;
    }
    // A disconnected client must not prevent local HTTP/OTA from running.
    // Individual DNS/TCP/TLS attempts are synchronous; retry is spaced out.
    if (!clockReady() || strcmp(MQTT_PASSWORD, "YOUR_MQTT_PASSWORD") == 0) return;
    unsigned long now = millis();
    if (attemptedMQTT && now - lastMQTTAttempt < MQTT_RETRY_MS) return;
    attemptedMQTT = true;
    lastMQTTAttempt = now;
    Serial.printf("MQTT: connecting; free heap=%u, max block=%u\n",
                  ESP.getFreeHeap(), ESP.getMaxFreeBlockSize());
    if (!mqttClient.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD,
                            MQTT_STATUS, 1, true, "offline", true)) {
        char tlsError[160] = {};
        int tlsCode = secureClient.getLastSSLError(tlsError, sizeof(tlsError));
        Serial.printf("MQTT: failed, state=%d, TLS=%d %s\n",
                      mqttClient.state(), tlsCode, tlsError);
        secureClient.stop();
    } else if (!mqttClient.subscribe(MQTT_COMMANDS, 1) ||
               !mqttClient.publish(MQTT_STATUS, "online", true)) {
        Serial.println("MQTT: subscription/status send failed");
        secureClient.stop();  // abrupt disconnect permits broker's last will
    } else {
        Serial.printf("MQTT: connected; free heap=%u, max block=%u\n",
                      ESP.getFreeHeap(), ESP.getMaxFreeBlockSize());
    }
    lastMQTTAttempt = millis();
}

void setup() {
    Serial.begin(9600);
    Serial.println("=== ESP8266 WEB SERVER - VENTILADORES ===");

    // Inicializar CC1101
    ELECHOUSE_cc1101.Init();
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(10);
    ELECHOUSE_cc1101.SetTx();

    // Configurar transmissor
    transmissor.enableTransmit(4);

    // Conectar WiFi
    Serial.print("Conectando WiFi");
    // Static network configuration is defined in secrets.h.


    // Static IP requires explicit DNS for the broker hostname and NTP.
    WiFi.mode(WIFI_STA);
    WiFi.config(local_IP, gateway, subnet, gateway, IPAddress(1, 1, 1, 1));
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid, password);

    while (WiFi.status() != WL_CONNECTED) {
        delay(1000);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("✅ WiFi conectado!");
    Serial.print("🌐 IP do servidor: ");
    Serial.println(WiFi.localIP());
    Serial.println("Acesse este IP no navegador!");

    // Configurar atualização de firmware via WiFi (OTA)
    ArduinoOTA.setHostname(otaHostname);
    ArduinoOTA.setPassword(otaPassword);

    ArduinoOTA.onStart([]() {
        pauseMQTTForOTA();
        Serial.println("OTA: iniciando atualização de firmware...");
    });

    ArduinoOTA.onEnd([]() {
        Serial.println("OTA: atualização concluída. Reiniciando...");
    });

    ArduinoOTA.onError([](ota_error_t error) {
        otaInProgress = false;
        Serial.printf("OTA: erro %u\n", static_cast<unsigned int>(error));
    });

    ArduinoOTA.begin();
    Serial.println("OTA: pronto para atualizações via WiFi");

    // Configurar rotas do servidor
    setupRoutes();

    // Iniciar servidor
    server.begin();
    Serial.println("🚀 Servidor web iniciado!");
    configureMQTT();
}

void loop() {
    ArduinoOTA.handle();    // Processa atualizações de firmware via WiFi
    server.handleClient();  // Processa requisições web
    maintainMQTT();
}

void setupRoutes() {
    server.on("/", handleHome);
    server.on("/escritorio", handleEscritorio);
    server.on("/quartovic", handleQuartoVic);
    server.on("/quartomae", handleQuartoMae);
    server.on("/sala", handleSala);

    // Preserve all existing local HTTP paths and their responses.
    for (const auto& command : rfCommands) {
        const RFCommand* entry = &command;
        server.on(entry->path, [entry]() {
            transmitRF(*entry);
            server.sendHeader("Cache-Control", "no-store");
            server.send(200, "text/plain", String("OK - ") + entry->description);
        });
    }
}

// Pre-rendered pages in flash: do not allocate a full HTML String on the heap.
static const char PAGE_Home[] PROGMEM = R"webpage(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🏠 Controle de Ventiladores</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            margin: 0;
            padding: 20px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
        }
        .container {
            max-width: 600px;
            margin: 0 auto;
            background: white;
            padding: 30px;
            border-radius: 15px;
            box-shadow: 0 8px 25px rgba(0,0,0,0.2);
        }
        h1 {
            text-align: center;
            color: #333;
            margin-bottom: 40px;
            font-size: 2.5em;
        }
        .room-grid {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(250px, 1fr));
            gap: 20px;
            margin-top: 20px;
        }
        .room-card {
            background: linear-gradient(135deg, #f093fb 0%, #f5576c 100%);
            color: white;
            padding: 30px;
            border-radius: 15px;
            text-align: center;
            text-decoration: none;
            transition: all 0.3s;
            box-shadow: 0 5px 15px rgba(0,0,0,0.1);
        }
        .room-card:hover {
            transform: translateY(-5px);
            box-shadow: 0 10px 30px rgba(0,0,0,0.3);
        }
        .room-card h2 {
            margin: 0 0 15px 0;
            font-size: 1.8em;
        }
        .room-card p {
            margin: 0;
            opacity: 0.9;
            font-size: 1.1em;
        }

        .escritorio { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); }
        .quartovic { background: linear-gradient(135deg, #f093fb 0%, #f5576c 100%); }
        .quartomae { background: linear-gradient(135deg, #4facfe 0%, #00f2fe 100%); }
        .sala { background: linear-gradient(135deg, #fa709a 0%, #fee140 100%); }
    </style>
</head>
<body>
    <div class="container">
        <h1>🏠 Controle de Ventiladores</h1>

        <div class="room-grid">
            <!-- Escritório original oculto; códigos RF e rotas preservados.
            <a href="/escritorio" class="room-card escritorio">
                <h2>🏢 Escritório</h2>
                <p>Ventilador + Dispositivo RF</p>
            </a>
            -->

            <a href="/quartovic" class="room-card quartovic">
                <h2>🛏️ Quarto Casal❤️</h2>
                <p>Ventilador + Dispositivo RF</p>
            </a>

            <a href="/quartomae" class="room-card quartomae">
                <h2>🏢 Escritório</h2>
                <p>Ventilador + Dispositivo RF</p>
            </a>

            <a href="/sala" class="room-card sala">
                <h2>🛋️ Sala</h2>
                <p>Ventilador + Dispositivo RF</p>
            </a>
        </div>
    </div>
</body>
</html>
)webpage";

static const char PAGE_Escritorio[] PROGMEM = R"webpage(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🏢 Escritório</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            margin: 0;
            padding: 20px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
        }
        .container {
            max-width: 600px;
            margin: 0 auto;
            background: white;
            padding: 30px;
            border-radius: 15px;
            box-shadow: 0 8px 25px rgba(0,0,0,0.2);
        }
        h1 {
            text-align: center;
            color: #333;
            margin-bottom: 30px;
            font-size: 2.2em;
        }
        .back-btn {
            background: #6c757d;
            color: white;
            padding: 10px 20px;
            border: none;
            border-radius: 25px;
            cursor: pointer;
            margin-bottom: 20px;
            text-decoration: none;
            display: inline-block;
            font-size: 16px;
        }
        .back-btn:hover {
            background: #5a6268;
        }
        .section {
            margin-bottom: 30px;
            padding: 20px;
            border: 2px solid #ddd;
            border-radius: 10px;
            background: #fafafa;
        }
        .section h2 {
            margin-top: 0;
            color: #444;
            border-bottom: 2px solid #007BFF;
            padding-bottom: 5px;
        }
        .buttons {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(120px, 1fr));
            gap: 15px;
            margin-top: 20px;
        }
        button {
            padding: 15px 10px;
            font-size: 14px;
            border: none;
            border-radius: 8px;
            cursor: pointer;
            transition: all 0.3s;
            font-weight: bold;
        }
        .luz { background: #FFC107; color: #000; }
        .liga { background: #28A745; color: white; }
        .baixo { background: #17A2B8; color: white; }
        .cima { background: #17A2B8; color: white; }
        .oscila { background: #6C757D; color: white; }
        .vel { background: #007BFF; color: white; }
        .desligar { background: #DC3545; color: white; }
        .device { background: #FF6B35; color: white; }

        button:hover {
            transform: translateY(-2px);
            box-shadow: 0 4px 8px rgba(0,0,0,0.2);
        }

        .status {
            margin-top: 20px;
            padding: 15px;
            background: #e8f5e8;
            border-radius: 8px;
            text-align: center;
            font-weight: bold;
            color: #2d5a2d;
            display: none;
        }

        @media (max-width: 600px) {
            .buttons { grid-template-columns: repeat(2, 1fr); }
            button { font-size: 12px; padding: 12px 8px; }
        }
    </style>
</head>
<body>
    <div class="container">
        <a href="/" class="back-btn">← Voltar</a>
        <h1>🏢 Escritório</h1>

        <div class="section">
            <h2>🔧 Dispositivo RF</h2>
            <div class="buttons">
                <button class="device" onclick="enviarComando('/device/activate', 'Dispositivo RF - Ativar')">🎯 Ativar Dispositivo</button>
            </div>
        </div>

        <div class="section">
            <h2>🌪️ Controles do Ventilador</h2>
            <div class="buttons">
                <button class="luz" onclick="enviarComando('/escritorio/luz', 'Escritório - Luz')">💡 Luz</button>
                <button class="liga" onclick="enviarComando('/escritorio/liga', 'Escritório - Liga')">🔌 Liga</button>
                <button class="baixo" onclick="enviarComando('/escritorio/baixo', 'Escritório - Baixo')">🔽 Baixo</button>
                <button class="cima" onclick="enviarComando('/escritorio/cima', 'Escritório - Cima')">🔼 Cima</button>
                <button class="oscila" onclick="enviarComando('/escritorio/oscila', 'Escritório - Oscila')">🔄 Oscila</button>
                <button class="desligar" onclick="enviarComando('/escritorio/vel0', 'Escritório - Desligar')">🛑 Desligar</button>
            </div>
        </div>

        <div class="section">
            <h2>⚡ Velocidades</h2>
            <div class="buttons">
                <button class="vel" onclick="enviarComando('/escritorio/vel1', 'Escritório - Vel 1')">🌪️ Vel 1</button>
                <button class="vel" onclick="enviarComando('/escritorio/vel2', 'Escritório - Vel 2')">🌪️ Vel 2</button>
                <button class="vel" onclick="enviarComando('/escritorio/vel3', 'Escritório - Vel 3')">🌪️ Vel 3</button>
                <button class="vel" onclick="enviarComando('/escritorio/vel4', 'Escritório - Vel 4')">🌪️ Vel 4</button>
                <button class="vel" onclick="enviarComando('/escritorio/vel5', 'Escritório - Vel 5')">🌪️ Vel 5</button>
                <button class="vel" onclick="enviarComando('/escritorio/vel6', 'Escritório - Vel 6')">🌪️ Vel 6</button>
            </div>
        </div>

        <div id="status" class="status"></div>
    </div>

    <script>
        function enviarComando(url, descricao) {
            const status = document.getElementById('status');
            status.style.display = 'block';
            status.textContent = '📡 Enviando: ' + descricao + '...';
            status.style.background = '#fff3cd';
            status.style.color = '#856404';

            fetch(url, { cache: "no-store" })
                .then(response => {
                    if (!response.ok) throw new Error("HTTP " + response.status);
                    return response.text();
                })
                .then(data => {
                    status.textContent = '✅ ' + descricao + ' - Comando enviado!';
                    status.style.background = '#e8f5e8';
                    status.style.color = '#2d5a2d';

                    setTimeout(() => {
                        status.style.display = 'none';
                    }, 3000);
                })
                .catch(error => {
                    status.textContent = '❌ Erro ao enviar comando';
                    status.style.background = '#f8d7da';
                    status.style.color = '#721c24';
                });
        }
    </script>
</body>
</html>
)webpage";

static const char PAGE_QuartoVic[] PROGMEM = R"webpage(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🛏️ Quarto Casal❤️</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            margin: 0;
            padding: 20px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
        }
        .container {
            max-width: 600px;
            margin: 0 auto;
            background: white;
            padding: 30px;
            border-radius: 15px;
            box-shadow: 0 8px 25px rgba(0,0,0,0.2);
        }
        h1 {
            text-align: center;
            color: #333;
            margin-bottom: 30px;
            font-size: 2.2em;
        }
        .back-btn {
            background: #6c757d;
            color: white;
            padding: 10px 20px;
            border: none;
            border-radius: 25px;
            cursor: pointer;
            margin-bottom: 20px;
            text-decoration: none;
            display: inline-block;
            font-size: 16px;
        }
        .back-btn:hover {
            background: #5a6268;
        }
        .section {
            margin-bottom: 30px;
            padding: 20px;
            border: 2px solid #ddd;
            border-radius: 10px;
            background: #fafafa;
        }
        .section h2 {
            margin-top: 0;
            color: #444;
            border-bottom: 2px solid #007BFF;
            padding-bottom: 5px;
        }
        .buttons {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(120px, 1fr));
            gap: 15px;
            margin-top: 20px;
        }
        button {
            padding: 15px 10px;
            font-size: 14px;
            border: none;
            border-radius: 8px;
            cursor: pointer;
            transition: all 0.3s;
            font-weight: bold;
        }
        .luz { background: #FFC107; color: #000; }
        .liga { background: #28A745; color: white; }
        .baixo { background: #17A2B8; color: white; }
        .cima { background: #17A2B8; color: white; }
        .oscila { background: #6C757D; color: white; }
        .vel { background: #007BFF; color: white; }
        .desligar { background: #DC3545; color: white; }
        .device { background: #FF6B35; color: white; }

        button:hover {
            transform: translateY(-2px);
            box-shadow: 0 4px 8px rgba(0,0,0,0.2);
        }

        .status {
            margin-top: 20px;
            padding: 15px;
            background: #e8f5e8;
            border-radius: 8px;
            text-align: center;
            font-weight: bold;
            color: #2d5a2d;
            display: none;
        }

        @media (max-width: 600px) {
            .buttons { grid-template-columns: repeat(2, 1fr); }
            button { font-size: 12px; padding: 12px 8px; }
        }
    </style>
</head>
<body>
    <div class="container">
        <a href="/" class="back-btn">← Voltar</a>
        <h1>🛏️ Quarto Casal❤️</h1>

        <div class="section">
            <h2>🔧 Dispositivo RF</h2>
            <div class="buttons">
                <button class="device" onclick="enviarComando('/device/activate', 'Dispositivo RF - Ativar')">🎯 Ativar Dispositivo</button>
            </div>
        </div>

        <div class="section">
            <h2>🌪️ Controles do Ventilador</h2>
            <div class="buttons">
                <button class="luz" onclick="enviarComando('/quartovic/luz', 'Quarto Casal❤️ - Luz')">💡 Luz</button>
                <button class="liga" onclick="enviarComando('/quartovic/liga', 'Quarto Casal❤️ - Liga')">🔌 Liga</button>
                <button class="baixo" onclick="enviarComando('/quartovic/baixo', 'Quarto Casal❤️ - Baixo')">🔽 Baixo</button>
                <button class="cima" onclick="enviarComando('/quartovic/cima', 'Quarto Casal❤️ - Cima')">🔼 Cima</button>
                <button class="oscila" onclick="enviarComando('/quartovic/oscila', 'Quarto Casal❤️ - Oscila')">🔄 Oscila</button>
                <button class="desligar" onclick="enviarComando('/quartovic/vel0', 'Quarto Casal❤️ - Desligar')">🛑 Desligar</button>
            </div>
        </div>

        <div class="section">
            <h2>⚡ Velocidades</h2>
            <div class="buttons">
                <button class="vel" onclick="enviarComando('/quartovic/vel1', 'Quarto Casal❤️ - Vel 1')">🌪️ Vel 1</button>
                <button class="vel" onclick="enviarComando('/quartovic/vel2', 'Quarto Casal❤️ - Vel 2')">🌪️ Vel 2</button>
                <button class="vel" onclick="enviarComando('/quartovic/vel3', 'Quarto Casal❤️ - Vel 3')">🌪️ Vel 3</button>
                <button class="vel" onclick="enviarComando('/quartovic/vel4', 'Quarto Casal❤️ - Vel 4')">🌪️ Vel 4</button>
                <button class="vel" onclick="enviarComando('/quartovic/vel5', 'Quarto Casal❤️ - Vel 5')">🌪️ Vel 5</button>
                <button class="vel" onclick="enviarComando('/quartovic/vel6', 'Quarto Casal❤️ - Vel 6')">🌪️ Vel 6</button>
            </div>
        </div>

        <div id="status" class="status"></div>
    </div>

    <script>
        function enviarComando(url, descricao) {
            const status = document.getElementById('status');
            status.style.display = 'block';
            status.textContent = '📡 Enviando: ' + descricao + '...';
            status.style.background = '#fff3cd';
            status.style.color = '#856404';

            fetch(url, { cache: "no-store" })
                .then(response => {
                    if (!response.ok) throw new Error("HTTP " + response.status);
                    return response.text();
                })
                .then(data => {
                    status.textContent = '✅ ' + descricao + ' - Comando enviado!';
                    status.style.background = '#e8f5e8';
                    status.style.color = '#2d5a2d';

                    setTimeout(() => {
                        status.style.display = 'none';
                    }, 3000);
                })
                .catch(error => {
                    status.textContent = '❌ Erro ao enviar comando';
                    status.style.background = '#f8d7da';
                    status.style.color = '#721c24';
                });
        }
    </script>
</body>
</html>
)webpage";

static const char PAGE_QuartoMae[] PROGMEM = R"webpage(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🏢 Escritório</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            margin: 0;
            padding: 20px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
        }
        .container {
            max-width: 600px;
            margin: 0 auto;
            background: white;
            padding: 30px;
            border-radius: 15px;
            box-shadow: 0 8px 25px rgba(0,0,0,0.2);
        }
        h1 {
            text-align: center;
            color: #333;
            margin-bottom: 30px;
            font-size: 2.2em;
        }
        .back-btn {
            background: #6c757d;
            color: white;
            padding: 10px 20px;
            border: none;
            border-radius: 25px;
            cursor: pointer;
            margin-bottom: 20px;
            text-decoration: none;
            display: inline-block;
            font-size: 16px;
        }
        .back-btn:hover {
            background: #5a6268;
        }
        .section {
            margin-bottom: 30px;
            padding: 20px;
            border: 2px solid #ddd;
            border-radius: 10px;
            background: #fafafa;
        }
        .section h2 {
            margin-top: 0;
            color: #444;
            border-bottom: 2px solid #007BFF;
            padding-bottom: 5px;
        }
        .buttons {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(120px, 1fr));
            gap: 15px;
            margin-top: 20px;
        }
        button {
            padding: 15px 10px;
            font-size: 14px;
            border: none;
            border-radius: 8px;
            cursor: pointer;
            transition: all 0.3s;
            font-weight: bold;
        }
        .luz { background: #FFC107; color: #000; }
        .liga { background: #28A745; color: white; }
        .baixo { background: #17A2B8; color: white; }
        .cima { background: #17A2B8; color: white; }
        .oscila { background: #6C757D; color: white; }
        .vel { background: #007BFF; color: white; }
        .desligar { background: #DC3545; color: white; }
        .device { background: #FF6B35; color: white; }

        button:hover {
            transform: translateY(-2px);
            box-shadow: 0 4px 8px rgba(0,0,0,0.2);
        }

        .status {
            margin-top: 20px;
            padding: 15px;
            background: #e8f5e8;
            border-radius: 8px;
            text-align: center;
            font-weight: bold;
            color: #2d5a2d;
            display: none;
        }

        @media (max-width: 600px) {
            .buttons { grid-template-columns: repeat(2, 1fr); }
            button { font-size: 12px; padding: 12px 8px; }
        }
    </style>
</head>
<body>
    <div class="container">
        <a href="/" class="back-btn">← Voltar</a>
        <h1>🏢 Escritório</h1>

        <div class="section">
            <h2>🔧 Dispositivo RF</h2>
            <div class="buttons">
                <button class="device" onclick="enviarComando('/device/activate', 'Dispositivo RF - Ativar')">🎯 Ativar Dispositivo</button>
            </div>
        </div>

        <div class="section">
            <h2>🌪️ Controles do Ventilador</h2>
            <div class="buttons">
                <button class="luz" onclick="enviarComando('/quartomae/luz', 'Escritório - Luz')">💡 Luz</button>
                <button class="liga" onclick="enviarComando('/quartomae/liga', 'Escritório - Liga')">🔌 Liga</button>
                <button class="baixo" onclick="enviarComando('/quartomae/baixo', 'Escritório - Baixo')">🔽 Baixo</button>
                <button class="cima" onclick="enviarComando('/quartomae/cima', 'Escritório - Cima')">🔼 Cima</button>
                <button class="oscila" onclick="enviarComando('/quartomae/oscila', 'Escritório - Oscila')">🔄 Oscila</button>
                <button class="desligar" onclick="enviarComando('/quartomae/vel0', 'Escritório - Desligar')">🛑 Desligar</button>
            </div>
        </div>

        <div class="section">
            <h2>⚡ Velocidades</h2>
            <div class="buttons">
                <button class="vel" onclick="enviarComando('/quartomae/vel1', 'Escritório - Vel 1')">🌪️ Vel 1</button>
                <button class="vel" onclick="enviarComando('/quartomae/vel2', 'Escritório - Vel 2')">🌪️ Vel 2</button>
                <button class="vel" onclick="enviarComando('/quartomae/vel3', 'Escritório - Vel 3')">🌪️ Vel 3</button>
                <button class="vel" onclick="enviarComando('/quartomae/vel4', 'Escritório - Vel 4')">🌪️ Vel 4</button>
                <button class="vel" onclick="enviarComando('/quartomae/vel5', 'Escritório - Vel 5')">🌪️ Vel 5</button>
                <button class="vel" onclick="enviarComando('/quartomae/vel6', 'Escritório - Vel 6')">🌪️ Vel 6</button>
            </div>
        </div>

        <div id="status" class="status"></div>
    </div>

    <script>
        function enviarComando(url, descricao) {
            const status = document.getElementById('status');
            status.style.display = 'block';
            status.textContent = '📡 Enviando: ' + descricao + '...';
            status.style.background = '#fff3cd';
            status.style.color = '#856404';

            fetch(url, { cache: "no-store" })
                .then(response => {
                    if (!response.ok) throw new Error("HTTP " + response.status);
                    return response.text();
                })
                .then(data => {
                    status.textContent = '✅ ' + descricao + ' - Comando enviado!';
                    status.style.background = '#e8f5e8';
                    status.style.color = '#2d5a2d';

                    setTimeout(() => {
                        status.style.display = 'none';
                    }, 3000);
                })
                .catch(error => {
                    status.textContent = '❌ Erro ao enviar comando';
                    status.style.background = '#f8d7da';
                    status.style.color = '#721c24';
                });
        }
    </script>
</body>
</html>
)webpage";

static const char PAGE_Sala[] PROGMEM = R"webpage(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>🛋️ Sala</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            margin: 0;
            padding: 20px;
            background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
            min-height: 100vh;
        }
        .container {
            max-width: 600px;
            margin: 0 auto;
            background: white;
            padding: 30px;
            border-radius: 15px;
            box-shadow: 0 8px 25px rgba(0,0,0,0.2);
        }
        h1 {
            text-align: center;
            color: #333;
            margin-bottom: 30px;
            font-size: 2.2em;
        }
        .back-btn {
            background: #6c757d;
            color: white;
            padding: 10px 20px;
            border: none;
            border-radius: 25px;
            cursor: pointer;
            margin-bottom: 20px;
            text-decoration: none;
            display: inline-block;
            font-size: 16px;
        }
        .back-btn:hover {
            background: #5a6268;
        }
        .section {
            margin-bottom: 30px;
            padding: 20px;
            border: 2px solid #ddd;
            border-radius: 10px;
            background: #fafafa;
        }
        .section h2 {
            margin-top: 0;
            color: #444;
            border-bottom: 2px solid #007BFF;
            padding-bottom: 5px;
        }
        .buttons {
            display: grid;
            grid-template-columns: repeat(auto-fit, minmax(120px, 1fr));
            gap: 15px;
            margin-top: 20px;
        }
        button {
            padding: 15px 10px;
            font-size: 14px;
            border: none;
            border-radius: 8px;
            cursor: pointer;
            transition: all 0.3s;
            font-weight: bold;
        }
        .luz { background: #FFC107; color: #000; }
        .liga { background: #28A745; color: white; }
        .baixo { background: #17A2B8; color: white; }
        .cima { background: #17A2B8; color: white; }
        .oscila { background: #6C757D; color: white; }
        .vel { background: #007BFF; color: white; }
        .desligar { background: #DC3545; color: white; }
        .device { background: #FF6B35; color: white; }

        button:hover {
            transform: translateY(-2px);
            box-shadow: 0 4px 8px rgba(0,0,0,0.2);
        }

        .status {
            margin-top: 20px;
            padding: 15px;
            background: #e8f5e8;
            border-radius: 8px;
            text-align: center;
            font-weight: bold;
            color: #2d5a2d;
            display: none;
        }

        @media (max-width: 600px) {
            .buttons { grid-template-columns: repeat(2, 1fr); }
            button { font-size: 12px; padding: 12px 8px; }
        }
    </style>
</head>
<body>
    <div class="container">
        <a href="/" class="back-btn">← Voltar</a>
        <h1>🛋️ Sala</h1>

        <div class="section">
            <h2>🔧 Dispositivo RF</h2>
            <div class="buttons">
                <button class="device" onclick="enviarComando('/device/activate', 'Dispositivo RF - Ativar')">🎯 Ativar Dispositivo</button>
            </div>
        </div>

        <div class="section">
            <h2>🌪️ Controles do Ventilador</h2>
            <div class="buttons">
                <button class="luz" onclick="enviarComando('/sala/luz', 'Sala - Luz')">💡 Luz</button>
                <button class="liga" onclick="enviarComando('/sala/liga', 'Sala - Liga')">🔌 Liga</button>
                <button class="baixo" onclick="enviarComando('/sala/baixo', 'Sala - Baixo')">🔽 Baixo</button>
                <button class="cima" onclick="enviarComando('/sala/cima', 'Sala - Cima')">🔼 Cima</button>
                <button class="oscila" onclick="enviarComando('/sala/oscila', 'Sala - Oscila')">🔄 Oscila</button>
                <button class="desligar" onclick="enviarComando('/sala/vel0', 'Sala - Desligar')">🛑 Desligar</button>
            </div>
        </div>

        <div class="section">
            <h2>⚡ Velocidades</h2>
            <div class="buttons">
                <button class="vel" onclick="enviarComando('/sala/vel1', 'Sala - Vel 1')">🌪️ Vel 1</button>
                <button class="vel" onclick="enviarComando('/sala/vel2', 'Sala - Vel 2')">🌪️ Vel 2</button>
                <button class="vel" onclick="enviarComando('/sala/vel3', 'Sala - Vel 3')">🌪️ Vel 3</button>
                <button class="vel" onclick="enviarComando('/sala/vel4', 'Sala - Vel 4')">🌪️ Vel 4</button>
                <button class="vel" onclick="enviarComando('/sala/vel5', 'Sala - Vel 5')">🌪️ Vel 5</button>
                <button class="vel" onclick="enviarComando('/sala/vel6', 'Sala - Vel 6')">🌪️ Vel 6</button>
            </div>
        </div>

        <div id="status" class="status"></div>
    </div>

    <script>
        function enviarComando(url, descricao) {
            const status = document.getElementById('status');
            status.style.display = 'block';
            status.textContent = '📡 Enviando: ' + descricao + '...';
            status.style.background = '#fff3cd';
            status.style.color = '#856404';

            fetch(url, { cache: "no-store" })
                .then(response => {
                    if (!response.ok) throw new Error("HTTP " + response.status);
                    return response.text();
                })
                .then(data => {
                    status.textContent = '✅ ' + descricao + ' - Comando enviado!';
                    status.style.background = '#e8f5e8';
                    status.style.color = '#2d5a2d';

                    setTimeout(() => {
                        status.style.display = 'none';
                    }, 3000);
                })
                .catch(error => {
                    status.textContent = '❌ Erro ao enviar comando';
                    status.style.background = '#f8d7da';
                    status.style.color = '#721c24';
                });
        }
    </script>
</body>
</html>
)webpage";

static void sendFlashPage(PGM_P page) {
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, PSTR("text/html; charset=UTF-8"), page);
}

void handleHome() {
    sendFlashPage(PAGE_Home);
}

void handleEscritorio() {
    sendFlashPage(PAGE_Escritorio);
}

void handleQuartoVic() {
    sendFlashPage(PAGE_QuartoVic);
}

void handleQuartoMae() {
    sendFlashPage(PAGE_QuartoMae);
}

void handleSala() {
    sendFlashPage(PAGE_Sala);
}