#include "WelcomeMode.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>

static const char *PREFIX = "@welcome";
static const uint32_t BLINK_MS = 500;

static int statusPin = -1;

// LED di stato lampeggiante: dice che il dispositivo e' in prima configurazione. Va chiamata spesso.
static void blinkStatusLed()
{
  static uint32_t lastToggle = 0;
  static bool on = false;
  if (statusPin < 0 || millis() - lastToggle < BLINK_MS)
    return;
  on = !on;
  digitalWrite(statusPin, on ? HIGH : LOW);
  lastToggle = millis();
}

// Legge un carattere alla volta e completa una riga a '\n' o '\r'. true quando una riga e' pronta.
// Le righe troppo lunghe vengono scartate per intero.
static bool readLine(Stream &serial, String &buffer, bool &overflow, String &line)
{
  while (serial.available())
  {
    char c = (char)serial.read();
    if (c == '\n' || c == '\r')
    {
      bool discard = overflow;
      overflow = false;
      buffer.trim();
      if (discard || buffer.length() == 0)
      {
        buffer = "";
        continue;
      }
      line = buffer;
      buffer = "";
      return true;
    }
    if (buffer.length() < WELCOME_MAX_LINE)
      buffer += c;
    else
      overflow = true;
  }
  return false;
}

static bool isWelcomeLine(const String &line)
{
  return line == PREFIX || line.startsWith(String(PREFIX) + " ");
}

bool welcomeWaitRequest(Stream &serial, uint32_t windowMs)
{
  String buffer;
  String line;
  bool overflow = false;
  uint32_t start = millis();
  while (millis() - start < windowMs)
  {
    if (readLine(serial, buffer, overflow, line) && isWelcomeLine(line))
      return true;
    delay(10);
  }
  return false;
}

static const char *NVS_NAMESPACE = "welcome";
static const char *KEY_REQUESTED = "requested";

bool welcomeConsumeRequest()
{
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, false))
    return false;
  bool requested = prefs.getBool(KEY_REQUESTED, false);
  if (requested)
    prefs.remove(KEY_REQUESTED); // vale per un solo avvio
  prefs.end();
  return requested;
}

bool welcomeRuntimeRequest(Stream &serial)
{
  // a capo rimasti da messaggi precedenti
  while (serial.available() && (serial.peek() == '\n' || serial.peek() == '\r'))
    serial.read();
  if (!serial.available() || serial.peek() != '@')
    return false;
  String line = serial.readStringUntil('\n');
  line.trim();
  return isWelcomeLine(line);
}

static void send(Stream &serial, const char *event, const String &json)
{
  serial.print(PREFIX);
  serial.print(" ");
  serial.print(event);
  serial.print(" ");
  serial.print(json);
  serial.print("\n");
}

static void send(Stream &serial, const char *event, JsonDocument &doc)
{
  String json;
  serializeJson(doc, json);
  send(serial, event, json);
}

// "ok" con il ruolo e la configurazione attuale
static void sendOk(Stream &serial, const WelcomeCallbacks &callbacks)
{
  send(serial, "ok", String("{\"role\":\"") + WELCOME_ROLE + "\",\"settings\":" + callbacks.currentSettings() + "}");
}

static void sendError(Stream &serial, const String &message)
{
  JsonDocument doc;
  doc["message"] = message;
  send(serial, "error", doc);
}

void welcomeRestartIntoWelcome(Stream &serial)
{
  Preferences prefs;
  if (prefs.begin(NVS_NAMESPACE, false))
  {
    prefs.putBool(KEY_REQUESTED, true);
    prefs.end();
  }
  JsonDocument doc;
  doc["role"] = WELCOME_ROLE;
  send(serial, "restarting", doc);
  serial.flush();
  delay(200);
  ESP.restart();
}

static void sayByeAndRestart(Stream &serial)
{
  send(serial, "bye", String("{}"));
  serial.flush();
  delay(300);
  WiFi.disconnect(true);
  ESP.restart();
}

// Prova le reti salvate come all'avvio in WIFI_MODE e comunica l'esito.
static void reportResult(Stream &serial, const SettingsModel &saved)
{
  JsonDocument result;
  result["communicationMode"] = saved.communicationMode;
  result["ssidAP"] = saved.ssidAP;
  if (saved.communicationMode != "WIFI_MODE")
  {
    send(serial, "result", result);
    return;
  }

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  int connected = wifiNetworksConnect(
      saved.wifiNetworks,
      [&](size_t i)
      {
        JsonDocument attempt;
        attempt["ssid"] = saved.wifiNetworks[i].ssid;
        send(serial, "connecting", attempt);
      },
      blinkStatusLed); // durante i tentativi (fino a 10 s per rete) il LED continua a lampeggiare
  result["connected"] = connected >= 0;
  result["mac"] = WiFi.macAddress();
  if (connected >= 0)
  {
    result["ssid"] = saved.wifiNetworks[connected].ssid;
    result["ip"] = WiFi.localIP().toString();
  }
  send(serial, "result", result);
}

static void handleSave(Stream &serial, const String &json, const WelcomeCallbacks &callbacks)
{
  SettingsModel saved;
  String error = callbacks.save(json, saved);
  if (error.length() > 0)
  {
    sendError(serial, error);
    return;
  }
  JsonDocument doc;
  doc["communicationMode"] = saved.communicationMode;
  send(serial, "saved", doc);
  reportResult(serial, saved);
  sayByeAndRestart(serial);
}

void welcomeModeRun(Stream &serial, const WelcomeCallbacks &callbacks, int statusLedPin)
{
  // strisce e matrice spente; il LED di stato lampeggia
  statusPin = statusLedPin;
  pinMode(statusLedPin, OUTPUT);
  digitalWrite(statusLedPin, LOW);

  // l'app manda "@welcome" di continuo durante il riavvio: quelli rimasti in coda si scartano,
  // altrimenti si risponderebbe con la configurazione una volta per ciascuno
  while (serial.available())
    serial.read();
  // la richiesta che ci ha portati qui era "@welcome": si risponde subito
  sendOk(serial, callbacks);

  String buffer;
  String line;
  bool overflow = false;
  uint32_t lastCommand = millis();
  while (true)
  {
    blinkStatusLed();
    if (millis() - lastCommand >= WELCOME_IDLE_TIMEOUT_MS)
      sayByeAndRestart(serial);

    if (!readLine(serial, buffer, overflow, line) || !isWelcomeLine(line))
    {
      delay(5);
      continue;
    }
    lastCommand = millis();

    String body = line.substring(strlen(PREFIX));
    body.trim();
    int space = body.indexOf(' ');
    String command = space < 0 ? body : body.substring(0, space);
    String payload = space < 0 ? String() : body.substring(space + 1);

    if (command.length() == 0 || command == "hello")
      sendOk(serial, callbacks);
    else if (command == "save")
      handleSave(serial, payload, callbacks);
    else if (command == "exit")
      sayByeAndRestart(serial);
    else
      sendError(serial, "Comando sconosciuto: " + command);
  }
}
