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
//                 SW rapido torna al menu, SW tenuto premuto abilita / disabilita (con conferma)
//   ESCI          chiude il menu (come BOOT + SW)
// Mentre il menu e' aperto la direzione del joystick NON va inviata ai dispositivi.

struct MenuInfoRow
{
  String label;
  String value;
  int32_t dotColor = -1; // pallino colorato (RGB565) dopo il valore; -1 = nessuno
  uint16_t color = 0xFFFF; // colore del valore (RGB565)
};

struct MenuInfoPage
{
  String title; // se e' lungo va su due righe (dimensione 2), poi si rimpicciolisce
  std::vector<MenuInfoRow> rows; // al massimo 6 righe per pagina
  String holdAction;             // azione di SW tenuto premuto ("abilita" / "disabilita"); vuota = nessuna
};

// Prova del collegamento con un MastroDevice avviata dall'app (POST /api/v1/testDevice)
struct MenuDeviceTest
{
  bool running = false;
  bool ok = false;
  String deviceName, ip, macAdress;
  String mode;    // "ESP-NOW" / "API-CALL"
  String message; // esito (vuoto durante la prova)
  uint16_t color = 0xFFFF; // pallino (RGB565): colore riportato dal dispositivo, se noto
};

struct RemoteMenuCallbacks
{
  // Prova del collegamento: stato attuale (chiamata DENTRO il lock, come tutto il menu)
  void (*deviceTest)(MenuDeviceTest &test) = nullptr;
  // Pagine della voce INFO (richiamata a ogni ridisegno: i valori, es. RSSI, restano aggiornati)
  std::vector<MenuInfoPage> (*infoPages)() = nullptr;
  // Pagine della voce DISPOSITIVI ESP32 (una per dispositivo, aggiornate come quelle di INFO)
  std::vector<MenuInfoPage> (*devicePages)() = nullptr;
  // RICERCA ESP32: avvia la ricerca. false (con il motivo in error) se non e' possibile.
  bool (*startSearch)(String &error) = nullptr;
  // RICERCA ESP32 finita con il file cambiato: SW riavvia subito
  void (*rebootNow)() = nullptr;
  // DISPOSITIVI ESP32: abilita / disabilita il dispositivo della pagina index (stesso ordine di devicePages).
  // false (con il motivo in error) se non e' possibile.
  bool (*toggleDevice)(int index, String &error) = nullptr;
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

// Ricerca avviata dall'app (POST /api/v1/searchDevices): apre il menu direttamente sulla schermata della ricerca
// (accende lo schermo). Finita senza modifiche, l'esito resta qualche secondo e poi il menu si chiude da solo
// (SW lo chiude subito); con il file cambiato resta "Salvato: riavvio..." fino al riavvio.
void remoteMenuShowSearch();

// Prova del collegamento avviata dall'app (pulsante con l'antenna): schermata PROVA COLLEGAMENTO con il dispositivo
// e, finita, l'esito; dopo qualche secondo il menu si chiude da solo (SW lo chiude subito).
void remoteMenuShowDeviceTest();

// Un giro del menu: direction = joystick.read() (letta con il toggle BUTTON disattivato),
// confirmPressed = pressione di SW senza BOOT. Ridisegna solo se serve. Puo' chiudere il menu da solo
// (voce ESCI): controllare remoteMenuActive() dopo la chiamata.
// heldMs = da quanto SW e' tenuto premuto (0 = rilasciato).
void remoteMenuUpdate(J_DIRECTION direction, bool confirmPressed, uint32_t heldMs = 0);

#endif // REMOTE_MENU_H
