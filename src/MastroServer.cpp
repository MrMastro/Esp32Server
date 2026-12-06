#include "MastroServer.h"
#include <ArduinoOTA.h>

MastroServer mastroServer;

// Stato OTA (statico: mastroServer viene ricreato per copia in setup_communication)
static std::function<void()> otaStartHook = nullptr;
static std::function<void()> otaStopHook = nullptr;
static volatile bool otaInProgress = false;
static bool otaPrevWifiSleep = true;

void MastroServer::setOtaHooks(std::function<void()> onStart, std::function<void()> onStop)
{
    otaStartHook = onStart;
    otaStopHook = onStop;
}

bool MastroServer::isOtaInProgress()
{
    return otaInProgress;
}

// Durante l'OTA il server risponde 503 a tutto, senza arrivare ai controller (comandi, effetti, accoppiamento).
// Va aggiunto prima di ogni altro handler: vince il primo che accetta la richiesta.
class OtaGuardHandler : public AsyncWebHandler
{
public:
    bool canHandle(AsyncWebServerRequest *request) override { return otaInProgress; }
    void handleRequest(AsyncWebServerRequest *request) override
    {
        request->send(503, "application/json", "{\"status\":\"error\",\"message\":\"aggiornamento OTA in corso\"}");
    }
};
// DNSServer dnsServer;

// Nome di rete (hostname DHCP, quello che mostrano router e antivirus) dal deviceName, come fa il MastroRemote.
// Ammessi solo lettere, cifre e '-': gli altri caratteri diventano '-' ("Mastro Device_1" -> "Mastro-Device-1").
// Senza, il core usa "esp32-" + parte del MAC.
static String networkHostnameFromDeviceName(const String &deviceName)
{
    String name;
    for (size_t i = 0; i < deviceName.length() && name.length() < 32; i++)
    {
        char c = deviceName[i];
        if (isalnum((unsigned char)c))
            name += c;
        else if (name.length() > 0 && !name.endsWith("-"))
            name += '-';
    }
    while (name.endsWith("-"))
        name.remove(name.length() - 1);
    return name.length() > 0 ? name : String("MastroDevice");
}

MastroServer::MastroServer()
{
    pointWebServer = nullptr;
    serverActive = false;
    isActiveIndicatorLed = false;
    ledIndicatorMode = false;
    littleFSAvaible = false;
    debug = false;
    wifiCommunicationMode = "off";
}

// mode:
// Ap= access point
// WIFI = wirless connect to your wifi
MastroServer::MastroServer(AsyncWebServer *webServer, String mode, const WifiNetworkList &wifiNetworks, String ssidAP, String passwordAP, String deviceName, String devicePassword, boolean debugMode, int ledPin)
{
    MastroServer();
    pointWebServer = webServer;
    debug = debugMode;
    this->deviceName = deviceName;
    logInfo("\n");

    initLittleFs();

    if (ledPin != -1)
    {
        ledIndicatorMode = true;
        ledPinIndicator = ledPin;
    }
    else
    {
        logInfoln("Led indicator disabled");
    }

    // Wait Indicator
    // welcomeWaitLedBlink();

    logInfo("\n");

    if (mode != "AP")
    {
        boolean successWifi = initWIFI(wifiNetworks);
        if (!successWifi)
        {
            logInfo("\n");
            logInfoln("No WiFi network available. Connecting in Access point mode");
            initAP(ssidAP, passwordAP);
            // in AP resta il tentativo sulla rete principale: se torna, il dispositivo e' raggiungibile anche da li'
            if (!wifiNetworks.empty())
            {
                const WifiNetwork &first = wifiNetworks.front();
                WiFi.begin(first.ssid.c_str(), first.password.length() > 0 ? first.password.c_str() : nullptr);
            }
        }
    }
    else
    {
        initAP(ssidAP, passwordAP);
    }
    delay(200);

    //init default route
    logInfoln("Set Route");
    webServer->addHandler(new OtaGuardHandler());
    setRoutes();
    //beginListFiles("/www");

    //Init web server
    logInfoln("Starting web server...");
    webServer->begin();
    logInfoln("HTTP server started");
    serverActive = true;
}

boolean MastroServer::initWIFI(const WifiNetworkList &wifiNetworks)
{
    logInfoln("init WIFI mode");

    WiFi.persistent(false); // piu' reti: senza, ogni tentativo riscriverebbe la flash
    // prima della connessione: il nome va al router nella richiesta DHCP
    WiFi.setHostname(networkHostnameFromDeviceName(deviceName).c_str());
    WiFi.mode(WIFI_STA);
    wifiCommunicationMode = "WIFI_STA";

    int connected = wifiNetworksConnect(
        wifiNetworks,
        [&](size_t i)
        { logInfoln("Try to connected to " + wifiNetworks[i].ssid + " (priority " + String(wifiNetworks[i].priority) + ")"); },
        [&]()
        {
            logInfo(".");
            activeIndicatorLed(true, true);
        });
    if (connected < 0)
    {
        return false;
    }
    logInfoln("Connected to " + wifiNetworks[connected].ssid);

    // Success
    logInfoln("IP address: ");
    ip = WiFi.localIP().toString();
    logInfoln(ip);
    activeIndicatorLed(false, false);
    return true;
}

void MastroServer::initAP(String ssid, String password)
{
    logInfoln("init AP mode");
    WiFi.setHostname(networkHostnameFromDeviceName(deviceName).c_str()); // per il tentativo sulla rete principale
    WiFi.mode(WIFI_AP_STA);
    wifiCommunicationMode = "WIFI_AP_STA";
    WiFi.softAPsetHostname(networkHostnameFromDeviceName(deviceName).c_str());
    WiFi.softAP(ssid, password);
    // dnsServer.start(53, "*", WiFi.softAPIP());
    //  Print the AP IP address to the serial monitor
    logInfoln("AP IP address: ");
    ip = WiFi.softAPIP().toString();
    logInfoln(ip);
    // Configure the captive portal behavior
    // WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
    activeIndicatorLed(true, false);
}

void MastroServer::initLittleFs()
{
    logInfo("Prepared littleFs");
    if (!LittleFS.begin())
    {
        littleFSAvaible = false;
        logInfoln("An Error has occurred while mounting SPIFFS (read file in rom)");
        logInfoln("Try go into /update elegant ota set ota mode littleFs / SPIFFS and upload FileSystem image (littlefs.bin)");
    }
    else
    {
        littleFSAvaible = true;
    }
}

boolean MastroServer::isAvaible()
{
    return serverActive;
}

AsyncWebServer *MastroServer::getWebServer()
{
    return pointWebServer;
}

void MastroServer::handleOta()
{
    if(isAvaible()){
        ArduinoOTA.handle();
    }
}

String MastroServer::getName()
{
    return deviceName;
}

String MastroServer::getIp()
{
    if(isAvaible()){
        return ip;        
    }
    else return "Server not connected";

}

String MastroServer::getMacAdress()
{
    if(isAvaible()){
        return WiFi.macAddress();
    }
    else return "Server not connected";
}

String MastroServer::getWifiCommunicationMode()
{
    return wifiCommunicationMode;
}

String MastroServer::splitIpHost(String ip)
{
    int index = ip.lastIndexOf("\\");

    // Get the length of the "My_S" string.
    int length = ip.length();

    // Use `substring()` function to extract a substring from "My_S" starting from the last newline character up to the end of the string.
    return ip.substring(index, length);
}

boolean MastroServer::activeIndicatorLed(bool active, bool toggle)
{
    if (ledIndicatorMode == false)
    {
        return isActiveIndicatorLed;
    }

    delay(50);
    if (toggle)
    {
        if (isActiveIndicatorLed)
        {
            digitalWrite(ledPinIndicator, LOW);
        }
        else
        {
            digitalWrite(ledPinIndicator, HIGH);
        }
        isActiveIndicatorLed = !isActiveIndicatorLed;
    }
    else if (active)
    {
        digitalWrite(ledPinIndicator, HIGH); // Accendi il LED
        isActiveIndicatorLed = true;
    }
    else
    {
        digitalWrite(ledPinIndicator, LOW); // Spegni il LED
        isActiveIndicatorLed = false;
    }
    delay(100);
    return isActiveIndicatorLed;
}

void MastroServer::welcomeWaitLedBlink()
{
    if (ledIndicatorMode)
    {
        for (int i = 0; i < 10; i++)
        {
            delay(100);
            Serial.print(".");
            activeIndicatorLed(true, true);
        }
    }
}

void MastroServer::beginListFiles(String path)
{
    if (littleFSAvaible)
    {
        logInfoln("Listing absolute file");
        logInfoln("Add api /favicon.ico - getting: /www/assets/img/favicon.png");
        if (LittleFS.exists("/www/assets/img/favicon.png"))
        {
            pointWebServer->on("/favicon.ico", HTTP_GET, [](AsyncWebServerRequest *request)
                               { request->send(LittleFS, "/www/assets/img/favicon.ico", String(), false); });
        }
        else
        {
            logInfoln("Warning: /www/assets/img/favicon.png dosen't exist");
        }

        logInfoln("Listing files in: " + path);
        fs::File root = LittleFS.open(path);
        listFiles(root, path);
    }
    else
    {
        logInfoln("Can't preparated www api for get pages (littelFs don't ready)");
    }
}

void MastroServer::listFiles(fs::File root, String path)
{

    for (fs::File file = root.openNextFile(); file != File(); file = root.openNextFile())
    {

        if (!file.isDirectory())
        {
            logInfoln("is a file: ");
            logInfoln(file.name());
            logInfoln(" - Add api ");
            setRouteSystem(path, String(file.name()));
        }
        else
        {
            // Serial.print("is a directory: ");
            // Serial.print(file.name());
            // Serial.println(" - Analizing directory");
            listFiles(file, path + "/" + String(file.name()));
        }
    }
}

void MastroServer::setRouteSystem(String path, String resource)
{
    boolean apiRedirected = false;
    String resourcePath = path + "/" + resource;
    String apiPath = path + "/" + resource;
    if (resource.endsWith(".html"))
    {
        String pathNotModified = resourcePath;
        int index = resource.lastIndexOf(".html");
        resource = resource.substring(0, index);
        apiPath = path + "/" + resource;
        pointWebServer->on(pathNotModified.c_str(), HTTP_GET, [apiPath](AsyncWebServerRequest *request)
                           { request->redirect(apiPath); });
    }

    // if for redirect on web commented for now
    // if (resource.endsWith("bootstrap.min.css"))
    // {
    //     apiRedirected = true;
    //     String bootStraptWeb = "https://cdn.jsdelivr.net/npm/bootstrap@5.3.3/dist/css/bootstrap.min.css";
    //     Serial.println(String("" + apiPath + " - getting: redirected on web - " + bootStraptWeb));
    //     webServer.on(apiPath.c_str(), HTTP_GET, [bootStraptWeb](AsyncWebServerRequest *request)
    //             {
    //                 //
    //                 request->redirect(bootStraptWeb);
    //                 //
    //             });
    // }

    if (!apiRedirected)
    {
        logInfoln(String("" + apiPath + " - getting: " + resourcePath));
        pointWebServer->on(apiPath.c_str(), HTTP_GET, [resourcePath](AsyncWebServerRequest *request)
                           {
                               //
                               request->send(LittleFS, resourcePath, String(), false);
                               //
                           });
    }
}

void MastroServer::initOta(String deviceName, String devicePassword)
{
    // Port defaults to 3232
    ArduinoOTA.setPort(3232);
    ArduinoOTA.setHostname(deviceName.c_str());
    ArduinoOTA.setPassword(devicePassword.c_str());

    // Password can be set with it's md5 value as well
    // MD5(admin) = 21232f297a57a5a743894a0e4a801fc3
    // ArduinoOTA.setPasswordHash("21232f297a57a5a743894a0e4a801fc3");

    ArduinoOTA
        .onStart([]()
                 {
      otaInProgress = true;
      // Modem sleep spento durante l'OTA: con il sleep attivo la radio si sveglia
      // solo ai beacon (~100 ms) e il trasferimento TCP diventa lentissimo / va in timeout
      otaPrevWifiSleep = WiFi.getSleep();
      // prima si ferma chi usa la radio (ESP-NOW), che altrimenti potrebbe rimettere il modem sleep
      if (otaStartHook) otaStartHook();
      WiFi.setSleep(false);

      String type;
      if (ArduinoOTA.getCommand() == U_FLASH)
        type = "sketch";
      else // U_SPIFFS
        type = "filesystem";

      // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
      Serial.println("Start updating " + type); })
        .onEnd([]()
               { Serial.println("\nOTA end, rebooting"); })
        .onProgress([](unsigned int progress, unsigned int total)
                    {
      // stampa solo ogni 10%: la seriale a ogni blocco rallentava il trasferimento
      static unsigned int lastStep = 101;
      unsigned int pct = total ? (unsigned int)((uint64_t)progress * 100 / total) : 0;
      unsigned int step = pct / 10;
      if (step != lastStep) { lastStep = step; Serial.printf("OTA progress: %u%%\n", step * 10); } })
        .onError([](ota_error_t error)
                 {
      // errore prima dell'inizio (password, spazio): niente e' stato messo in pausa, niente da ripristinare
      if (otaInProgress)
      {
        WiFi.setSleep(otaPrevWifiSleep);
        if (otaStopHook) otaStopHook();
        otaInProgress = false;
      }
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
      else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
      else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
      else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
      else if (error == OTA_END_ERROR) Serial.println("End Failed"); });
    ArduinoOTA.begin();
}

// void MastroServer::initElegantOta(String deviceName, String devicePassword)
// {
    // ElegantOTA.begin(&webServer, deviceName.c_str(), devicePassword.c_str());
// }

void MastroServer::setRoutes()
{
    String scopeHost = getName();
    pointWebServer->on("/text", HTTP_GET, [](AsyncWebServerRequest *request)
                       { request->send(200, "text", "Hi! I am ESP32 :)"); });

    /*------------------------------------------ Deprecated area (use web app ) -----------------------------
    // New root
    webServer.on("/", HTTP_GET, [scopeHost](AsyncWebServerRequest *request)
                 { request->redirect("/www/control"); });

    // Api to get control web page
    webServer.on("/control", HTTP_GET, [](AsyncWebServerRequest *request)
                 { request->redirect("/www/control"); });
    --------------------------------------------------------------------------------------------------------*/
}

void MastroServer::setCustomApi(const char *uri, WebRequestMethodComposite method, ArRequestHandlerFunction onRequest)
{
    delay(50);
    pointWebServer->on(uri, method, onRequest);
}

void MastroServer::setCustomApi(const char *uri, WebRequestMethodComposite method, ArBodyHandlerFunction onRequest)
{
    delay(50);
    pointWebServer->on(uri, method, [](AsyncWebServerRequest *request) {}).onBody(onRequest);
}

void MastroServer::setCustomApi(const char *uri, WebRequestMethodComposite method, ArRequestHandlerFunction onRequest, ArBodyHandlerFunction onBody)
{
    delay(50);
    pointWebServer->on(uri, method, onRequest, nullptr, onBody);
}

String processor(const String &var)
{
    Serial.println(var);
    if (var == "HOST_NAME")
    {
        return ""; // mastroServer.getName();
    }
    return String();
}

void MastroServer::logInfoln(String msg)
{
    if (debug)
    {
        String log = "[ LOG - MastroServer ] {msg}";
        log.replace("{msg}", msg);
        differentSerialprintln(log, "\033[32m", &Serial);
    }
}

void MastroServer::logInfo(String msg)
{
    if (debug)
    {
        String log = "{msg}";
        log.replace("{msg}", msg);
        differentSerialprint(log, "\033[32m", &Serial);
        // differentSerialprint(log, "\033[32m", &Serial, nullptr);
    }
}
