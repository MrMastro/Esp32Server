# Mettere in servizio dispositivi nuovi

## ESP32 nuovo come MastroDevice

1. **Primo caricamento via USB** (l'OTA funziona solo con un firmware che lo contiene già):
   `pio run -e Esp32Com -t upload --upload-port COMx`. Se non entra in download: BOOT + EN.
2. Al primo avvio la scheda crea `settings.json` con i default: AP_MODE, rete `ESP32_AP` / `ap_password`,
   `deviceName` `ESP32_Device`, password `esp32password`, `ota_upload` false, LED e joystick spenti. Se la
   partizione LittleFS non contiene un file system (scheda nuova senza `uploadfs`) il firmware la formatta da solo;
   i preset degli effetti partono vuoti.
3. Configurazione, a scelta:
   - **App Android → "Configura dispositivo via USB"** (procedura di benvenuto, cavo OTG): "Prima configurazione"
     chiede solo le reti WiFi, poi l'app verifica di raggiungere la scheda in rete e la aggiunge ai dispositivi;
   - oppure collegarsi all'AP `ESP32_AP` e usare le impostazioni dell'app via rete;
   - oppure preparare `data/settings/settings.json` per questa scheda e fare `uploadfs` (solo su scheda nuova).
4. Impostare `deviceName` univoco, una `devicePassword` propria, `deviceColor`, `ota_upload: true`.
5. Aggiungere la scheda a `ota_local.ini` (`[ota_esp32_N]`) e a `docs/local/DISPOSITIVI.md` (nome, MAC, IP, COM).
6. Se deve ricevere il telecomando: `joystickSettings.remoteControlWireless = true`, `enableJoystick = true`, poi
   RICERCA ESP32 dal telecomando (o "Aggiorna i dispositivi" nell'app) e password nel suo `espDevices.json`.

Una scheda che aveva un firmware con layout `huge_app` (es. vecchio firmware Bluetooth) cambia layout passando a
`Esp32Com`: LittleFS si sposta e le impostazioni vanno riscritte. Prima di toccarla fare un backup completo della
flash (`esptool read_flash`).

## ESP32-C6-LCD-1.3 nuovo come MastroRemote

1. microSD FAT32 con il contenuto di `sd_card/` e un `main_settings.json` (vedi [FIRMWARE_MASTROREMOTE.md](FIRMWARE_MASTROREMOTE.md#microsd)).
2. Primo caricamento via USB-C: `pio run -e esp32-c6-lcd-1_3 -t upload` (da PowerShell).
3. Configurazione dall'app ("Configura dispositivo via USB" riconosce il ruolo MastroRemote) o modificando la SD.
4. Aggiungerlo a `addon_project/remote_control_esp32/ota_local.ini` e a `docs/local/DISPOSITIVI.md`.

**Qualunque scheda può avere l'uno o l'altro firmware**: il ruolo lo dichiara il firmware (`role` in
`getInfoHello` e nella procedura di benvenuto), non l'hardware.

## Telefono Android nuovo

1. Impostazioni → Info telefono → toccare 7 volte "Numero build" → Opzioni sviluppatore.
2. Attivare **Debug USB** (e, se serve, **Debug wireless**). Su Xiaomi/MIUI attivare anche "Installa tramite USB" e
   "Debug USB (impostazioni di sicurezza)", altrimenti l'installazione via adb viene rifiutata.
3. Collegare al PC e accettare l'impronta RSA sullo schermo ("Consenti sempre"). `adb devices` deve mostrare
   `device`, non `unauthorized`.
4. Debug wireless: prima associazione con `adb pair` (vedi [APP_ANDROID.md](APP_ANDROID.md#debug-wireless-senza-cavo)).
5. F5 "Telefono (USB)": lo script stampa modello, versione Android e versione della WebView. Annotarli in
   `docs/claude/STATO_PROGETTI.md` se è un telefono di prova nuovo.
6. Per l'uso senza PC: attività "Installa app autonoma (senza PC)".
7. Hotspot del telefono per le schede: **2,4 GHz** (in molti telefoni "Banda AP" o "Compatibilità estesa").

`minSdkVersion` è 26 (Android 8). Permessi chiesti dall'app: rete locale/WiFi, USB (per la procedura di
benvenuto il permesso USB si dà solo a dispositivo collegato, Android non permette di darlo prima).
