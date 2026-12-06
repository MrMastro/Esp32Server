#ifndef COLOR_CALIBRATION_MODEL_H
#define COLOR_CALIBRATION_MODEL_H

#include <Arduino.h>
#include <ArduinoJson.h>

// Taratura colori di una striscia WS2811 o della matrice, applicata da DriverLed a ogni Show().
// Modificata dall'App Android (schermata "Taratura colori") con anteprima dal vivo sui LED.
class ColorCalibrationModel
{
public:
    static const int MIN_CURRENT_LIMIT_MA = 100;
    static const int MAX_CURRENT_LIMIT_MA = 20000;
    static const int DEFAULT_CURRENT_LIMIT_MA = 2000;
    // sotto il 30% un canale sarebbe quasi spento: colori irriconoscibili
    static const int MIN_GAIN = 30;
    static const int MAX_GAIN = 100;

    // Limitatore di corrente: se il frame stimato supera maxCurrentMa la luminosita' cala in proporzione.
    // Il minimo reale dipende dai pixel della striscia: lo applica DriverLed (pixel x 1 mA + 200 mA).
    bool enableCurrentLimiter = false;
    int maxCurrentMa = DEFAULT_CURRENT_LIMIT_MA;
    // Bilanciamento dei canali in percentuale (100 = invariato): corregge LED con un colore dominante,
    // ad esempio il rosso che fa diventare arancione il giallo
    int gainR = MAX_GAIN;
    int gainG = MAX_GAIN;
    int gainB = MAX_GAIN;

    bool hasNeutralGains() const
    {
        return gainR == MAX_GAIN && gainG == MAX_GAIN && gainB == MAX_GAIN;
    }

    // Riporta i valori nei limiti consentiti
    void normalize()
    {
        maxCurrentMa = constrain(maxCurrentMa, MIN_CURRENT_LIMIT_MA, MAX_CURRENT_LIMIT_MA);
        gainR = constrain(gainR, MIN_GAIN, MAX_GAIN);
        gainG = constrain(gainG, MIN_GAIN, MAX_GAIN);
        gainB = constrain(gainB, MIN_GAIN, MAX_GAIN);
    }

    void toJson(JsonObject json) const
    {
        json["enableCurrentLimiter"] = enableCurrentLimiter;
        json["maxCurrentMa"] = maxCurrentMa;
        json["gainR"] = gainR;
        json["gainG"] = gainG;
        json["gainB"] = gainB;
    }

    // Campi assenti (o fuori dal range di un int) -> valori di 'defaults'
    static ColorCalibrationModel fromJson(JsonVariantConst json, const ColorCalibrationModel &defaults)
    {
        ColorCalibrationModel c = defaults;
        if (json.is<JsonObjectConst>())
        {
            c.enableCurrentLimiter = json["enableCurrentLimiter"] | defaults.enableCurrentLimiter;
            c.maxCurrentMa = json["maxCurrentMa"] | defaults.maxCurrentMa;
            c.gainR = json["gainR"] | defaults.gainR;
            c.gainG = json["gainG"] | defaults.gainG;
            c.gainB = json["gainB"] | defaults.gainB;
        }
        c.normalize();
        return c;
    }

    static ColorCalibrationModel fromJson(JsonVariantConst json)
    {
        return fromJson(json, ColorCalibrationModel());
    }
};

#endif // COLOR_CALIBRATION_MODEL_H
