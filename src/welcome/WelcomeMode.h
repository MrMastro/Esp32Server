#ifndef WELCOME_MODE_H
#define WELCOME_MODE_H

#include <Arduino.h>
#include <functional>
#include <models/settingModel/SettingsModel.h>

// Procedura di benvenuto (prima configurazione via cavo USB): l'App Android legge tutta la
// configurazione (settings.json) dalla seriale, la modifica e la rimanda; il dispositivo la controlla,
// la salva, prova le reti WiFi, comunica l'esito e si riavvia.
//
// - si entra solo all'avvio: per WELCOME_WINDOW_MS (al posto del vecchio delay(1000)) si ascolta la
//   seriale e, se arriva una riga che inizia con "@welcome", si entra in benvenuto PRIMA di accendere
//   LED, server, OTA, joystick e wireless. L'app manda "@welcome" di continuo finche' non riceve "ok";
// - a scheda gia' accesa "@welcome" fa rispondere "@welcome restarting {"role":"MastroDevice"}" e
//   riavviare la scheda in benvenuto (flag in NVS, vale per un solo avvio, come la modalita' file);
// - in benvenuto girano solo la seriale e, al salvataggio, il WiFi in STA per provare le reti;
//   strisce e matrice restano spente, il LED di stato sulla scheda lampeggia (500 ms);
// - si esce con il salvataggio (riavvio), con "@welcome exit" o dopo WELCOME_IDLE_TIMEOUT_MS senza
//   comandi (riavvio normale, configurazione invariata).
//
// Protocollo: una riga per messaggio, "@welcome <evento> <json>" (il resto della seriale sono log).
//   app -> @welcome                 dev -> @welcome ok {"role":"MastroDevice","settings":{configurazione, come getSettings}}
//                                   (a scheda accesa: dev -> @welcome restarting {"role":"MastroDevice"}, riavvio, poi "ok")
//   app -> @welcome save {config}   dev -> @welcome error {"message":"..."}   (non salvata, si resta qui)
//                                   dev -> @welcome saved {"communicationMode":"..."}
//                                   dev -> @welcome connecting {"ssid":"..."}  (una per rete provata)
//                                   dev -> @welcome result {"communicationMode", "connected", "ssid", "ip", "mac", "ssidAP"}
//                                   dev -> @welcome bye {} e riavvio
//   app -> @welcome exit            dev -> @welcome bye {} e riavvio
// result: in WIFI_MODE connected dice se una delle reti risponde (ssid/ip della rete trovata);
// se nessuna risponde il dispositivo si avviera' come Access Point ssidAP.

static const uint32_t WELCOME_WINDOW_MS = 1000;
static const uint32_t WELCOME_IDLE_TIMEOUT_MS = 5UL * 60UL * 1000UL;
static const size_t WELCOME_MAX_LINE = 6144; // come il body massimo di saveSettings
static const size_t WELCOME_SERIAL_RX_BUFFER = 4096;

struct WelcomeCallbacks
{
  // JSON della configurazione attuale
  std::function<String()> currentSettings;
  // Controlla e salva la configurazione: "" se salvata (in saved), altrimenti l'errore
  std::function<String(const String &json, SettingsModel &saved)> save;
};

// Ruolo comunicato all'app (come "role" di getInfoHello): decide quale finestra mostrare
static const char *WELCOME_ROLE = "MastroDevice";

// Richiesta fatta a scheda accesa: true se era stata chiesta; la cancella (va chiamata all'avvio).
bool welcomeConsumeRequest();

// A scheda accesa: true se in seriale c'e' una riga "@welcome" (la consuma). Le altre righe che iniziano
// con '@' vengono scartate; il resto resta per la lettura dei comandi.
bool welcomeRuntimeRequest(Stream &serial);

// Risponde "restarting" con il ruolo, salva la richiesta e riavvia: non ritorna.
void welcomeRestartIntoWelcome(Stream &serial);

// Ascolta la seriale per windowMs: true se arriva una riga che inizia con "@welcome".
bool welcomeWaitRequest(Stream &serial, uint32_t windowMs = WELCOME_WINDOW_MS);

// Esegue la procedura di benvenuto. Non ritorna: finisce sempre con un riavvio.
void welcomeModeRun(Stream &serial, const WelcomeCallbacks &callbacks, int statusLedPin);

#endif // WELCOME_MODE_H
