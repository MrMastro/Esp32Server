#ifndef DEVICE_COLOR_H
#define DEVICE_COLOR_H

// Colore di un dispositivo, "#RRGGBB": "deviceColor" nelle impostazioni (settings.json del MastroDevice,
// main_settings.json del MastroRemote), nella risposta di GET /api/v1/getInfoHello e di POST /api/v1/remote/pair,
// in espDevices.json del telecomando (copia dell'ultimo colore ricevuto da ogni MastroDevice).
// Se manca: bianco.
//
// STESSO FILE nei due progetti (tenerli allineati):
//   - MastroDevice: src/models/settingModel/DeviceColor.h
//   - MastroRemote: addon_project/remote_control_esp32/src/settings/DeviceColor.h

#include <Arduino.h>

#define DEVICE_COLOR_DEFAULT "#FFFFFF"

// true se "#RRGGBB" (cifre esadecimali maiuscole o minuscole)
static inline bool deviceColorIsValid(const String &color)
{
    if (color.length() != 7 || color[0] != '#')
        return false;
    for (size_t i = 1; i < color.length(); i++)
    {
        if (!isHexadecimalDigit(color[i]))
            return false;
    }
    return true;
}

// Per i valori da mostrare o da inviare: maiuscolo, anche senza '#'; mancante o non valido -> bianco
static inline String deviceColorNormalize(String color)
{
    color.trim();
    if (!color.startsWith("#"))
        color = "#" + color;
    color.toUpperCase();
    return deviceColorIsValid(color) ? color : String(DEVICE_COLOR_DEFAULT);
}

#endif // DEVICE_COLOR_H
