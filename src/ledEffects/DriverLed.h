#ifndef DriverLed_H
#define DriverLed_H

#include <Arduino.h>
#include <NeoPixelBus.h>
#include <LEDStripDriver.h>
#include "EnviromentEffect.h"
#include <vector>
#include "models/LedSettingsModel/ColorCalibrationModel.h"

enum class TYPE_STRIP;

class DriverLed{
    public:
        DriverLed();
        DriverLed(NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> *ws2811Matrix, NeoPixelBus<NeoBrgFeature, Neo800KbpsMethod> *ws2811Strip, LEDStripDriver *rgbStrip);
        int getMaxNumPixel(TYPE_STRIP type);
        RgbColor getColorPixel(uint16_t indexPixel, TYPE_STRIP type);
        void sendStripData(TYPE_STRIP type, RgbColor colorInput, uint16_t indexPixel = 0);
        void showData(TYPE_STRIP type);
        void clear(TYPE_STRIP type);
        // Taratura colori di WS2811 / WS2811_MATRIX (neutra di default), applicata a ogni showData()
        void setCalibration(TYPE_STRIP type, const ColorCalibrationModel &calibration);
    private:
        // Stima della corrente: ~20 mA per canale a 255, ~1 mA a riposo per pixel
        static const uint32_t MA_PER_CHANNEL_FULL = 20;
        static const uint32_t MA_IDLE_PER_PIXEL = 1;
        // margine minimo per i colori oltre al consumo a riposo: sotto questo i LED sarebbero spenti
        static const uint32_t MIN_COLOR_BUDGET_MA = 200;
        template <typename T_BUS>
        void showCalibrated(T_BUS *bus, const ColorCalibrationModel &calibration);
        ColorCalibrationModel calibrationWs2811;
        ColorCalibrationModel calibrationWs2811Matrix;
        NeoPixelBus<NeoBrgFeature, Neo800KbpsMethod> *ws2811Strip;
        NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> *ws2811Matrix;
        LEDStripDriver *rgbStrip;
        RgbColor colorRgbMemorized;
        boolean enableStripRgb;
        boolean enableStripWs2811;
        boolean enableStripWs2811Matrix;
};

#endif