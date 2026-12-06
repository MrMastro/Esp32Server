#ifndef WIRELESS_RECEIVER_H
#define WIRELESS_RECEIVER_H

#include <Arduino.h>

// Ricevitore ESP-NOW del joystick wireless (fase 2, addon_project/remote_control_esp32/docs/WIRELESS_JOYSTICK.md).
// La callback ESP-NOW (task WiFi) mette solo il pacchetto in coda; wirelessReceiverProcess(), chiamata in loop
// dal task wireless, verifica mittente, firma e seq e chiama l'handler solo quando la direzione cambia.

// Riceve la stringa della direzione ("UP", "CENTER_BUTTON", ...)
typedef void (*WirelessDirectionHandler)(const String &direction);

// Avvia ESP-NOW (il WiFi deve essere gia' attivo) e mette la radio in modem sleep (riposo). false se l'avvio fallisce.
// sessionTimeoutS: senza SESSION_START/DIRECTION per questo tempo la sessione si chiude da sola (modem sleep).
// debug: log informativi solo se true (come logInfoln di SerialService); gli errori escono sempre.
bool wirelessReceiverBegin(WirelessDirectionHandler onDirection, uint32_t sessionTimeoutS, bool debug);

// Attende un pacchetto fino a waitMs e lo elabora.
void wirelessReceiverProcess(uint32_t waitMs);

// OTA: ESP-NOW spento e ricevitore fermo (non tocca piu' la radio ne' il modem sleep) fino a Resume. Se l'OTA
// fallisce si riparte da riposo: il telecomando si ricollega da solo. Senza effetto se il ricevitore non e' avviato.
void wirelessReceiverPause();
void wirelessReceiverResume();

#endif // WIRELESS_RECEIVER_H
