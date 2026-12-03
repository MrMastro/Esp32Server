#ifndef INFO_ESP_32_MODEL_H
#define INFO_ESP_32_MODEL_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <models/settingModel/DeviceColor.h>

// Ruolo dichiarato da getInfoHello (il telecomando risponde "MastroRemote")
#define ROLE_MASTRO_DEVICE "MastroDevice"

class InfoEsp32Model
{
public:
    String deviceName;
    String ip;
    String macAdress;
    String role = ROLE_MASTRO_DEVICE;
    String deviceColor = DEVICE_COLOR_DEFAULT; // colore del dispositivo che risponde (vedi DeviceColor.h)

    String toJson() const
    {
        JsonDocument doc;

        doc["deviceName"] = deviceName;
        doc["ip"] = ip;
        doc["macAdress"] = macAdress;
        doc["role"] = role;
        doc["deviceColor"] = deviceColor;

        String output;

        doc.shrinkToFit();  // optional

        serializeJson(doc, output);
        return output;
    }

    // Deserializzazione da JSON
    bool fromJson(const String &json)
    {
        JsonDocument doc;

        DeserializationError error = deserializeJson(doc, json);

        if (error) {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.c_str());
        return false;
        }

        deviceName = doc["deviceName"].as<String>();
        ip = doc["ip"].as<String>();
        macAdress = doc["macAdress"].as<String>();
        role = doc["role"] | ROLE_MASTRO_DEVICE; // assente nei firmware più vecchi
        deviceColor = deviceColorNormalize(doc["deviceColor"] | ""); // assente nei firmware più vecchi: bianco

        return true;
    }
};

#endif // INFO_ESP_32_MODEL_H