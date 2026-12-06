# Firmware MastroDevice (radice della repository)

ESP32 classico (`esp32doit-devkit-v1`), Arduino core 2.x, piattaforma `espressif32 @ 6.8.1`. Aprire in VS Code la
**radice** della repository. Comandi da **PowerShell** (o terminale PlatformIO), mai da Git Bash.

## Ambienti (`platformio.ini`)

| Ambiente | Uso | Partizioni |
| --- | --- | --- |
| `Esp32Com` (default) | build e upload **USB**; senza Bluetooth (`-DEXCLUDE_BLUETOOTH`) | `min_spiffs.csv`: 2 slot app da 1,9 MB (OTA) + LittleFS 128 KB |
| `Esp32Server` | stesso firmware, upload **OTA** (espota) | come sopra |
| `Esp32ComBT` | variante con Bluetooth, solo USB, OTA disattivato | `huge_app.csv` |

Passare da `Esp32Com` a `Esp32ComBT` o viceversa cambia la tabella partizioni e sposta LittleFS: dopo il firmware
bisogna riscrivere anche il filesystem (con le impostazioni **di quella scheda**).

## Build

```powershell
pio run -e Esp32Com
```

Controllare nella riga `Flash:` che il firmware resti sotto lo slot da 1,9 MB, altrimenti l'OTA smette di funzionare.

## Upload USB

```powershell
pio run -e Esp32Com -t upload --upload-port COMx
```

- Driver CH340. Aprire la porta COM resetta la scheda.
- `esptool.cfg` limita i tentativi di collegamento: se la scheda non entra in download l'upload fallisce in ~5 s.
- Alcune schede non entrano da sole in modalità download: tenere premuto **BOOT**, premere e rilasciare **EN/RST**,
  rilasciare BOOT. Se serve, chiederlo all'utente e aspettare il suo via; con la scheda già in download usare
  esptool con `--before no_reset`.
- Porte bloccate: chiudere monitor seriali, PuTTY, SignalRGB, OrcaSlicer.

## Upload OTA

Metodo preferito per le schede già in servizio. Richiede `"ota_upload": true` nel `settings.json` della scheda e il
PC sulla stessa rete.

1. In `ota_local.ini` (vedi [FILE_LOCALI.md](FILE_LOCALI.md)) una sezione `[ota_<nome>]` per scheda, con `ip` e
   `password` (= `devicePassword`).
2. **Prima dell'OTA fare una richiesta HTTP alla scheda dal PC**, altrimenti sull'hotspot del telefono la scheda non
   riesce a ricollegarsi al PC e l'upload finisce con "No response from device":

   ```powershell
   Invoke-RestMethod http://<ip>/api/v1/getInfoHello
   ```

3. Upload, scegliendo la scheda al volo:

   ```powershell
   $env:OTA_TARGET = "esp32_1"; pio run -e Esp32Server -t upload
   ```

   Il log mostra `[OTA] destinazione: <nome> (<ip>)` (script `scripts/ota_select.py`). Senza `OTA_TARGET` vale
   `[ota] target` di `ota_local.ini`.

Gli IP sull'hotspot del telefono cambiano: se la scheda non risponde, cercarla per MAC (App Android, RICERCA ESP32
del telecomando, oppure il comando seriale `info_ip`).

## Filesystem (LittleFS)

`data/` contiene `settings/` (impostazioni e preset) e `www/`. Il firmware legge `/settings/settings.json` e
`/settings/effectPreset.json`; se `settings.json` manca o non è valido lo ricrea con i default
(`SettingsModel::getDefault()`: AP_MODE, rete `ESP32_AP` / `ap_password`, password `esp32password`). Se LittleFS
non si monta (partizione vuota o corrotta, cambio di tabella partizioni) `SettingService::loadSettings` la formatta;
se fallisce anche la formattazione usa i default solo in memoria.

```powershell
pio run -e Esp32Com -t uploadfs
```

**Non usarlo alla cieca**: riscrive tutta la partizione con i file del PC. Per modificare le impostazioni di una
scheda in servizio: App Android (impostazioni, preset, taratura colori) oppure **modalità file**: comando seriale
`microsd` / `fileremote`, la flash appare come unità di rete WebDAV (vedi README della radice; serve il servizio
Windows WebClient).

## Monitor seriale

```powershell
pio device monitor -e Esp32Com --port COMx
```

`monitor_raw = yes`: i caratteri partono subito e il comando viene eseguito dopo 1 s senza nuovi caratteri (non serve
Invio). Comandi utili: `help`, `info`, `info_ip`, `reboot`, `debug` / `prod` (log completi o ridotti, salvati in
`settings.json` con riavvio), `microsd` (modalità file).

Nel primo secondo dopo l'avvio una riga `@welcome` avvia la **procedura di benvenuto** (configurazione via USB
dall'App Android): vedi [claude/STATO_PROGETTI.md](claude/STATO_PROGETTI.md#procedura-di-benvenuto).

## Debug

- **Log seriale**: è lo strumento usato finora. `debug: true` nelle impostazioni (o comando `debug`) per i log
  informativi.
- **Debug con breakpoint (JTAG)**: PlatformIO genera `.vscode/launch.json` ("PIO Debug") all'apertura, ma in
  `platformio.ini` non c'è `debug_tool`. L'ESP32 classico non ha JTAG integrato: servirebbe una sonda esterna
  (es. ESP-Prog su GPIO 12-15, con `debug_tool = esp-prog`). Non risulta configurato né provato.

## Test

`test/test_settingmodel.cpp` (Unity) gira sulla scheda, non sul PC: `pio test -e Esp32Com --upload-port COMx`.
Non verificato di recente.

## Struttura del codice

`src/Main.cpp` avvio e loop; `src/MastroServer.*` rete e server; `src/controllers/` API HTTP; `src/services/`
servizi (impostazioni, LED, seriale, comandi); `src/ledEffects/` effetti; `src/wireless/` ricezione dal telecomando;
`src/welcome/` procedura di benvenuto; `src/fileMode/` WebDAV. `lib/` contiene librerie locali versionate.
`dataBackup/` e `compile_commandsBACKUP.txt` sono archivio.
