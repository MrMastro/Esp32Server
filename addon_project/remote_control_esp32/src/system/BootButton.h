#ifndef BOOT_BUTTON_H
#define BOOT_BUTTON_H

// Tasto BOOT (GPIO 9, attivo basso) dopo l'avvio:
//  - premuto e rilasciato da solo: accende / spegne lo schermo (al RILASCIO, non alla pressione);
//  - tenuto premuto + SW del joystick: apre / chiude il menu. In quel caso il rilascio di BOOT non
//    tocca lo schermo (bootButtonMarkCombo()).
// Tutte le funzioni vanno chiamate dentro takeExclusiveExecution() (usano lo schermo).

void bootButtonBegin();

// Legge il tasto (anti-rimbalzo) e al rilascio, se non e' stato usato in combinazione, alterna lo schermo.
// Va chiamata a ogni giro.
void bootButtonUpdate();

// true mentre BOOT e' tenuto premuto
bool bootButtonHeld();

// La pressione in corso e' stata usata per una combinazione (BOOT + SW): al rilascio lo schermo non cambia.
void bootButtonMarkCombo();

#endif // BOOT_BUTTON_H
