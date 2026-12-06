#include "./DriverLed.h"
#include "DriverLed.h"

DriverLed::DriverLed()
{
    enableStripRgb = false;
    enableStripWs2811 = false;
    enableStripWs2811Matrix = false;
    ws2811Matrix = nullptr;
    ws2811Strip = nullptr;
    rgbStrip = nullptr;
    colorRgbMemorized = RgbColor(0,0,0);
}
//no rgb, no brg,
DriverLed::DriverLed(NeoPixelBus<NeoGrbFeature, Neo800KbpsMethod> *ws2811MatrixInput, NeoPixelBus<NeoBrgFeature, Neo800KbpsMethod> *ws2811StripInput, LEDStripDriver *rgbStripInput)
{
    ws2811Strip = ws2811StripInput;
    rgbStrip = rgbStripInput;
    ws2811Matrix = ws2811MatrixInput;
    colorRgbMemorized = RgbColor(0,0,0);

    if(ws2811Strip != nullptr){
        ws2811Strip->Begin();
        delay(100);
        ws2811Strip->Show();
        delay(100);
    }

    if(ws2811Matrix != nullptr){
        ws2811Matrix->Begin();
        delay(100);
        ws2811Matrix->Show();
        delay(100);
    }
}

int DriverLed::getMaxNumPixel(TYPE_STRIP type)
{
    switch (type)
    {
    case TYPE_STRIP::RGB:
        if(rgbStrip != nullptr){
            return 1;
        }
        break;
    case TYPE_STRIP::WS2811:
        if(ws2811Strip != nullptr){
            return ws2811Strip->PixelCount();
        }
        break;
    case TYPE_STRIP::WS2811_MATRIX:
        if(ws2811Matrix != nullptr){
            return ws2811Matrix->PixelCount();
        }
        break;
    default:
        break;
    }
    return 0;
}

RgbColor DriverLed::getColorPixel(uint16_t indexPixel, TYPE_STRIP type)
{
    switch (type)
    {
    case TYPE_STRIP::RGB:
        if(rgbStrip != nullptr){
            return colorRgbMemorized;
        }
        break;
    case TYPE_STRIP::WS2811:
        if(ws2811Strip != nullptr){
            return ws2811Strip->GetPixelColor(indexPixel);
        }
        break;
    case TYPE_STRIP::WS2811_MATRIX:
        if(ws2811Matrix != nullptr){
            return ws2811Matrix->GetPixelColor(indexPixel);
        }
        break;
    default:
        break;
    }
    return RgbColor();
}
void DriverLed::sendStripData(TYPE_STRIP type, RgbColor colorInput, uint16_t indexPixel) 
{
    switch (type)
    {
    case TYPE_STRIP::RGB:
        if(rgbStrip != nullptr){
            colorRgbMemorized = colorInput;
            rgbStrip->setColor(colorInput.R, colorInput.G, colorInput.B);
        }
        break;
    case TYPE_STRIP::WS2811:
        if(ws2811Strip != nullptr){
            ws2811Strip->SetPixelColor(indexPixel, colorInput);
        }
        break;
    case TYPE_STRIP::WS2811_MATRIX:
        if(ws2811Matrix != nullptr){
            ws2811Matrix->SetPixelColor(indexPixel, colorInput);
        }
        break;
    default:
        break;
    }
}

void DriverLed::showData(TYPE_STRIP type){
    switch (type)
    {
    case TYPE_STRIP::RGB:
        break;
    case TYPE_STRIP::WS2811:
        if(ws2811Strip != nullptr){
            showCalibrated(ws2811Strip, calibrationWs2811);
        }
        break;
    case TYPE_STRIP::WS2811_MATRIX:
        if(ws2811Matrix != nullptr){
            showCalibrated(ws2811Matrix, calibrationWs2811Matrix);
        }
    default:
        break;
    }
    //delay(100);
}

void DriverLed::clear(TYPE_STRIP type)
{
    switch (type)
    {
    case TYPE_STRIP::RGB:
        if(rgbStrip != nullptr){
            rgbStrip->setColor(0, 0, 0);
        }
        break;
    case TYPE_STRIP::WS2811:
        if(ws2811Strip != nullptr){
            ws2811Strip->ClearTo(RgbColor(0));
            ws2811Strip->Show();
        }
        break;
    case TYPE_STRIP::WS2811_MATRIX:
        if(ws2811Matrix != nullptr){
            ws2811Matrix->ClearTo(RgbColor(0));
            ws2811Matrix->Show();
        }
        break;
    default:
        break;
    }
}


void DriverLed::setCalibration(TYPE_STRIP type, const ColorCalibrationModel &calibration)
{
    if (type == TYPE_STRIP::WS2811)
        calibrationWs2811 = calibration;
    else if (type == TYPE_STRIP::WS2811_MATRIX)
        calibrationWs2811Matrix = calibration;
}

// Mostra il frame applicando la taratura: prima il bilanciamento dei canali, poi il limitatore di corrente
// (stima del frame bilanciato; se supera il budget tutti i pixel calano dello stesso fattore, la tinta resta).
// Dopo l'invio i colori originali tornano nel buffer: gli effetti che lasciano i pixel accesi tra un frame
// e l'altro non si affievoliscono frame dopo frame. Il ripristino e' sicuro perche' NeoPixelBus su ESP32 (RMT)
// trasmette da un buffer separato, scambiato dentro Show().
template <typename T_BUS>
void DriverLed::showCalibrated(T_BUS *bus, const ColorCalibrationModel &calibration)
{
    const bool gains = !calibration.hasNeutralGains();
    if (!gains && !calibration.enableCurrentLimiter)
    {
        bus->Show();
        return;
    }

    // fattori in 1/256 (256 = invariato)
    uint32_t scaleR = (uint32_t)calibration.gainR * 256 / 100;
    uint32_t scaleG = (uint32_t)calibration.gainG * 256 / 100;
    uint32_t scaleB = (uint32_t)calibration.gainB * 256 / 100;
    const uint16_t count = bus->PixelCount();

    if (calibration.enableCurrentLimiter)
    {
        uint32_t sumChannels = 0; // somma dei canali dopo il bilanciamento, per tutti i pixel
        for (uint16_t i = 0; i < count; i++)
        {
            RgbColor c = bus->GetPixelColor(i);
            sumChannels += (c.R * scaleR + c.G * scaleG + c.B * scaleB) >> 8;
        }
        const uint32_t idleMa = (uint32_t)count * MA_IDLE_PER_PIXEL;
        const uint32_t colorMa = (sumChannels * MA_PER_CHANNEL_FULL) / 255;
        // mai sotto il consumo a riposo + MIN_COLOR_BUDGET_MA: un limite troppo basso renderebbe la striscia nera
        const uint32_t maxMa = (uint32_t)calibration.maxCurrentMa;
        const uint32_t budgetMa = max(maxMa, idleMa + MIN_COLOR_BUDGET_MA) - idleMa;
        if (colorMa > budgetMa)
        {
            const uint32_t limit = (budgetMa * 256) / colorMa;
            scaleR = (scaleR * limit) >> 8;
            scaleG = (scaleG * limit) >> 8;
            scaleB = (scaleB * limit) >> 8;
        }
    }

    if (scaleR >= 256 && scaleG >= 256 && scaleB >= 256)
    {
        bus->Show();
        return;
    }

    std::vector<RgbColor> original(count);
    for (uint16_t i = 0; i < count; i++)
    {
        RgbColor c = bus->GetPixelColor(i);
        original[i] = c;
        bus->SetPixelColor(i, RgbColor((c.R * scaleR) >> 8, (c.G * scaleG) >> 8, (c.B * scaleB) >> 8));
    }

    bus->Show();

    for (uint16_t i = 0; i < count; i++)
    {
        bus->SetPixelColor(i, original[i]);
    }
}
