#include "WelcomeMode.h"

#include <ArduinoJson.h>
#include <WiFi.h>

static const char *PREFIX = "@welcome";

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

bool welcomeIsLine(const String &line)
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
    if (readLine(serial, buffer, overflow, line) && welcomeIsLine(line))
      return true;
    delay(10);
  }
  return false;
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

static void sendError(Stream &serial, const String &message)
{
  JsonDocument doc;
  doc["message"] = message;
  send(serial, "error", doc);
}

// "ok" con il ruolo e la configurazione attuale
static void sendOk(Stream &serial, const WelcomeCallbacks &callbacks)
{
  String json, error;
  if (!callbacks.currentSettings(json, error))
  {
    sendError(serial, error);
    return;
  }
  send(serial, "ok", String("{\"role\":\"") + WELCOME_ROLE + "\",\"settings\":" + json + "}");
}

static void sayByeAndRestart(Stream &serial, const WelcomeCallbacks &callbacks)
{
  send(serial, "bye", String("{}"));
  serial.flush();
  callbacks.show("Riavvio...", "");
  delay(300);
  WiFi.disconnect(true);
  ESP.restart();
}

// Prova le reti salvate come all'avvio in WIFI_MODE e comunica l'esito.
static void reportResult(Stream &serial, const WelcomeCallbacks &callbacks, const SettingsModel &saved)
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
  WiFi.disconnect();
  delay(200);
  WiFi.mode(WIFI_STA);
  int connected = wifiNetworksConnect(
      saved.wifiNetworks,
      [&](size_t i)
      {
        callbacks.show("Provo la rete", saved.wifiNetworks[i].ssid);
        JsonDocument attempt;
        attempt["ssid"] = saved.wifiNetworks[i].ssid;
        send(serial, "connecting", attempt);
      },
      nullptr);
  result["connected"] = connected >= 0;
  result["mac"] = WiFi.macAddress();
  if (connected >= 0)
  {
    result["ssid"] = saved.wifiNetworks[connected].ssid;
    result["ip"] = WiFi.localIP().toString();
    callbacks.show("Collegato", saved.wifiNetworks[connected].ssid);
  }
  else
    callbacks.show("Nessuna rete", "si avviera' in AP");
  send(serial, "result", result);
  delay(1500); // il tempo di leggere l'esito sullo schermo
}

static void handleSave(Stream &serial, const String &json, const WelcomeCallbacks &callbacks)
{
  callbacks.show("Salvataggio...", "");
  SettingsModel saved;
  String error;
  if (!callbacks.save(json, error, saved))
  {
    callbacks.show("CONFIG USB", "rifiutata");
    sendError(serial, error);
    return;
  }
  JsonDocument doc;
  doc["communicationMode"] = saved.communicationMode;
  send(serial, "saved", doc);
  reportResult(serial, callbacks, saved);
  sayByeAndRestart(serial, callbacks);
}

void welcomeModeRun(Stream &serial, const WelcomeCallbacks &callbacks)
{
  callbacks.show("CONFIG USB", "non scollegare");

  // l'app manda "@welcome" di continuo: quelli rimasti in coda si scartano,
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
    if (millis() - lastCommand >= WELCOME_IDLE_TIMEOUT_MS)
      sayByeAndRestart(serial, callbacks);

    if (!readLine(serial, buffer, overflow, line) || !welcomeIsLine(line))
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
      sayByeAndRestart(serial, callbacks);
    else
      sendError(serial, "Comando sconosciuto: " + command);
  }
}
