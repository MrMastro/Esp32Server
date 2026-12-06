#ifndef LedService_H
#define LedService_H

#include <services/Service.h>
#include <LEDStripDriver.h>
#include <NeoPixelBus.h>
#include "constants/LedEffects.h"
#include "SerialService.h"
#include "ledEffects/Effect.h"
#include "ledEffects/EffectOrchestrator.h"

// numPixel = 32
// pinStrip = 5

class LedService : public Service
{
public:
  LedService();
  //LedService(NeoPixelBus<NeoBrgFeature, Neo800KbpsMethod> *ledStriptInput, LEDStripDriver *rgbLedStriptInput, boolean enableRgb, boolean enableWs2811);
  LedService(DriverLed* driverInput, boolean enableRgb, boolean enableWs2811, boolean enableWs2811Matrix);
  boolean isAvaible() override;
  boolean preparePin();
  boolean changeLed(boolean active, boolean toggle);

  void setOperativeRgbOrchestrator(boolean enable);
  void setOperativeWs2811Orchestrator(boolean enable);
  void setOperativeWs2811MatrixOrchestrator(boolean enable);
  
  boolean isOperativeRgbOrchestrator();
  boolean isOperative2811Orchestrator();
  boolean isOperative2811MatrixOrchestrator();


  // Service Methods
  void startEffect(String effect, std::vector<RgbColor> colorsRgb, int deltaTmsInput, boolean actionRgbStript, boolean actionWs2811Stript, boolean actionWs2811Matrix);
  void stopEffect(String effectInput, RgbColor colorRgb, int deltaTms, boolean actionRgb, boolean actionWs2811, boolean actionWs2811Matrix);
  void startEffect(String effectInput, RgbColor colorRgb, int deltaTms, boolean actionRgbStript, boolean actionWs2811Stript, boolean actionWs2811Matrix);
  void stopEffect(String effect, std::vector<RgbColor> colorsRgb, int deltaTmsInput, boolean actionRgbStript, boolean actionWs2811Stript, boolean actionWs2811Matrix);
  boolean runRgbLifeCycle();
  boolean runWs2811LifeCycle();
  boolean runWs2811MatrixLifeCycle();
  std::vector<Effect*> getAvaibleEffects();

  // ---- Taratura colori (App Android) ----
  // Le API registrano solo la richiesta: i colori li disegna il task dei LED in runCalibrationStep(),
  // cosi' non si scrive sulla striscia mentre un effetto e' a meta' di un passo.
  static const unsigned long CALIBRATION_TIMEOUT_MS = 60000;
  // Taratura salvata in settings.json: applicata ai LED fuori dalla taratura
  void setSavedCalibration(TYPE_STRIP strip, const ColorCalibrationModel &calibration);
  // Mostra 'color' su tutta la striscia 'strip' con la taratura 'calibration' (non salvata). Entra in taratura
  // se serve; senza richieste per CALIBRATION_TIMEOUT_MS si esce da soli (app chiusa o rete persa)
  void calibrationPreview(TYPE_STRIP strip, const ColorCalibrationModel &calibration, RgbColor color);
  // Esce dalla taratura: torna la taratura salvata e riparte l'effetto di prima
  void calibrationEnd();
  // Chiamato a ogni giro dal task dei LED: true se le strisce WS2811 sono in taratura (niente effetti)
  boolean runCalibrationStep();

protected:
  void onInitServiceCollector() override;

private:
  SerialService *serialService;
  DriverLed *driver = nullptr;
  boolean isAttachedLed;
  int ledPin;
  bool isLedOn;

  EffectOrchestrator rgbOrchestrator;
  EffectOrchestrator ws2811Orchestrator;
  EffectOrchestrator ws2811MatrixOrchestrator;

  ColorCalibrationModel savedCalibrationWs2811;
  ColorCalibrationModel savedCalibrationWs2811Matrix;
  // stato visto solo dal task dei LED
  boolean calibrationActive = false;
  // richiesta delle API, protetta da calibrationMux
  boolean calibrationRequested = false;
  boolean calibrationDirty = false;
  boolean calibrationExit = false;
  TYPE_STRIP calibrationStrip;
  ColorCalibrationModel calibrationValues;
  RgbColor calibrationColor;
  unsigned long calibrationLastMs = 0;
};

#endif // LedService_H
