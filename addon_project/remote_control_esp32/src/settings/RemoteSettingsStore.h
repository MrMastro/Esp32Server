#ifndef REMOTE_SETTINGS_STORE_H
#define REMOTE_SETTINGS_STORE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "SettingsModel.h"

// Impostazioni modificabili dall'app (GET getSettings / POST saveSettings): i file di /config
//   { "main_settings": {...}, "joystick": {...}, "wireless": {...}, "espDevices": [...] }
// Da chiamare DENTRO il lock (la SD condivide il bus con lo schermo).

// Legge i valori in uso dai tre file (quelli mancanti nel file prendono il default).
// false + error se un file esiste ma non si legge: mostrare i default porterebbe a salvarli al suo posto.
bool remoteSettingsRead(const SettingsModel &current, JsonDocument &out, String &error);

// Controlla tutto e poi salva solo i file cambiati. I campi (o file) assenti nella richiesta restano invariati.
// 'code' e' il codice HTTP dell'esito.
bool remoteSettingsSave(const SettingsModel &current, JsonDocument &request, int &code, String &error);

// Header Authorization "Basic base64(deviceName:devicePassword)", come isAuthorized() del MastroDevice
bool remoteSettingsAuthorized(const SettingsModel &current, const String &authorization);

#endif // REMOTE_SETTINGS_STORE_H
