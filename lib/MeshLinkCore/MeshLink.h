#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoMqttClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <functional>

class MeshLink
{
public:
    MeshLink(const char *model,
             const char *type,
             const char *firmwareVersion);

    void begin(const char *ssid,
               const char *wifiPassword,
               const char *mqttUsername,
               const char *mqttPassword);

    void loop();

    void addCapability(const char *key,
                       const char *label,
                       const char *type,
                       const char *access,
                       const char *unit = "");

    bool publishTelemetry(const JsonDocument &data);

    void factoryReset();

    bool isRegistered();
    bool isOnline();

    using CommandHandler =
        std::function<bool(const String &, JsonVariantConst)>;

    void onCommand(CommandHandler handler);

    bool publishState(const JsonDocument &state);

    String getUid();
    String getName();

    unsigned long getReportInterval();

private:
    WiFiClient _wifiClient;
    MqttClient _mqtt;
    Preferences _preferences;

    JsonDocument _capabilities;

    String _model;
    String _type;
    String _firmwareVersion;

    String _hardwareId;
    String _uid;
    String _name;
    String _requestId;

    String _mqttUsername;
    String _mqttPassword;

    IPAddress _brokerIp;
    uint16_t _brokerPort = 1883;

    bool _mdnsStarted = false;
    bool _operational = false;

    unsigned long _lastPairingAttempt = 0;
    unsigned long _lastConnectionAttempt = 0;
    unsigned long _reportInterval = 5000;

    bool discoverHub();
    void connectMqtt();

    void requestPairing();
    void sendDescriptor();

    void handleMessage(const String &topic,
                       const String &payload);

    void saveIdentity();
    void publishAvailability(bool online);

    String pairingTopic(const char *suffix);
    String deviceTopic(const char *suffix);

    bool publish(const String &topic,
                 const String &payload,
                 bool retained = false,
                 uint8_t qos = 1);

    CommandHandler _commandHandler = nullptr;

    JsonDocument _state;

    void handleCommand(const JsonDocument &doc);

    uint32_t _configRevision = 0;

    void handleConfiguration(const JsonDocument &doc);
};