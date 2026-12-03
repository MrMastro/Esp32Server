#include "EspDevices.h"

#include <ArduinoJson.h>
#include <SD.h>
#include <WiFi.h>
#include "settings/DeviceColor.h"
#include "storage/SdStorage.h"
#include "system/Log.h"
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
#include <lwip/priv/tcpip_priv.h> // tcpip_api_call

static const uint16_t ESP_DEVICES_HTTP_PORT = 80;
static const uint32_t ESP_DEVICES_HTTP_TIMEOUT_MS = 7000; // default (hello): l'Esp32Server può impiegare ~5s a rispondere
static const size_t ESP_DEVICES_MAX_RESPONSE = 2048;

static std::vector<EspDevice> devices;
static std::map<String, EspDeviceState> devicesState;
static uint32_t stateVersion = 0;

String espDeviceStatusToString(ESP_DEVICE_STATUS status)
{
  switch (status)
  {
  case ESP_DEVICE_STATUS::ONLINE:
    return "ONLINE";
  case ESP_DEVICE_STATUS::CONNECTED:
    return "CONNECTED";
  default:
    return "OFFLINE";
  }
}

// "#RRGGBB" valido (normalizzato) -> RGB565
static uint16_t colorTo565(const String &color)
{
  uint32_t rgb = strtoul(color.c_str() + 1, nullptr, 16);
  uint8_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

String espDevicesColorOf(JsonObjectConst item)
{
  JsonVariantConst value = item["deviceColor"].isNull() ? item["color"] : item["deviceColor"];
  return deviceColorNormalize(value | "");
}

static String normalizeMac(String mac)
{
  mac.trim();
  mac.toUpperCase();
  return mac;
}

bool espDevicesLoad(const char *path, bool sdAvailable, String *info)
{
  devices.clear();
  devicesState.clear();
  stateVersion++;

  if (!sdAvailable)
  {
    if (info)
      *info = "[Devices] microSD assente: nessun dispositivo conosciuto";
    return false;
  }

  File file = SD.open(path, FILE_READ);
  if (!file)
  {
    if (info)
      *info = String("[Devices] ") + path + " assente: nessun dispositivo conosciuto";
    return false;
  }

  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, file);
  file.close();
  if (error)
  {
    if (info)
      *info = String("[Devices] ") + path + " non valido: " + error.c_str();
    return false;
  }
  if (!doc.is<JsonArray>())
  {
    if (info)
      *info = String("[Devices] ") + path + " deve contenere una lista [...]";
    return false;
  }

  int skipped = 0;
  int overLimit = 0;
  for (JsonObjectConst item : doc.as<JsonArrayConst>())
  {
    if (devices.size() >= ESP_DEVICES_MAX)
    {
      overLimit++;
      continue;
    }
    EspDevice device;
    device.deviceName = item["deviceName"] | "";
    device.ip = item["ip"] | "";
    device.macAdress = normalizeMac(item["macAdress"] | "");
    String color = espDevicesColorOf(item);
    device.color565 = colorTo565(color);
    device.devicePassword = item["devicePassword"] | "";
    device.enable = item["enable"] | true;
    if (device.ip.length() == 0 || device.macAdress.length() == 0)
    {
      skipped++;
      continue; // senza ip o macAdress il dispositivo non è verificabile
    }
    devices.push_back(device);

    EspDeviceState state;
    state.deviceName = device.deviceName;
    state.ip = device.ip;
    state.macAdress = device.macAdress;
    state.deviceColor = color;
    state.error = "mai controllato";
    devicesState[device.macAdress] = state;
  }

  if (info)
  {
    *info = "[Devices] dispositivi conosciuti: " + String(devices.size());
    if (skipped > 0)
      *info += " (" + String(skipped) + " scartati: ip o macAdress mancanti)";
    if (overLimit > 0)
      *info += " (" + String(overLimit) + " ignorati: massimo " + String(ESP_DEVICES_MAX) + ")";
  }
  return true;
}

const std::vector<EspDevice> &espDevicesList()
{
  return devices;
}

const std::map<String, EspDeviceState> &espDevicesState()
{
  return devicesState;
}

// Richiesta minimale su HTTP in chiaro (niente HTTPClient: si porterebbe dietro il TLS e
// appesantirebbe il firmware, che deve restare sotto lo slot OTA).
// method "GET" (requestBody ignorato) o "POST" (requestBody JSON).
static bool httpRequest(const char *method, const String &ip, const char *path, const String &requestBody,
                        uint32_t timeoutMs, int &statusCode, String &body, String &error, uint32_t connectTimeoutMs = 0)
{
  if (connectTimeoutMs == 0)
    connectTimeoutMs = timeoutMs;
  IPAddress address;
  if (!address.fromString(ip))
  {
    error = "ip non valido";
    return false;
  }

  WiFiClient client;
  uint32_t connectStart = millis();
  if (!client.connect(address, ESP_DEVICES_HTTP_PORT, connectTimeoutMs))
  {
    // errno qui non è affidabile (resta EINPROGRESS): conta il tempo trascorso
    uint32_t elapsed = millis() - connectStart;
    if (elapsed + 50 >= connectTimeoutMs)
      error = "nessuna risposta in " + String(elapsed) + "ms (pacchetti non arrivano o non tornano)";
    else
      error = "connessione rifiutata in " + String(elapsed) + "ms (raggiungibile, porta chiusa)";
    return false;
  }

  bool post = strcmp(method, "POST") == 0;
  String request = String(method) + " " + path + " HTTP/1.1\r\n" +
                   "Host: " + ip + "\r\n" +
                   "Connection: close\r\n";
  if (post)
    request += "Content-Type: application/json\r\nContent-Length: " + String(requestBody.length()) + "\r\n";
  request += "\r\n";
  if (post)
    request += requestBody; // un'unica scrittura: il server riceve il body in un solo pezzo
  client.print(request);

  // Si legge finché: la risposta è completa (header + Content-Length byte di body),
  // il server chiude la connessione, o scade il timeout.
  String response;
  int headerEnd = -1;
  long contentLength = -1;
  uint32_t start = millis();
  while (millis() - start < timeoutMs)
  {
    while (client.available() && response.length() < ESP_DEVICES_MAX_RESPONSE)
    {
      response += (char)client.read();
    }

    if (headerEnd < 0)
    {
      headerEnd = response.indexOf("\r\n\r\n");
      if (headerEnd >= 0)
      {
        String headers = response.substring(0, headerEnd);
        headers.toLowerCase();
        int cl = headers.indexOf("content-length:");
        if (cl >= 0)
          contentLength = headers.substring(cl + 15, headers.indexOf('\r', cl)).toInt();
      }
    }
    if (headerEnd >= 0 && contentLength >= 0 &&
        (long)response.length() >= headerEnd + 4 + contentLength)
      break; // risposta completa

    if (!client.connected() && !client.available())
      break;
    delay(5);
  }
  client.stop();

  // "HTTP/1.1 200 OK\r\n...headers...\r\n\r\nbody"
  if (!response.startsWith("HTTP/"))
  {
    error = response.length() == 0 ? "nessuna risposta" : "risposta non HTTP";
    return false;
  }
  int space = response.indexOf(' ');
  statusCode = response.substring(space + 1, space + 4).toInt();
  int bodyStart = response.indexOf("\r\n\r\n");
  body = bodyStart >= 0 ? response.substring(bodyStart + 4) : "";
  return true;
}

static bool httpGet(const String &ip, const char *path, int &statusCode, String &body, String &error)
{
  return httpRequest("GET", ip, path, "", ESP_DEVICES_HTTP_TIMEOUT_MS, statusCode, body, error);
}

// ARP verso un dispositivo (eseguito nel thread di lwIP con tcpip_api_call)
struct ArpCall
{
  struct tcpip_api_call_data base; // deve essere il primo campo
  ip4_addr_t ip;
  struct eth_addr mac;
  bool unicastSent;
};

// Richiesta ARP "chi ha <ip>?" inviata in unicast al MAC del dispositivo invece che in broadcast:
// il dispositivo la riceve come un pacchetto normale anche in modem sleep, impara il MAC del telecomando
// (una richiesta indirizzata a lui aggiorna la sua tabella ARP) e risponde in unicast.
static bool sendUnicastArpRequest(struct netif *netif, const ip4_addr_t *ip, const struct eth_addr *mac)
{
  const uint16_t frameLen = 14 + 28; // header Ethernet + pacchetto ARP
  struct pbuf *p = pbuf_alloc(PBUF_RAW, frameLen, PBUF_RAM);
  if (p == nullptr)
    return false;
  uint8_t *f = (uint8_t *)p->payload;
  const uint8_t *ownMac = netif->hwaddr;
  const ip4_addr_t *ownIp = netif_ip4_addr(netif);
  // Ethernet: destinazione = dispositivo, sorgente = telecomando, tipo ARP
  memcpy(f + 0, mac->addr, 6);
  memcpy(f + 6, ownMac, 6);
  f[12] = 0x08;
  f[13] = 0x06;
  // ARP: Ethernet/IPv4, richiesta
  uint8_t *a = f + 14;
  a[0] = 0x00; a[1] = 0x01; // hardware type: Ethernet
  a[2] = 0x08; a[3] = 0x00; // protocol type: IPv4
  a[4] = 6;                 // hardware size
  a[5] = 4;                 // protocol size
  a[6] = 0x00; a[7] = 0x01; // opcode: request
  memcpy(a + 8, ownMac, 6);
  memcpy(a + 14, &ownIp->addr, 4);
  memcpy(a + 18, mac->addr, 6);
  memcpy(a + 24, &ip->addr, 4);
  err_t err = netif->linkoutput(netif, p);
  pbuf_free(p);
  return err == ERR_OK;
}

bool espDevicesSendUnicastArp(struct netif *netif, const void *ip, const struct eth_addr *mac)
{
  return sendUnicastArpRequest(netif, (const ip4_addr_t *)ip, mac);
}

static err_t prepareArpInTcpip(struct tcpip_api_call_data *data)
{
  ArpCall *call = (ArpCall *)data;
  err_t err = etharp_add_static_entry(&call->ip, &call->mac);
  if (err != ERR_OK)
    return err;
  struct netif *netif = netif_default;
  call->unicastSent = netif != nullptr && netif_is_up(netif) && netif->linkoutput != nullptr &&
                      sendUnicastArpRequest(netif, &call->ip, &call->mac);
  return ERR_OK;
}

static err_t releaseArpInTcpip(struct tcpip_api_call_data *data)
{
  ArpCall *call = (ArpCall *)data;
  err_t err = etharp_remove_static_entry(&call->ip);
  if (err != ERR_OK)
    return err;
  struct netif *netif = netif_default;
  if (netif != nullptr && netif_is_up(netif) && netif->linkoutput != nullptr)
    sendUnicastArpRequest(netif, &call->ip, &call->mac);
  return ERR_OK;
}

static bool fillArpCall(ArpCall &call, const String &ip, const String &mac, String &error)
{
  IPAddress address;
  if (!address.fromString(ip))
  {
    error = "ip non valido";
    return false;
  }
  unsigned int b[6];
  if (sscanf(mac.c_str(), "%x:%x:%x:%x:%x:%x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6)
  {
    error = "macAdress non valido";
    return false;
  }
  IP4_ADDR(&call.ip, address[0], address[1], address[2], address[3]);
  for (int i = 0; i < 6; i++)
    call.mac.addr[i] = (uint8_t)b[i];
  return true;
}

void espDevicesReleaseArp(const String &ip, const String &mac)
{
  ArpCall call = {};
  String error;
  if (fillArpCall(call, ip, mac, error))
    tcpip_api_call(releaseArpInTcpip, &call.base);
}

bool espDevicesPrepareArp(const String &ip, const String &mac, String &error)
{
  ArpCall call = {};
  if (!fillArpCall(call, ip, mac, error))
    return false;
  err_t err = tcpip_api_call(prepareArpInTcpip, &call.base);
  if (err != ERR_OK)
  {
    error = "etharp_add_static_entry: errore " + String(err);
    return false;
  }
  if (!call.unicastSent)
  {
    error = "voce statica impostata, richiesta ARP unicast non inviata";
    return false;
  }
  return true;
}

bool espDevicesHttpGet(const String &ip, const char *path, uint32_t timeoutMs, int &statusCode, String &responseBody, String &error)
{
  return httpRequest("GET", ip, path, "", timeoutMs, statusCode, responseBody, error);
}

bool espDevicesHttpPost(const String &ip, const char *path, const String &jsonBody, uint32_t timeoutMs,
                        int &statusCode, String &responseBody, String &error, uint32_t connectTimeoutMs)
{
  return httpRequest("POST", ip, path, jsonBody, timeoutMs, statusCode, responseBody, error, connectTimeoutMs);
}

// Scrive su .tmp, rilegge per verifica, poi sostituisce l'originale (che resta come .bak)
bool espDevicesSaveFile(JsonDocument &doc, String &error)
{
  const String path = SD_ESP_DEVICES;
  const String tmp = path + ".tmp", bak = path + ".bak";
  File out = SD.open(tmp, FILE_WRITE);
  if (!out)
  {
    error = "scrittura su SD fallita";
    return false;
  }
  size_t written = serializeJsonPretty(doc, out);
  out.close();

  JsonDocument check;
  File in = SD.open(tmp, FILE_READ);
  bool ok = in && written == measureJsonPretty(doc) && !deserializeJson(check, in) &&
            check.as<JsonVariantConst>() == doc.as<JsonVariantConst>();
  if (in)
    in.close();
  if (!ok)
  {
    SD.remove(tmp);
    error = "verifica del file fallita";
    return false;
  }

  if (SD.exists(bak))
    SD.remove(bak);
  bool hadOriginal = SD.exists(path);
  if (hadOriginal && !SD.rename(path, bak))
  {
    SD.remove(tmp);
    error = "backup su SD fallito";
    return false;
  }
  if (!SD.rename(tmp, path))
  {
    if (hadOriginal)
      SD.rename(bak, path); // si rimette l'originale
    error = "rename su SD fallito";
    return false;
  }
  return true;
}

bool espDevicesSetEnabled(int index, bool enable, String &error)
{
  if (index < 0 || index >= (int)devices.size())
  {
    error = "dispositivo non valido";
    return false;
  }
  const String mac = devices[index].macAdress;

  JsonDocument doc;
  File in = SD.open(SD_ESP_DEVICES, FILE_READ);
  if (!in)
  {
    error = "lettura da SD fallita";
    return false;
  }
  DeserializationError parseError = deserializeJson(doc, in);
  in.close();
  if (parseError || !doc.is<JsonArray>())
  {
    error = "espDevices.json errato";
    return false;
  }
  bool found = false;
  for (JsonObject item : doc.as<JsonArray>())
  {
    if (normalizeMac(item["macAdress"] | "") != mac)
      continue;
    item["enable"] = enable;
    found = true;
  }
  if (!found)
  {
    error = "non trovato nel file";
    return false;
  }
  if (doc.overflowed())
  {
    error = "memoria insufficiente";
    return false;
  }
  if (!espDevicesSaveFile(doc, error))
    return false;

  for (EspDevice &device : devices)
  {
    if (device.macAdress == mac)
      device.enable = enable;
  }
  EspDeviceState &state = devicesState[mac];
  state.status = ESP_DEVICE_STATUS::OFFLINE;
  state.paired = false;
  state.error = "";
  state.pairError = "";
  state.lastCheckMs = 0;
  stateVersion++; // il pallino compare / scompare
  return true;
}

void espDevicesSetState(const EspDeviceState &state)
{
  EspDeviceState &current = devicesState[state.macAdress];
  if (current.status != state.status)
    stateVersion++;
  String color = current.deviceColor;
  current = state;
  if (current.deviceColor.length() == 0)
    current.deviceColor = color;
}

void espDevicesUpdateColor(const String &macAdress, const String &deviceColor)
{
  if (deviceColor.length() == 0)
    return; // firmware del dispositivo senza deviceColor
  String color = deviceColorNormalize(deviceColor);
  auto it = devicesState.find(macAdress);
  if (it == devicesState.end() || it->second.deviceColor == color)
    return;

  it->second.deviceColor = color;
  for (EspDevice &device : devices)
  {
    if (device.macAdress == macAdress)
      device.color565 = colorTo565(color);
  }
  stateVersion++; // il pallino cambia colore

  // copia in espDevices.json: dopo un riavvio il pallino ha gia' il colore giusto, anche a dispositivo spento
  JsonDocument doc;
  File in = SD.open(SD_ESP_DEVICES, FILE_READ);
  if (!in)
  {
    logWarning("[Devices] " + it->second.deviceName + ": nuovo colore " + color + " non salvato (lettura da SD fallita)");
    return;
  }
  DeserializationError parseError = deserializeJson(doc, in);
  in.close();
  String error = parseError || !doc.is<JsonArray>() ? "espDevices.json errato" : "";
  bool found = false;
  if (error.length() == 0)
  {
    for (JsonObject item : doc.as<JsonArray>())
    {
      if (normalizeMac(item["macAdress"] | "") != macAdress)
        continue;
      item.remove("color"); // nome dei file precedenti
      item["deviceColor"] = color;
      found = true;
    }
    if (!found)
      error = "non trovato nel file";
    else if (doc.overflowed())
      error = "memoria insufficiente";
  }
  if (error.length() == 0 && espDevicesSaveFile(doc, error))
    logInfo("[Devices] " + it->second.deviceName + ": nuovo colore " + color);
  else
    logWarning("[Devices] " + it->second.deviceName + ": nuovo colore " + color + " non salvato (" + error + ")");
}

String espDevicesProbe(const String &ip, const char *path)
{
  int statusCode = 0;
  String body, error;
  uint32_t start = millis();
  if (!httpGet(ip, path, statusCode, body, error))
    return "ERRORE " + error;
  return "HTTP " + String(statusCode) + " in " + String(millis() - start) + "ms: " + body.substring(0, 200);
}

uint32_t espDevicesStateVersion()
{
  return stateVersion;
}

String espDevicesStateToJson()
{
  JsonDocument doc;
  JsonArray list = doc.to<JsonArray>();
  for (const auto &entry : devicesState)
  {
    const EspDeviceState &state = entry.second;
    JsonObject item = list.add<JsonObject>();
    item["deviceName"] = state.deviceName;
    item["ip"] = state.ip;
    item["macAdress"] = state.macAdress;
    item["deviceColor"] = state.deviceColor;
    item["status"] = espDeviceStatusToString(state.status);
    if (state.error.length() > 0)
      item["error"] = state.error;
    item["paired"] = state.paired;
    for (const EspDevice &device : devices)
    {
      if (device.macAdress == state.macAdress)
        item["enable"] = (bool)device.enable;
    }
    if (state.pairError.length() > 0)
      item["pairError"] = state.pairError;
  }
  String out;
  serializeJsonPretty(doc, out);
  return out;
}
