#include <Arduino.h>
#include "system/Log.h"

#include "BoardPins.h"
#include "display/Display.h"
#include "display/StatusBar.h"
#include "storage/SdStorage.h"
#include "settings/SettingsModel.h"
#include "settings/DeviceMode.h"
#include "network/WifiConnection.h"
#include "network/OtaUpload.h"
#include "settings/SettingsValidator.h"
#include "settings/RemoteSettingsStore.h"
#include "system/ExclusiveExecution.h"
#include "devices/EspDevices.h"
#include "storage/FsWebDav.h"
#include "system/BootMode.h"
#include "network/MdnsName.h"
#include <WebServer.h>
#include <WiFi.h>
#include <SD.h>
#include <vector>
#include "hal/usb_serial_jtag_ll.h" // watchdog ricezione USB, vedi readSerialMessage()

#ifndef BOOT_SERIAL_WAIT_MS
#define BOOT_SERIAL_WAIT_MS 3000 // valore reale in platformio.ini (build_flags)
#endif
#include "joystick/Joystick.h"
#include "joystick/JoystickConfig.h"
#include "test/JoystickDisplayTest.h"
#include "wireless/WirelessPairing.h"
#include "wireless/WirelessLink.h"
#include "wireless/WirelessManager.h"
#include "wireless/WirelessConfig.h"
#include "apicall/ApiCommandSender.h"
#include "display/RemoteControlScreen.h"
#include "system/BootButton.h"
#include "menu/RemoteMenu.h"
#include "devices/DeviceSearch.h"
#include "devices/DeviceRole.h"
#include "welcome/WelcomeMode.h"

static SettingsModel settings;
static DEVICE_MODE deviceMode = DEVICE_MODE::REMOTE_CONTROL;
static WifiStatus wifiStatus;

static JoystickConfig joystickConfig;
static Joystick joystick;

static bool sdAvailable = false;
// Modalità SD (comando "microsd"): la microSD è esposta via WebDAV, il resto del programma non gira
static bool sdModeActive = false;

// ---------------------------------------------------------------------------
// API impostazioni: POST /api/settings
// Corpo JSON: deviceName + devicePassword (autenticazione) + UNA chiave di main_settings.json.
//   { "deviceName": "ESP32_Remote", "devicePassword": "...", "ota_upload": true }
//   { "deviceName": "ESP32_Remote", "devicePassword": "...", "communicationMode": "WIFI_MODE" }
// Se valida: salva la chiave sulla SD, risponde 200 e riavvia la scheda dopo 5 secondi.
// ---------------------------------------------------------------------------
static WebServer server(80);

static const uint32_t REBOOT_DELAY_MS = 5000;
static bool rebootPending = false;
static uint32_t rebootAtMs = 0;
static String rebootKey = "";
static int rebootShownSeconds = -1;

static void sendJson(int code, const String &status, const String &message)
{
  JsonDocument res;
  res["status"] = status;
  res["message"] = message;
  String body;
  serializeJson(res, body);
  server.send(code, "application/json", body);
}

static void handleSettingsPost()
{
  if (rebootPending)
  {
    sendJson(409, "error", "riavvio già in corso");
    return;
  }
  if (!server.hasArg("plain"))
  {
    sendJson(400, "error", "corpo della richiesta mancante");
    return;
  }

  JsonDocument request;
  DeserializationError error = deserializeJson(request, server.arg("plain"));
  if (error)
  {
    sendJson(400, "error", String("JSON non valido: ") + error.c_str());
    return;
  }

  SettingsValidation v = validateSettingsRequest(request, settings);
  if (!v.ok)
  {
    logWarning("[API] richiesta rifiutata: " + v.error);
    sendJson(v.httpCode, "error", v.error);
    return;
  }

  if (!sdAvailable)
  {
    sendJson(503, "error", "microSD non disponibile: impossibile salvare");
    return;
  }
  if (!settings.saveKey(SD_MAIN_SETTINGS, v.key, request[v.key]))
  {
    sendJson(500, "error", "scrittura su microSD fallita");
    return;
  }

  logInfo("[API] modificata la chiave '" + v.key + "', riavvio tra 5 secondi");
  sendJson(200, "ok", "chiave '" + v.key + "' salvata, riavvio tra 5 secondi");

  rebootPending = true;
  rebootKey = v.key;
  rebootAtMs = millis() + REBOOT_DELAY_MS;
  rebootShownSeconds = -1;
}

// Schermata "chiave modificata + conto alla rovescia", poi riavvio
static void handlePendingReboot()
{
  int32_t remainingMs = (int32_t)(rebootAtMs - millis());
  if (remainingMs <= 0)
  {
    displayMessage("Riavvio...");
    delay(100);
    ESP.restart();
  }

  int seconds = (remainingMs + 999) / 1000;
  if (seconds == rebootShownSeconds)
    return;
  rebootShownSeconds = seconds;

  displaySetOn(true); // il conto alla rovescia si vede anche se lo schermo era spento
  gfx->fillScreen(RGB565_BLACK);
  displayPrintCentered("MODIFICA", 40, 3, RGB565_CYAN);
  uint8_t keySize = rebootKey.length() * 6 * 2 <= LCD_WIDTH - 10 ? 2 : 1;
  displayPrintCentered(rebootKey, 90, keySize, RGB565_YELLOW);
  displayPrintCentered("Riavvio tra", 140, 2, RGB565_WHITE);
  displayPrintCentered(String(seconds), 170, 4, RGB565_ORANGE);
  displayFlush();
}

// GET /api/v1/getInfoHello: stesso formato del MastroDevice, cosi' l'app trova anche il telecomando
static void handleInfoHello()
{
  JsonDocument res;
  res["deviceName"] = settings.deviceName;
  // letto al momento: il DHCP puo' cambiarlo dopo l'avvio
  res["ip"] = (wifiStatus.activeMode == COMMUNICATION_MODE::WIFI_MODE ? WiFi.localIP() : WiFi.softAPIP()).toString();
  res["macAdress"] = WiFi.macAddress();
  res["role"] = ROLE_MASTRO_REMOTE;
  res["deviceColor"] = deviceColorNormalize(settings.deviceColor);
  String body;
  serializeJson(res, body);
  server.send(200, "application/json", body);
}

// ---------------------------------------------------------------------------
// API dell'app, stessi percorsi e stesse risposte del MastroDevice:
//   POST /api/v1/login         { deviceName, devicePassword } -> { code, message, description }
//   GET  /api/v1/getSettings   Authorization: Basic -> { status, data: { main_settings, joystick, wireless, espDevices } }
//   POST /api/v1/saveSettings  Authorization: Basic, corpo = data -> { status }, poi riavvio
// ---------------------------------------------------------------------------
static const uint32_t APP_REBOOT_DELAY_MS = 3000; // il tempo di consegnare la risposta; l'app cerca il telecomando dopo 5 s
static const size_t APP_MAX_BODY = 10240;

static void fillStatus(JsonObject status, int code, const String &description)
{
  status["code"] = code;
  status["message"] = code == 200   ? "OK"
                      : code == 202 ? "Accepted"
                      : code == 400 ? "Bad Request"
                      : code == 401 ? "Unauthorized"
                      : code == 409 ? "Conflict"
                                    : "Error";
  status["description"] = description;
}

static void sendAppStatus(int code, const String &description)
{
  JsonDocument res;
  fillStatus(res["status"].to<JsonObject>(), code, description);
  String body;
  serializeJson(res, body);
  server.send(code, "application/json", body);
}

static void handleLogin()
{
  JsonDocument request;
  bool parsed = server.hasArg("plain") && !deserializeJson(request, server.arg("plain")) && request.is<JsonObject>();
  String name = request["deviceName"] | "", password = request["devicePassword"] | "";
  bool logged = parsed && !settings.devicePassword.isEmpty() && settings.deviceName == name &&
                settings.devicePassword == password;
  int code = !parsed ? 400 : logged ? 200 : 401;
  JsonDocument res;
  fillStatus(res.to<JsonObject>(), code,
             !parsed ? "Errore Serializzazione" : logged ? "Accesso effettuato" : "Credenziali errate");
  String body;
  serializeJson(res, body);
  server.send(code, "application/json", body);
}

// true se la richiesta puo' proseguire, altrimenti ha gia' risposto
static bool appRequestAllowed()
{
  if (!remoteSettingsAuthorized(settings, server.header("Authorization")))
    sendAppStatus(401, "Accesso non autorizzato");
  else if (rebootPending)
    sendAppStatus(409, "Riavvio già in corso");
  else if (!sdAvailable)
    sendAppStatus(503, "microSD non disponibile");
  else
    return true;
  return false;
}

static void handleGetSettings()
{
  if (!appRequestAllowed())
    return;
  JsonDocument res, data;
  String error;
  if (!remoteSettingsRead(settings, data, error))
  {
    sendAppStatus(500, error);
    return;
  }
  fillStatus(res["status"].to<JsonObject>(), 200, "Impostazioni lette");
  res["data"] = data;
  String body;
  serializeJson(res, body);
  server.send(200, "application/json", body);
}

static void handleSaveSettings()
{
  if (!appRequestAllowed())
    return;
  if (!server.hasArg("plain") || server.arg("plain").length() > APP_MAX_BODY)
  {
    sendAppStatus(400, "Corpo della richiesta mancante o troppo lungo");
    return;
  }
  JsonDocument request;
  if (deserializeJson(request, server.arg("plain")))
  {
    sendAppStatus(400, "Errore Serializzazione");
    return;
  }
  int code;
  String error;
  if (!remoteSettingsSave(settings, request, code, error))
  {
    logWarning("[API] impostazioni rifiutate: " + error);
    sendAppStatus(code, error);
    return;
  }
  logInfo("[API] impostazioni salvate dall'app, riavvio");
  sendAppStatus(200, "Impostazioni salvate con successo, il telecomando verrà riavviato");

  // come dal menu: uscendo da ESP-NOW si avvisano i dispositivi collegati
  String transport = request["main_settings"]["commandTransportMode"] | settings.commandTransportMode;
  if (settings.usesEspNow() &&
      commandTransportModeStringToEnum(transport) == COMMAND_TRANSPORT_MODE::API_CALL)
    wirelessRequestDisconnect();

  rebootPending = true;
  rebootKey = "impostazioni";
  rebootAtMs = millis() + APP_REBOOT_DELAY_MS;
  rebootShownSeconds = -1;
}

// ---------------------------------------------------------------------------
// Ricerca dei MastroDevice dall'app (come RICERCA ESP32 del menu e il comando seriale "search"):
//   POST /api/v1/searchDevices  Authorization: Basic -> 202 avviata | 409 gia' in corso
//   GET  /api/v1/searchDevices  Authorization: Basic -> { status, data: { phase, progress, total, found, updated,
//                                                         added, discarded, missing, saved, error } }
// phase: IDLE, WAITING, SCANNING, CHECKING, DONE, FAILED, CANCELLED. Se espDevices.json e' cambiato (saved) il
// telecomando si riavvia poco dopo la fine (handleSearchFinished), perche' la lista si carica all'avvio.
// ---------------------------------------------------------------------------
static const char *searchPhaseToString(SEARCH_PHASE phase)
{
  switch (phase)
  {
  case SEARCH_PHASE::WAITING:
    return "WAITING";
  case SEARCH_PHASE::SCANNING:
    return "SCANNING";
  case SEARCH_PHASE::CHECKING:
    return "CHECKING";
  case SEARCH_PHASE::DONE:
    return "DONE";
  case SEARCH_PHASE::FAILED:
    return "FAILED";
  case SEARCH_PHASE::CANCELLED:
    return "CANCELLED";
  default:
    return "IDLE";
  }
}

// La ricerca avviata dall'app si vede a schermo: la schermata la apre joystickTask (che gestisce schermo e menu)
static bool showSearchScreen = false;

static void handleSearchDevicesStart()
{
  if (!appRequestAllowed())
    return;
  // { "macAdresses": [...] } facoltativo: MAC che l'app conosce, cercati anche in unicast (dispositivi nuovi in modem
  // sleep non ricevono i broadcast ARP su alcuni hotspot)
  std::vector<String> extraMacs;
  JsonDocument request;
  if (server.hasArg("plain") && server.arg("plain").length() <= 2048 && !deserializeJson(request, server.arg("plain")))
  {
    for (JsonVariantConst mac : request["macAdresses"].as<JsonArrayConst>())
      extraMacs.push_back(mac | "");
  }
  String error;
  if (!deviceSearchStart(false, sdAvailable, error, extraMacs))
  {
    sendAppStatus(409, error);
    return;
  }
  showSearchScreen = true;
  logInfo("[API] ricerca dei dispositivi avviata dall'app");
  sendAppStatus(202, "Ricerca dei dispositivi avviata");
}

static void handleSearchDevicesStatus()
{
  if (!appRequestAllowed())
    return;
  const DeviceSearchStatus &st = deviceSearchStatus();
  JsonDocument res;
  fillStatus(res["status"].to<JsonObject>(), 200, "Stato della ricerca");
  JsonObject data = res["data"].to<JsonObject>();
  data["phase"] = searchPhaseToString(st.phase);
  data["progress"] = st.progress;
  data["total"] = st.total;
  data["found"] = st.found;
  data["updated"] = st.updated;
  data["added"] = st.added;
  data["discarded"] = st.discarded;
  data["missing"] = st.missing;
  data["saved"] = st.saved;
  data["error"] = st.error;
  String body;
  serializeJson(res, body);
  server.send(200, "application/json", body);
}

// ---------------------------------------------------------------------------
// Prova del collegamento telecomando -> MastroDevice dall'app (pulsante con l'antenna nella lista dei dispositivi),
// con i dati scritti nella finestra anche se non ancora salvati:
//   POST /api/v1/testDevice  Authorization: Basic, { deviceName, ip, macAdress, devicePassword }
//                            -> 202 avviata | 400 dati non validi | 409 prova o ricerca gia' in corso
//   GET  /api/v1/testDevice  Authorization: Basic -> { status, data: { phase, ok, mode, macAdress, message, deviceColor } }
// phase: IDLE, RUNNING, DONE. mode = commandTransportMode del telecomando:
//  - ESP_NOW: accoppiamento vero (POST /api/v1/remote/pair) con quella password. Se il telecomando ha gia' una
//    sessione con quel dispositivo, la sostituisce con la nuova (il dispositivo tiene solo l'ultima);
//  - API_CALL: GET getInfoHello all'ip, deve rispondere proprio quel macAdress.
// Gira in un task a parte (la rete e' bloccante e va fatta fuori dal lock).
// ---------------------------------------------------------------------------
static const uint32_t TEST_CONNECT_TIMEOUT_MS = 4000;
static const uint32_t TEST_TIMEOUT_MS = 8000;

struct DeviceTestStatus
{
  volatile bool running = false;
  bool done = false;
  bool ok = false;
  String mode, macAdress, message, deviceColor;
};
static DeviceTestStatus deviceTest; // campi String scritti e letti DENTRO il lock
static EspDevice deviceTestTarget;  // scritto prima di creare il task, poi solo letto dal task
static bool showDeviceTestScreen = false; // la prova si vede a schermo (schermata PROVA COLLEGAMENTO del menu)

// Stato per la schermata del menu (DENTRO il lock)
static void menuDeviceTest(MenuDeviceTest &test)
{
  test.running = deviceTest.running;
  test.ok = deviceTest.ok;
  test.deviceName = deviceTestTarget.deviceName;
  test.ip = deviceTestTarget.ip;
  test.macAdress = deviceTestTarget.macAdress;
  test.mode = deviceTest.mode == "ESP_NOW" ? "ESP-NOW" : "API-CALL";
  test.message = deviceTest.message;
  // colore: quello riportato dalla prova, altrimenti quello noto del dispositivo, altrimenti bianco
  String color = deviceTest.deviceColor;
  auto it = espDevicesState().find(deviceTestTarget.macAdress);
  if (color.isEmpty() && it != espDevicesState().end())
    color = it->second.deviceColor;
  color = deviceColorNormalize(color);
  long rgb = strtol(color.c_str() + 1, nullptr, 16);
  test.color = ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
}

static void deviceTestFinish(bool ok, const String &message, const String &deviceColor)
{
  takeExclusiveExecution();
  deviceTest.ok = ok;
  deviceTest.message = message;
  deviceTest.deviceColor = deviceColor;
  deviceTest.done = true;
  deviceTest.running = false;
  freeExclusiveExecution();
  logInfo("[API] prova collegamento " + deviceTestTarget.deviceName + ": " + (ok ? "OK" : "fallita") + " - " + message);
}

static void deviceTestTask(void *)
{
  const EspDevice &device = deviceTestTarget;
  if (settings.usesEspNow())
  {
    WirelessSession session;
    String error;
    PAIR_RESULT result = wirelessPair(device, TEST_CONNECT_TIMEOUT_MS, TEST_TIMEOUT_MS, session, error);
    if (result == PAIR_RESULT::PAIRED)
    {
      takeExclusiveExecution();
      // il dispositivo ora conosce solo questa chiave: la sessione gia' attiva del telecomando non varrebbe piu'
      if (wirelessSessions().count(device.macAdress) > 0)
        wirelessSessionSet(session);
      espDevicesUpdateColor(device.macAdress, session.deviceColor);
      freeExclusiveExecution();
      deviceTestFinish(true, "Accoppiamento ESP-NOW riuscito", deviceColorNormalize(session.deviceColor));
    }
    else
      // con un MAC sbagliato i pacchetti vanno a quel MAC (voce ARP statica): anche cosi' non risponde nessuno
      deviceTestFinish(false, result == PAIR_RESULT::UNREACHABLE ? error + " - controlla IP e MAC" : error, "");
  }
  else
  {
    String arpError, body, error;
    int statusCode = 0;
    if (!espDevicesPrepareArp(device.ip, device.macAdress, arpError))
      logWarning("[API] prova collegamento: ARP: " + arpError);
    bool answered = espDevicesHttpGet(device.ip, "/api/v1/getInfoHello", TEST_TIMEOUT_MS, statusCode, body, error);
    espDevicesReleaseArp(device.ip, device.macAdress);
    JsonDocument hello;
    if (!answered)
      deviceTestFinish(false, "nessuna risposta: " + error + " - controlla IP e MAC", "");
    else if (statusCode != 200 || deserializeJson(hello, body))
      deviceTestFinish(false, "getInfoHello: HTTP " + String(statusCode), "");
    else if (!String(hello["macAdress"] | "").equalsIgnoreCase(device.macAdress))
      deviceTestFinish(false, "all'ip risponde un altro dispositivo (" + String(hello["macAdress"] | "?") + ")", "");
    else
    {
      String color = hello["deviceColor"] | "";
      takeExclusiveExecution();
      espDevicesUpdateColor(device.macAdress, color);
      freeExclusiveExecution();
      deviceTestFinish(true, "Il dispositivo risponde (API-CALL; la password non si usa)", deviceColorNormalize(color));
    }
  }
  vTaskDelete(NULL);
}

static void handleDeviceTestStart()
{
  if (!appRequestAllowed())
    return;
  JsonDocument request;
  if (!server.hasArg("plain") || server.arg("plain").length() > 1024 || deserializeJson(request, server.arg("plain")))
  {
    sendAppStatus(400, "Corpo della richiesta non valido");
    return;
  }
  String name = request["deviceName"] | "", ip = request["ip"] | "", mac = request["macAdress"] | "",
         password = request["devicePassword"] | "";
  name.trim();
  ip.trim();
  mac.trim();
  mac.toUpperCase();
  IPAddress parsedIp;
  uint8_t parsedMac[WIRELESS_MAC_LEN];
  if (name.isEmpty() || !parsedIp.fromString(ip) || !wirelessParseMac(mac, parsedMac))
  {
    sendAppStatus(400, "Servono nome, IP e MAC validi");
    return;
  }
  if (settings.usesEspNow() && password.isEmpty())
  {
    sendAppStatus(400, "Inserire la password del dispositivo");
    return;
  }
  if (WiFi.status() != WL_CONNECTED)
  {
    sendAppStatus(409, "Telecomando non collegato al WiFi");
    return;
  }
  SEARCH_PHASE phase = deviceSearchStatus().phase;
  if (phase == SEARCH_PHASE::WAITING || phase == SEARCH_PHASE::SCANNING || phase == SEARCH_PHASE::CHECKING)
  {
    sendAppStatus(409, "Ricerca dei dispositivi in corso");
    return;
  }
  if (deviceTest.running)
  {
    sendAppStatus(409, "Prova del collegamento già in corso");
    return;
  }

  deviceTestTarget.deviceName = name;
  deviceTestTarget.ip = ip;
  deviceTestTarget.macAdress = mac;
  deviceTestTarget.devicePassword = password;
  deviceTest.running = true;
  deviceTest.done = false;
  deviceTest.ok = false;
  deviceTest.mode = settings.usesEspNow() ? "ESP_NOW" : "API_CALL";
  deviceTest.macAdress = mac;
  deviceTest.message = "";
  deviceTest.deviceColor = "";
  if (xTaskCreate(deviceTestTask, "DeviceTestTask", 6144, NULL, 1, NULL) != pdPASS)
  {
    deviceTest.running = false;
    sendAppStatus(500, "Impossibile avviare la prova");
    return;
  }
  showDeviceTestScreen = true; // la apre joystickTask, come quella della ricerca
  logInfo("[API] prova collegamento con " + name + " (" + ip + ", " + mac + ") in " + deviceTest.mode);
  sendAppStatus(202, "Prova del collegamento avviata");
}

static void handleDeviceTestStatus()
{
  if (!appRequestAllowed())
    return;
  JsonDocument res;
  fillStatus(res["status"].to<JsonObject>(), 200, "Stato della prova");
  JsonObject data = res["data"].to<JsonObject>();
  data["phase"] = deviceTest.running ? "RUNNING" : deviceTest.done ? "DONE"
                                                                   : "IDLE";
  data["ok"] = deviceTest.ok;
  data["mode"] = deviceTest.mode;
  data["macAdress"] = deviceTest.macAdress;
  data["message"] = deviceTest.message;
  data["deviceColor"] = deviceTest.deviceColor;
  String body;
  serializeJson(res, body);
  server.send(200, "application/json", body);
}

static void serverBegin()
{
  const char *headers[] = {"Authorization"};
  server.collectHeaders(headers, 1);
  server.on("/api/v1/login", HTTP_POST, handleLogin);
  server.on("/api/v1/getSettings", HTTP_GET, handleGetSettings);
  server.on("/api/v1/saveSettings", HTTP_POST, handleSaveSettings);
  server.on("/api/v1/searchDevices", HTTP_POST, handleSearchDevicesStart);
  server.on("/api/v1/searchDevices", HTTP_GET, handleSearchDevicesStatus);
  server.on("/api/v1/testDevice", HTTP_POST, handleDeviceTestStart);
  server.on("/api/v1/testDevice", HTTP_GET, handleDeviceTestStatus);
  server.on("/api/v1/getInfoHello", HTTP_GET, handleInfoHello);
  server.on("/api/settings", HTTP_POST, handleSettingsPost);
  server.onNotFound([]()
                    { sendJson(404, "error", "endpoint non trovato"); });
  server.begin();
  logInfo("[API] server attivo: POST http://" + wifiStatus.ip + "/api/settings");
}

static void setupRemoteControl(bool sdAvailable)
{
  if (sdAvailable)
  {
    joystickConfig.loadFromFile(SD_JOYSTICK_CONFIG);
  }

  if (joystickConfig.enableJoystick)
  {
    joystick.begin(joystickConfig);
    if (joystickConfig.autoCalibrate)
    {
      displayMessage("Calibrazione", "non toccare");
      joystick.calibrate();
    }
  }
}

// Stampa la configurazione in uso (password in chiaro, per il debug)
static void printSettings()
{
  Serial.println("\nLoad settings:");
  Serial.println(settings.toJsonString(false));
}

// ---------------------------------------------------------------------------
// Comandi seriali: stessi nomi e formato del progetto principale (CommandService / Commands.cpp),
// "comando,param1,param2" con i parametri separati da virgola (qui va bene anche lo spazio).
// ---------------------------------------------------------------------------

// Riavvio ritardato (come insertDelayedCommand(CMD::REBOOT, ...) del progetto principale)
static bool delayedRebootPending = false;
static uint32_t delayedRebootAtMs = 0;

static bool isUnsignedLong(const String &str)
{
  if (str.length() == 0)
    return false;
  for (size_t i = 0; i < str.length(); i++)
  {
    if (!isDigit(str[i]))
      return false;
  }
  return true;
}

static void insertDelayedReboot(unsigned long millsDelayed)
{
  delayedRebootPending = true;
  delayedRebootAtMs = millis() + millsDelayed;
}

static void checkDelayedRebootAndExecute()
{
  if (delayedRebootPending && (int32_t)(millis() - delayedRebootAtMs) >= 0)
  {
    Serial.println("Comando delayed eseguito: reboot");
    delay(50);
    ESP.restart();
  }
}

// Esito dei comandi, con gli stessi messaggi del progetto principale (constants.h)
static void printCommandSuccess(const String &command, const String &description = "")
{
  Serial.println("Comando eseguito: " + command + " - " + description);
}

static void printCommandError(const String &command, const String &description)
{
  Serial.println("ERRORE: " + command + " - " + description);
}

// reboot[,ms]: senza parametro (o 0) riavvia subito, altrimenti dopo ms millisecondi
static void reboot(const String &command, const String &param)
{
  if (param.length() > 0 && !isUnsignedLong(param))
  {
    printCommandError(command, "first param must be a number");
    return;
  }

  unsigned long millsDelayed = param.length() > 0 ? strtoul(param.c_str(), nullptr, 10) : 0;
  if (millsDelayed == 0)
  {
    printCommandSuccess(command, "restarting...");
    delay(50);
    ESP.restart();
    return;
  }
  insertDelayedReboot(millsDelayed);
  printCommandSuccess(command, "reboot tra " + String(millsDelayed) + " ms");
}

// change_communication_mode,<AP_MODE|WIFI_MODE>: salva su main_settings.json e riavvia dopo 1s
static void changeCommunicationMode(const String &command, const String &param)
{
  if (param.length() == 0)
  {
    printCommandError(command, "insert mode like first param");
    return;
  }
  COMMUNICATION_MODE cm = communicationModeStringToEnum(param);
  if (cm == COMMUNICATION_MODE::UNKNOWN_MODE)
  {
    printCommandError(command, "Communication mode is not valid");
    return;
  }
  if (!sdAvailable)
  {
    printCommandError(command, "microSD non disponibile: impossibile salvare");
    return;
  }

  JsonDocument value;
  value.set(communicationModeEnumToString(cm));
  if (!settings.saveKey(SD_MAIN_SETTINGS, "communicationMode", value.as<JsonVariantConst>()))
  {
    printCommandError(command, "Error while set new communication");
    return;
  }
  printCommandSuccess(command, "communication mode is setted, restarting....");
  insertDelayedReboot(1000);
}

static String communicationModeLabel()
{
  return wifiStatus.fallbackToAp ? String("AP_MODE (fallback)") : communicationModeEnumToString(wifiStatus.activeMode);
}

static void printInfo(const String &command)
{
  String info = "mode=" + settings.mode +
                ", deviceName=" + settings.deviceName +
                ", communicationMode=" + communicationModeLabel() +
                ", ssid=" + wifiStatus.ssid +
                ", ip=" + wifiStatus.ip +
                (WiFi.status() == WL_CONNECTED
                     ? ", mask=" + WiFi.subnetMask().toString() + ", gateway=" + WiFi.gatewayIP().toString() +
                           ", mac=" + WiFi.macAddress() + ", rssi=" + String(WiFi.RSSI())
                     : String("")) +
                ", ota=" + (otaIsEnabled() ? "ON" : "OFF") +
                ", sd=" + (sdAvailable ? "OK" : "NO") +
                // RAM libera adesso, minimo dall'avvio e blocco contiguo piu' grande (limite per nuovi task)
                ", heap=" + String(ESP.getFreeHeap()) + ", heapMin=" + String(ESP.getMinFreeHeap()) +
                ", heapBlock=" + String(ESP.getMaxAllocHeap());
  printCommandSuccess(command, info);
}

// Funzione di prova lanciata dal comando seriale "t": metti qui il codice da testare
static void test()
{
  Serial.println("[Test] test() eseguita");
}

// prod / debug: salva "debug" in main_settings.json e riavvia dopo 1s (come change_communication_mode).
// Con debug = false escono solo warning, errori, le risposte ai comandi e la configurazione all'avvio.
static void setDebugAndReboot(const String &command, bool debug)
{
  if (!sdAvailable)
  {
    printCommandError(command, "microSD non disponibile: impossibile salvare");
    return;
  }
  JsonDocument value;
  value.set(debug);
  if (!settings.saveKey(SD_MAIN_SETTINGS, "debug", value.as<JsonVariantConst>()))
  {
    printCommandError(command, "Error while saving debug");
    return;
  }
  printCommandSuccess(command, String("debug = ") + (debug ? "true" : "false") + " saved, restarting....");
  insertDelayedReboot(1000);
}

// microsd: riavvia in modalità SD (microSD esposta via WebDAV per Esplora risorse).
// Senza microSD il comando viene ignorato. Per uscire: riavvio o corrente staccata.
static void requestSdMode(const String &command)
{
  if (sdModeActive)
  {
    printCommandError(command, "modalita' SD gia' attiva: riavvia (reboot) per uscire");
    return;
  }
  if (!sdAvailable)
  {
    printCommandError(command, "microSD non disponibile: comando ignorato");
    return;
  }
  bootModeRequestSdMode();
  printCommandSuccess(command, "riavvio in modalita' SD (WebDAV); per uscire: reboot o stacca la corrente");
  insertDelayedReboot(1000);
}

// Voce INFO del menu (BOOT + SW): gli stessi dati del comando "info", su due pagine
static std::vector<MenuInfoPage> menuInfoPages()
{
  bool connected = WiFi.status() == WL_CONNECTED;
  MenuInfoPage device{"DISPOSITIVO", {
                                         {"NOME", settings.deviceName},
                                         {"MODE", settings.mode},
                                         {"COMANDI", settings.usesEspNow() ? "ESP-NOW" : "API-CALL"},
                                         {"COMUNICAZIONE", communicationModeLabel()},
                                         {"OTA", otaIsEnabled() ? "ON" : "OFF"},
                                         {"MICRO SD", sdAvailable ? "OK" : "NO"},
                                     }};
  MenuInfoPage network{"RETE", {
                                   {"SSID", wifiStatus.ssid},
                                   {"IP", wifiStatus.ip},
                                   {"MASK", connected ? WiFi.subnetMask().toString() : String("")},
                                   {"GATEWAY", connected ? WiFi.gatewayIP().toString() : String("")},
                                   {"MAC", connected ? WiFi.macAddress() : String("")},
                                   {"RSSI", connected ? String(WiFi.RSSI()) + " dBm" : String("")},
                               }};
  return {device, network};
}

// Voce DISPOSITIVI ESP32 del menu: una pagina per dispositivo di espDevices.json, con lo stato attuale
// (la password non si mostra: solo se c'e')
static std::vector<MenuInfoPage> menuDevicePages()
{
  std::vector<MenuInfoPage> pages;
  const std::vector<EspDevice> &list = espDevicesList();
  const std::map<String, EspDeviceState> &states = espDevicesState();
  for (size_t i = 0; i < list.size(); i++)
  {
    const EspDevice &device = list[i];
    String mac = device.macAdress;
    mac.toUpperCase();
    auto it = states.find(mac);
    String status = "-", paired = "-", note = "";
    bool enabled = device.enable;
    if (!enabled)
      status = "DISATTIVATO";
    else if (it != states.end())
    {
      const EspDeviceState &state = it->second;
      status = espDeviceStatusToString(state.status);
      if (state.lastCheckMs == 0 && state.status == ESP_DEVICE_STATUS::OFFLINE)
        status += " (mai controllato)";
      paired = state.paired ? "SI" : "NO";
      note = state.error.length() > 0 ? state.error : state.pairError;
    }
    MenuInfoPage page;
    page.title = device.deviceName.length() > 0 ? device.deviceName : "ESP32 " + String(i + 1);
    page.rows = {
        {"IP", device.ip},
        {"MAC", device.macAdress},
        {"STATO", status, -1, (uint16_t)(enabled ? RGB565_WHITE : RGB565_ORANGE)},
        {"ACCOPPIATO", paired},
        {"NOTE", note},
        {"COLORE", "", device.color565},
    };
    page.holdAction = enabled ? "disabilita" : "abilita";
    pages.push_back(page);
  }
  return pages;
}

// SW tenuto premuto nella lista dei dispositivi (dopo la conferma): abilita / disabilita, con effetto subito
static bool menuToggleDevice(int index, String &error)
{
  if (!sdAvailable)
  {
    error = "microSD assente";
    return false;
  }
  if (index < 0 || index >= (int)espDevicesList().size())
  {
    error = "dispositivo non valido";
    return false;
  }
  const EspDevice &device = espDevicesList()[index];
  if (!espDevicesSetEnabled(index, !device.enable, error))
    return false;
  if (settings.usesEspNow())
    wirelessDeviceEnableChanged(index);
  else
    apiDeviceEnableChanged(index);
  logInfo("[Devices] " + device.deviceName + (device.enable ? " abilitato" : " disabilitato"));
  return true;
}

// Ricerca dei dispositivi (menu e comando "search")
static bool menuStartSearch(String &error)
{
  return deviceSearchStart(false, sdAvailable, error);
}

static void menuRebootNow()
{
  insertDelayedReboot(0);
}

// Fine della ricerca: esito sulla seriale e, se espDevices.json e' cambiato, riavvio (la lista si carica all'avvio)
static const uint32_t SEARCH_REBOOT_MS = 8000;

static void handleSearchFinished()
{
  if (!deviceSearchTakeFinished())
    return;
  const DeviceSearchStatus &st = deviceSearchStatus();
  if (st.phase == SEARCH_PHASE::FAILED)
    printCommandError("search", st.error);
  else if (st.phase == SEARCH_PHASE::CANCELLED)
    printCommandError("search", "annullata, nessuna modifica");
  else
    printCommandSuccess("search", "trovati " + String(st.found) + ", aggiornati " + String(st.updated) +
                                      ", nuovi " + String(st.added) + ", non trovati " + String(st.missing) +
                                      (st.saved ? ", file salvato: riavvio" : ", file non modificato"));
  Serial.print(st.report);
  if (st.saved)
    insertDelayedReboot(SEARCH_REBOOT_MS);
}

// Voce CONNESSIONE del menu: salva l'altra commandTransportMode e riavvia. "settings" in memoria non cambia:
// fino al riavvio il resto del programma continua nella modalita' attuale.
static const uint32_t TRANSPORT_REBOOT_MS = 1500; // lascia il tempo al DISCONNECT (max ~0,5 s)

static bool menuUsesEspNow()
{
  return settings.usesEspNow();
}

static bool menuSwitchTransport(String &error)
{
  if (!sdAvailable)
  {
    error = "microSD assente";
    return false;
  }
  JsonDocument value;
  value.set(commandTransportModeEnumToString(settings.usesEspNow() ? COMMAND_TRANSPORT_MODE::API_CALL
                                                                   : COMMAND_TRANSPORT_MODE::ESP_NOW));
  if (!settings.saveKey(SD_MAIN_SETTINGS, "commandTransportMode", value.as<JsonVariantConst>()))
  {
    error = "scrittura SD fallita";
    return false;
  }
  if (settings.usesEspNow())
    wirelessRequestDisconnect();
  logInfo("[Menu] commandTransportMode = " + value.as<String>() + ", riavvio");
  insertDelayedReboot(TRANSPORT_REBOOT_MS);
  return true;
}

// Voce FILE REMOTE del menu: come il comando "microsd" (riavvio in modalita' SD)
static bool menuRequestFileRemote(String &error)
{
  if (!sdAvailable)
  {
    error = "microSD assente";
    return false;
  }
  bootModeRequestSdMode();
  logInfo("[Menu] riavvio in modalita' SD (WebDAV); per uscire: reboot o stacca la corrente");
  insertDelayedReboot(1500);
  return true;
}

// help: lista dei comandi (esce sempre, anche con debug = false)
static void printHelp(const String &command)
{
  printCommandSuccess(command, "lista dei comandi (parametri separati da virgola o spazio):");
  Serial.println("  reboot[,ms]                       riavvia (subito o dopo ms millisecondi); alias: reset");
  Serial.println("  change_communication_mode,<modo>  AP_MODE | WIFI_MODE, salva sulla SD e riavvia");
  Serial.println("  info | info_ip                    stato del dispositivo / indirizzo IP");
  Serial.println("  settings                          ristampa la configurazione caricata");
  Serial.println("  hello,<ip>                        diagnosi: GET http://<ip>/api/v1/getInfoHello");
  Serial.println("  devices                           stato dei dispositivi e delle sessioni wireless");
  Serial.println("  pair                              riaccoppia tutti i dispositivi (in background)");
  Serial.println("  search[,dry]                      cerca gli ESP32 e aggiorna espDevices.json (dry: senza salvare)");
  Serial.println("  prod                              debug = false (solo warning, errori e risposte), salva e riavvia");
  Serial.println("  debug                             debug = true (tutti i log), salva e riavvia");
  Serial.println("  microsd | fileremote              riavvia in modalita' SD: microSD come unita' di rete (WebDAV)");
  Serial.println("  help                              questa lista");
  Serial.println("  t                                 funzione di prova test()");
}

// devices: stato dei dispositivi conosciuti (online, accoppiati) e sessioni wireless
static void printDevices(const String &command)
{
  printCommandSuccess(command, "dispositivi:");
  Serial.println(espDevicesStateToJson());
  if (!settings.usesEspNow())
  {
    Serial.print(apiCommandSenderStatus());
    return;
  }
  Serial.println("[Wireless] " + wirelessLinkStats());
  Serial.print(wirelessManagerStatus());
}

// Direzione del joystick ai dispositivi: ESP-NOW (collegamento continuo) oppure POST /api/v1/sendCommand
static void sendDirectionToDevices(J_DIRECTION direction)
{
  if (settings.usesEspNow())
    wirelessSendDirection(direction);
  else
    apiCommandSend(direction); // CENTER / CENTER_BUTTON: nessuna chiamata
}

// Comandi riconosciuti (in C++ lo switch non accetta String: si mappa su un enum).
// I primi sono gli stessi di CMD nel progetto principale; gli ultimi sono solo di questo progetto.
enum class SERIAL_COMMAND
{
  REBOOT,                    // "reboot" (alias "reset")
  CHANGE_COMMUNICATION_MODE, // "change_communication_mode"
  INFO,                      // "info"
  INFO_IP,                   // "info_ip"
  SETTINGS,                  // "settings"
  HELLO,                     // "hello"
  DEVICES,                   // "devices"
  PAIR,                      // "pair"
  SEARCH,                    // "search"
  PROD,                      // "prod"
  DEBUG,                     // "debug"
  HELP,                      // "help"
  MICROSD,                   // "microsd" (alias "fileremote", come nel progetto generale)
  TEST,                      // "t"
  NONE,
  UNKNOWN
};

static SERIAL_COMMAND parseSerialCommand(String command)
{
  command.toLowerCase();
  if (command.length() == 0)
    return SERIAL_COMMAND::NONE;
  if (command == "reboot" || command == "reset")
    return SERIAL_COMMAND::REBOOT;
  if (command == "change_communication_mode")
    return SERIAL_COMMAND::CHANGE_COMMUNICATION_MODE;
  if (command == "info")
    return SERIAL_COMMAND::INFO;
  if (command == "info_ip")
    return SERIAL_COMMAND::INFO_IP;
  if (command == "settings")
    return SERIAL_COMMAND::SETTINGS;
  if (command == "hello")
    return SERIAL_COMMAND::HELLO;
  if (command == "devices")
    return SERIAL_COMMAND::DEVICES;
  if (command == "pair")
    return SERIAL_COMMAND::PAIR;
  if (command == "search")
    return SERIAL_COMMAND::SEARCH;
  if (command == "prod")
    return SERIAL_COMMAND::PROD;
  if (command == "debug")
    return SERIAL_COMMAND::DEBUG;
  if (command == "help")
    return SERIAL_COMMAND::HELP;
  if (command == "microsd" || command == "fileremote")
    return SERIAL_COMMAND::MICROSD;
  if (command == "t")
    return SERIAL_COMMAND::TEST;
  return SERIAL_COMMAND::UNKNOWN;
}

// Comandi dal monitor seriale (caratteri in sequenza, il messaggio si chiude dopo 1s di pausa):
//   reboot[,ms]                      -> riavvia l'ESP32 (subito, o dopo ms millisecondi); alias: reset
//   change_communication_mode,<mode> -> AP_MODE / WIFI_MODE, salva sulla SD e riavvia
//   info                             -> stato del dispositivo
//   info_ip                          -> indirizzo IP
//   settings                         -> ristampa la configurazione caricata
//   hello,<ip>                       -> diagnosi: GET http://<ip>/api/v1/getInfoHello
//   devices                          -> stato dei dispositivi (online, accoppiati) e sessioni wireless
//   pair                             -> ricontatta e riaccoppia tutti i dispositivi (in background)
//   search[,dry]                     -> cerca gli ESP32 e aggiorna espDevices.json (dry: non salva)
//   prod / debug                     -> debug = false / true in main_settings.json, poi riavvio
//   microsd | fileremote             -> riavvia in modalita' SD (WebDAV); ignorato senza microSD
//   help                             -> lista dei comandi
//   t                                -> esegue test() (funzione di prova libera)
// Raccolta del messaggio seriale come SerialService::getMsgbySerial() del progetto principale
// (Serial.readString): i caratteri si scrivono in sequenza e il messaggio è completo quando
// non ne arrivano altri per SERIAL_MSG_TIMEOUT_MS. Non serve premere Invio.
// A differenza di readString non blocca il task mentre aspetta.
static const uint32_t SERIAL_MSG_TIMEOUT_MS = 1000; // come il timeout di default di Serial
static const size_t SERIAL_MSG_MAX_LENGTH = 64;

// Watchdog della ricezione USB (HWCDC, USB Serial/JTAG del C6).
// Il driver Arduino legge la FIFO hardware solo nell'interrupt "pacchetto ricevuto"; se un
// pacchetto arriva prima/durante Serial.begin() (che azzera i flag di interrupt) o se un
// interrupt va perso, i dati restano nella FIFO (64 byte), nessuno la svuota e l'host non può
// più inviare nulla: la COM risulta "occupata" (Write timeout) finché non si stacca il cavo.
// Qui, se la FIFO contiene dati non letti dal driver, li si legge direttamente.
static portMUX_TYPE usbRxMux = portMUX_INITIALIZER_UNLOCKED;

static size_t drainStuckUsbRxFifo(uint8_t *out, size_t maxLen)
{
  if (Serial.available() || !usb_serial_jtag_ll_rxfifo_data_available())
    return 0;
  portENTER_CRITICAL(&usbRxMux); // niente interrupt nel frattempo: l'ISR non legge in parallelo
  size_t n = usb_serial_jtag_ll_read_rxfifo(out, maxLen);
  portEXIT_CRITICAL(&usbRxMux);
  return n;
}

static bool readSerialMessage(String &msg)
{
  static String buffer = "";
  static uint32_t lastCharMs = 0;

  // le righe che iniziano con '@' (procedura di benvenuto) possono essere lunghe quanto la configurazione
  auto maxLength = [&]() { return buffer.startsWith("@") ? WELCOME_MAX_LINE : SERIAL_MSG_MAX_LENGTH; };
  while (Serial.available())
  {
    char c = Serial.read();
    if (buffer.length() < maxLength())
      buffer += c;
    lastCharMs = millis();
  }

  uint8_t stuck[64];
  size_t stuckLen = drainStuckUsbRxFifo(stuck, sizeof(stuck));
  for (size_t i = 0; i < stuckLen; i++)
  {
    if (buffer.length() < maxLength())
      buffer += (char)stuck[i];
    lastCharMs = millis();
  }

  // a capo rimasti da una riga precedente
  while (buffer.startsWith("\n") || buffer.startsWith("\r"))
    buffer.remove(0, 1);
  // "@...": si legge a righe, senza aspettare il silenzio (l'app ripete "@welcome" ogni 150 ms)
  int newline = buffer.startsWith("@") ? buffer.indexOf('\n') : -1;
  if (newline >= 0)
  {
    msg = buffer.substring(0, newline);
    buffer.remove(0, newline + 1);
    msg.trim();
    return msg.length() > 0;
  }

  if (buffer.length() == 0 || millis() - lastCharMs < SERIAL_MSG_TIMEOUT_MS)
    return false;

  msg = buffer;
  buffer = "";
  msg.trim(); // toglie eventuali CR/LF se il monitor li invia
  return msg.length() > 0;
}

static void runWelcome();

static void executeSerialMessage(const String &msg)
{
  // procedura di benvenuto dall'App Android: senza eco (la configurazione contiene le password)
  if (welcomeIsLine(msg))
  {
    runWelcome();
    return;
  }
  if (msg.startsWith("@"))
    return; // altre righe del protocollo (es. un "save" arrivato fuori procedura): ignorate
  Serial.println("Serial has msg: " + msg);

  String command = msg;
  String param = "";
  int sep = msg.indexOf(',');
  if (sep < 0)
    sep = msg.indexOf(' ');
  if (sep > 0)
  {
    command = msg.substring(0, sep);
    param = msg.substring(sep + 1);
    command.trim();
    param.trim();
  }

  SERIAL_COMMAND parsed = parseSerialCommand(command);

  // in modalità SD girano solo rete, WebDAV e seriale: gli altri comandi non hanno senso
  if (sdModeActive && parsed != SERIAL_COMMAND::REBOOT && parsed != SERIAL_COMMAND::INFO &&
      parsed != SERIAL_COMMAND::INFO_IP && parsed != SERIAL_COMMAND::HELP && parsed != SERIAL_COMMAND::MICROSD &&
      parsed != SERIAL_COMMAND::NONE)
  {
    printCommandError(command, "non disponibile in modalita' SD: riavvia (reboot) per uscire");
    return;
  }

  switch (parsed)
  {
  case SERIAL_COMMAND::REBOOT:
    reboot(command, param);
    break;
  case SERIAL_COMMAND::CHANGE_COMMUNICATION_MODE:
    changeCommunicationMode(command, param);
    break;
  case SERIAL_COMMAND::INFO:
    printInfo(command);
    break;
  case SERIAL_COMMAND::INFO_IP:
    printCommandSuccess(command, wifiStatus.ip);
    break;
  case SERIAL_COMMAND::SETTINGS:
    printSettings();
    break;
  case SERIAL_COMMAND::HELLO:
    if (param.length() == 0)
      printCommandError(command, "insert ip like first param");
    else
      printCommandSuccess(command, espDevicesProbe(param));
    break;
  case SERIAL_COMMAND::DEVICES:
    printDevices(command);
    break;
  case SERIAL_COMMAND::PAIR:
  {
    if (!settings.usesEspNow())
    {
      printCommandError(command, "modalita' API-CALL (commandTransportMode = API_CALL): niente accoppiamento");
      break;
    }
    if (wirelessManagerDisconnected())
    {
      printCommandError(command, "dispositivi disconnessi: riconnettili con la pressione lunga di SW");
      break;
    }
    int queued = wirelessRequestPairAll();
    if (queued > 0)
      printCommandSuccess(command, "accoppiamento di " + String(queued) + " dispositivi avviato: il risultato arriva sulla seriale");
    else
      printCommandError(command, "accoppiamento gia' in corso o nessun dispositivo in espDevices.json");
  }
    break;
  case SERIAL_COMMAND::SEARCH:
  {
    String error;
    if (param.length() > 0 && param != "dry")
      printCommandError(command, "parametro ammesso: dry");
    else if (deviceSearchStart(param == "dry", sdAvailable, error))
      printCommandSuccess(command, "ricerca avviata: il risultato arriva sulla seriale");
    else
      printCommandError(command, error);
    break;
  }
  case SERIAL_COMMAND::PROD:
    setDebugAndReboot(command, false);
    break;
  case SERIAL_COMMAND::DEBUG:
    setDebugAndReboot(command, true);
    break;
  case SERIAL_COMMAND::HELP:
    printHelp(command);
    break;
  case SERIAL_COMMAND::MICROSD:
    requestSdMode(command);
    break;
  case SERIAL_COMMAND::TEST:
    test();
    break;
  case SERIAL_COMMAND::UNKNOWN:
    printCommandError(command, "Comando non riconosciuto (scrivi help per la lista dei comandi)");
    break;
  case SERIAL_COMMAND::NONE:
  default:
    break;
  }
}

// Attesa del monitor seriale all'avvio, solo se alla USB c'e' un PC (pacchetti SOF): con batteria o
// alimentatore si parte subito. Le prime letture di isPlugged() dopo il reset non sono affidabili, e un PC
// impiega qualche centinaio di ms a riconoscere la porta: si decide tra 100 e 500 ms.
static void waitSerialMonitor()
{
  const uint32_t IGNORE_MS = 100, DETECT_MS = 500;
  uint32_t start = millis();
  bool plugged = false;
  while (millis() - start < BOOT_SERIAL_WAIT_MS)
  {
    uint32_t elapsed = millis() - start;
    if (elapsed >= IGNORE_MS && HWCDC::isPlugged())
      plugged = true;
    if (elapsed >= DETECT_MS && !plugged)
      return;
    delay(10);
  }
}

static void startTasks();        // definita sotto, insieme ai task
static void startSdModeTasks();  // idem

// Spezza un indirizzo in righe di al massimo maxChars caratteri, andando a capo dopo i '-' e prima
// dei '.' (es. "ferdinando-the-second.local/" -> "ferdinando-" / "the-second" / ".local/").
// I pezzi più lunghi di una riga vengono tagliati.
static std::vector<String> wrapAddress(const String &text, size_t maxChars)
{
  std::vector<String> tokens;
  String current;
  for (size_t i = 0; i < text.length(); i++)
  {
    char c = text[i];
    if (c == '.' && current.length() > 0)
    {
      tokens.push_back(current);
      current = "";
    }
    current += c;
    if (c == '-')
    {
      tokens.push_back(current);
      current = "";
    }
  }
  if (current.length() > 0)
    tokens.push_back(current);

  std::vector<String> lines;
  String line;
  for (String token : tokens)
  {
    while (token.length() > maxChars) // pezzo troppo lungo: taglio netto
    {
      if (line.length() > 0)
      {
        lines.push_back(line);
        line = "";
      }
      lines.push_back(token.substring(0, maxChars));
      token = token.substring(maxChars);
    }
    if (line.length() + token.length() > maxChars)
    {
      lines.push_back(line);
      line = "";
    }
    line += token;
  }
  if (line.length() > 0)
    lines.push_back(line);
  return lines;
}

// Modalità SD, annuncio sulla rete (SW tenuto premuto): stato condiviso tra il task del tasto, quello
// dell'annuncio e la schermata. DENTRO il lock.
enum class SD_ANNOUNCE
{
  IDLE,
  HOLDING, // SW premuto: barra
  RUNNING,
  DONE,
  FAILED
};
static String sdMdnsHost = "";
static bool sdSwAvailable = false; // joystick abilitato: SW si puo' usare
static SD_ANNOUNCE sdAnnounce = SD_ANNOUNCE::IDLE;
static const uint32_t SD_HOLD_SHOW_MS = 300;
static const uint32_t SD_HOLD_MS = 2000;
static const uint32_t SD_RESULT_MS = 2000;

// Schermata della modalità SD: in grande l'IP (funziona anche quando il nome non si risolve), sotto il nome mDNS
// su una o due righe, in fondo le istruzioni o lo stato dell'annuncio.
static void drawSdModeScreen(uint32_t heldMs = 0)
{
  const int16_t CHAR_W = 6; // font del display a dimensione 1
  const String &ip = wifiStatus.ip;

  gfx->fillScreen(RGB565_BLACK);

  // il font del display non ha le lettere accentate
  displayPrintCentered("MICRO SD", 8, 3, RGB565_CYAN);
  displayPrintCentered("in rete WiFi", 38, 2, RGB565_WHITE);
  displayPrintCentered("http://", 66, 2, RGB565_YELLOW);
  uint8_t ipSize = (int16_t)ip.length() * CHAR_W * 3 <= LCD_WIDTH - 6 ? 3 : 2;
  displayPrintCentered(ip, 90, ipSize, RGB565_YELLOW);

  if (sdMdnsHost.length() > 0)
  {
    uint8_t size = 2;
    std::vector<String> lines = wrapAddress(sdMdnsHost + ".local", (LCD_WIDTH - 6) / (CHAR_W * size));
    if (lines.size() > 2)
    {
      size = 1;
      lines = wrapAddress(sdMdnsHost + ".local", (LCD_WIDTH - 6) / CHAR_W);
    }
    int16_t y = lines.size() > 1 ? 130 : 140;
    for (const String &line : lines)
    {
      displayPrintCentered(line, y, size, RGB565_WHITE);
      y += 8 * size + 4;
    }
  }

  switch (sdAnnounce)
  {
  case SD_ANNOUNCE::HOLDING:
  {
    displayPrintCentered("annuncia", 190, 2, RGB565_YELLOW);
    const int16_t barX = 10, barY = 216, barW = LCD_WIDTH - 20, barH = 14;
    gfx->drawRect(barX, barY, barW, barH, RGB565_YELLOW);
    uint32_t done = constrain(heldMs, SD_HOLD_SHOW_MS, SD_HOLD_MS) - SD_HOLD_SHOW_MS;
    gfx->fillRect(barX + 2, barY + 2, (int32_t)(barW - 4) * done / (SD_HOLD_MS - SD_HOLD_SHOW_MS), barH - 4,
                  RGB565_YELLOW);
    break;
  }
  case SD_ANNOUNCE::RUNNING:
    displayPrintCentered("ANNUNCIO...", 200, 2, RGB565_YELLOW);
    break;
  case SD_ANNOUNCE::DONE:
    displayPrintCentered("ANNUNCIO INVIATO", 200, 2, RGB565_GREEN);
    break;
  case SD_ANNOUNCE::FAILED:
    displayPrintCentered("ANNUNCIO FALLITO", 200, 2, RGB565_RED);
    break;
  default:
    if (sdSwAvailable)
      displayPrintCentered("tieni SW: annuncia", 190, 2, RGB565_LIGHTGREY);
    displayPrintCentered("riavvia per uscire", 214, 2, RGB565_DARKGREY);
    break;
  }
  displayFlush();
}

// Modalità SD: solo rete + WebDAV sulla microSD + seriale. Niente wireless, OTA, API; del joystick
// si usa solo SW (annuncio sulla rete).
static void runSdMode()
{
  sdModeActive = true;
  WiFi.setSleep(false); // trasferimenti più veloci; la modalità dura solo fino al riavvio
  // WebDAV sulla radice della microSD (stesso modulo FsWebDav del progetto generale, lì su LittleFS)
  fsWebDavBegin(server, SD, []() { return (uint64_t)SD.totalBytes(); }, []() { return (uint64_t)SD.usedBytes(); });
  server.begin();
  // indirizzo con il nome al posto dell'IP: http://<deviceName adattato>.local/ (es. esp32-remote.local)
  String mdnsHost = mdnsBeginForWebDav(settings.deviceName);
  sdMdnsHost = mdnsHost;
  joystickConfig.loadFromFile(SD_JOYSTICK_CONFIG); // serve il pin di SW: niente calibrazione
  sdSwAvailable = joystickConfig.enableJoystick;
  if (sdSwAvailable)
    joystick.begin(joystickConfig);
  String url = mdnsHost.length() > 0 ? "http://" + mdnsHost + ".local/" : "http://" + wifiStatus.ip + "/";
  Serial.println("[SD] modalita' SD attiva (micro SD in rete WiFi): in Esplora risorse \"Connetti unita' di rete\" -> " + url);
  if (mdnsHost.length() > 0)
    Serial.println("[SD] se il nome non viene trovato usa l'IP: http://" + wifiStatus.ip + "/");
  Serial.println("[SD] per uscire: reboot o stacca la corrente");
  displaySetOn(true);
  drawSdModeScreen();
  startSdModeTasks();
}

// Procedura di benvenuto (vedi welcome/WelcomeMode.h): stesse letture e stessi controlli dell'API dell'app.
// Non ritorna: finisce sempre con un riavvio.
static void runWelcome()
{
  logInfo("[Welcome] configurazione via USB dall'app");
  WelcomeCallbacks callbacks;
  callbacks.currentSettings = [](String &json, String &error)
  {
    if (!sdAvailable)
    {
      error = "microSD non disponibile";
      return false;
    }
    JsonDocument data;
    if (!remoteSettingsRead(settings, data, error))
      return false;
    serializeJson(data, json);
    return true;
  };
  callbacks.save = [](const String &json, String &error, SettingsModel &saved)
  {
    if (!sdAvailable)
    {
      error = "microSD non disponibile: impossibile salvare";
      return false;
    }
    JsonDocument request;
    if (deserializeJson(request, json) || !request.is<JsonObject>())
    {
      error = "Errore Serializzazione";
      return false;
    }
    int code;
    if (!remoteSettingsSave(settings, request, code, error))
      return false;
    saved = SettingsModel::load(SD_MAIN_SETTINGS, sdAvailable);
    return true;
  };
  callbacks.show = [](const String &title, const String &subtitle)
  {
    displaySetOn(true);
    displayMessage(title, subtitle);
  };
  welcomeModeRun(Serial, callbacks);
}

void setup()
{
  // la procedura di benvenuto riceve la configurazione intera in una riga (alcuni KB)
  Serial.setRxBufferSize(WELCOME_SERIAL_RX_BUFFER);
  Serial.begin(115200);
  // richiesta di modalità SD (comando "microsd"): letta e cancellata subito, vale per un solo avvio
  bool sdModeRequested = bootModeConsumeSdMode();
  // NB: non usare Serial.setTxTimeoutMs(0): sul C6 manda in stallo la ricezione USB (HWCDC)
  // dopo le stampe lunghe e la COM smette di accettare comandi. Si lascia il default (100ms):
  // senza host USB (es. power bank) le print vengono comunque scartate senza attese.

  // 1) Display: avvia anche il bus SPI condiviso con la SD
  displayBegin();
  displayMessage("Avvio...");

  // Dopo ogni reset la porta USB del C6 sparisce e ricompare: il monitor seriale impiega
  // qualche secondo a ricollegarsi e ciò che viene stampato prima va perso (Windows lo legge
  // e lo scarta). Si attende BOOT_SERIAL_WAIT_MS prima del log di avvio (0 = nessuna attesa),
  // ma solo se alla USB e' collegato un PC.
  waitSerialMonitor();

  // 2) microSD + impostazioni generali (default se SD o file mancano).
  //    Come nel progetto principale, la prima cosa stampata è la configurazione caricata.
  String sdInfo, settingsInfo;
  sdAvailable = sdBegin(&sdInfo);
  bool settingsFromFile = false;
  settings = SettingsModel::load(SD_MAIN_SETTINGS, sdAvailable, &settingsFromFile, &settingsInfo);

  // A volte, subito dopo un reset, la lettura fallisce anche con la SD montata e la scheda partiva
  // con le impostazioni di default (deviceName, rete...). Si stampa sempre il motivo, si rimonta la SD
  // e si ritenta prima di arrendersi ai default.
  const int SETTINGS_LOAD_ATTEMPTS = 3;
  for (int attempt = 2; attempt <= SETTINGS_LOAD_ATTEMPTS && sdAvailable && !settingsFromFile; attempt++)
  {
    logWarning(settingsInfo + " - nuovo tentativo " + String(attempt) + "/" + String(SETTINGS_LOAD_ATTEMPTS));
    SD.end();
    delay(200);
    sdAvailable = sdBegin(&sdInfo);
    settings = SettingsModel::load(SD_MAIN_SETTINGS, sdAvailable, &settingsFromFile, &settingsInfo);
  }
  if (sdAvailable && !settingsFromFile)
    logWarning(settingsInfo); // fallito anche l'ultimo tentativo: uso i default
  // da qui i log informativi escono solo con "debug": true (warning, errori e risposte ai comandi sempre)
  logSetDebug(settings.debug);
  printSettings();
  logInfo(settingsInfo);
  logInfo(sdInfo);
  if (commandTransportModeStringToEnum(settings.commandTransportMode) == COMMAND_TRANSPORT_MODE::UNKNOWN_MODE)
    logWarning("[Settings] commandTransportMode non valida (" + settings.commandTransportMode +
               "): uso ESP_NOW (valori: ESP_NOW, API_CALL)");

  // Dispositivi conosciuti (lista vuota se SD o file mancano)
  String devicesInfo;
  espDevicesLoad(SD_ESP_DEVICES, sdAvailable, &devicesInfo);
  logInfo(devicesInfo);

  if (!settingsFromFile)
  {
    displayMessage(sdAvailable ? "No settings" : "No SD", "uso default");
    delay(1500);
  }

  // Procedura di benvenuto all'avvio, prima del WiFi: solo se alla USB e' collegato un host (app o PC)
  if (HWCDC::isPlugged() && welcomeWaitRequest(Serial, WELCOME_WINDOW_MS))
    runWelcome();

  // 3) Rete (AP_MODE / WIFI_MODE)
  displayMessage("WiFi...", settings.communicationMode);
  wifiStatus = wifiBegin(settings);
  displayMessage(wifiStatus.fallbackToAp ? "AP (fallback)" : communicationModeEnumToString(wifiStatus.activeMode),
                 wifiStatus.ip);
  if (wifiStatus.fallbackToAp)
    delay(1500); // solo l'avviso del ripiego in AP: l'IP si vede gia' nella schermata principale

  if (sdModeRequested)
  {
    if (sdAvailable)
    {
      runSdMode();
      return; // il resto dell'avvio (joystick, wireless, OTA, API) non serve in modalità SD
    }
    logWarning("[SD] modalita' SD richiesta ma microSD assente: avvio normale");
  }

  // ESP-NOW per il joystick wireless (serve il WiFi gia' attivo), solo con il collegamento continuo
  bool linkReady = false;
  if (settings.usesEspNow())
  {
    String linkError;
    linkReady = wirelessLinkBegin(linkError);
    if (!linkReady)
      logWarning("[Wireless] ESP-NOW non avviato: " + linkError);
  }

  // 4) OTA (solo se ota_upload = true) e API impostazioni
  otaBegin(settings);
  serverBegin();

  // 5) Modalità del dispositivo
  deviceMode = deviceModeStringToEnum(settings.mode);
  if (deviceMode == DEVICE_MODE::UNKNOWN)
  {
    logWarning("[Main] mode sconosciuta (" + settings.mode + "): uso remote_control");
    displayMessage("Mode ignota", "uso remote_control");
    delay(1500);
    deviceMode = DEVICE_MODE::REMOTE_CONTROL;
  }

  switch (deviceMode)
  {
  case DEVICE_MODE::REMOTE_CONTROL:
    setupRemoteControl(sdAvailable);
    break;
  default:
    break;
  }

  statusBarBegin(&wifiStatus);
  remoteControlScreenSetNetworkInfo("IP " + wifiStatus.ip + (otaIsEnabled() ? "  OTA ON" : ""));
  if (settings.usesEspNow())
    remoteControlScreenSetModeLabel("ESP-NOW", RGB565_CYAN);
  else
    remoteControlScreenSetModeLabel("API-CALL", RGB565_MAGENTA);

  // menu (BOOT + SW) della modalita' remote_control
  RemoteMenuCallbacks menuCallbacks;
  menuCallbacks.infoPages = menuInfoPages;
  menuCallbacks.devicePages = menuDevicePages;
  menuCallbacks.toggleDevice = menuToggleDevice;
  menuCallbacks.usesEspNow = menuUsesEspNow;
  menuCallbacks.switchTransport = menuSwitchTransport;
  menuCallbacks.startSearch = menuStartSearch;
  menuCallbacks.rebootNow = menuRebootNow;
  menuCallbacks.requestFileRemote = menuRequestFileRemote;
  menuCallbacks.deviceTest = menuDeviceTest;
  remoteMenuBegin(menuCallbacks);

  // 6) Task (serial, API/OTA, comandi ritardati, joystick)
  startTasks();

  // 7) Ultima cosa: joystick wireless (heartbeat, riaccoppiamento, riscoperta) e accoppiamento
  //    dei dispositivi conosciuti, in background; in modalita' API-CALL i task delle chiamate HTTP
  if (!settings.usesEspNow())
    apiCommandSenderBegin();
  else if (linkReady)
  {
    WirelessConfig wirelessConfig;
    if (sdAvailable)
      wirelessConfig.loadFromFile(SD_WIRELESS_CONFIG);
    wirelessManagerBegin(wirelessConfig);
    wirelessRequestPairAll();
  }
}

// ---------------------------------------------------------------------------
// Task FreeRTOS (come Main.cpp del progetto principale).
// Ogni task fa un giro di lavoro dentro take/freeExclusiveExecution e poi dorme 10ms
// con vTaskDelay: il C6 ha un solo core, quindi ogni task DEVE cedere la CPU.
// ---------------------------------------------------------------------------

// Priorità: NON quelle del progetto principale. Là l'ESP32 ha due core e i task dell'app
// girano su un core diverso da WiFi/lwIP; il C6 ha un solo core, e valori come
// configMAX_PRIORITIES-3 (=22) mettono i task sopra lwIP (18) e alla pari di esp_timer (22),
// togliendo CPU allo stack di rete e alla seriale USB.
// Qui tutti i task stanno in basso (come loop() di Arduino, priorità 1) e la seriale è la più alta
// tra loro, così i comandi hanno sempre la precedenza su joystick e schermo.
#define PRIORITY_SERIAL 5
#define PRIORITY_DELAYED_TASK 4
#define PRIORITY_SERVER 3
#define PRIORITY_JOYSTICK 2 // al posto di PRIORITY_LED_EFFECTS (qui non ci sono strisce LED)

#define STACK_SIZE_SERVER 8192
#define STACK_SIZE_JOYSTICK 6144
#define STACK_SIZE_DELAYED_TASK 4096
#define STACK_SIZE_SERIAL 8192

static const TickType_t TASK_DELAY_TICKS = 10 / portTICK_PERIOD_MS;

// API impostazioni (WebServer) e OTA.
// Durante un upload OTA, otaHandle() resta dentro per tutto il trasferimento tenendo il lock:
// gli altri task aspettano e la schermata di avanzamento non viene sovrascritta.
static void apiServerTask(void *pvParameters)
{
  logInfo("[Task] apiServerTask avviato");
  while (true)
  {
    takeExclusiveExecution();
    otaHandle();
    server.handleClient();
    freeExclusiveExecution();
    vTaskDelay(TASK_DELAY_TICKS);
  }
}

// Comandi dal monitor seriale (serialCableTask nel progetto principale)
static void serialCableTask(void *pvParameters)
{
  logInfo("[Task] serialCableTask avviato");
  while (true)
  {
    String msg;
    if (readSerialMessage(msg))
    {
      takeExclusiveExecution();
      executeSerialMessage(msg);
      freeExclusiveExecution();
    }
    vTaskDelay(TASK_DELAY_TICKS);
  }
}

// Comandi ritardati (reboot,ms / change_communication_mode), riavvio richiesto dall'API e tasto schermo
static void commandDelayedTask(void *pvParameters)
{
  logInfo("[Task] commandDelayedTask avviato");
  while (true)
  {
    takeExclusiveExecution();
    bootButtonUpdate(); // tasto BOOT: accende / spegne lo schermo al rilascio
    handleSearchFinished();
    checkDelayedRebootAndExecute();
    if (rebootPending)
    {
      handlePendingReboot();
    }
    freeExclusiveExecution();
    vTaskDelay(TASK_DELAY_TICKS);
  }
}

// Pressione lunga di SW: da LONG_PRESS_SHOW_MS la barra a schermo; a longPressS il toggle BUTTON fatto
// alla pressione viene annullato (ai dispositivi torna la direzione di prima) e:
//  - tutti collegati -> disconnessione ("DISCONNESSIONE");
//  - qualcuno non collegato -> si collegano quelli che mancano ("CONNESSIONE");
//  - disconnessi -> connessione ("CONNESSIONE").
static const uint32_t LONG_PRESS_SHOW_MS = 2000;

static void handleLongPress(J_DIRECTION &direction)
{
  if (!settings.usesEspNow())
    return; // modalita' API-CALL: niente da connettere / disconnettere, SW e' solo il tasto BUTTON
  uint32_t longPressMs = wirelessManagerLongPressMs();
  if (longPressMs == 0)
    return; // joystick wireless non avviato
  uint32_t showFrom = min(LONG_PRESS_SHOW_MS, longPressMs / 2);
  uint32_t held = joystick.heldMs();

  if (joystick.takeLongPress(longPressMs))
  {
    direction = joystick.read(); // toggle BUTTON annullato: direzione di prima della pressione
    if (joystick.changed())
      wirelessSendDirection(direction);
    bool connecting = wirelessManagerLongPressConnects();
    logInfo("[Wireless] t=" + String(millis()) + " pressione lunga di SW: " +
            (connecting ? (wirelessManagerDisconnected() ? "connessione" : "collegamento dei dispositivi scollegati")
                        : "disconnessione"));
    // riscontro immediato: la barra diventa subito uno slider animato (stesso punto, stessa scritta) finche'
    // il task wireless non ha finito (DISCONNECT + ACK, oppure accoppiamento); poi conferma breve a schermo
    remoteControlScreenSetHold(-1, nullptr);
    remoteControlScreenSetBusy(connecting ? "CONNESSIONE" : "DISCONNESSIONE");
    wirelessRequestConnectToggle();
    return;
  }

  if (held >= showFrom && !joystick.longPressFired())
    remoteControlScreenSetHold((float)(held - showFrom) / (float)(longPressMs - showFrom),
                               wirelessManagerLongPressConnects() ? "CONNESSIONE" : "DISCONNESSIONE");
  else
    remoteControlScreenSetHold(-1, nullptr);
}

// Menu aperto (BOOT + SW): il joystick serve solo a scorrere le voci, ai dispositivi non arriva nulla.
// Ritorna true se il menu si e' chiuso in questo giro.
static bool runMenuStep()
{
  joystick.setToggleEnabled(false); // SW conferma la voce, non alterna la modalita' BUTTON
  J_DIRECTION menuDirection = joystick.read();
  bool swPressed = joystick.takePress();
  if (swPressed && bootButtonHeld())
  {
    bootButtonMarkCombo(); // il rilascio di BOOT non deve spegnere lo schermo
    remoteMenuClose();
  }
  else
    remoteMenuUpdate(menuDirection, swPressed, joystick.heldMs());
  return !remoteMenuActive();
}

// BOOT tenuto premuto + SW: apre il menu. I dispositivi devono restare fermi mentre e' aperto, quindi
// ricevono il centro (nella stessa modalita' BUTTON) se l'ultima direzione inviata era un'altra.
static void openMenu(J_DIRECTION &direction)
{
  bootButtonMarkCombo(); // il rilascio di BOOT non deve spegnere lo schermo
  J_DIRECTION neutral = joystick.buttonMode() ? J_DIRECTION::CENTER_BUTTON : J_DIRECTION::CENTER;
  if (direction != neutral)
  {
    direction = neutral;
    sendDirectionToDevices(direction);
  }
  remoteControlScreenSetHold(-1, nullptr);
  remoteMenuOpen();
  remoteMenuUpdate(J_DIRECTION::NONE, false); // prima schermata del menu subito
}

// Ricerca o prova del collegamento avviata dall'app: come openMenu, ma direttamente sulla sua schermata (show)
static void openAppScreen(J_DIRECTION &direction, void (*show)())
{
  J_DIRECTION neutral = joystick.buttonMode() ? J_DIRECTION::CENTER_BUTTON : J_DIRECTION::CENTER;
  if (!remoteMenuActive() && direction != neutral)
  {
    direction = neutral;
    sendDirectionToDevices(direction);
  }
  remoteControlScreenSetHold(-1, nullptr);
  show();
  remoteMenuUpdate(J_DIRECTION::NONE, false);
}

// Lettura del joystick e schermo (modalità remote_control)
static void joystickTask(void *pvParameters)
{
  logInfo("[Task] joystickTask avviato");
  while (true)
  {
    takeExclusiveExecution();
    bootButtonUpdate(); // stato di BOOT aggiornato prima di guardare la combinazione BOOT + SW
    // ultima direzione inviata ai dispositivi
    static J_DIRECTION direction = J_DIRECTION::NONE;
    // all'uscita dal menu la direzione corrente va reinviata anche se per il joystick non e' "cambiata"
    static bool resendDirection = false;
    if (showSearchScreen && !rebootPending)
    {
      showSearchScreen = false;
      openAppScreen(direction, remoteMenuShowSearch);
    }
    if (showDeviceTestScreen && !rebootPending)
    {
      showDeviceTestScreen = false;
      openAppScreen(direction, remoteMenuShowDeviceTest);
    }
    // durante il conto alla rovescia del riavvio lo schermo è di commandDelayedTask
    if (!rebootPending && remoteMenuActive())
    {
      if (runMenuStep())
      {
        resendDirection = true;
        remoteControlScreenInvalidate(); // il menu ha usato lo schermo: ridisegno completo
      }
    }
    else if (!rebootPending)
    {
      // mentre c'e' lo slider (disconnessione / connessione in corso) il joystick non si legge, quindi
      // la direzione a schermo resta ferma e non si invia nulla
      if (!remoteControlScreenBusy())
      {
        // con BOOT premuto SW non alterna la modalita' BUTTON: BOOT + SW apre il menu
        bool bootHeld = bootButtonHeld();
        joystick.setToggleEnabled(!bootHeld);
        // la lettura avviene a ogni giro, così nessuna pressione viene persa
        J_DIRECTION read = joystick.read();
        if (joystick.takePress() && bootHeld)
        {
          openMenu(direction);
          freeExclusiveExecution();
          vTaskDelay(TASK_DELAY_TICKS);
          continue;
        }
        // al cambio di direzione: pacchetto ESP-NOW firmato a tutti i dispositivi accoppiati, oppure
        // (modalita' API-CALL) una POST /api/v1/sendCommand a ogni dispositivo
        bool changed = joystick.changed() || resendDirection;
        resendDirection = false;
        direction = read;
        if (changed)
          sendDirectionToDevices(direction);

        // pressione lunga di SW: disconnette / riconnette i dispositivi (WIRELESS_JOYSTICK.md, fase 5)
        handleLongPress(direction);
      }

      // --- TEST: schermata con "JOYSTICK TEST" in fondo (decommenta questa e commenta quella sotto) ---
      // parametri: stampa le direzioni sulla seriale, mostra centro e X/Y grezzi
      // testJoystickOnDisplay(joystick, direction, false, true);

      // Schermata definitiva. Parametro: true = mostra centro e X/Y grezzi del joystick
      remoteControlOnDisplay(joystick, direction, false);
    }
    freeExclusiveExecution();
    vTaskDelay(TASK_DELAY_TICKS);
  }
}

static void startTasks()
{
  exclusiveExecutionBegin();
  bootButtonBegin();

  xTaskCreate(serialCableTask, "SerialCableTaskExecution", STACK_SIZE_SERIAL, NULL, PRIORITY_SERIAL, NULL);
  xTaskCreate(apiServerTask, "ApiServerTaskExecution", STACK_SIZE_SERVER, NULL, PRIORITY_SERVER, NULL);
  xTaskCreate(commandDelayedTask, "CommandDelayedTaskExecution", STACK_SIZE_DELAYED_TASK, NULL, PRIORITY_DELAYED_TASK, NULL);

  switch (deviceMode)
  {
  case DEVICE_MODE::REMOTE_CONTROL:
    if (joystickConfig.enableJoystick)
    {
      xTaskCreate(joystickTask, "JoystickTaskExecution", STACK_SIZE_JOYSTICK, NULL, PRIORITY_JOYSTICK, NULL);
    }
    break;
  default:
    break;
  }

  logInfo("[Main] Init procedure completed");
}

// Dopo il primo annuncio il nome si ripete da solo fino al riavvio: i PC lo ricordano circa 2 minuti. Un solo
// piccolo pacchetto (niente ARP), fuori dal lock: non tocca SD ne' schermo e non rallenta i trasferimenti.
static const uint32_t SD_REPEAT_MS = 60000;

static void sdRepeatTask(void *pvParameters)
{
  while (true)
  {
    vTaskDelay(pdMS_TO_TICKS(SD_REPEAT_MS));
    mdnsAnnounce();
  }
}

// Annuncio: nome mDNS e passata ARP (circa 2 s, fuori dal lock: WebDAV e schermo continuano)
static void sdAnnounceTask(void *pvParameters)
{
  {
    bool ok = sdMdnsHost.length() == 0 || mdnsAnnounce();
    String error;
    if (!deviceSearchArpAnnounce(error))
    {
      logWarning("[SD] annuncio ARP: " + error);
      ok = false;
    }
    takeExclusiveExecution();
    sdAnnounce = ok ? SD_ANNOUNCE::DONE : SD_ANNOUNCE::FAILED;
    freeExclusiveExecution();
    logInfo(ok ? "[SD] annuncio inviato" : "[SD] annuncio fallito");
    static bool repeating = false; // gli annunci non si sovrappongono (stato RUNNING): nessun altro task la tocca
    if (ok && !repeating && sdMdnsHost.length() > 0)
      repeating = xTaskCreate(sdRepeatTask, "SdRepeatTask", STACK_SIZE_DELAYED_TASK, NULL, 1, NULL) == pdPASS;
  } // gli oggetti vanno distrutti prima di vTaskDelete, che non ritorna
  vTaskDelete(NULL);
}

// Modalità SD: SW tenuto premuto SD_HOLD_MS -> annuncio. Una pressione breve non fa nulla.
static void sdButtonTask(void *pvParameters)
{
  const uint32_t BAR_REFRESH_MS = 50;
  SD_ANNOUNCE shown = SD_ANNOUNCE::IDLE;
  uint32_t shownMs = 0;
  bool fired = false; // una sola volta per pressione
  while (true)
  {
    takeExclusiveExecution();
    joystick.setToggleEnabled(false);
    joystick.read();
    uint32_t held = joystick.heldMs();
    uint32_t now = millis();
    if (held == 0)
      fired = false;

    if (sdAnnounce == SD_ANNOUNCE::IDLE || sdAnnounce == SD_ANNOUNCE::HOLDING)
    {
      if (held >= SD_HOLD_MS && !fired)
      {
        fired = true;
        displaySetOn(true); // l'esito si vede anche se lo schermo era spento
        sdAnnounce = SD_ANNOUNCE::RUNNING;
        if (xTaskCreate(sdAnnounceTask, "SdAnnounceTask", STACK_SIZE_JOYSTICK, NULL, 1, NULL) != pdPASS)
          sdAnnounce = SD_ANNOUNCE::FAILED;
      }
      else
        sdAnnounce = held >= SD_HOLD_SHOW_MS && !fired ? SD_ANNOUNCE::HOLDING : SD_ANNOUNCE::IDLE;
    }
    else if (sdAnnounce == shown && sdAnnounce != SD_ANNOUNCE::RUNNING && now - shownMs >= SD_RESULT_MS)
      sdAnnounce = SD_ANNOUNCE::IDLE;

    if (sdAnnounce != shown || (sdAnnounce == SD_ANNOUNCE::HOLDING && now - shownMs >= BAR_REFRESH_MS))
    {
      shown = sdAnnounce;
      shownMs = now;
      drawSdModeScreen(held);
    }
    freeExclusiveExecution();
    vTaskDelay(TASK_DELAY_TICKS);
  }
}

// Modalità SD: seriale (reboot, info...), WebDAV (apiServerTask: OTA non è avviato, quindi solo
// server.handleClient) e comandi ritardati / tasto BOOT per spegnere lo schermo.
static void startSdModeTasks()
{
  exclusiveExecutionBegin();
  bootButtonBegin();

  xTaskCreate(serialCableTask, "SerialCableTaskExecution", STACK_SIZE_SERIAL, NULL, PRIORITY_SERIAL, NULL);
  xTaskCreate(apiServerTask, "WebDavServerTaskExecution", STACK_SIZE_SERVER, NULL, PRIORITY_SERVER, NULL);
  if (sdSwAvailable)
    xTaskCreate(sdButtonTask, "SdButtonTaskExecution", STACK_SIZE_JOYSTICK, NULL, PRIORITY_JOYSTICK, NULL);
  xTaskCreate(commandDelayedTask, "CommandDelayedTaskExecution", STACK_SIZE_DELAYED_TASK, NULL, PRIORITY_DELAYED_TASK, NULL);
}

// Tutto il lavoro è nei task: come nel progetto principale loop() non fa nulla.
// Il task di loop() viene eliminato per non tenere occupato l'unico core del C6.
void loop()
{
  vTaskDelete(NULL);
}
