#ifndef ESP_DEVICES_H
#define ESP_DEVICES_H

#include <Arduino.h>
#include <map>
#include <vector>
#include <ArduinoJson.h>

struct netif;
struct eth_addr;

// Dispositivi conosciuti (ESP32 del progetto principale), letti da /config/espDevices.json:
// Al massimo ESP_DEVICES_MAX dispositivi (quelli in più vengono ignorati).
// [
//   { "deviceName": "Esp32Server", "ip": "172.17.252.192", "macAdress": "14:33:5C:02:7B:A0", "deviceColor": "#52A3BA",
//     "devicePassword": "...", "enable": true },
//   ...
// ]
// La lista può essere vuota ([]) o il file assente: in quel caso non ci sono dispositivi.
// deviceColor: colore del pallino a schermo, "#RRGGBB" (se manca o non è valido: bianco; nei file precedenti
//              si chiamava "color", ancora letto). Non si sceglie qui: e' il deviceColor delle impostazioni del
//              dispositivo, copiato a ogni accoppiamento (o getInfoHello in API-CALL e nella ricerca).
// devicePassword: devicePassword del settings.json di quel dispositivo, per l'accoppiamento del
//                 joystick wireless (se manca il dispositivo viene contattato ma non accoppiato)
// enable: false = dispositivo disabilitato (se manca: true)
#define ESP_DEVICES_MAX 10

struct EspDevice
{
  String deviceName;
  String ip;
  String macAdress;
  // deviceColor convertito per il display (RGB565). Cambia dopo l'avvio quando il dispositivo comunica un colore
  // nuovo: si scrive nel lock, chi disegna lo legge anche fuori (come enable)
  volatile uint16_t color565 = 0xFFFF;
  String devicePassword;
  // false = disabilitato: nessun pallino, nessun accoppiamento ne' comando (resta nella lista del menu e nella
  // ricerca). Unico campo che cambia dopo l'avvio: si scrive nel lock, gli altri task lo leggono anche fuori.
  volatile bool enable = true;
};

// Stato di un dispositivo e pallino a schermo
enum class ESP_DEVICE_STATUS
{
  OFFLINE,   // non contattabile        -> pallino vuoto
  ONLINE,    // risponde all'accoppiamento HTTP -> pallino mezzo pieno
  CONNECTED  // collegato (HEARTBEAT_ACK) -> pallino pieno
  // disconnesso con la pressione lunga di SW: OFFLINE (pallino vuoto), motivo in pairError
};

String espDeviceStatusToString(ESP_DEVICE_STATUS status);

// Stato di un dispositivo, aggiornato dalla scansione (accoppiamento) in main.cpp
struct EspDeviceState
{
  String deviceName;
  String ip;
  String macAdress;
  String deviceColor;         // "#RRGGBB"; vuoto in espDevicesSetState = resta quello attuale
  ESP_DEVICE_STATUS status = ESP_DEVICE_STATUS::OFFLINE; // ONLINE se ha risposto all'accoppiamento
  String error = "";          // motivo per cui è offline (vuoto se online)
  uint32_t lastCheckMs = 0;   // millis() dell'ultimo controllo (0 = mai controllato)
  bool paired = false;        // accoppiato per il joystick wireless (chiave di sessione calcolata)
  String pairError = "";      // motivo per cui non è accoppiato (vuoto se accoppiato o mai tentato)
};

// Carica la lista dalla SD e inizializza lo stato (tutti offline, mai controllati).
// Non stampa nulla: l'esito va in info.
bool espDevicesLoad(const char *path, bool sdAvailable, String *info = nullptr);

const std::vector<EspDevice> &espDevicesList();

// Stato dei dispositivi, con chiave il macAdress (maiuscolo)
const std::map<String, EspDeviceState> &espDevicesState();

// Abilita / disabilita un dispositivo: salva "enable" in espDevices.json e poi cambia la lista in memoria.
// false + error (niente cambia) se il file non si puo' aggiornare. DENTRO takeExclusiveExecution(); chi la
// chiama avvisa poi wirelessDeviceEnableChanged() / apiDeviceEnableChanged().
bool espDevicesSetEnabled(int index, bool enable, String &error);

// Scrive espDevices.json in sicurezza (.tmp verificato, il precedente resta in .bak). DENTRO il lock.
bool espDevicesSaveFile(JsonDocument &doc, String &error);

// Aggiorna lo stato condiviso di un dispositivo (chiamare DENTRO takeExclusiveExecution()).
void espDevicesSetState(const EspDeviceState &state);

// deviceColor di un elemento di espDevices.json, normalizzato ("color" nei file precedenti; mancante: bianco)
String espDevicesColorOf(JsonObjectConst item);

// Colore comunicato dal dispositivo (risposta dell'accoppiamento o di getInfoHello): se e' cambiato aggiorna
// pallino, stato ed espDevices.json. Vuoto = firmware senza deviceColor: niente cambia. DENTRO il lock.
void espDevicesUpdateColor(const String &macAdress, const String &deviceColor);

// POST http://<ip><path> con body JSON (bloccante, fino a timeoutMs). false + error se non c'e' risposta HTTP.
bool espDevicesHttpPost(const String &ip, const char *path, const String &jsonBody, uint32_t timeoutMs,
                        int &statusCode, String &responseBody, String &error, uint32_t connectTimeoutMs = 0);
// connectTimeoutMs: attesa massima della sola connessione (0 = timeoutMs)

// GET http://<ip><path> (bloccante, fino a timeoutMs). false + error se non c'e' risposta HTTP.
bool espDevicesHttpGet(const String &ip, const char *path, uint32_t timeoutMs, int &statusCode, String &responseBody, String &error);

// Prepara l'ARP verso un dispositivo prima della connessione HTTP, senza broadcast (su alcune reti, es.
// hotspot del telefono, i broadcast non arrivano ai dispositivi in modem sleep):
//  - voce ARP statica ip -> mac (macAdress di espDevices.json): il telecomando non chiede il MAC del dispositivo;
//  - richiesta ARP in unicast al dispositivo: il dispositivo impara il MAC del telecomando (dopo un suo riavvio
//    non lo conosce, e chiederlo in broadcast fallirebbe) e puo' rispondere subito.
// Va chiamata con il WiFi collegato; ripeterla aggiorna la voce. false + error se qualcosa non riesce.
bool espDevicesPrepareArp(const String &ip, const String &mac, String &error);

// Da chiamare finita la richiesta HTTP: la tabella ARP di lwIP ha solo 10 posti e le voci statiche non scadono
// mai, quindi con molti dispositivi non ne resterebbero per il gateway e il PC. La voce statica viene tolta e una
// richiesta unicast la fa tornare come voce normale (sostituibile), utile per chiudere la connessione.
void espDevicesReleaseArp(const String &ip, const String &mac);

// Richiesta ARP "chi ha ip?" in unicast a mac. Solo dal thread di lwIP (tcpip_api_call). ip = ip4_addr_t*
bool espDevicesSendUnicastArp(struct netif *netif, const void *ip, const struct eth_addr *mac);

// Diagnosi (comando seriale hello): GET http://<ip><path> verso un IP qualsiasi, restituisce l'esito come testo.
// getInfoHello non si usa piu' nel funzionamento: il primo contatto e' l'accoppiamento.
String espDevicesProbe(const String &ip, const char *path = "/api/v1/getInfoHello");

// Contatore che cambia a ogni variazione di stato: chi disegna lo confronta per sapere se ridisegnare
uint32_t espDevicesStateVersion();

// Stato in JSON (per la seriale)
String espDevicesStateToJson();

#endif // ESP_DEVICES_H
