#include "Main.h"

boolean AP_MODE_PAUSE_LED = false;
int ledPin = 2;
SettingsModel s;
LedPresetListModel ledPresets;

AsyncWebServer webServer(80);
#ifndef EXCLUDE_BLUETOOTH
BluetoothSerial SerialBT;
#endif

// Deprecated: MastroLed myRgbStript; // LEDStripDriver(Din: 19, Cin: 18);
NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> *ws2811Matrix = nullptr;
NeoPixelBus<NeoBrgFeature, Neo800KbpsMethod> *ws2811Strip = nullptr;
LEDStripDriver *rgbStrip = nullptr;
DriverLed *myDriver;

CommandService commandService;
SettingService settingService;
LedService ledService;
InfoService infoService;
SerialService serialService;
FileManagerService fileManagerService;

// AsyncWebServer server(80);
//  ################################################################################ //
//                               Setup and Loop Method                               //
//  ################################################################################ //

// other baud rate: 115200
// baud rate: 9600

// Definizione delle priorità
#define PRIORITY_SERVER               (configMAX_PRIORITIES - 3)
#define PRIORITY_BLUETOOTH_SERVER     (configMAX_PRIORITIES - 3)
#define PRIORITY_LED_EFFECTS          (configMAX_PRIORITIES - 6)
#define PRIORITY_DELAYED_TASK         (configMAX_PRIORITIES - 7)
#define PRIORITY_SERIAL               (configMAX_PRIORITIES - 10)
#define PRIORITY_REMOTE_WIRELESS      (configMAX_PRIORITIES - 6)
#define PRIORITY_OTA                  (configMAX_PRIORITIES - 10)

#define STACK_SIZE_SERVER             8192
#define STACK_SIZE_BLUETOOTH_SERVER   8192
#define STACK_SIZE_LED_EFFECTS        4096
#define STACK_SIZE_DELAYED_TASK       4096
#define STACK_SIZE_SERIAL             8192
#define STACK_SIZE_REMOTE_WIRELESS    4096
#define STACK_SIZE_OTA                8192

// #define STACK_SIZE_SERVER             10000
// #define STACK_SIZE_BLUETOOTH_SERVER   10000
// #define STACK_SIZE_LED_EFFECTS        10000
// #define STACK_SIZE_DELAYED_TASK       10000
// #define STACK_SIZE_SERIAL             10000



void setup_communication(SettingsModel sm)
{
  serialService.logInfoln("setup_communication method", "MAIN");
  boolean unknonwMode = false;
  boolean defaultMode = false;

  // Task for serial COM
  serialService.logInfoln("Create SerialCableTaskExecution for comunicate with serial com", "MAIN");
  xTaskCreate(serialCableTask, "SerialCableTaskExecution", STACK_SIZE_SERIAL, NULL, PRIORITY_SERIAL, NULL);

  // Task for communication
  COMMUNICATION_MODE mode = communicationModeStringToEnum(sm.communicationMode);
  switch (mode)
  {

  case COMMUNICATION_MODE::AP_MODE:
    serialService.logInfoln("Communication mode is AP, init AP web Server", "MAIN");
    mastroServer = MastroServer(&webServer, "AP", sm.wifiNetworks, sm.ssidAP, sm.passwordAP, sm.deviceName, sm.devicePassword, sm.debug, ledPin);
    AP_MODE_PAUSE_LED = true;
    initRoutes(mastroServer);
    infoWebServer();
    break;

  case COMMUNICATION_MODE::WIFI_MODE:
    serialService.logInfoln("Communication mode is WIFI, init WIFI web Server", "MAIN");
    mastroServer = MastroServer(&webServer, "WIFI", sm.wifiNetworks, sm.ssidAP, sm.passwordAP, sm.deviceName, sm.devicePassword, sm.debug, ledPin);
    initRoutes(mastroServer);
    infoWebServer();
    break;

  case COMMUNICATION_MODE::BLUETOOTH_MODE:
#ifdef EXCLUDE_BLUETOOTH
    // Bluetooth excluded from this build (build flag EXCLUDE_BLUETOOTH): fall back to AP mode
    serialService.logWarning("Communication mode is BLUETOOTH but Bluetooth is excluded from this firmware (EXCLUDE_BLUETOOTH): falling back to AP mode", "MAIN", "setup_communication");
    mastroServer = MastroServer(&webServer, "AP", sm.wifiNetworks, sm.ssidAP, sm.passwordAP, sm.deviceName, sm.devicePassword, sm.debug, ledPin);
    AP_MODE_PAUSE_LED = true;
    initRoutes(mastroServer);
    infoWebServer();
#else
    serialService.logInfoln("Communication mode is BLUETOOTH, init Bluetooth and Bluetooth Serial", "MAIN");
    serialService.initSerialBtBegin(sm.deviceName, &SerialBT);
    xTaskCreate(serialBtTask, "SerialBluetoothTaskExecution", STACK_SIZE_BLUETOOTH_SERVER, NULL, PRIORITY_BLUETOOTH_SERVER, NULL);
#endif
    break;

  // Case WIP or Defaults
  case COMMUNICATION_MODE::UNKNOWN_MODE:
    serialService.logWarning("Communication mode is UNKNOWN", "MAIN", "setup_communication");
    defaultMode = true;
    unknonwMode = true;
    break;
  case COMMUNICATION_MODE::HYBRID_BLUETOOTH_AP:
    serialService.logWarning("Communication mode is HYBRID_BLUETOOTH_AP, this communication is yet as WIP", "MAIN", "setup_communication");
    delay(1000);
    mastroServer = MastroServer(&webServer, "AP", sm.wifiNetworks, sm.ssidAP, sm.passwordAP, sm.deviceName, sm.devicePassword, sm.debug, ledPin);
    initRoutes(mastroServer);
    infoWebServer();
    defaultMode = true;
    unknonwMode = false;
    break;
  case COMMUNICATION_MODE::HYBRID_BLUETOOTH_WIFI:
    serialService.logWarning("Communication mode is HYBRID_BLUETOOTH_WIFI, this communication is yet as WIP", "MAIN", "setup_communication");
    delay(1000);
    mastroServer = MastroServer(&webServer, "WIFI", sm.wifiNetworks, sm.ssidAP, sm.passwordAP, sm.deviceName, sm.devicePassword, sm.debug, ledPin);
    initRoutes(mastroServer);
    infoWebServer();
    defaultMode = true;
    unknonwMode = false;
    break;
  default:
    defaultMode = true;
    unknonwMode = true;
    break;
  }
  if (defaultMode)
  {
    if (unknonwMode)
    {
      serialService.logWarning("the mode passing is unknown. Loading ap mode as default", "MAIN", "setup_communication");
      mastroServer = MastroServer(&webServer, "AP", sm.wifiNetworks, sm.ssidAP, sm.passwordAP, sm.deviceName, sm.devicePassword, sm.debug, ledPin);
      initRoutes(mastroServer);
      infoWebServer();
    }
    else
    {
      serialService.logWarning("Hybrid Communcation isn't yet avaible in this version (WIP).", "MAIN", "setup_communication");
    }
  }
}

void infoWebServer()
{

  if (!mastroServer.isAvaible())
  {
    serialService.logError("Server not initializated", "MAIN", "setup_webServer");
    return;
  }

  Serial.println("\n");
  Serial.println("SERVER MODE: " + mastroServer.getWifiCommunicationMode());
  Serial.println("IP: " + infoService.getIp());
}

void initServices(HardwareSerial *serialPointer)
{
  serialService.attachSerial(&Serial);
  serialService.logInfoln("Service init", "MAIN");
  servicesCollector.addService(&serialService, "SerialService");
  servicesCollector.addService(&fileManagerService, "fileManagerService");
  servicesCollector.addService(&settingService, "SettingService");

  //Load main settings
  settingService.loadSettings(SETTINGS_FILE_LOCATION_PATH);
  s = settingService.getSettings();
  serialService.setSettings(&s);
  
  //Load effect presets
  // (assenti su una scheda nuova senza immagine LittleFS: si crea il file con la lista vuota, i preset si
  // aggiungono dall'app)
  if (!fileManagerService.fileExists(PRESETS_EFFECT_FILE_LOCATION_PATH))
  {
    serialService.logWarning("effectPreset.json non trovato: creo la lista dei preset vuota", "MAIN", "initServices");
    String emptyPresets = "[]";
    fileManagerService.writeFile(PRESETS_EFFECT_FILE_LOCATION_PATH, emptyPresets, true);
  }
  String dataLedPreset = fileManagerService.getFileData(PRESETS_EFFECT_FILE_LOCATION_PATH);
  if (!dataLedPreset.isEmpty())
    ledPresets.fromJson(dataLedPreset);
  settingService.setPresets(&ledPresets);

  // init LedService
  if(s.ledSettings.enableStripRgb){
    rgbStrip = new LEDStripDriver(s.ledSettings.pinLedDinRgb, s.ledSettings.pinLedCinRgb);
  }

  if(s.ledSettings.enableStripWs2811){
    ws2811Strip = new NeoPixelBus<NeoBrgFeature, Neo800KbpsMethod>(s.ledSettings.numLedWs2811, s.ledSettings.pinLedWs2811);
  }

  if(s.ledSettings.enableStripWs2811Matrix){
    ws2811Matrix = new NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod>(s.ledSettings.numLedWs2811Matrix, s.ledSettings.pinLedWs2811Matrix);
  }

  myDriver = new DriverLed(ws2811Matrix, ws2811Strip, rgbStrip);
  ledService = LedService(myDriver, s.ledSettings.enableStripRgb, s.ledSettings.enableStripWs2811, s.ledSettings.enableStripWs2811Matrix);
  ledService.setSavedCalibration(TYPE_STRIP::WS2811, s.ledSettings.calibrationWs2811);
  ledService.setSavedCalibration(TYPE_STRIP::WS2811_MATRIX, s.ledSettings.calibrationWs2811Matrix);

  servicesCollector.attachServer(&mastroServer);
  servicesCollector.addService(&commandService, "CommandService", &s);
  servicesCollector.addService(&ledService, "LedService", &s);
  servicesCollector.addService(&infoService, "InfoService", &s);

  //  Attach pin
  serialService.logInfoln("Attach pin", "MAIN");
  servicesCollector.getService("LedService")->attachPin({ledPin});
}

// Procedura di benvenuto ("@welcome" sulla seriale nel primo secondo): l'App Android legge e
// riscrive tutta la configurazione via seriale. Strisce spente, LED di stato lampeggiante,
// nessun server/OTA/joystick/wireless. Vedi welcome/WelcomeMode.h
static void runWelcomeMode()
{
  serialService.logInfoln("Welcome procedure (first configuration via serial)", "MAIN");
  WelcomeCallbacks callbacks;
  callbacks.currentSettings = []() { return settingService.getSettings().toJson(); };
  // stessi controlli di saveSettings via HTTP
  callbacks.save = [](const String &json, SettingsModel &saved) -> String
  {
    SettingsModel model;
    if (!model.fromJson(json))
      return String("Errore Serializzazione");
    String error = validateSettings(model);
    if (!error.isEmpty())
      return error;
    if (!settingService.saveSettings(SETTINGS_FILE_LOCATION_PATH, model))
      return String("Errore di salvataggio");
    saved = model;
    return String();
  };
  welcomeModeRun(Serial, callbacks, ledPin);
}

// Modalita' file (comandi microsd / fileremote): solo WiFi + WebDAV sulla flash + seriale + comandi ritardati.
// Il LED di stato resta acceso fisso per riconoscerla senza seriale.
static void runFileMode()
{
  fileModeRun(s.communicationMode, s.wifiNetworks, s.ssidAP, s.passwordAP, s.deviceName);
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, HIGH);
  xTaskCreate(serialCableTask, "SerialCableTaskExecution", STACK_SIZE_SERIAL, NULL, PRIORITY_SERIAL, NULL);
  xTaskCreate(commandDelayedTask, "commandDelayedTaskExecution", STACK_SIZE_DELAYED_TASK, NULL, PRIORITY_DELAYED_TASK, NULL);
}

void setup(void)
{
  // la procedura di benvenuto riceve la configurazione intera in una riga (fino a qualche KB)
  Serial.setRxBufferSize(WELCOME_SERIAL_RX_BUFFER);
  Serial.begin(115200);
  // richiesta di modalita' file (microsd / fileremote): letta e cancellata subito, vale per un solo avvio
  bool fileModeRequested = fileModeConsumeRequest();
  Serial.println("\n");
  Serial.println("Started");
  delay(10);
  Serial.print("\n");
  initServices(&Serial);
  delay(10);

  // Al posto del vecchio delay(1000): per 1 s si ascolta la seriale e, se arriva "@welcome",
  // si entra nella procedura di benvenuto (prima configurazione) prima di accendere i LED
  // (o se l'app l'ha chiesto a scheda accesa: flag in memoria, vale per un solo avvio)
  bool welcomeRequested = welcomeConsumeRequest() || welcomeWaitRequest(Serial, WELCOME_WINDOW_MS);

  Serial.println("");
  Serial.println("Load settings:");
  Serial.println(s.toJson());

  if (welcomeRequested)
  {
    runWelcomeMode();
    return; // non arriva mai qui: la procedura finisce sempre con un riavvio
  }

  if (fileModeRequested)
  {
    runFileMode();
    return; // niente AsyncWebServer, LED, OTA, joystick, wireless in modalita' file
  }

  // init communication (Server wifi/ap or Bluetooth)
  //xTaskCreate(apiServerTask, "apiServerTaskExecution", STACK_SIZE_SERVER, NULL, PRIORITY_SERVER, NULL);
  setup_communication(s);

  delay(100);

  // Task for wireless remote control (only if enabled: the physical joystick is then disabled).
  // Created after setup_communication: ESP-NOW needs the WiFi already started
  if (s.joystickSettings.useWirelessRemote())
  {
    if (mastroServer.isAvaible())
    {
      serialService.logInfoln("Remote control wireless enabled: physical joystick disabled, create RemoteControlWirelessTaskExecution", "MAIN");
      xTaskCreate(remoteControlWirelessTask, "RemoteControlWirelessTaskExecution", STACK_SIZE_REMOTE_WIRELESS, NULL, PRIORITY_REMOTE_WIRELESS, NULL);
    }
    else
    {
      serialService.logWarning("Remote control wireless enabled but WiFi is not active: wireless remote control not started", "MAIN", "setup");
    }
  }

#ifndef EXCLUDE_BLUETOOTH
  // Bluetooth build (env Esp32ComBT): the firmware (~2MB) needs huge_app.csv, which has a single
  // app slot, so OTA can never work: it is not started even with "ota_upload": true
  if (s.otaUpload)
  {
    serialService.logWarning("ota_upload is true but OTA is not available in the Bluetooth firmware (single app partition): ignored", "MAIN", "setup");
  }
#else
  // OTA (WiFi/AP only, and only with "ota_upload": true): during the update the other tasks are
  // paused (isBusyForServiceApi() is true for the whole OTA), ESP-NOW is off and HTTP answers 503, so they don't compete for CPU and flash with the transfer.
  if (s.otaUpload && mastroServer.isAvaible())
  {
    serialService.logInfoln("OTA upload enabled", "MAIN");
    mastroServer.initOta(s.deviceName, s.devicePassword);
    MastroServer::setOtaHooks(
        []() { wirelessReceiverPause(); },
        []() { wirelessReceiverResume(); });
    xTaskCreate(webOtaServerTask, "WebOtaServerTaskExecution", STACK_SIZE_OTA, NULL, PRIORITY_OTA, NULL);
  }
#endif
  xTaskCreate(ledTask, "LedTaskExecution", STACK_SIZE_LED_EFFECTS, NULL, PRIORITY_LED_EFFECTS, NULL);
  xTaskCreate(commandDelayedTask, "commandDelayedTaskExecution", STACK_SIZE_DELAYED_TASK, NULL, PRIORITY_DELAYED_TASK, NULL);
  //vTaskStartScheduler(); // Start the FreeRTOS scheduler, for some esp32 not working, commented!

  serialService.logInfoln("Init procedure completed", "MAIN");
}

// loop is used for print debug
void loop(void)
{
}

void apiServerTask(void *pvParameters) {
  // Il task può restare in esecuzione finché il sistema non è spento o resetta
  while (true) {
      // Puoi mettere qui del codice per monitorare o gestire il server, se necessario.
      // Ma questo task non termina mai a meno che non venga fermato o reset.

      // FreeRTOS richiede che i task chiamino vTaskDelay() periodicamente
      vTaskDelay(1); // Questo fa "pausare" il task per un breve periodo, lasciando spazio ad altri task
  }
}

#ifndef EXCLUDE_BLUETOOTH
// Serial bt task check input for bluetooth message
void serialBtTask(void *pvParameters)
{
  serialService.logInfoln("Serial Bluetooth Task execution", "MAIN");
  serialService.logInfoln("Start listining bluetooth serial", "MAIN");
  while (true)
  {
    if (!servicesCollector.isBusyForServiceApi())
    {
      if (serialService.availableSerialBt())
      {
        String msgBt = serialService.getMsgbyBluetooth();
        recvMsgBySerial(msgBt);
      }
    }
    else
    {
      yield();
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}
#endif

// Serial Cable task check input for usb Serial message or pin
void serialCableTask(void *pvParameters)
{
  serialService.logInfoln("Serial Task execution", "MAIN");
  // With remoteControlWireless the physical joystick is never read: no pinMode/analogRead on its pins
  // In modalita' file il joystick non si legge (niente effetti LED)
  const bool physicalJoystick = s.joystickSettings.usePhysicalJoystick() && !fileModeActive();
  if(physicalJoystick){
    pinMode(s.joystickSettings.pinSwitch, INPUT_PULLUP);
    servicesCollector.wakeUpJoystick();
  }else{
    servicesCollector.sleepyJoystick();
  }
  int xValue = 0;
  int yValue = 0;
  int swState = HIGH;
  int lastSwState = HIGH;
  bool activeButton = false;
  J_DIRECTION lastDirection = J_DIRECTION::NONE;
  while (true)
  {
    if (!servicesCollector.isBusyForServiceApi())
    {
      // "@welcome" dall'App Android a scheda accesa: si riavvia in prima configurazione.
      // Va letto a righe: l'app lo ripete ogni 150 ms e la lettura a tempo non finirebbe mai
      if (welcomeRuntimeRequest(Serial))
      {
        welcomeRestartIntoWelcome(Serial);
      }
      else if (serialService.availableSerial())
      {
        String msg = serialService.getMsgbySerial();
        if (msg.equals("t"))
        {
          test();
        }
        else
        {
          Serial.println("Serial has msg: " + msg);
          recvMsgBySerial(msg);
        }
      }
      if(physicalJoystick){
        readJoystickAndSendCommand(xValue, yValue, swState, lastSwState, activeButton, lastDirection);
      }
    }
    else
    {
      yield();
    }
    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

void webOtaServerTask(void *pvParameters)
{
  serialService.logInfoln("Web Task execution (OTA)", "MAIN");
  while (true)
  {
    // Not gated by the busy flag: it is the only task that must run during the update.
    // handle() only checks for an incoming UDP invite; the whole transfer runs inside it.
    mastroServer.handleOta();
    vTaskDelay(20 / portTICK_PERIOD_MS);
  }
}

void commandDelayedTask(void *pvParameters)
{
  serialService.logInfoln("Delayed Command Task execution", "MAIN");
  while (true)
  {
    if (!servicesCollector.isBusyForServiceApi())
    {
      commandService.checkDelyedCmdAndExecute();
    }
    else
    {
      yield();
    }

    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}

// Wireless remote control task (remote_control_esp32 via ESP-NOW).
// Structure only for now: see addon_project/remote_control_esp32/docs/WIRELESS_JOYSTICK.md
void remoteControlWirelessTask(void *pvParameters)
{
  serialService.logInfoln("Remote Control Wireless Task execution", "MAIN");

  // ESP-NOW receiver: signed packets from the paired remote; recvButtonByJoystick() only when the direction changes.
  // The "sleepy joystick" state is ignored: the remote has priority (see WIRELESS_JOYSTICK.md)
  wirelessReceiverBegin([](const String &direction) { recvButtonByJoystick(mapStringToJdirections(direction)); },
                        s.joystickSettings.wirelessSessionTimeoutS, s.debug);

  while (true)
  {
    wirelessReceiverProcess(1000);
  }
}

void ledTask(void *pvParameters)
{
  serialService.logInfoln("Led Task execution", "MAIN");
  String msg = "";

  std::vector<RgbColor> rgbColors = getRgbColorsByRequest(s.initialColors);

  // Initial effect (commented for disable initial effect)
  if (!isPresentEffect(s.initialEffect))
  {
    msg = formatMsg(" {} | time: {} | colors: {}  - None initial effect applied ", {s.initialEffect, vectorRgbColorToString(rgbColors)});
    serialService.logInfoln(msg, "MAIN");
  }
  else
  {
    msg = formatMsg("First effect running: {} | time: {} | colors: {} ", {s.initialEffect, String(s.initialDeltaT), vectorRgbColorToString(rgbColors)});
    serialService.logInfoln(msg, "MAIN");
    ((LedService *)servicesCollector.getService("LedService"))->startEffect(s.initialEffect, rgbColors, s.initialDeltaT, s.ledSettings.enableStripRgb, s.ledSettings.enableStripWs2811, s.ledSettings.enableStripWs2811Matrix);
  }

  // Loop principale del task
  while (true)
  {
    if (!servicesCollector.isBusyForServiceApi())
    {
      boolean executedCorrectly = false;
      // Taratura colori dall'App Android: le strisce WS2811 mostrano i colori di prova al posto dell'effetto
      const boolean calibrating = ((LedService *)servicesCollector.getService("LedService"))->runCalibrationStep();

      // Controllo e gestione per RGB
      if (s.ledSettings.enableStripRgb)
      {
        executedCorrectly = ((LedService *)servicesCollector.getService("LedService"))->runRgbLifeCycle();
        if (!executedCorrectly)
        {
          // Gestisci eventuali errori con un delay
          vTaskDelay(TIME_MS_FOR_ERROR_EXECUTION / portTICK_PERIOD_MS);  // Usa vTaskDelay per ridurre il carico
        }
      }

      if (s.ledSettings.enableStripWs2811 && !calibrating)
      {
        executedCorrectly = ((LedService *)servicesCollector.getService("LedService"))->runWs2811LifeCycle();
        if (!executedCorrectly)
        {
          vTaskDelay(TIME_MS_FOR_ERROR_EXECUTION / portTICK_PERIOD_MS);  // Usa vTaskDelay per ridurre il carico
        }
      }
      if (s.ledSettings.enableStripWs2811Matrix && !calibrating)
      {
        executedCorrectly = ((LedService *)servicesCollector.getService("LedService"))->runWs2811MatrixLifeCycle();
        if (!executedCorrectly)
        {
          vTaskDelay(TIME_MS_FOR_ERROR_EXECUTION / portTICK_PERIOD_MS);  // Usa vTaskDelay per ridurre il carico
        }
      }
    }
    else
    {
      // Se il servizio è occupato, sospendiamo temporaneamente il task senza bloccare la CPU
      yield();  // Cede il controllo al sistema operativo per altri task
    }

    vTaskDelay(10 / portTICK_PERIOD_MS);
  }
}


void printJoystickRaw() {
    Serial.println("Modalità RAW joystick");

    pinMode(s.joystickSettings.pinSwitch, INPUT_PULLUP);

    while (true) {
        int xValue = analogRead(s.joystickSettings.pinAnalogX);
        int yValue = analogRead(s.joystickSettings.pinAnalogY);
        int swState = digitalRead(s.joystickSettings.pinSwitch);

        Serial.print("X: "); Serial.print(xValue);
        Serial.print(" | Y: "); Serial.print(yValue);
        Serial.print(" | SW: "); Serial.println(swState);

        delay(100); // riduci se vuoi più frequenza
    }
}

void test() {
    Serial.println("Test method");
}

void calibrateJoystick(int &CENTER_X, int &CENTER_Y, int samples) {
    Serial.println("Centro calibrazione...");
    long sumX = 0, sumY = 0;

    pinMode(s.joystickSettings.pinSwitch, INPUT_PULLUP);

    for (int i = 0; i < samples; i++) {
        int x = analogRead(s.joystickSettings.pinAnalogX);
        int y = analogRead(s.joystickSettings.pinAnalogY);

        sumX += x;
        sumY += y;
        delay(10);
    }

    CENTER_X = sumX / samples;
    CENTER_Y = sumY / samples;

    Serial.print("Centro trovato -> X: "); Serial.print(CENTER_X);
    Serial.print(" | Y: "); Serial.println(CENTER_Y);
}

void readJoystickAndSendCommand( int &xValue, int &yValue, int &swState, int &lastSwState, bool &activeButton, J_DIRECTION &lastDirection, int CENTER_X, int CENTER_Y, const int DEAD_ZONE) {
  swState = digitalRead(s.joystickSettings.pinSwitch);
  xValue  = analogRead(s.joystickSettings.pinAnalogX);
  yValue  = analogRead(s.joystickSettings.pinAnalogY);

  if(servicesCollector.isSleepyJoystick()){
    if(swState == LOW){
      servicesCollector.wakeUpJoystick();
      recvButtonByJoystick(J_DIRECTION::CENTER_BUTTON);
      lastDirection = J_DIRECTION::NONE;
      delay(200); // debounce
    }
    return;
  }

  // TOGGLE PULSANTE
  if (lastSwState == HIGH && swState == LOW) {
      activeButton = !activeButton;
  }
  lastSwState = swState;

  String code = "";
  int dx = xValue - CENTER_X;
  int dy = yValue - CENTER_Y;

  bool xCentered = abs(dx) <= DEAD_ZONE;
  bool yCentered = abs(dy) <= DEAD_ZONE;

  if (xCentered && yCentered) {
      code = "CENTER";
  } else {
      if (!xCentered) {
          if (dx > DEAD_ZONE) code += "UP";
          else if (dx < -DEAD_ZONE) code += "DOWN";
      }
      if (!yCentered) {
          if (code.length() > 0) code += "_";
          if (dy > DEAD_ZONE) code += "RIGHT";
          else if (dy < -DEAD_ZONE) code += "LEFT";
      }
      if (code.length() == 0){
        code = "CENTER";
      } 
  }

  if (activeButton){
    code += "_BUTTON";
  }

  J_DIRECTION direction = mapStringToJdirections(code);

  if ( (direction != lastDirection) && (direction != J_DIRECTION::NONE) ) {
      //serialService.logInfoln(String("X: ") + xValue + " | Y: " + yValue + " -> " + code, "MAIN");
      recvButtonByJoystick(direction);
      lastDirection = direction;
  }
}

void recvMsgBySerialWeb(uint8_t *data, size_t len)
{
  servicesCollector.takeExclusiveExecution();
  String dataString = "";
  for (int i = 0; i < len; i++)
  {
    dataString += char(data[i]);
  }
  if (dataString.length() > 0)
  {
    ((CommandService *)servicesCollector.getService("CommandService"))->recvMsgAndExecute(dataString);
    servicesCollector.sleepyJoystick();
  }
  servicesCollector.freeExclusiveExecution();
}

void recvMsgBySerial(String data)
{
  servicesCollector.takeExclusiveExecution();
  ((CommandService *)servicesCollector.getService("CommandService"))->recvMsgAndExecute(data);
  servicesCollector.sleepyJoystick();
  servicesCollector.freeExclusiveExecution();
}

void recvButtonByJoystick(J_DIRECTION direction){
  servicesCollector.takeExclusiveExecution();
  String s_direction = mapJdirectionsToString(direction);
  serialService.logInfoln("Joystick direction: " + s_direction, "MAIN");
  const LedPresetModel* execPreset = ledPresets.getByTrigger(s_direction);
  if(execPreset != nullptr){
    std::vector<RgbColor> rgbColors = getRgbColorsByLedColor(execPreset->colors);
    ((LedService *)servicesCollector.getService("LedService"))->startEffect(execPreset->effect, rgbColors, execPreset->deltaT, s.ledSettings.enableStripRgb, s.ledSettings.enableStripWs2811, s.ledSettings.enableStripWs2811Matrix);
  }
  servicesCollector.freeExclusiveExecution();
}