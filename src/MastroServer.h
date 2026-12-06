#ifndef MastroServer_h
#define MastroServer_h
#define DEPRECATED __attribute__((deprecated))

#include <functional>
#include <ArduinoJson.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include "utils/SerialSimple.h"
#include "constants/Constants.h"
#include "models/settingModel/WifiNetworks.h"



class MastroServer
{
public:
    MastroServer();
    MastroServer(AsyncWebServer* webServer, String mode, const WifiNetworkList &wifiNetworks, String ssidAP, String passwordAP, String deviceName, String devicePassword, boolean debug, int ledPin = -1); // Costruttore
    // Avvia ArduinoOTA: chiamato solo se "ota_upload": true in settings.json
    void initOta(String deviceName, String devicePassword);
    void handleOta();
    // Hook chiamati a inizio OTA e in caso di errore (es. per sospendere gli effetti LED)
    static void setOtaHooks(std::function<void()> onStart, std::function<void()> onStop);
    static bool isOtaInProgress();
    String getName();
    String getIp();
    String getMacAdress();
    String getWifiCommunicationMode();
    void setCustomApi(const char *uri, WebRequestMethodComposite method, ArRequestHandlerFunction onRequest);
    void setCustomApi(const char *uri, WebRequestMethodComposite method, ArBodyHandlerFunction onRequest);
    // onBody riceve il body (se c'e'), onRequest viene chiamata sempre a richiesta completa e invia la risposta
    void setCustomApi(const char *uri, WebRequestMethodComposite method, ArRequestHandlerFunction onRequest, ArBodyHandlerFunction onBody);
    boolean isAvaible();
    AsyncWebServer* getWebServer();
private:
    AsyncWebServer* pointWebServer;
    bool ledIndicatorMode;
    int ledPinIndicator;
    bool serverActive;
    bool isActiveIndicatorLed;
    bool littleFSAvaible;
    String wifiCommunicationMode;
    String ip;
    String deviceName;
    boolean debug;
    void setRoutes();
    String splitIpHost(String ip);
    boolean initWIFI(const WifiNetworkList &wifiNetworks);
    void initAP(String ssid, String password);
    void initLittleFs();
    bool activeIndicatorLed(bool active, bool toggle);
    void welcomeWaitLedBlink();
    void beginListFiles(String path);
    void listFiles(fs::File file, String path);
    void setRouteSystem(String path, String resource);
    void logInfoln(String msg);
    void logInfo(String msg);
};

String processor(const String& var);

extern MastroServer mastroServer;

#endif