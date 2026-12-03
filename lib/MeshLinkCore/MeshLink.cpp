#include "MeshLink.h"

MeshLink::MeshLink(const char *model,
                   const char *type,
                   const char *firmwareVersion)
    : _mqtt(_wifiClient),
      _model(model),
      _type(type),
      _firmwareVersion(firmwareVersion)
{
    _capabilities.to<JsonArray>();
}

void MeshLink::addCapability(const char *key,
                             const char *label,
                             const char *type,
                             const char *access,
                             const char *unit)
{
    JsonObject capability =
        _capabilities.as<JsonArray>().add<JsonObject>();

    capability["key"] = key;
    capability["label"] = label;
    capability["type"] = type;
    capability["access"] = access;

    if (strlen(unit) > 0)
        capability["unit"] = unit;
}

void MeshLink::begin(const char *ssid,
                     const char *wifiPassword,
                     const char *mqttUsername,
                     const char *mqttPassword)
{
    _mqttUsername = mqttUsername;
    _mqttPassword = mqttPassword;

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    _hardwareId = WiFi.macAddress();
    _hardwareId.replace(":", "");
    _hardwareId.toUpperCase();

    Serial.println("Hardware ID: " + _hardwareId);

    _preferences.begin("meshlink", false);

    _uid = _preferences.getString("uid", "");
    _name = _preferences.getString("name", "");

    _reportInterval =
        _preferences.getULong("interval", 5000);

    _configRevision =
        _preferences.getUInt("revision", 0);

    if (isRegistered())
    {
        Serial.println("Saved UID: " + _uid);
        Serial.println("Device name: " + _name);
    }

    _mqtt.setUsernamePassword(
        _mqttUsername, _mqttPassword);

    _mqtt.setKeepAliveInterval(30000);
    _mqtt.setConnectionTimeout(5000);

    WiFi.begin(ssid, wifiPassword);

    Serial.println("Connecting to Wi-Fi...");
}

bool MeshLink::discoverHub()
{
    if (!_mdnsStarted)
    {
        String hostname = "meshlink-" + _hardwareId;

        if (!MDNS.begin(hostname.c_str()))
        {
            Serial.println("mDNS initialization failed");
            return false;
        }

        _mdnsStarted = true;
    }

    Serial.println("Discovering MeshLink hub...");

    int count = MDNS.queryService("meshlink", "tcp");

    if (count == 0)
    {
        Serial.println("No MeshLink hub found");
        return false;
    }

    _brokerIp = MDNS.IP(0);
    _brokerPort = MDNS.port(0);

    Serial.print("Hub discovered: ");
    Serial.print(_brokerIp);
    Serial.print(":");
    Serial.println(_brokerPort);

    return true;
}
void MeshLink::connectMqtt()
{
    _operational = false;

    if (!discoverHub())
        return;

    String clientId = isRegistered()
                          ? _uid
                          : _hardwareId;

    _mqtt.setId(clientId);

    if (isRegistered())
    {
        _mqtt.beginWill(
            deviceTopic("availability"), true, 1);

        _mqtt.print("{\"online\":false}");
        _mqtt.endWill();
    }

    if (!_mqtt.connect(_brokerIp, _brokerPort))
    {
        Serial.print("MQTT connection failed: ");
        Serial.println(_mqtt.connectError());
        return;
    }

    Serial.println("MQTT connected");

    if (isRegistered())
    {
        if (!_mqtt.subscribe(deviceTopic("set"), 1))
        {
            _mqtt.stop();
            return;
        }

        _operational = true;

        publishAvailability(true);

        if (!_state.isNull())
        {
            String payload;
            serializeJson(_state, payload);

            publish(deviceTopic("state"), payload, true, 1);
        }

        // Subscribe to retained configuration last.
        if (!_mqtt.subscribe(deviceTopic("config"), 1))
        {
            _operational = false;
            _mqtt.stop();
            return;
        }

        Serial.println("Subscribed to configuration");
    }
    else
    {
        if (!_mqtt.subscribe(pairingTopic("interview"), 1) ||
            !_mqtt.subscribe(pairingTopic("response"), 1))
        {
            _mqtt.stop();
            return;
        }

        requestPairing();
    }
}
void MeshLink::requestPairing()
{
    _lastPairingAttempt = millis();

    _requestId = _hardwareId + "-" + String(esp_random(), HEX);

    JsonDocument doc;

    doc["requestId"] = _requestId;
    doc["hardwareId"] = _hardwareId;
    doc["protocolVersion"] = 1;
    doc["model"] = _model;
    doc["firmwareVersion"] = _firmwareVersion;

    String payload;
    serializeJson(doc, payload);

    publish("meshlink/v1/pairing/request", payload);

    Serial.println("Pairing requested");
}

void MeshLink::sendDescriptor()
{
    JsonDocument doc;

    doc["requestId"] = _requestId;
    doc["type"] = _type;
    doc["capabilities"] = _capabilities.as<JsonArray>();

    String payload;
    serializeJson(doc, payload);

    publish(pairingTopic("descriptor"), payload);

    Serial.println("Capability descriptor sent");
}

void MeshLink::handleMessage(const String &topic,
                             const String &payload)
{
    JsonDocument doc;

    if (deserializeJson(doc, payload))
    {
        Serial.println("Invalid JSON received");
        return;
    }

    if (isRegistered() && topic == deviceTopic("set"))
    {
        handleCommand(doc);
        return;
    }

    if (isRegistered() && topic == deviceTopic("config"))
    {
        handleConfiguration(doc);
        return;
    }

    String requestId = doc["requestId"] | "";

    if (requestId != _requestId)
        return;

    if (topic == pairingTopic("interview"))
    {
        Serial.println("Interview received");
        sendDescriptor();
    }
    else if (topic == pairingTopic("response"))
    {
        String status = doc["status"] | "";

        if (status != "accepted")
        {
            Serial.print("Pairing rejected: ");
            Serial.println(
                doc["error"]["code"] | "UNKNOWN_ERROR");
            return;
        }

        _uid = doc["uid"] | "";
        _name = doc["name"] | "";

        if (_uid.length() == 0)
            return;

        _reportInterval =
            doc["config"]["reportInterval"] | 5000UL;

        saveIdentity();

        JsonDocument ack;
        ack["requestId"] = _requestId;
        ack["status"] = "success";

        String response;
        serializeJson(ack, response);

        publish(pairingTopic("ack"), response);

        Serial.println("Device registered!");
        Serial.println("UID: " + _uid);
        Serial.println("Name: " + _name);

        // Reconnect using the assigned identity.
        _mqtt.stop();
    }
}

void MeshLink::saveIdentity()
{
    _preferences.putString("uid", _uid);
    _preferences.putString("name", _name);
    _preferences.putULong("interval", _reportInterval);
    _preferences.putUInt("revision", _configRevision);
}

void MeshLink::loop()
{
    if (WiFi.status() != WL_CONNECTED)
    {
        _operational = false;

        if (_mqtt.connected())
            _mqtt.stop();

        return;
    }

    if (!_mqtt.connected())
    {
        _operational = false;

        if (millis() - _lastConnectionAttempt >= 5000)
        {
            _lastConnectionAttempt = millis();
            connectMqtt();
        }

        return;
    }

    int messageSize = _mqtt.parseMessage();

    if (messageSize > 0)
    {
        String topic = _mqtt.messageTopic();
        String payload;

        // Read the complete MQTT payload.
        for (int i = 0; i < messageSize; i++)
        {
            int value = _mqtt.read();

            if (value < 0)
            {
                _mqtt.stop();
                return;
            }

            payload += (char)value;
        }

        handleMessage(topic, payload);
    }

    if (_mqtt.connected() &&
        !isRegistered() &&
        millis() - _lastPairingAttempt >= 10000)
    {
        requestPairing();
    }
}

bool MeshLink::publish(const String &topic,
                       const String &payload,
                       bool retained,
                       uint8_t qos)
{
    if (!_mqtt.connected())
        return false;

    if (!_mqtt.beginMessage(
            topic,
            (unsigned long)payload.length(),
            retained,
            qos))
        return false;

    _mqtt.print(payload);

    return _mqtt.endMessage() == 1;
}

bool MeshLink::publishTelemetry(const JsonDocument &data)
{
    if (!isOnline())
        return false;

    String payload;
    serializeJson(data, payload);

    return publish(
        deviceTopic("telemetry"), payload, false, 0);
}

void MeshLink::publishAvailability(bool online)
{
    JsonDocument doc;
    doc["online"] = online;

    String payload;
    serializeJson(doc, payload);

    publish(deviceTopic("availability"), payload, true);
}

String MeshLink::pairingTopic(const char *suffix)
{
    return "meshlink/v1/pairing/" +
           _hardwareId + "/" + suffix;
}

String MeshLink::deviceTopic(const char *suffix)
{
    return "meshlink/v1/devices/" +
           _uid + "/" + suffix;
}

bool MeshLink::isRegistered()
{
    return _uid.length() > 0;
}

bool MeshLink::isOnline()
{
    return _operational &&
           isRegistered() &&
           _mqtt.connected();
}

String MeshLink::getUid()
{
    return _uid;
}

String MeshLink::getName()
{
    return _name;
}

unsigned long MeshLink::getReportInterval()
{
    return _reportInterval;
}

void MeshLink::factoryReset()
{
    if (isOnline())
        publishAvailability(false);

    _mqtt.stop();

    _preferences.clear();

    Serial.println("MeshLink factory reset");

    delay(500);
    ESP.restart();
}

void MeshLink::onCommand(CommandHandler handler)
{
    _commandHandler = handler;
}

bool MeshLink::publishState(const JsonDocument &state)
{
    _state.set(state);

    if (!isOnline())
        return false;

    String payload;
    serializeJson(_state, payload);

    return publish(
        deviceTopic("state"),
        payload,
        true,
        1);
}

void MeshLink::handleCommand(const JsonDocument &doc)
{
    String requestId = doc["requestId"] | "";

    if (requestId.isEmpty())
        return;

    JsonObjectConst values =
        doc["values"].as<JsonObjectConst>();

    bool success = false;

    if (!values.isNull() &&
        values.size() == 1 &&
        _commandHandler != nullptr)
    {
        for (JsonPairConst property : values)
        {
            String key = property.key().c_str();

            success = _commandHandler(
                key, property.value());
        }
    }

    JsonDocument ack;

    ack["requestId"] = requestId;
    ack["status"] = success ? "success" : "error";

    if (!success)
        ack["error"]["code"] = "COMMAND_REJECTED";

    String payload;
    serializeJson(ack, payload);

    publish(deviceTopic("ack"), payload);

    Serial.println(
        success ? "Command executed" : "Command rejected");
}

void MeshLink::handleConfiguration(const JsonDocument &doc)
{
    if (doc["removed"] == true)
    {
        Serial.println("Device removed by hub");

        _mqtt.stop();

        _preferences.clear();

        delay(500);
        ESP.restart();

        return;
    }

    if (!doc["revision"].is<uint32_t>() ||
        !doc["name"].is<const char *>() ||
        !doc["reportInterval"].is<unsigned long>())
        return;

    uint32_t revision = doc["revision"];
    String name = doc["name"].as<String>();

    unsigned long interval = doc["reportInterval"];

    if (revision < _configRevision)
        return;

    if (interval < 1000 || interval > 3600000 ||
        name.isEmpty())
        return;

    if (revision != _configRevision ||
        name != _name ||
        interval != _reportInterval)
    {
        if (_preferences.putString("name", name) == 0 ||
            _preferences.putULong("interval", interval) == 0 ||
            _preferences.putUInt("revision", revision) == 0)
        {
            Serial.println("Configuration storage failed");
            return;
        }

        _name = name;
        _reportInterval = interval;
        _configRevision = revision;

        Serial.println("Configuration updated");
        Serial.println("Name: " + _name);

        Serial.print("Report interval: ");
        Serial.println(_reportInterval);
    }

    JsonDocument ack;

    ack["revision"] = _configRevision;
    ack["status"] = "success";

    String payload;
    serializeJson(ack, payload);

    publish(deviceTopic("config_ack"), payload);
}