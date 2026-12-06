#ifndef JOYSTICK_SETTINGS_MODEL_H
#define JOYSTICK_SETTINGS_MODEL_H

#include <Arduino.h>
#include <ArduinoJson.h>

class JoystickSettingsModel
{
public:
    // false: disattivati sia il joystick fisico sia il telecomando wireless
    bool enableJoystick;
    int pinSwitch;
    int pinAnalogX;
    int pinAnalogY;
    // true: comandi dal telecomando wireless (ESP-NOW); il joystick fisico e' disabilitato e i suoi pin non vengono toccati
    bool remoteControlWireless = false;
    // Telecomando wireless: senza movimenti per questo tempo il dispositivo chiude da solo la sessione e torna
    // in modem sleep (sicurezza se il telecomando si spegne). Deve essere > sessionTimeoutS del telecomando.
    int wirelessSessionTimeoutS = 30;

    // Telecomando wireless attivo solo se il joystick e' abilitato
    bool useWirelessRemote() const
    {
        return enableJoystick && remoteControlWireless;
    }

    // Joystick fisico attivo solo se abilitato e non in modalita' wireless
    bool usePhysicalJoystick() const
    {
        return enableJoystick && !remoteControlWireless;
    }

    // Serializzazione nello stesso formato di LedSettings
    void toJson(JsonObject &json) const
    {
        json["enableJoystick"] = enableJoystick;
        json["pinSwitch"] = pinSwitch;
        json["pinAnalogX"] = pinAnalogX;
        json["pinAnalogY"] = pinAnalogY;
        json["remoteControlWireless"] = remoteControlWireless;
        json["wirelessSessionTimeoutS"] = wirelessSessionTimeoutS;
    }

    // Deserializzazione dallo stesso stile di LedSettings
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

        enableJoystick = doc["enableJoystick"];
        pinSwitch = doc["pinSwitch"];
        pinAnalogX = doc["pinAnalogX"];
        pinAnalogY = doc["pinAnalogY"];
        remoteControlWireless = doc["remoteControlWireless"] | false; // assente nei vecchi file -> false
        wirelessSessionTimeoutS = doc["wirelessSessionTimeoutS"] | 30;
        if (wirelessSessionTimeoutS < 5)
            wirelessSessionTimeoutS = 5;

        return true;
    }
};

#endif // JOYSTICK_SETTINGS_MODEL_H