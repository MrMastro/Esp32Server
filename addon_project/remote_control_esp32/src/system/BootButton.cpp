#include "BootButton.h"

#include <Arduino.h>
#include "BoardPins.h"
#include "display/Display.h"
#include "system/Log.h"

// Un cambio di stato entro questo tempo dall'ultimo accettato e' un rimbalzo
static const uint32_t BOOT_DEBOUNCE_MS = 80;

static bool bootDown = false;
static bool comboUsed = false;
static uint32_t lastEdgeMs = 0;

void bootButtonBegin()
{
  pinMode(PIN_BOOT_BUTTON, INPUT_PULLUP);
  bootDown = digitalRead(PIN_BOOT_BUTTON) == LOW;
  comboUsed = bootDown; // premuto gia' all'avvio: il primo rilascio non conta
  lastEdgeMs = millis();
}

void bootButtonUpdate()
{
  uint32_t now = millis();
  if (now - lastEdgeMs < BOOT_DEBOUNCE_MS)
    return;

  bool pressed = digitalRead(PIN_BOOT_BUTTON) == LOW;
  if (pressed && !bootDown)
  {
    bootDown = true;
    comboUsed = false;
    lastEdgeMs = now;
  }
  else if (!pressed && bootDown)
  {
    bootDown = false;
    lastEdgeMs = now;
    if (!comboUsed)
    {
      displaySetOn(!displayIsOn());
      logInfo(displayIsOn() ? "[Display] schermo acceso" : "[Display] schermo spento");
    }
  }
}

bool bootButtonHeld()
{
  return bootDown;
}

void bootButtonMarkCombo()
{
  comboUsed = true;
}
