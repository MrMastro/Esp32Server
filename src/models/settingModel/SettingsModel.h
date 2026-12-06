#ifndef SETTINGS_MODEL_H
#define SETTINGS_MODEL_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>
#include <models/LedSettingsModel/LedSettingsModel.h>
#include <models/LedEffectRequest/LedColorRequest.h>
#include <models/JoystickSettingsModel/JoystickSettingsModel.h>
#include "WifiNetworks.h"
#include "DeviceColor.h"

class SettingsModel
{
public:
    void setSettingModel(const SettingsModel &other)
    {
        this->deviceName = other.deviceName;
        this->devicePassword = other.devicePassword;
        this->deviceColor = other.deviceColor;
        this->communicationMode = other.communicationMode;
        this->debug = other.debug;
        this->initialEffect = other.initialEffect;
        this->initialDeltaT = other.initialDeltaT;
        this->initialColors = other.initialColors;
        this->ssidAP = other.ssidAP;
        this->passwordAP = other.passwordAP;
        this->wifiNetworks = other.wifiNetworks;
        this->wifiNetworksError = other.wifiNetworksError;
        this->ledSettings = other.ledSettings;
        this->joystickSettings = other.joystickSettings;
        this->otaUpload = other.otaUpload;
    };

    String deviceName;
    String devicePassword;
    // colore del dispositivo, "#RRGGBB" (vedi DeviceColor.h): restituito da getInfoHello e dall'accoppiamento
    String deviceColor = DEVICE_COLOR_DEFAULT;
    String communicationMode;
    boolean debug;
    String initialEffect;
    int initialDeltaT;
    std::vector<LedColorRequest> initialColors;
    String ssidAP;
    String passwordAP;
    WifiNetworkList wifiNetworks; // in ordine di priorita'
    String wifiNetworksError;     // errore nella lista letta da fromJson (per validateSettings), non salvato
    LedSettingsModel ledSettings;
    JoystickSettingsModel joystickSettings;
    // true: abilita l'upload del firmware via WiFi (ArduinoOTA). Funziona solo nel firmware
    // senza Bluetooth (env Esp32Com, min_spiffs.csv); nel firmware con Bluetooth viene ignorato
    boolean otaUpload = false;

    String toJson() const
    {
        JsonDocument doc;

        doc["deviceName"] = deviceName;
        doc["devicePassword"] = devicePassword;
        doc["deviceColor"] = deviceColor;
        doc["communicationMode"] = communicationMode;
        doc["debug"] = debug;
        doc["initialEffect"] = initialEffect;
        doc["initialDeltaT"] = initialDeltaT;

        JsonArray colorsArray = doc["initialColors"].to<JsonArray>();
        for (const auto &color : initialColors)
        {
            JsonObject colorObj = colorsArray.add<JsonObject>();
            colorObj["r"] = color.r;
            colorObj["g"] = color.g;
            colorObj["b"] = color.b;
        }

        doc["ssidAP"] = ssidAP;
        doc["passwordAP"] = passwordAP;
        wifiNetworksToJson(wifiNetworks, doc["wifiNetworks"].to<JsonArray>());
        doc["ota_upload"] = otaUpload;

        JsonObject ledSettingsJson = doc["ledSettings"].to<JsonObject>();
        ledSettings.toJson(ledSettingsJson);

        JsonObject joystickSettingsJson = doc["joystickSettings"].to<JsonObject>();
        joystickSettings.toJson(joystickSettingsJson);

        String output;
        doc.shrinkToFit();
        serializeJson(doc, output);
        return output;
    }

    bool fromJson(const String &json)
    {
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, json);

        if (error)
        {
            Serial.print(F("deserializeJson() failed: "));
            Serial.println(error.f_str());
            return false;
        }

        deviceName = doc["deviceName"].as<String>();
        devicePassword = doc["devicePassword"].as<String>();
        // assente nei vecchi file -> bianco; un valore non valido resta com'e' e lo rifiuta validateSettings
        deviceColor = doc["deviceColor"] | DEVICE_COLOR_DEFAULT;
        communicationMode = doc["communicationMode"].as<String>();
        debug = doc["debug"];
        initialEffect = doc["initialEffect"].as<String>();
        initialDeltaT = doc["initialDeltaT"];

        initialColors.clear();
        JsonArray colorsArray = doc["initialColors"].as<JsonArray>();
        for (JsonObject colorObj : colorsArray)
        {
            LedColorRequest color;
            color.r = colorObj["r"];
            color.g = colorObj["g"];
            color.b = colorObj["b"];
            initialColors.push_back(color);
        }

        ssidAP = doc["ssidAP"].as<String>();
        passwordAP = doc["passwordAP"].as<String>();
        wifiNetworks.clear();
        bool found = wifiNetworksFromJson(doc.as<JsonVariantConst>(), wifiNetworks);
        if (!doc["wifiNetworks"].isNull())
            wifiNetworksError = wifiNetworksValidate(doc["wifiNetworks"]);
        else
            wifiNetworksError = found ? "" : "wifiNetworks mancante";
        otaUpload = doc["ota_upload"] | false; // assente nei vecchi file -> false

        if (!ledSettings.fromJson(doc["ledSettings"].as<String>()))
        {
            return false;
        }

        if (!joystickSettings.fromJson(doc["joystickSettings"].as<String>()))
        {
            return false;
        }

        return true;
    }

    String toString()
    {
        return toJson();
    }

    static SettingsModel getDefault()
    {
        SettingsModel defaultSettings;
        defaultSettings.deviceName = "ESP32_Device";
        defaultSettings.devicePassword = "esp32password";
        defaultSettings.deviceColor = DEVICE_COLOR_DEFAULT;
        defaultSettings.communicationMode = "WIFI_MODE";
        defaultSettings.debug = false;
        defaultSettings.initialEffect = "NO_EFFECT";
        defaultSettings.initialDeltaT = 100;

        defaultSettings.initialColors.push_back(LedColorRequest());

        defaultSettings.ssidAP = "ESP32_AP";
        defaultSettings.passwordAP = "ap_password";
        WifiNetwork network;
        network.ssid = "Home_Network";
        network.password = "wifi_password";
        defaultSettings.wifiNetworks.push_back(network);
        defaultSettings.ledSettings = LedSettingsModel::getDefault();
        // joystick spento: su una scheda non configurata i pin analogici flottanti darebbero comandi casuali
        defaultSettings.joystickSettings.enableJoystick = false;
        defaultSettings.joystickSettings.pinSwitch = 32;
        defaultSettings.joystickSettings.pinAnalogX = 34;
        defaultSettings.joystickSettings.pinAnalogY = 35;
        defaultSettings.joystickSettings.remoteControlWireless = false;
        defaultSettings.otaUpload = false;

        return defaultSettings;
    }
};

#endif // SETTINGS_MODEL_H