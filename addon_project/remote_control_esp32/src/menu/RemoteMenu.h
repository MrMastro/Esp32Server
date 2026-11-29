#ifndef REMOTE_MENU_H
#define REMOTE_MENU_H

#include <Arduino.h>
#include <vector>
#include "joystick/JoystickDirections.h"

// Menu del telecomando: si apre e si chiude tenendo premuto BOOT e premendo SW (gestito in main.cpp).
// Joystick a sinistra / destra = voce precedente / successiva, SW = conferma.
// Voci:
//   INFO          le informazioni del comando seriale "info" su due pagine (sinistra / destra);
//                 SW torna al menu
//   CONNESSIONE   passa da ESP-NOW a API-CALL o viceversa (commandTransportMode) e riavvia, senza conferma
//   FILE REMOTE   riavvio in modalita' SD (microSD come unita' di rete, WebDAV)
//   RICERCA ESP32 cerca i dispositivi sulla rete e aggiorna espDevices.json (devices/DeviceSearch);
//                 SW annulla / conferma il risultato
//   DISPOSITIVI   i dispositivi di espDevices.json (con lo stato attuale), uno per pagina (sinistra / destra);
//                 SW torna al menu
//   ESCI          chiude il menu (come BOOT + SW)
// Mentre il menu e' aperto la direzione del joystick NON va inviata ai dispositivi.

struct MenuInfoRow
{
  String label;
  String value;
  int32_t dotColor = -1; // pallino colorato (RGB565) dopo il valore; -1 = nessuno
};

struct MenuInfoPage
{
  String title; // se e' lungo va su due righe (dimensione 2), poi si rimpicciolisce
  std::vector<MenuInfoRow> rows; // al massimo 6 righe per pagina
};

struct RemoteMenuCallbacks
{
  // Pagine della voce INFO (richiamata a ogni ridisegno: i valori, es. RSSI, restano aggiornati)
  std::vector<MenuInfoPage> (*infoPages)() = nullptr;
  // Pagine della voce DISPOSITIVI ESP32 (una per dispositivo, aggiornate come quelle di INFO)
  std::vector<MenuInfoPage> (*devicePages)() = nullptr;
  // RICERCA ESP32: avvia la ricerca. false (con il motivo in error) se non e' possibile.
  bool (*startSearch)(String &error) = nullptr;
  // RICERCA ESP32 finita con il file cambiato: SW riavvia subito
  void (*rebootNow)() = nullptr;
  // CONNESSIONE: modalita' attuale (true = ESP-NOW, false = API-CALL)
  bool (*usesEspNow)() = nullptr;
  // CONNESSIONE: salva l'altra modalita' e chiede il riavvio. false (con il motivo in error) se non e' possibile.
  bool (*switchTransport)(String &error) = nullptr;
  // FILE REMOTE: chiede il riavvio in modalita' SD. false (con il motivo in error) se non e' possibile.
  bool (*requestFileRemote)(String &error) = nullptr;
};

void remoteMenuBegin(const RemoteMenuCallbacks &callbacks);

bool remoteMenuActive();

// Apre il menu sulla prima voce (accende lo schermo se era spento)
void remoteMenuOpen();

// Chiude il menu da qualsiasi schermata (il chiamante deve far ridisegnare la schermata normale)
void remoteMenuClose();

// Un giro del menu: direction = joystick.read() (letta con il toggle BUTTON disattivato),
// confirmPressed = pressione di SW senza BOOT. Ridisegna solo se serve. Puo' chiudere il menu da solo
// (voce ESCI): controllare remoteMenuActive() dopo la chiamata.
void remoteMenuUpdate(J_DIRECTION direction, bool confirmPressed);

#endif // REMOTE_MENU_H
