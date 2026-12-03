#ifndef DEVICE_SEARCH_H
#define DEVICE_SEARCH_H

#include <Arduino.h>
#include <vector>

// Ricerca degli ESP32 sulla rete (voce RICERCA ESP32 del menu, comando seriale "search"):
//  1) ARP su tutta la sottorete (al massimo /24): broadcast, poi unicast ai MAC conosciuti non trovati
//     (su alcuni hotspot i broadcast non arrivano ai dispositivi in modem sleep);
//  2) GET /api/v1/getInfoHello a chi ha risposto: conta solo il macAdress della risposta;
//  3) espDevices.json: MAC gia' presente -> si aggiornano ip e deviceName; MAC nuovo -> si aggiunge con devicePassword "".
// La lista in memoria non cambia (altri task la usano senza lock): se il file e' cambiato serve un riavvio.
// Tutte le funzioni vanno chiamate DENTRO takeExclusiveExecution().

enum class SEARCH_PHASE
{
  IDLE,
  WAITING,  // attesa della fine di un accoppiamento in corso
  SCANNING, // ARP
  CHECKING, // getInfoHello
  DONE,
  FAILED, // motivo in error
  CANCELLED
};

struct DeviceSearchStatus
{
  SEARCH_PHASE phase = SEARCH_PHASE::IDLE;
  int progress = 0; // indirizzi provati (SCANNING) o host interrogati (CHECKING)
  int total = 0;
  int found = 0;     // ESP32 che hanno risposto a getInfoHello
  int updated = 0;   // dispositivi del file con ip o nome cambiato
  int added = 0;     // dispositivi nuovi
  int discarded = 0; // nuovi non aggiunti: lista piena (ESP_DEVICES_MAX)
  int missing = 0;   // dispositivi del file non trovati
  bool saved = false;
  String error;
  String report; // dettaglio per la seriale
};

// dryRun = true: cerca e riferisce, senza scrivere il file. false + error se non puo' partire.
// extraMacs: MAC da cercare anche in unicast oltre a quelli della lista (al massimo ESP_DEVICES_MAX), per trovare
// dispositivi nuovi in modem sleep che non ricevono i broadcast: l'app manda quelli che conosce.
bool deviceSearchStart(bool dryRun, bool sdAvailable, String &error, const std::vector<String> &extraMacs = {});
void deviceSearchCancel();
const DeviceSearchStatus &deviceSearchStatus();
// true UNA volta quando la ricerca e' finita (DONE, FAILED, CANCELLED)
bool deviceSearchTakeFinished();

// Una richiesta ARP broadcast a ogni indirizzo della sottorete: chi la riceve impara il nostro MAC (modalita' SD,
// annuncio al PC). Bloccante (circa 2 s): l'unica da chiamare FUORI dal lock. false + error se non c'e' rete.
bool deviceSearchArpAnnounce(String &error);

#endif // DEVICE_SEARCH_H
