#include "WifiConnection.h"
#include "system/Log.h"
#include "display/Display.h"

#include <WiFi.h>

static WifiStatus startAp(const SettingsModel &settings)
{
  WifiStatus status;
  logInfo("[WiFi] avvio access point: " + settings.ssidAP);

  if (settings.passwordAP.length() > 0 && settings.passwordAP.length() < 8)
  {
    logWarning("[WiFi] ATTENZIONE: passwordAP deve avere almeno 8 caratteri, l'AP potrebbe non partire");
  }

  // AP + STA come nel progetto principale (lascia la possibilità di cercare reti)
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAPsetHostname(settings.deviceName.c_str());
  if (!WiFi.softAP(settings.ssidAP.c_str(), settings.passwordAP.c_str()))
  {
    logWarning("[WiFi] softAP() fallito");
  }

  status.activeMode = COMMUNICATION_MODE::AP_MODE;
  status.ssid = settings.ssidAP;
  status.ip = WiFi.softAPIP().toString();
  logInfo("[WiFi] AP attivo, IP: " + status.ip);
  return status;
}

static bool connectStation(const SettingsModel &settings, WifiStatus &status)
{
  const WifiNetworkList &networks = settings.wifiNetworks;

  WiFi.persistent(false); // piu' reti: senza, ogni tentativo riscriverebbe la flash
  WiFi.mode(WIFI_STA);
  // Niente modem sleep (risparmio energetico WiFi): con il modem sleep il C6 non riusciva a
  // comunicare direttamente con gli altri ESP32 della rete (anch'essi in modem sleep), mentre
  // dal PC funzionava. Costa qualche decina di mA in più.
  WiFi.setSleep(false);
  WiFi.setHostname(settings.deviceName.c_str());

  int connected = wifiNetworksConnect(
      networks,
      [&](size_t i)
      {
        logInfo("\n[WiFi] connessione a: " + networks[i].ssid + " (priorita' " + String(networks[i].priority) + ")");
        if (networks.size() > 1)
          displayMessage("WiFi...", "rete " + String((unsigned)(i + 1)) + " di " + String((unsigned)networks.size()));
      },
      []() { logInfoRaw("."); });
  if (connected < 0)
  {
    logWarning("\n[WiFi] nessuna rete disponibile");
    WiFi.disconnect(true);
    return false;
  }

  status.activeMode = COMMUNICATION_MODE::WIFI_MODE;
  status.ssid = networks[connected].ssid;
  status.ip = WiFi.localIP().toString();
  logInfo("\n[WiFi] connesso, IP: " + status.ip);
  return true;
}

NETWORK_STATE wifiCurrentState(const WifiStatus &status)
{
  switch (status.activeMode)
  {
  case COMMUNICATION_MODE::AP_MODE:
    return NETWORK_STATE::AP;
  case COMMUNICATION_MODE::WIFI_MODE:
    return WiFi.status() == WL_CONNECTED ? NETWORK_STATE::WIFI_CONNECTED : NETWORK_STATE::WIFI_DISCONNECTED;
  default:
    return NETWORK_STATE::OFF;
  }
}

WifiStatus wifiBegin(const SettingsModel &settings)
{
  switch (communicationModeStringToEnum(settings.communicationMode))
  {
  case COMMUNICATION_MODE::WIFI_MODE:
  {
    WifiStatus status;
    if (connectStation(settings, status))
    {
      return status;
    }
    logWarning("[WiFi] WIFI_MODE fallito: passo in AP_MODE");
    status = startAp(settings);
    status.fallbackToAp = true;
    return status;
  }

  case COMMUNICATION_MODE::AP_MODE:
    return startAp(settings);

  default:
    logWarning("[WiFi] communicationMode sconosciuta (" + settings.communicationMode + "): uso AP_MODE");
    return startAp(settings);
  }
}
