#ifndef SETTINGS_MODEL_H
#define SETTINGS_MODEL_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "CommandTransportMode.h"
#include "WifiNetworks.h"
#include "DeviceColor.h"

// Impostazioni generali, lette da /config/main_settings.json sulla microSD.
// Stessi nomi dei campi di SettingsModel del progetto principale (solo quelli utili al telecomando),
// più "mode" per scegliere la funzione del dispositivo e "ota_upload" per l'OTA.
class SettingsModel
{
public:
  String mode;              // "remote_control" (vedi DeviceMode.h)
  String deviceName;        // hostname in rete (e nome per l'OTA)
  String devicePassword;    // password per l'OTA e per l'API delle impostazioni
  String deviceColor;       // colore del telecomando, "#RRGGBB" (vedi DeviceColor.h): restituito da getInfoHello
  String communicationMode; // "AP_MODE" | "WIFI_MODE" (vedi CommunicationMode.h)
  bool debug;
  String ssidAP;
  String passwordAP; // almeno 8 caratteri, altrimenti l'AP non parte
  WifiNetworkList wifiNetworks; // reti conosciute, in ordine di priorita' (vedi WifiNetworks.h)
  bool otaUpload; // JSON: "ota_upload". true = OTA via WiFi (upload da PlatformIO) attivo
  // Come le direzioni arrivano ai dispositivi (vedi CommandTransportMode.h):
  //   "ESP_NOW"  = collegamento continuo ESP-NOW (accoppiamento, heartbeat, sessioni);
  //   "API_CALL" = niente ESP-NOW: a ogni direzione (tranne CENTER / CENTER_BUTTON) una POST /api/v1/sendCommand
  //                a ogni dispositivo di espDevices.json (vedi apicall/ApiCommandSender.h)
  String commandTransportMode;

  // true se commandTransportMode e' ESP_NOW (anche se il valore non e' valido: ESP_NOW e' il default)
  bool usesEspNow() const { return commandTransportModeStringToEnum(commandTransportMode) != COMMAND_TRANSPORT_MODE::API_CALL; }

  // Come SettingsModel::getDefault() del progetto principale
  static SettingsModel getDefault();

  // Applica i campi presenti nel JSON; quelli mancanti restano invariati.
  void fromJson(const JsonDocument &doc);

  // Scrive tutti i campi nel JSON.
  void toJson(JsonDocument &doc) const;

  // Carica il file dalla SD. Se la SD manca, il file non esiste o il JSON
  // non è valido, ritorna le impostazioni di default. 'loadedFromFile' dice quale dei due.
  // Non stampa nulla: la descrizione dell'origine finisce in 'loadInfo'.
  static SettingsModel load(const char *path, bool sdAvailable, bool *loadedFromFile = nullptr, String *loadInfo = nullptr);

  // JSON formattato delle impostazioni (per il log di avvio). Password mascherate se hidePasswords.
  String toJsonString(bool hidePasswords = true) const;

  // Modifica una sola chiave nel file sulla SD, lasciando invariato il resto.
  // Se il file non esiste (o non è valido) lo crea partendo dalle impostazioni correnti.
  bool saveKey(const char *path, const String &key, JsonVariantConst value) const;
};

#endif // SETTINGS_MODEL_H
