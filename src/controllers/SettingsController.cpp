#include "Controllers.h"

static const size_t SETTINGS_MAX_BODY = 6144;

// Il body puo' arrivare a pezzi: si ricompone in request->_tempObject (liberato con free() dalla libreria
// alla fine della richiesta). Senza credenziali non si conserva nulla.
void saveSettingsBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    if (total == 0 || total > SETTINGS_MAX_BODY)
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

void saveSettings(AsyncWebServerRequest *request)
{
    servicesCollector.takeExclusiveExecution();
    BasicResponse response;

    if (!isAuthorized(request))
    {
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::Unauthorized);
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }

    String body = request->_tempObject != NULL ? String((const char *)request->_tempObject) : String();

    SettingsModel settingModel;

    if(!settingModel.fromJson(body)){
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::BadRequest);
        s.setDescription("Errore Serializzazione");
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }

    String error = validateSettings(settingModel);
    if(!error.isEmpty())
    {
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::BadRequest);
        s.setDescription("Validation fail, bad request: " + error);
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }
    boolean result = ((SettingService *)servicesCollector.getService("SettingService"))->saveSettings(SETTINGS_FILE_LOCATION_PATH,settingModel);
    if (!result)
    {
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::InternalServerError);
        s.setDescription("Errore di salvataggio");
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }
    // riavvio solo se il salvataggio e' riuscito; 3 s: il tempo di consegnare la risposta (l'app cerca il dispositivo dopo 5 s)
    ((CommandService *)servicesCollector.getService("CommandService"))->insertDelayedCommand(CMD::REBOOT, {}, 3000);
    StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::OK);
    s.setDescription("Impostazioni salvate con successo, il dispositivo verrà riavviato");
    response = BasicResponse(s);
    String jsonResponse = dtoToJson(response);
    request->send(s.getCode(), "application/json", jsonResponse);
    servicesCollector.freeExclusiveExecution();
}

void saveInitialSettings(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
    servicesCollector.takeExclusiveExecution();
    BasicResponse response;

    // Get body by HttpUtils, getBodyString
    String body = getBodyString(data, len);

    InitialSettingSaveModel is;

    //Serial.println("Received:\n" + body);

    if(!is.fromJson(body)){
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::BadRequest);
        s.setDescription("Errore Serializzazione");
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }

    String error = validateInitialSettings(is);
    if(!error.isEmpty())
    {
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::BadRequest);
        s.setDescription("Validation fail, bad request: " + error);
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }
    boolean result = ((SettingService *)servicesCollector.getService("SettingService"))->saveInitialSettings(SETTINGS_FILE_LOCATION_PATH,is);
    if (!result)
    {
        StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::InternalServerError);
        s.setDescription("Errore di salvataggio");
        response = BasicResponse(s);
        String jsonResponse = dtoToJson(response);
        request->send(s.getCode(), "application/json", jsonResponse);
        servicesCollector.freeExclusiveExecution();
        return;
    }
    StatusInfo s = getStatusInfoByHttpCode(HTTP_CODE::OK);
    s.setDescription("Impostazioni sull'effetto iniziale salvate, saranno disponibili al prossimo riavvio");
    response = BasicResponse(s);
    String jsonResponse = dtoToJson(response);
    request->send(s.getCode(), "application/json", jsonResponse);
    servicesCollector.freeExclusiveExecution();
}