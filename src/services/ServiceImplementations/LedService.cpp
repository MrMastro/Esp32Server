#include "LedService.h"

// protegge la richiesta di taratura, scritta dalle API e letta dal task dei LED
static portMUX_TYPE calibrationMux = portMUX_INITIALIZER_UNLOCKED;

LedService::LedService()
{
  isLedOn = false;
  isAttachedLed = false;
  rgbOrchestrator = EffectOrchestrator();
  ws2811Orchestrator = EffectOrchestrator();
  ws2811MatrixOrchestrator = EffectOrchestrator();
}

LedService::LedService(DriverLed* driverInput, boolean enableRgb, boolean enableWs2811, boolean enableWs2811Matrix)
{
  driver = driverInput;
  rgbOrchestrator = EffectOrchestrator("RGB player", driver, TYPE_STRIP::RGB, serialService);
  ws2811Orchestrator = EffectOrchestrator("WS2811 player", driver, TYPE_STRIP::WS2811, serialService);
  ws2811MatrixOrchestrator = EffectOrchestrator("WS2811 Matrix player", driver, TYPE_STRIP::WS2811_MATRIX, serialService);
  setOperativeRgbOrchestrator(enableRgb);
  setOperativeWs2811Orchestrator(enableWs2811);
  setOperativeWs2811MatrixOrchestrator(enableWs2811Matrix);
}


boolean LedService::isAvaible()
{
  return isAttachedLed;
}

void LedService::onInitServiceCollector()
{
  serialService = ((SerialService *)servicesCollector.getService("SerialService"));
  rgbOrchestrator.attachSerialService(serialService);
  ws2811Orchestrator.attachSerialService(serialService);
  ws2811MatrixOrchestrator.attachSerialService(serialService);
}

// Prepare pin that you have attached with method attach led, for led service prepare one led. this method is executed when you call attachPin.
boolean LedService::preparePin()
{
  serialService->logInfoln("prepare pin of ledService", "LedService");
  String s = "Pins size: {n}";
  s.replace("{n}", String(pins.size()));
  serialService->logInfoln(s, "LedService");
  for (int i = 0; i < pins.size(); ++i)
  {
    s = "Preparing pin: {pin} at position: {i}";
    int pin = pins.at(i);
    s.replace("{pin}", String(pin));
    s.replace("{i}", String(i));
    serialService->logInfoln(s, "LedService");
    if (i == 0)
    {
      ledPin = pin;
      pinMode(pin, OUTPUT);
    }
    else
    {
      s = "Pin {pin} have been ignored, this service has already all the necessary pin";
      s.replace("{pin}", String(pin));
      serialService->logWarning(s, "LedService", "preparePin");
    }
    isAttachedLed = true;
  }
  serialService->logInfoln("Pin preparated", "LedService");
  return isAttachedLed;
}

// Turn on, turn off or toggle the single led
boolean LedService::changeLed(boolean active, boolean toggle)
{
  delay(50);
  if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "led not attached", "changeLed");
    serialService->logError("Led not attached", "LedService", "changeLed");
  }
  if (toggle)
  {
    if (isLedOn)
    {
      digitalWrite(ledPin, LOW);
    }
    else
    {
      digitalWrite(ledPin, HIGH);
    }
    isLedOn = !isLedOn;
  }
  else if (active)
  {
    digitalWrite(ledPin, HIGH); // Accendi il LED
    isLedOn = true;
  }
  else
  {
    digitalWrite(ledPin, LOW); // Spegni il LED
    isLedOn = false;
  }
  delay(100);
  return isLedOn;
}

void LedService::setOperativeRgbOrchestrator(boolean enable)
{
  rgbOrchestrator.setOperative(enable);
}

void LedService::setOperativeWs2811Orchestrator(boolean enable)
{
  ws2811Orchestrator.setOperative(enable);
}

void LedService::setOperativeWs2811MatrixOrchestrator(boolean enable)
{
  ws2811MatrixOrchestrator.setOperative(enable);
}

boolean LedService::isOperativeRgbOrchestrator()
{
    return rgbOrchestrator.isOperative();
}

boolean LedService::isOperative2811Orchestrator()
{
    return ws2811Orchestrator.isOperative();
}

boolean LedService::isOperative2811MatrixOrchestrator()
{
    return ws2811MatrixOrchestrator.isOperative();
}

// Metodo che tramite parametri da le direttive ai due orchestratori su come iniziare un effetto
void LedService::startEffect(String effectInput, RgbColor colorRgb, int deltaTms, boolean actionRgbStript, boolean actionWs2811Stript, boolean actionWs2811Matrix)
{
  if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "ws2811 Stript not attached", "effectPrograssiveBar");3
    serialService->logError("ws2811 Stript not attached", "LedService", "changeLed");
    return;
  }
  calibrationEnd(); // un comando sugli effetti (app, joystick, telecomando) chiude la taratura
  String colorString = rgbColorToString(colorRgb);
  String msg = formatMsg("start: {}, colorRgb: {}, deltaTms: {}, actionRgb: {}, actionWs2811: {}", {effectInput, colorString, String(deltaTms), String(actionRgbStript), String(actionWs2811Stript)});
  serialService->logInfoln(msg, "LedService");

  if (actionRgbStript)
  {
    rgbOrchestrator.startEffect(effectInput, {colorRgb}, deltaTms);
  }

  if (actionWs2811Stript)
  {
    ws2811Orchestrator.startEffect(effectInput, {colorRgb}, deltaTms);
  }

  if (actionWs2811Matrix)
  {
    ws2811MatrixOrchestrator.startEffect(effectInput, {colorRgb}, deltaTms);
  }
}

// Metodo che tramite parametri da le direttive ai due orchestratori su come iniziare un effetto
void LedService::startEffect(String effect, std::vector<RgbColor> colorsRgb, int deltaTmsInput, boolean actionRgbStript, boolean actionWs2811Stript, boolean actionWs2811Matrix)
{
    if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "ws2811 Stript not attached", "effectPrograssiveBar");3
    serialService->logError("ws2811 Stript not attached", "LedService", "changeLed");
    return;
  }

  calibrationEnd(); // un comando sugli effetti (app, joystick, telecomando) chiude la taratura
  String colorString = vectorRgbColorToString(colorsRgb);
  String msg = formatMsg("start: {}, colorsRgb: {}, deltaTms: {}, actionRgb: {}, actionWs2811: {}", {effect, colorString, String(deltaTmsInput), String(actionRgbStript), String(actionWs2811Stript)});
  serialService->logInfoln(msg, "LedService");

  if (actionRgbStript)
  {
    rgbOrchestrator.startEffect(effect, colorsRgb, deltaTmsInput);
  }

  if (actionWs2811Stript)
  {
    ws2811Orchestrator.startEffect(effect, colorsRgb, deltaTmsInput);
  }

  if (actionWs2811Matrix)
  {
    ws2811MatrixOrchestrator.startEffect(effect, colorsRgb, deltaTmsInput);
  }
}

// Metodo che tramite parametri da le direttive ai due orchestratori su come finire un effetto
void LedService::stopEffect(String effectInput, RgbColor colorRgb, int deltaTms, boolean actionRgb, boolean actionWs2811, boolean actionWs2811Matrix)
{
  calibrationEnd();
  String colorString = formatMsg("[{},{},{}]", {String(colorRgb.R), String(colorRgb.G), String(colorRgb.B)});
  String msg = formatMsg("stop: {}, colorRgb: {}, deltaTms: {}, actionRgb: {}, actionWs2811: {}", {effectInput, colorString, String(deltaTms), String(actionRgb), String(actionWs2811)});
  serialService->logInfoln(msg, "LedService");

  if (actionRgb)
  {
    rgbOrchestrator.stopEffect(effectInput, {colorRgb}, deltaTms);
  }

  if (actionWs2811)
  {
    ws2811Orchestrator.stopEffect(effectInput, {colorRgb}, deltaTms);
  }

  if (actionWs2811Matrix)
  {
    ws2811MatrixOrchestrator.stopEffect(effectInput, {colorRgb}, deltaTms);
  }
}

// Metodo che tramite parametri da le direttive ai due orchestratori su come finire un effetto
void LedService::stopEffect(String effect, std::vector<RgbColor> colorsRgb, int deltaTmsInput, boolean actionRgbStript, boolean actionWs2811Stript, boolean actionWs2811Matrix)
{
    if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "ws2811 Stript not attached", "effectPrograssiveBar");3
    serialService->logError("ws2811 Stript not attached", "LedService", "changeLed");
    return;
  }
  calibrationEnd();
  String colorString = vectorRgbColorToString(colorsRgb);
  String msg = formatMsg("stop: {}, colorsRgb: {}, deltaTms: {}, actionRgb: {}, actionWs2811: {}", {effect, colorString, String(deltaTmsInput), String(actionRgbStript), String(actionWs2811Stript)});
  serialService->logInfoln(msg, "LedService");

  if (actionRgbStript)
  {
    rgbOrchestrator.stopEffect(effect, colorsRgb, deltaTmsInput);
  }

  if (actionWs2811Stript)
  {
    ws2811Orchestrator.stopEffect(effect, colorsRgb, deltaTmsInput);
  }

  if (actionWs2811Matrix)
  {
    ws2811MatrixOrchestrator.stopEffect(effect, colorsRgb, deltaTmsInput);
  }
}

//return true if the effect is played, else false 
boolean LedService::runRgbLifeCycle()
{
  if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "rgb Stript not attached", "runEffectRgb");
    serialService->logError("rgb Stript not attached", "LedService", "runEffectRgb");
    return false;
  }

  return rgbOrchestrator.runLifeCycle();
}

//return true if the effect is played, else false 
boolean LedService::runWs2811LifeCycle()
{
  if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "ws2811 Stript not attached", "runEffectWs2811");
    serialService->logError("ws2811 Stript not attached", "LedService", "runEffectWs2811LifeCycle");
    return false;
  }
  return ws2811Orchestrator.runLifeCycle();
}

//return true if the effect is played, else false 
boolean LedService::runWs2811MatrixLifeCycle()
{
  if (!isAttachedLed)
  {
    // todo throwError(ERROR_CODE::SERVICE_ERROR, "ws2811 Stript not attached", "runEffectWs2811");
    serialService->logError("ws2811 Matrix not attached", "LedService", "runWs2811MatrixLifeCycle");
    return false;
  }
  return ws2811MatrixOrchestrator.runLifeCycle();
}


// Return all avaible effect that the orchestrator can play
std::vector<Effect*> LedService::getAvaibleEffects()
{
  return getAllWS2811EffectReference();
}

void LedService::setSavedCalibration(TYPE_STRIP strip, const ColorCalibrationModel &calibration)
{
  portENTER_CRITICAL(&calibrationMux);
  if (strip == TYPE_STRIP::WS2811)
    savedCalibrationWs2811 = calibration;
  else if (strip == TYPE_STRIP::WS2811_MATRIX)
    savedCalibrationWs2811Matrix = calibration;
  // in taratura la striscia mostra i valori dell'anteprima: quelli salvati si applicano all'uscita
  const boolean apply = !calibrationRequested && !calibrationActive;
  portEXIT_CRITICAL(&calibrationMux);
  if (apply && driver != nullptr)
    driver->setCalibration(strip, calibration);
}

void LedService::calibrationPreview(TYPE_STRIP strip, const ColorCalibrationModel &calibration, RgbColor color)
{
  portENTER_CRITICAL(&calibrationMux);
  calibrationStrip = strip;
  calibrationValues = calibration;
  calibrationColor = color;
  calibrationLastMs = millis();
  calibrationRequested = true;
  calibrationDirty = true;
  calibrationExit = false;
  portEXIT_CRITICAL(&calibrationMux);
}

void LedService::calibrationEnd()
{
  portENTER_CRITICAL(&calibrationMux);
  if (calibrationRequested)
  {
    calibrationRequested = false;
    calibrationExit = true;
  }
  portEXIT_CRITICAL(&calibrationMux);
}

boolean LedService::runCalibrationStep()
{
  portENTER_CRITICAL(&calibrationMux);
  if (calibrationRequested && millis() - calibrationLastMs > CALIBRATION_TIMEOUT_MS)
  {
    calibrationRequested = false;
    calibrationExit = true;
  }
  const boolean requested = calibrationRequested;
  const boolean dirty = calibrationDirty;
  const boolean exit = calibrationExit;
  const TYPE_STRIP strip = calibrationStrip;
  const ColorCalibrationModel values = calibrationValues;
  const RgbColor color = calibrationColor;
  const ColorCalibrationModel savedWs2811 = savedCalibrationWs2811;
  const ColorCalibrationModel savedMatrix = savedCalibrationWs2811Matrix;
  calibrationDirty = false;
  calibrationExit = false;
  portEXIT_CRITICAL(&calibrationMux);

  if (driver == nullptr)
    return false;

  if (exit && calibrationActive && !requested)
  {
    calibrationActive = false;
    driver->setCalibration(TYPE_STRIP::WS2811, savedWs2811);
    driver->setCalibration(TYPE_STRIP::WS2811_MATRIX, savedMatrix);
    ws2811Orchestrator.resumeAfterPause();
    ws2811MatrixOrchestrator.resumeAfterPause();
    if (serialService != nullptr)
      serialService->logInfoln("Taratura colori terminata", "LedService");
    return false;
  }
  if (!requested)
    return false;

  if (dirty || !calibrationActive)
  {
    if (!calibrationActive && serialService != nullptr)
      serialService->logInfoln("Taratura colori iniziata", "LedService");
    calibrationActive = true;
    // solo la striscia in taratura usa i valori dell'anteprima; l'altra resta spenta (non consuma corrente)
    driver->setCalibration(TYPE_STRIP::WS2811, savedWs2811);
    driver->setCalibration(TYPE_STRIP::WS2811_MATRIX, savedMatrix);
    driver->setCalibration(strip, values);
    const TYPE_STRIP other = strip == TYPE_STRIP::WS2811 ? TYPE_STRIP::WS2811_MATRIX : TYPE_STRIP::WS2811;
    driver->clear(other);
    const int pixels = driver->getMaxNumPixel(strip);
    for (int i = 0; i < pixels; i++)
    {
      driver->sendStripData(strip, color, i);
    }
    driver->showData(strip);
  }
  return true;
}
