# Firmware MastroRemote (`addon_project/remote_control_esp32`)

Waveshare ESP32-C6-LCD-1.3, Arduino core 3.x tramite la piattaforma **pioarduino** (scaricata da GitHub, URL in
`platformio.ini`). Documentazione funzionale completa (API, microSD, menu, comandi seriali, pin) nel
[README del progetto](../addon_project/remote_control_esp32/README.md). Qui solo ciò che serve per l'ambiente.

Aprire in VS Code la cartella `addon_project/remote_control_esp32`.

## Particolarità dell'ambiente

- **Solo PowerShell** (o pulsanti PlatformIO): `idf_tools.py` di pioarduino rifiuta Git Bash/MSYS e la toolchain
  non si installa. Una volta un upload lanciato da Git Bash con l'output passato a cmdlet PowerShell ha bloccato
  esptool e lasciato la scheda nel bootloader.
- `core_dir = ~/.platformio-pioarduino`: pacchetti separati da quelli del MastroDevice, altrimenti i due progetti si
  sostituirebbero a vicenda framework ed esptool. Il primo build scarica molto.
- `pio ... -t nobuild` non funziona con questo progetto.
- USB nativa: nessun driver. `monitor_dtr = 0` e `monitor_rts = 0` evitano il riavvio della scheda all'apertura del
  monitor. Al reset la porta USB sparisce e ricompare (ri-enumerazione).
- `BOOT_SERIAL_WAIT_MS=3000`: all'avvio aspetta 3 s per dare tempo al monitor di ricollegarsi.

## Ambienti

| Ambiente | Uso |
| --- | --- |
| `esp32-c6-lcd-1_3` (default) | build e upload USB-C |
| `esp32-c6-lcd-1_3-ota` | upload OTA (richiede `"ota_upload": true` in `main_settings.json` sulla SD) |

```powershell
pio run -e esp32-c6-lcd-1_3                          # build
pio run -e esp32-c6-lcd-1_3 -t upload --upload-port COMx
$env:OTA_TARGET = "esp32_1"; pio run -e esp32-c6-lcd-1_3-ota -t upload
pio device monitor -e esp32-c6-lcd-1_3 --port COMx
```

Per il telecomando USB e OTA vanno bene entrambi. Firmware sotto 1,9 MB (riga `Flash:`), altrimenti niente OTA.
Se la porta non compare: tenere premuto BOOT, premere RST, rilasciare BOOT.

## microSD

FAT32, cartella `/config`. Contenuto da copiare: `sd_card/` → radice della SD. `main_settings.json` si crea da
`default_main_settings.json`, `espDevices.json` da `espDevices.json.example` (vedi [FILE_LOCALI.md](FILE_LOCALI.md)).
Senza SD il firmware usa i default (AP_MODE). Per modificarla senza estrarla: modalità SD (comando `microsd` o
menu FILE REMOTE), WebDAV da Esplora risorse, serve il servizio Windows **WebClient**.

## Debug

- Log seriale: `debug: true` in `main_settings.json` (o comando `debug`).
- JTAG: l'ESP32-C6 ha JTAG integrato sulla stessa USB. PlatformIO genera `.vscode/launch.json` con `svdPath`, ma
  `platformio.ini` non ha `debug_tool` (per la sonda integrata sarebbe `debug_tool = esp-builtin`). Non risulta
  configurato né provato.

## File in comune con il MastroDevice

Da tenere allineati: `src/storage/FsWebDav.*` ↔ `src/fileMode/FsWebDav.*` (la radice adatta il salvataggio a
LittleFS), `WifiNetworks.h` (identico nei due firmware), `DeviceColor.h`, `WirelessProtocol.h`, enum `J_DIRECTION`.
