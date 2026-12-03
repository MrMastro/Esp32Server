#ifndef Controllers_H
#define Controllers_H

#include <ESPAsyncWebServer.h>
#include "services/ServiceImplementations/CommandService.h"
#include "services/ServiceImplementations/InfoService.h"
#include <models/response/BasicResponse/BasicResponse.h>
#include <models/InitialSettingSaveModel/InitialSettingSaveModel.h>
#include "constants/Constants.h"
#include "models/DataModelling.h"

//CommandController
void commandController(AsyncWebServerRequest *request);
// body di /api/v1/sendCommand (JSON {"command": "..."}): lo conserva per commandController
void commandControllerBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);

//InfoController
void getOk(AsyncWebServerRequest *request);
void login(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
// richiede le credenziali, vedi isAuthorized()
void getJsonSettings(AsyncWebServerRequest *request);
void getInfoHello(AsyncWebServerRequest *request);

//LedController
void setEffectWs2811(AsyncWebServerRequest *request);
void stopEffectWs2811(AsyncWebServerRequest *request);
void setEffectWs2811_v2(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
void stopEffectWs2811_v2(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
void getAvaibleEffects(AsyncWebServerRequest *request);

//SettingsController
// richiede le credenziali, vedi isAuthorized(); il body si ricompone in saveSettingsBody
void saveSettings(AsyncWebServerRequest *request);
void saveSettingsBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
void saveInitialSettings(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);

//PresetController (preset degli effetti ed effetto iniziale)
// richiedono le credenziali, vedi isAuthorized(); il body si ricompone in savePresetsBody
void getPresets(AsyncWebServerRequest *request);
void savePresets(AsyncWebServerRequest *request);
void savePresetsBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);

//CalibrationController (taratura colori delle strisce WS2811, App Android)
// richiedono le credenziali, vedi isAuthorized()
void calibrationPreview(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);
void calibrationEnd(AsyncWebServerRequest *request);
void calibrationSave(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);

//RemoteControllers (joystick wireless)
void remotePair(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total);

//------------------------------------------------------------------------------------------------------------

//utils
String getBodyString(uint8_t *data, size_t len);
// true se la richiesta porta le credenziali del dispositivo (header Authorization: Basic)
bool isAuthorized(AsyncWebServerRequest *request);

#endif  // Controllers_H