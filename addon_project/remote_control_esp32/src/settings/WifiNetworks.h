#ifndef WIFI_NETWORKS_H
#define WIFI_NETWORKS_H

// Lista delle reti WiFi conosciute, nella configurazione:
//   "wifiNetworks": [ { "ssid": "...", "password": "...", "priority": 1 }, ... ]
// priority 1 = la prima da provare, poi 2, 3... Password vuota = rete aperta.
//
// STESSO FILE nei due progetti (tenerli allineati):
//   - MastroDevice: src/models/settingModel/WifiNetworks.h
//   - MastroRemote: addon_project/remote_control_esp32/src/settings/WifiNetworks.h

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <algorithm>
#include <functional>
#include <vector>

struct WifiNetwork
{
    String ssid;
    String password;
    int priority = 1;
};

typedef std::vector<WifiNetwork> WifiNetworkList;

static const size_t WIFI_NETWORKS_MAX = 10;
static const uint32_t WIFI_NETWORK_TIMEOUT_MS = 10000; // tentativo massimo per ogni rete
static const uint32_t WIFI_NETWORK_ABSENT_MS = 6000;   // rete non trovata: si passa prima alla successiva

// Controlla il valore di "wifiNetworks". Ritorna "" se valido, altrimenti l'errore.
inline String wifiNetworksValidate(JsonVariantConst value)
{
    if (!value.is<JsonArrayConst>())
        return "wifiNetworks deve essere una lista";
    JsonArrayConst list = value.as<JsonArrayConst>();
    if (list.size() > WIFI_NETWORKS_MAX)
        return String("al massimo ") + WIFI_NETWORKS_MAX + " reti WiFi";
    std::vector<String> names;
    std::vector<int> priorities;
    for (JsonVariantConst item : list)
    {
        if (!item["ssid"].is<const char *>() || !item["password"].is<const char *>() || !item["priority"].is<int>())
            return "rete WiFi: servono ssid, password e priority";
        String ssid = item["ssid"].as<String>();
        size_t passwordLength = item["password"].as<String>().length();
        int priority = item["priority"];
        if (ssid.length() < 1 || ssid.length() > 32)
            return "rete WiFi: ssid deve avere da 1 a 32 caratteri";
        if (passwordLength != 0 && (passwordLength < 8 || passwordLength > 63))
            return "rete WiFi " + ssid + ": password vuota o da 8 a 63 caratteri";
        if (priority < 1 || std::find(priorities.begin(), priorities.end(), priority) != priorities.end())
            return "rete WiFi " + ssid + ": priority deve essere maggiore di 0 e non ripetuta";
        if (std::find(names.begin(), names.end(), ssid) != names.end())
            return "rete WiFi " + ssid + " ripetuta";
        names.push_back(ssid);
        priorities.push_back(priority);
    }
    return "";
}

// Legge la lista, ordinata per priorita'. Le configurazioni precedenti avevano una sola rete
// (ssidWIFI / passwordWIFI): diventa la prima della lista. false se non c'e' ne' l'una ne' l'altra.
inline bool wifiNetworksFromJson(JsonVariantConst doc, WifiNetworkList &networks)
{
    if (doc["wifiNetworks"].is<JsonArrayConst>())
    {
        networks.clear();
        for (JsonVariantConst item : doc["wifiNetworks"].as<JsonArrayConst>())
        {
            WifiNetwork network;
            network.ssid = item["ssid"] | "";
            network.password = item["password"] | "";
            network.priority = item["priority"] | (int)WIFI_NETWORKS_MAX;
            if (network.ssid.length() > 0 && networks.size() < WIFI_NETWORKS_MAX)
                networks.push_back(network);
        }
        std::stable_sort(networks.begin(), networks.end(),
                         [](const WifiNetwork &a, const WifiNetwork &b) { return a.priority < b.priority; });
        return true;
    }
    if (doc["ssidWIFI"].is<const char *>())
    {
        WifiNetwork network;
        network.ssid = doc["ssidWIFI"].as<String>();
        network.password = doc["passwordWIFI"] | "";
        networks.clear();
        if (network.ssid.length() > 0)
            networks.push_back(network);
        return true;
    }
    return false;
}

inline void wifiNetworksToJson(const WifiNetworkList &networks, JsonArray list)
{
    for (const WifiNetwork &network : networks)
    {
        JsonObject item = list.add<JsonObject>();
        item["ssid"] = network.ssid;
        item["password"] = network.password;
        item["priority"] = network.priority;
    }
}

// Prova le reti in ordine di priorita' (WiFi.mode gia' impostato). Ritorna l'indice di quella a cui si e'
// collegato, -1 se nessuna: chi chiama passa in AP. onAttempt: inizio di ogni tentativo; onTick: durante l'attesa.
inline int wifiNetworksConnect(const WifiNetworkList &networks, std::function<void(size_t)> onAttempt,
                               std::function<void()> onTick)
{
    // Rete non trovata: si guarda l'evento, perche' WiFi.status() viene sovrascritto dalla riconnessione automatica
    static volatile bool notFound;
    wifi_event_id_t eventId = WiFi.onEvent(
        [](arduino_event_id_t event, arduino_event_info_t info)
        {
            if (info.wifi_sta_disconnected.reason == WIFI_REASON_NO_AP_FOUND)
                notFound = true;
        },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    int connected = -1;
    for (size_t i = 0; i < networks.size() && connected < 0; i++)
    {
        if (onAttempt)
            onAttempt(i);
        const WifiNetwork &network = networks[i];
        WiFi.begin(network.ssid.c_str(), network.password.length() > 0 ? network.password.c_str() : nullptr);
        notFound = false;
        uint32_t start = millis();
        while (millis() - start < WIFI_NETWORK_TIMEOUT_MS)
        {
            if (WiFi.status() == WL_CONNECTED)
            {
                connected = i;
                break;
            }
            if (networks.size() > 1 && notFound && millis() - start >= WIFI_NETWORK_ABSENT_MS)
                break;
            delay(100);
            if (onTick)
                onTick();
        }
        if (connected >= 0)
            break;
        WiFi.disconnect();
        delay(200); // l'evento di disconnessione deve arrivare prima del tentativo successivo
    }
    WiFi.removeEvent(eventId);
    return connected;
}

#endif // WIFI_NETWORKS_H
