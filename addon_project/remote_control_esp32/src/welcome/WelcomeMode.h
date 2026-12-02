#ifndef WELCOME_MODE_H
#define WELCOME_MODE_H

#include <Arduino.h>
#include <functional>
#include "settings/SettingsModel.h"

// Procedura di benvenuto ("Carica configurazione da USB" nell'App Android): stesso protocollo del
// MastroDevice (src/welcome/WelcomeMode.h del progetto principale), con ruolo "MastroRemote".
// L'app legge tutta la configurazione (come getSettings: main_settings, joystick, wireless, espDevices),
// la modifica e la rimanda; il telecomando la controlla e la salva come saveSettings, prova le reti WiFi,
// comunica l'esito e si riavvia.
//
// - all'avvio (solo con un host USB collegato): per WELCOME_WINDOW_MS, dopo la lettura della microSD e
//   prima del WiFi, si ascolta la seriale; una riga "@welcome" fa entrare in benvenuto;
// - a telecomando acceso: una riga "@welcome" fa entrare in benvenuto SENZA riavviare (sul C6 un riavvio
//   fa sparire e ricomparire la porta USB, e Android chiederebbe di nuovo il permesso). Si entra dal task
//   seriale, dentro il lock: joystick, schermo, server e comandi restano fermi fino al riavvio finale;
// - lo schermo mostra la procedura in corso;
// - si esce con il salvataggio (riavvio), con "@welcome exit" o dopo WELCOME_IDLE_TIMEOUT_MS senza
//   comandi (riavvio, configurazione invariata).
//
// Protocollo: una riga per messaggio, "@welcome <evento> <json>" (il resto della seriale sono log).
//   app -> @welcome                 dev -> @welcome ok {"role":"MastroRemote","settings":{come getSettings}}
//   app -> @welcome save {config}   dev -> @welcome error {"message":"..."}   (non salvata, si resta qui)
//                                   dev -> @welcome saved {"communicationMode":"..."}
//                                   dev -> @welcome connecting {"ssid":"..."}  (una per rete provata)
//                                   dev -> @welcome result {"communicationMode", "connected", "ssid", "ip", "mac", "ssidAP"}
//                                   dev -> @welcome bye {} e riavvio
//   app -> @welcome exit            dev -> @welcome bye {} e riavvio

static const char *WELCOME_ROLE = "MastroRemote";
static const uint32_t WELCOME_WINDOW_MS = 1000;
static const uint32_t WELCOME_IDLE_TIMEOUT_MS = 5UL * 60UL * 1000UL;
static const size_t WELCOME_MAX_LINE = 12288; // configurazione intera in una riga (APP_MAX_BODY = 10 KB)
static const size_t WELCOME_SERIAL_RX_BUFFER = 4096;

struct WelcomeCallbacks
{
  // JSON della configurazione attuale (come "data" di getSettings): false + error se non si legge
  std::function<bool(String &json, String &error)> currentSettings;
  // Controlla e salva (come saveSettings): false + error se rifiutata; in saved le impostazioni salvate
  std::function<bool(const String &json, String &error, SettingsModel &saved)> save;
  // Messaggio sullo schermo
  std::function<void(const String &title, const String &subtitle)> show;
};

// true se la riga e' "@welcome" o "@welcome <comando> ..."
bool welcomeIsLine(const String &line);

// Ascolta la seriale per windowMs: true se arriva una riga che inizia con "@welcome".
bool welcomeWaitRequest(Stream &serial, uint32_t windowMs = WELCOME_WINDOW_MS);

// Esegue la procedura di benvenuto. Non ritorna: finisce sempre con un riavvio.
void welcomeModeRun(Stream &serial, const WelcomeCallbacks &callbacks);

#endif // WELCOME_MODE_H
