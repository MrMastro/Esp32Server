#ifndef LED_SETTINGS_H
#define LED_SETTINGS_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "ColorCalibrationModel.h"

class LedSettingsModel
{
public:
    //---- WS2811_MATRIX SETTINGS -------
    boolean enableStripWs2811Matrix;
    int numLedWs2811Matrix;
    int pinLedWs2811Matrix;

    //---- WS2811 SETTINGS -------
    boolean enableStripWs2811;
    int numLedWs2811;
    int pinLedWs2811;

    //---- SIMPLE STRIPT RGB SETTINGS -------
    boolean enableStripRgb;
    int pinLedDinRgb;
    int pinLedCinRgb;

    //---- TARATURA COLORI (solo WS2811 / WS2811_MATRIX) -------
    // Una per striscia: LED diversi hanno bisogno di valori diversi. Assente nel settings.json -> taratura
    // neutra (limitatore spento, canali al 100%)
    ColorCalibrationModel calibrationWs2811Matrix;
    ColorCalibrationModel calibrationWs2811;

    // Serializzazione in JSON
    void toJson(JsonObject &json) const
    {
        json["enableStripWs2811Matrix"] = enableStripWs2811Matrix;
        json["numLedWs2811Matrix"] = numLedWs2811Matrix;
        json["pinLedWs2811Matrix"] = pinLedWs2811Matrix;
        json["enableStripWs2811"] = enableStripWs2811;
        json["numLedWs2811"] = numLedWs2811;
        json["pinLedWs2811"] = pinLedWs2811;
        json["enableStripRgb"] = enableStripRgb;
        json["pinLedDinRgb"] = pinLedDinRgb;
        json["pinLedCinRgb"] = pinLedCinRgb;
        calibrationWs2811Matrix.toJson(json["colorCalibrationWs2811Matrix"].to<JsonObject>());
        calibrationWs2811.toJson(json["colorCalibrationWs2811"].to<JsonObject>());
    }

    // Deserializzazione da JSON
    bool fromJson(const String& json) {
        // Usa JsonDocument per la deserializzazione
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, json);

        if (error) {
            Serial.print(F("deserializeJson() failed: "));
            Serial.println(error.f_str());
            return false;
        }

        // Assegna i valori deserializzati ai membri della classe
        enableStripWs2811 = doc["enableStripWs2811"];
        numLedWs2811 = doc["numLedWs2811"];
        pinLedWs2811 = doc["pinLedWs2811"];
        enableStripRgb = doc["enableStripRgb"];
        pinLedDinRgb = doc["pinLedDinRgb"];
        pinLedCinRgb = doc["pinLedCinRgb"];
        enableStripWs2811Matrix = doc["enableStripWs2811Matrix"];
        numLedWs2811Matrix = doc["numLedWs2811Matrix"];
        pinLedWs2811Matrix = doc["pinLedWs2811Matrix"];
        // prima versione del limitatore: due campi piatti, comuni alle strisce (assenti -> spento)
        ColorCalibrationModel legacy;
        legacy.enableCurrentLimiter = doc["enableCurrentLimiter"] | false;
        legacy.maxCurrentMa = doc["maxCurrentMa"] | (int)ColorCalibrationModel::DEFAULT_CURRENT_LIMIT_MA;
        calibrationWs2811Matrix = ColorCalibrationModel::fromJson(doc["colorCalibrationWs2811Matrix"], legacy);
        calibrationWs2811 = ColorCalibrationModel::fromJson(doc["colorCalibrationWs2811"], legacy);
        
        return true;
    }

    // Metodo statico per ottenere un'istanza di LedSettingsModel con valori di default
    static LedSettingsModel getDefault()
    {
        LedSettingsModel defaultLedSettings;
        defaultLedSettings.enableStripWs2811Matrix = false;
        defaultLedSettings.numLedWs2811Matrix = 128;
        defaultLedSettings.pinLedWs2811Matrix = 21;
        defaultLedSettings.enableStripWs2811 = false;
        defaultLedSettings.numLedWs2811 = 32;
        defaultLedSettings.pinLedWs2811 = 5;
        defaultLedSettings.enableStripRgb = false;
        defaultLedSettings.pinLedDinRgb = 19;
        defaultLedSettings.pinLedCinRgb = 18;
        defaultLedSettings.calibrationWs2811Matrix = ColorCalibrationModel();
        defaultLedSettings.calibrationWs2811 = ColorCalibrationModel();
        return defaultLedSettings;
    }
};

#endif // LED_SETTINGS_H