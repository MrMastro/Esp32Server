#include "DeviceSearch.h"

#include <ArduinoJson.h>
#include <SD.h>
#include <WiFi.h>
#include <vector>
#include <algorithm>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
#include <lwip/priv/tcpip_priv.h>
#include "DeviceRole.h"
#include "EspDevices.h"
#include "settings/DeviceColor.h"
#include "storage/SdStorage.h"
#include "system/ExclusiveExecution.h"
#include "system/Log.h"
#include "wireless/WirelessManager.h"

#define PRIORITY_SEARCH 1
#define STACK_SIZE_SEARCH 8192

static const int ARP_BATCH = 4;
static const uint32_t ARP_BATCH_MS = 30;
static const int ARP_ROUNDS = 2;
static const uint32_t ARP_SETTLE_MS = 1000; // ultime risposte dei dispositivi in modem sleep
static const int HELLO_ATTEMPTS = 2;
static const uint32_t HELLO_TIMEOUT_MS = 5000; // l'Esp32Server puo' impiegare alcuni secondi a rispondere
static const char *HELLO_PATH = "/api/v1/getInfoHello";

struct Host
{
  uint32_t ip; // network byte order, come IPAddress
  String mac;
};

struct FoundDevice
{
  String name, ip, mac;
  String color; // deviceColor di getInfoHello (vuoto se il firmware non lo manda)
};

static DeviceSearchStatus status;
static volatile bool running = false;
static volatile bool cancelled = false;
static volatile bool finished = false;
static bool dry = false;
static std::vector<String> hintMacs; // MAC suggeriti per l'ARP unicast (deviceSearchStart), maiuscoli

// ---------------------------------------------------------------------------
// ARP: tutto nel thread di lwIP (tcpip_api_call)
// ---------------------------------------------------------------------------

struct ArpScanCall
{
  struct tcpip_api_call_data base; // deve essere il primo campo
  uint32_t ownIp;
  uint32_t targets[ARP_BATCH];
  int targetCount;
  bool unicast;
  struct eth_addr mac;
  struct
  {
    uint32_t ip;
    struct eth_addr mac;
  } entries[ARP_TABLE_SIZE];
  int entryCount;
};

static err_t arpScanInTcpip(struct tcpip_api_call_data *data)
{
  ArpScanCall *call = (ArpScanCall *)data;
  // l'interfaccia giusta e' quella con il nostro IP (in AP_MODE non e' detto che sia quella di default)
  struct netif *netif = netif_list;
  while (netif != nullptr && netif_ip4_addr(netif)->addr != call->ownIp)
    netif = netif->next;
  if (netif == nullptr || !netif_is_up(netif))
    return ERR_IF;

  for (int i = 0; i < call->targetCount; i++)
  {
    ip4_addr_t ip;
    ip.addr = call->targets[i];
    if (call->unicast)
      espDevicesSendUnicastArp(netif, &ip, &call->mac);
    else
      etharp_request(netif, &ip);
  }

  call->entryCount = 0;
  for (size_t i = 0; i < ARP_TABLE_SIZE; i++)
  {
    ip4_addr_t *ip;
    struct netif *entryNetif;
    struct eth_addr *mac;
    if (etharp_get_entry(i, &ip, &entryNetif, &mac) && entryNetif == netif)
    {
      call->entries[call->entryCount].ip = ip->addr;
      call->entries[call->entryCount].mac = *mac;
      call->entryCount++;
    }
  }
  return ERR_OK;
}

struct ArpRemoveCall
{
  struct tcpip_api_call_data base;
  ip4_addr_t ip;
};

static err_t arpRemoveInTcpip(struct tcpip_api_call_data *data)
{
  return etharp_remove_static_entry(&((ArpRemoveCall *)data)->ip);
}

// Le voci statiche (espDevicesPrepareArp) sono vecchie e occupano la tabella, che e' di poche voci
static void removeStaticArp(const String &ip)
{
  IPAddress address;
  if (!address.fromString(ip))
    return;
  ArpRemoveCall call = {};
  call.ip.addr = (uint32_t)address;
  tcpip_api_call(arpRemoveInTcpip, &call.base);
}

struct Scan
{
  uint32_t ownIp, gateway;
  uint32_t first, count; // first in host byte order
  std::vector<Host> hosts;
};

// Invia le richieste di un gruppo (anche vuoto) e raccoglie le risposte arrivate finora
static bool arpStep(Scan &scan, uint32_t offset, int count, const struct eth_addr *mac)
{
  ArpScanCall call = {};
  call.ownIp = scan.ownIp;
  for (int i = 0; i < count; i++)
  {
    uint32_t ip = lwip_htonl(scan.first + offset + i);
    if (ip != scan.ownIp)
      call.targets[call.targetCount++] = ip;
  }
  call.unicast = mac != nullptr;
  if (mac != nullptr)
    call.mac = *mac;
  if (tcpip_api_call(arpScanInTcpip, &call.base) != ERR_OK)
    return false;

  for (int i = 0; i < call.entryCount; i++)
  {
    uint32_t ip = call.entries[i].ip;
    uint32_t host = lwip_ntohl(ip);
    if (ip == scan.ownIp || ip == scan.gateway || host < scan.first || host >= scan.first + scan.count)
      continue;
    const uint8_t *m = call.entries[i].mac.addr;
    char text[18];
    snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
    bool known = false;
    for (const Host &h : scan.hosts)
      known = known || (h.ip == ip && h.mac == text);
    if (!known)
      scan.hosts.push_back({ip, String(text)});
  }
  return true;
}

static bool hostSeen(const Scan &scan, const String &mac)
{
  for (const Host &h : scan.hosts)
  {
    if (h.mac == mac)
      return true;
  }
  return false;
}

static bool arpSweep(Scan &scan, const struct eth_addr *mac)
{
  for (uint32_t offset = 0; offset < scan.count && !cancelled; offset += ARP_BATCH)
  {
    if (!arpStep(scan, offset, (int)min<uint32_t>(ARP_BATCH, scan.count - offset), mac))
      return false;
    takeExclusiveExecution();
    status.progress = offset;
    freeExclusiveExecution();
    delay(ARP_BATCH_MS);
  }
  for (uint32_t t = 0; t < ARP_SETTLE_MS && !cancelled; t += ARP_BATCH_MS)
  {
    if (!arpStep(scan, 0, 0, nullptr))
      return false;
    delay(ARP_BATCH_MS);
  }
  return true;
}

// ---------------------------------------------------------------------------
// espDevices.json (DENTRO il lock: la SD condivide il bus con lo schermo)
// ---------------------------------------------------------------------------

static bool parseMac(const String &text, struct eth_addr &mac)
{
  unsigned int b[6];
  if (text.length() != 17 ||
      sscanf(text.c_str(), "%2x:%2x:%2x:%2x:%2x:%2x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6)
    return false;
  for (int i = 0; i < 6; i++)
    mac.addr[i] = (uint8_t)b[i];
  return true;
}

static bool mergeAndSave(const std::vector<FoundDevice> &found, String &error)
{
  JsonDocument doc;
  if (SD.exists(SD_ESP_DEVICES))
  {
    File in = SD.open(SD_ESP_DEVICES, FILE_READ);
    if (!in)
    {
      error = "lettura da SD fallita";
      return false;
    }
    DeserializationError parseError = deserializeJson(doc, in);
    in.close();
    // file illeggibile: non si tocca, si perderebbero le password
    if (parseError || !doc.is<JsonArray>())
    {
      error = "espDevices.json errato";
      return false;
    }
  }
  else
  {
    doc.to<JsonArray>();
  }

  JsonArray list = doc.as<JsonArray>();
  std::vector<bool> matched(found.size(), false);
  for (JsonObject item : list)
  {
    String mac = item["macAdress"] | "";
    mac.trim();
    mac.toUpperCase();
    bool present = false;
    for (size_t i = 0; i < found.size(); i++)
    {
      if (found[i].mac != mac)
        continue;
      present = true;
      matched[i] = true;
      String oldIp = item["ip"] | "";
      String oldName = item["deviceName"] | "";
      String oldColor = espDevicesColorOf(item);
      bool colorChanged = found[i].color.length() > 0 && found[i].color != oldColor;
      // il nome serve all'accoppiamento: se quello nel file e' vecchio il dispositivo risponde 401
      if (oldIp != found[i].ip || oldName != found[i].name || colorChanged)
      {
        status.report += "  aggiornato " + found[i].name + " (" + mac + "):";
        if (oldIp != found[i].ip)
          status.report += " ip " + oldIp + " -> " + found[i].ip;
        if (oldName != found[i].name)
          status.report += " nome " + oldName + " -> " + found[i].name;
        if (colorChanged)
          status.report += " colore " + oldColor + " -> " + found[i].color;
        status.report += "\n";
        item["ip"] = found[i].ip;
        item["deviceName"] = found[i].name;
        if (colorChanged)
        {
          item.remove("color"); // nome dei file precedenti
          item["deviceColor"] = found[i].color;
        }
        status.updated++;
      }
      else
      {
        status.report += "  invariato " + found[i].name + " (" + mac + "): " + oldIp + "\n";
      }
    }
    if (!present)
    {
      status.missing++;
      status.report += "  NON TROVATO " + String(item["deviceName"] | "") + " (" + mac + ")\n";
    }
  }
  for (size_t i = 0; i < found.size(); i++)
  {
    if (matched[i])
      continue;
    String text = found[i].name + " (" + found[i].mac + "): " + found[i].ip + "\n";
    if (list.size() >= ESP_DEVICES_MAX)
    {
      status.discarded++;
      status.report += "  lista piena, non aggiunto " + text;
      continue;
    }
    JsonObject item = list.add<JsonObject>();
    item["deviceName"] = found[i].name;
    item["ip"] = found[i].ip;
    item["macAdress"] = found[i].mac;
    item["deviceColor"] = found[i].color.length() > 0 ? found[i].color : String(DEVICE_COLOR_DEFAULT);
    item["devicePassword"] = "";
    item["enable"] = true;
    status.added++;
    status.report += "  nuovo " + text;
  }

  if (status.updated + status.added == 0 || dry)
    return true;
  if (doc.overflowed())
  {
    error = "memoria insufficiente";
    return false;
  }
  status.saved = espDevicesSaveFile(doc, error);
  return status.saved;
}

// ---------------------------------------------------------------------------
// Task
// ---------------------------------------------------------------------------

static void setPhase(SEARCH_PHASE phase, int total)
{
  takeExclusiveExecution();
  status.phase = phase;
  status.progress = 0;
  status.total = total;
  freeExclusiveExecution();
}

static bool askHello(const Host &host, FoundDevice &device)
{
  String ip = IPAddress(host.ip).toString();
  for (int attempt = 0; attempt < HELLO_ATTEMPTS && !cancelled; attempt++)
  {
    String body, error, arpError;
    int code = 0;
    espDevicesPrepareArp(ip, host.mac, arpError);
    bool answered = espDevicesHttpGet(ip, HELLO_PATH, HELLO_TIMEOUT_MS, code, body, error);
    removeStaticArp(ip);
    if (!answered)
      continue;
    JsonDocument doc;
    if (code != 200 || deserializeJson(doc, body))
      return false; // ha risposto, ma non e' un Esp32Server
    if (doc["role"] == ROLE_MASTRO_REMOTE)
      return false; // un altro telecomando: non e' un dispositivo da comandare
    struct eth_addr mac;
    device.name = doc["deviceName"] | "";
    device.mac = doc["macAdress"] | "";
    device.mac.trim();
    device.mac.toUpperCase();
    device.ip = ip; // quello a cui ha risposto
    String color = doc["deviceColor"] | "";
    device.color = color.length() > 0 ? deviceColorNormalize(color) : "";
    return device.name.length() > 0 && parseMac(device.mac, mac);
  }
  return false;
}

// Sottorete da percorrere (la nostra, al massimo un /24). false + error se non c'e' rete
static bool scanSetup(Scan &scan, String &error)
{
  bool station = WiFi.status() == WL_CONNECTED;
  IPAddress ip = station ? WiFi.localIP() : WiFi.softAPIP();
  IPAddress mask = station ? WiFi.subnetMask() : IPAddress(255, 255, 255, 0);
  if ((uint32_t)ip == 0)
  {
    error = "rete non collegata";
    return false;
  }
  scan.ownIp = (uint32_t)ip;
  scan.gateway = station ? (uint32_t)WiFi.gatewayIP() : 0;
  uint32_t hostMask = lwip_ntohl((uint32_t)mask) | 0xFFFFFF00UL; // reti piu' grandi: solo il nostro /24
  uint32_t size = ~hostMask + 1;
  if (size < 4)
  {
    error = "rete troppo piccola";
    return false;
  }
  scan.first = (lwip_ntohl(scan.ownIp) & hostMask) + 1;
  scan.count = size - 2;
  return true;
}

// false + error se fallisce; true anche se annullata
static bool runSearch(String &error)
{
  // un accoppiamento in corso tiene occupata la radio e rimette voci ARP: si aspetta che finisca
  while (wirelessManagerPairing() && !cancelled)
    delay(50);
  if (cancelled)
    return true;

  Scan scan;
  if (!scanSetup(scan, error))
    return false;

  for (const EspDevice &device : espDevicesList()) // la lista non cambia dopo l'avvio
    removeStaticArp(device.ip);

  // MAC da cercare anche in unicast: quelli della lista e quelli suggeriti (es. dall'app, che li conosce)
  std::vector<String> unicastMacs;
  for (const EspDevice &device : espDevicesList())
    unicastMacs.push_back(device.macAdress);
  for (const String &hint : hintMacs)
  {
    if (std::find(unicastMacs.begin(), unicastMacs.end(), hint) == unicastMacs.end())
      unicastMacs.push_back(hint);
  }

  for (int round = 0; round < ARP_ROUNDS && !cancelled; round++)
  {
    setPhase(SEARCH_PHASE::SCANNING, scan.count);
    bool ok = arpSweep(scan, nullptr);
    for (const String &macAdress : unicastMacs)
    {
      struct eth_addr mac;
      if (!ok || cancelled || hostSeen(scan, macAdress) || !parseMac(macAdress, mac))
        continue;
      setPhase(SEARCH_PHASE::SCANNING, scan.count);
      ok = arpSweep(scan, &mac);
    }
    if (!ok)
    {
      error = "rete non disponibile";
      return false;
    }
  }

  std::vector<FoundDevice> found;
  setPhase(SEARCH_PHASE::CHECKING, scan.hosts.size());
  for (size_t i = 0; i < scan.hosts.size() && !cancelled; i++)
  {
    FoundDevice device;
    bool ok = askHello(scan.hosts[i], device);
    for (const FoundDevice &f : found)
      ok = ok && f.mac != device.mac;
    if (ok)
      found.push_back(device);
    takeExclusiveExecution();
    status.progress = i + 1;
    status.found = found.size();
    status.report += "  host " + IPAddress(scan.hosts[i].ip).toString() + " " + scan.hosts[i].mac + " -> " +
                     (ok ? device.name : String("nessun getInfoHello valido")) + "\n";
    freeExclusiveExecution();
  }

  takeExclusiveExecution();
  bool ok = cancelled || mergeAndSave(found, error); // annullata: il file non si tocca
  freeExclusiveExecution();
  return ok;
}

static void searchTask(void *pvParameters)
{
  {
    String error;
    bool ok = runSearch(error);
    takeExclusiveExecution();
    status.error = error;
    // se il file e' gia' stato salvato la ricerca conta come conclusa, anche se annullata subito dopo
    if (cancelled && !status.saved)
      status.phase = SEARCH_PHASE::CANCELLED;
    else
      status.phase = ok ? SEARCH_PHASE::DONE : SEARCH_PHASE::FAILED;
    wirelessManagerSetPaused(false);
    running = false;
    finished = true;
    freeExclusiveExecution();
  } // gli oggetti vanno distrutti prima di vTaskDelete, che non ritorna
  vTaskDelete(NULL);
}

bool deviceSearchArpAnnounce(String &error)
{
  Scan scan;
  if (!scanSetup(scan, error))
    return false;
  for (uint32_t offset = 0; offset < scan.count; offset += ARP_BATCH)
  {
    if (!arpStep(scan, offset, (int)min<uint32_t>(ARP_BATCH, scan.count - offset), nullptr))
    {
      error = "rete non disponibile";
      return false;
    }
    delay(ARP_BATCH_MS);
  }
  return true;
}

bool deviceSearchStart(bool dryRun, bool sdAvailable, String &error, const std::vector<String> &extraMacs)
{
  if (running || finished)
  {
    error = "ricerca in corso";
    return false;
  }
  if (!sdAvailable)
  {
    error = "microSD assente";
    return false;
  }
  status = DeviceSearchStatus();
  status.phase = SEARCH_PHASE::WAITING;
  dry = dryRun;
  hintMacs.clear();
  for (String mac : extraMacs)
  {
    struct eth_addr parsed;
    mac.trim();
    mac.toUpperCase();
    if (hintMacs.size() < ESP_DEVICES_MAX && parseMac(mac, parsed))
      hintMacs.push_back(mac);
  }
  cancelled = false;
  running = true;
  wirelessManagerSetPaused(true);
  if (xTaskCreate(searchTask, "DeviceSearchTask", STACK_SIZE_SEARCH, NULL, PRIORITY_SEARCH, NULL) != pdPASS)
  {
    wirelessManagerSetPaused(false);
    running = false;
    status.phase = SEARCH_PHASE::IDLE;
    error = "memoria insufficiente";
    return false;
  }
  return true;
}

void deviceSearchCancel()
{
  if (running)
    cancelled = true;
}

const DeviceSearchStatus &deviceSearchStatus()
{
  return status;
}

bool deviceSearchTakeFinished()
{
  bool f = finished;
  finished = false;
  return f;
}
