#include "Controllers.h"
#include <ArduinoJson.h>

// Taratura colori delle strisce WS2811 / matrice dall'App Android.
// preview: mostra un colore di prova con valori non salvati (va ripetuta almeno ogni 60 s, altrimenti il
// dispositivo esce da solo dalla taratura); end: esce e riparte l'effetto di prima; save: scrive i valori
// di una striscia in settings.json senza riavvio.

static const size_t CALIBRATION_MAX_BODY = 512;

static void sendCalibrationStatus(AsyncWebServerRequest *request, HTTP_CODE code, const String &description)
{
    StatusInfo s = getStatusInfoByHttpCode(code);
    s.setDescription(description);
    BasicResponse response(s);
    request->send(s.getCode(), "application/json", dtoToJson(response));
}

// "" se la striscia e' valida e abilitata nelle impostazioni
static String parseStrip(JsonVariantConst value, TYPE_STRIP &strip)
{
    const String name = value.is<const char *>() ? value.as<String>() : String();
    const LedSettingsModel led = ((SettingService *)servicesCollector.getService("SettingService"))->getSettings().ledSettings;
    if (name == "WS2811_MATRIX")
    {
        strip = TYPE_STRIP::WS2811_MATRIX;
        return led.enableStripWs2811Matrix ? "" : "matrice WS2811 non abilitata";
    }
    if (name == "WS2811")
    {
        strip = TYPE_STRIP::WS2811;
        return led.enableStripWs2811 ? "" : "striscia WS2811 non abilitata";
    }
    return "strip deve essere WS2811 o WS2811_MATRIX";
}

// Legge il body (un solo pezzo: la richiesta e' piccola), controlla credenziali, striscia e taratura.
// "" se tutto va bene; altrimenti la risposta e' gia' stata inviata.
static bool readCalibrationRequest(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total,
                                   JsonDocument &doc, TYPE_STRIP &strip, ColorCalibrationModel &calibration)
{
    if (index != 0 || len != total || total > CALIBRATION_MAX_BODY)
    {
        sendCalibrationStatus(request, HTTP_CODE::BadRequest, "body troppo grande o frammentato");
        return false;
    }
    if (!isAuthorized(request))
    {
        sendCalibrationStatus(request, HTTP_CODE::Unauthorized, "Accesso non autorizzato");
        return false;
    }
    if (deserializeJson(doc, data, len) || !doc.is<JsonObject>())
    {
        sendCalibrationStatus(request, HTTP_CODE::BadRequest, "Errore Serializzazione");
        return false;
    }
    const String error = parseStrip(doc["strip"], strip);
    if (!error.isEmpty())
    {
        sendCalibrationStatus(request, HTTP_CODE::BadRequest, error);
        return false;
    }
    if (!doc["calibration"].is<JsonObject>())
    {
        sendCalibrationStatus(request, HTTP_CODE::BadRequest, "calibration mancante");
        return false;
    }
    calibration = ColorCalibrationModel::fromJson(doc["calibration"]);
    return true;
}

// Body: { "strip": "WS2811_MATRIX" | "WS2811", "calibration": {...}, "color": { "r", "g", "b" } }
void calibrationPreview(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    servicesCollector.takeExclusiveExecution();
    JsonDocument doc;
    TYPE_STRIP strip;
    ColorCalibrationModel calibration;
    if (readCalibrationRequest(request, data, len, index, total, doc, strip, calibration))
    {
        JsonVariantConst color = doc["color"];
        bool valid = true;
        for (const char *k : {"r", "g", "b"})
        {
            valid = valid && color[k].is<int>() && color[k].as<int>() >= 0 && color[k].as<int>() <= 255;
        }
        if (!valid)
        {
            sendCalibrationStatus(request, HTTP_CODE::BadRequest, COLOR_OUT_OF_RANGE_ERROR);
        }
        else
        {
            ((LedService *)servicesCollector.getService("LedService"))
                ->calibrationPreview(strip, calibration, RgbColor(color["r"].as<int>(), color["g"].as<int>(), color["b"].as<int>()));
            sendCalibrationStatus(request, HTTP_CODE::OK, "Anteprima taratura");
        }
    }
    servicesCollector.freeExclusiveExecution();
}

void calibrationEnd(AsyncWebServerRequest *request)
{
    servicesCollector.takeExclusiveExecution();
    if (!isAuthorized(request))
    {
        sendCalibrationStatus(request, HTTP_CODE::Unauthorized, "Accesso non autorizzato");
    }
    else
    {
        ((LedService *)servicesCollector.getService("LedService"))->calibrationEnd();
        sendCalibrationStatus(request, HTTP_CODE::OK, "Taratura terminata");
    }
    servicesCollector.freeExclusiveExecution();
}

// Body: { "strip": "WS2811_MATRIX" | "WS2811", "calibration": {...} }
void calibrationSave(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    servicesCollector.takeExclusiveExecution();
    JsonDocument doc;
    TYPE_STRIP strip;
    ColorCalibrationModel calibration;
    if (readCalibrationRequest(request, data, len, index, total, doc, strip, calibration))
    {
        if (!((SettingService *)servicesCollector.getService("SettingService"))->saveColorCalibration(SETTINGS_FILE_LOCATION_PATH, strip, calibration))
        {
            sendCalibrationStatus(request, HTTP_CODE::InternalServerError, "Errore di salvataggio");
        }
        else
        {
            ((LedService *)servicesCollector.getService("LedService"))->setSavedCalibration(strip, calibration);
            sendCalibrationStatus(request, HTTP_CODE::OK, "Taratura salvata");
        }
    }
    servicesCollector.freeExclusiveExecution();
}
