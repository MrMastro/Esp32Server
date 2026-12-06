#include "Controllers.h"
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <ledEffects/Effect.h>
#include "validators/validators.h"
#include "wireless/WirelessReceiver.h"

// Preset degli effetti (effectPreset.json) ed effetto iniziale (settings.json), modificati dall'app.
// I preset si caricano solo all'avvio: dopo il salvataggio il dispositivo si riavvia.

static const size_t PRESETS_MAX_BODY = 16384;
static const size_t PRESET_TRIGGER_MAX = 32;
static const int PRESET_DELTA_MAX = 60000;

static void sendStatus(AsyncWebServerRequest *request, HTTP_CODE code, const String &description)
{
    StatusInfo s = getStatusInfoByHttpCode(code);
    s.setDescription(description);
    BasicResponse response(s);
    request->send(s.getCode(), "application/json", dtoToJson(response));
}

// Risposta: { "status": {...}, "data": { "presets": [...], "unreadable": bool } }
// I preset sono quelli del file, cosi' come sono; unreadable: il file c'e' ma non e' una lista JSON.
void getPresets(AsyncWebServerRequest *request)
{
    servicesCollector.takeExclusiveExecution();
    if (!isAuthorized(request))
    {
        sendStatus(request, HTTP_CODE::Unauthorized, "Accesso non autorizzato");
        servicesCollector.freeExclusiveExecution();
        return;
    }
    JsonDocument file;
    bool unreadable = false;
    bool noMemory = false;
    if (LittleFS.exists(PRESETS_EFFECT_FILE_LOCATION_PATH))
    {
        File in = LittleFS.open(PRESETS_EFFECT_FILE_LOCATION_PATH, "r");
        DeserializationError error = deserializeJson(file, in);
        in.close();
        noMemory = error == DeserializationError::NoMemory || file.overflowed();
        unreadable = error || !file.is<JsonArray>();
    }
    if (unreadable || !file.is<JsonArray>())
        file.to<JsonArray>();
    const String head = String("{\"status\":{\"code\":200,\"message\":\"OK\"},\"data\":{\"unreadable\":") +
                        (unreadable ? "true" : "false") + ",\"presets\":";
    const size_t size = head.length() + measureJson(file) + 2;
    String body;
    if (noMemory || !body.reserve(size))
    {
        sendStatus(request, HTTP_CODE::InternalServerError, "Memoria insufficiente");
    }
    else
    {
        body = head;
        std::vector<char> text(measureJson(file) + 1);
        serializeJson(file, text.data(), text.size());
        file.clear();
        body += text.data();
        body += "}}";
        request->send(200, "application/json", body);
    }
    servicesCollector.freeExclusiveExecution();
}

// Ricompone il body in request->_tempObject (liberato dalla libreria). Senza credenziali non si conserva nulla.
void savePresetsBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    if (total == 0 || total > PRESETS_MAX_BODY)
        return;
    if (index == 0)
    {
        if (!isAuthorized(request))
            return;
        if (request->_tempObject != NULL)
            free(request->_tempObject);
        request->_tempObject = calloc(total + 1, 1); // +1: terminatore della stringa
    }
    if (request->_tempObject == NULL || index + len > total)
        return;
    memcpy((uint8_t *)request->_tempObject + index, data, len);
}

static bool isColor(JsonVariantConst c)
{
    for (const char *k : {"r", "g", "b"})
    {
        if (!c[k].is<int>() || c[k].as<int>() < 0 || c[k].as<int>() > 255)
            return false;
    }
    return true;
}

// "" se la lista e' valida. Un preset incompleto farebbe ignorare al firmware anche quelli dopo: qui si rifiuta.
static String validatePresets(JsonVariantConst list)
{
    if (!list.is<JsonArrayConst>())
        return "presets deve essere una lista";
    std::vector<String> used;
    int n = 0;
    for (JsonVariantConst p : list.as<JsonArrayConst>())
    {
        n++;
        String label = "preset " + String(n) + ": ";
        Effect *effect = p["effect"].is<const char *>() ? getEffectByEffectName(p["effect"].as<String>()) : nullptr;
        if (effect == nullptr || effect->getName() != p["effect"].as<String>())
            return label + "effetto sconosciuto";
        if (!p["deltaT"].is<int>() || p["deltaT"].as<int>() < 1 || p["deltaT"].as<int>() > PRESET_DELTA_MAX)
            return label + "deltaT deve essere tra 1 e " + String(PRESET_DELTA_MAX);
        JsonArrayConst colors = p["colors"].as<JsonArrayConst>();
        if (!p["colors"].is<JsonArrayConst>() || (int)colors.size() < effect->getMinColorsNumber() ||
            (int)colors.size() > effect->getMaxColorsNumber())
            return label + "numero di colori non valido";
        for (JsonVariantConst c : colors)
        {
            if (!isColor(c))
                return label + "colore non valido";
        }
        if (!p["triggers"].is<JsonArrayConst>())
            return label + "triggers deve essere una lista";
        for (JsonVariantConst t : p["triggers"].as<JsonArrayConst>())
        {
            String trigger = t.is<const char *>() ? t.as<String>() : String();
            if (trigger.isEmpty() || trigger.length() > PRESET_TRIGGER_MAX)
                return label + "trigger non valido";
            if (std::find(used.begin(), used.end(), trigger) != used.end())
                return label + "trigger " + trigger + " usato piu' volte";
            used.push_back(trigger);
        }
    }
    return "";
}

// Scrive 'path'.tmp e lo rilegge: il file vero si tocca solo in commitFile()
static bool prepareFile(const String &path, const String &content)
{
    String tmp = path + ".tmp";
    File file = LittleFS.open(tmp, "w", true);
    if (!file)
        return false;
    size_t written = file.print(content);
    file.close();
    // rilettura a blocchi: una seconda copia intera occuperebbe troppa memoria
    File check = LittleFS.open(tmp, "r");
    bool same = check && written == content.length() && check.size() == written;
    char block[128];
    for (size_t done = 0; same && done < written;)
    {
        size_t n = check.readBytes(block, min(sizeof(block), written - done));
        same = n > 0 && memcmp(block, content.c_str() + done, n) == 0;
        done += n;
    }
    check.close();
    if (same)
        return true;
    LittleFS.remove(tmp);
    return false;
}

// La versione precedente resta in .bak; rename su LittleFS sostituisce il file in modo atomico
static bool commitFile(const String &path)
{
    if (LittleFS.exists(path))
    {
        File old = LittleFS.open(path, "r");
        File bak = LittleFS.open(path + ".bak", "w", true);
        uint8_t block[128];
        for (size_t n; old && bak && (n = old.read(block, sizeof(block))) > 0;)
            bak.write(block, n);
        old.close();
        bak.close();
    }
    return LittleFS.rename(path + ".tmp", path);
}

// Body: { "presets": [...], "initialEffect", "initialDeltaT", "initialColors" }: i tre campi iniziali vanno insieme
// e si possono omettere. Nulla viene scritto se anche un solo valore non e' valido.
void savePresets(AsyncWebServerRequest *request)
{
    servicesCollector.takeExclusiveExecution();
    if (!isAuthorized(request))
    {
        sendStatus(request, HTTP_CODE::Unauthorized, "Accesso non autorizzato");
        servicesCollector.freeExclusiveExecution();
        return;
    }

    JsonDocument doc;
    String error;
    if (request->contentLength() > PRESETS_MAX_BODY)
        error = "Troppi preset: la richiesta supera " + String(PRESETS_MAX_BODY / 1024) + " KB";
    else if (request->_tempObject == NULL || deserializeJson(doc, (const char *)request->_tempObject) || !doc.is<JsonObject>())
        error = "Errore Serializzazione";
    else
        error = validatePresets(doc["presets"]);

    SettingService *settingService = (SettingService *)servicesCollector.getService("SettingService");
    SettingsModel settings = settingService->getSettings();
    const bool initial = !doc["initialEffect"].isNull();
    if (error.isEmpty() && initial)
    {
        InitialSettingSaveModel model;
        bool typed = doc["initialEffect"].is<const char *>() && doc["initialDeltaT"].is<int>() && doc["initialColors"].is<JsonArray>();
        for (JsonVariantConst c : doc["initialColors"].as<JsonArrayConst>())
            typed = typed && isColor(c);
        if (!typed || !model.fromJson((const char *)request->_tempObject))
            error = "effetto iniziale non valido";
        else
            error = validateInitialSettings(model);
        settings.initialEffect = model.initialEffect;
        settings.initialDeltaT = model.initialDeltaT;
        settings.initialColors = model.initialColors;
    }
    if (!error.isEmpty())
    {
        sendStatus(request, HTTP_CODE::BadRequest, error);
        servicesCollector.freeExclusiveExecution();
        return;
    }

    const String presetsPath = PRESETS_EFFECT_FILE_LOCATION_PATH, settingsPath = SETTINGS_FILE_LOCATION_PATH;
    String presets;
    const size_t size = measureJson(doc["presets"]);
    bool ok = !doc.overflowed();
    // la richiesta non serve piu': si libera prima di allocare il testo da scrivere
    free(request->_tempObject);
    request->_tempObject = NULL;
    ok = ok && presets.reserve(size) && serializeJson(doc["presets"], presets) == size && presets.length() == size;
    doc.clear();
    ok = ok && prepareFile(presetsPath, presets);
    if (ok && initial && !prepareFile(settingsPath, settings.toJson()))
    {
        LittleFS.remove(presetsPath + ".tmp");
        ok = false;
    }
    ok = ok && commitFile(presetsPath) && (!initial || commitFile(settingsPath));
    if (!ok)
    {
        sendStatus(request, HTTP_CODE::InternalServerError, "Errore di salvataggio");
        servicesCollector.freeExclusiveExecution();
        return;
    }

    sendStatus(request, HTTP_CODE::OK, "Effetti salvati con successo, il dispositivo verrà riavviato");
    // come saveSettings: 3 s per consegnare la risposta
    ((CommandService *)servicesCollector.getService("CommandService"))->insertDelayedCommand(CMD::REBOOT, {}, 3000);
    servicesCollector.freeExclusiveExecution();
    // fuori da ESP-NOW fino al riavvio (senza effetto se il telecomando wireless non e' attivo)
    wirelessReceiverPause();
}
