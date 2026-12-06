# Trappole note

## Ambiente Windows

- **Git Bash**: non usarlo per PlatformIO. pioarduino (MastroRemote) non installa la toolchain sotto MSYS; un upload
  con l'output passato a cmdlet PowerShell ha bloccato esptool e lasciato la scheda nel bootloader.
- `git status` può mostrare "Filename too long" sulle cartelle generate di Cordova: `git config core.longpaths true`.
- **SignalRGB** e **OrcaSlicer** aprono le porte CH340 e tengono le schede in reset o bloccate dopo un OTA: chiuderli.
- Aprire una porta CH340 (MastroDevice) resetta la scheda.
- La modalità file/SD (WebDAV) richiede il servizio Windows **WebClient**; dopo un errore Windows lo ricorda per 60 s.

## Firmware

- Il firmware deve restare sotto 1,9 MB, altrimenti con `min_spiffs.csv` l'OTA non funziona più.
- Cambiare tabella partizioni (`Esp32Com` ↔ `Esp32ComBT`, o una scheda nata con `huge_app`) sposta LittleFS:
  impostazioni da riscrivere. Una migrazione già fatta ha richiesto bootloader + partizioni + `boot_app0` + firmware +
  immagine LittleFS personalizzata scritti in una sola sessione esptool. Prima: backup completo della flash.
- `uploadfs` scrive i file del PC (`data/`), non quelli della scheda.
- OTA sull'hotspot del telefono senza una richiesta HTTP preventiva dal PC: "No response from device".
- La scansione della rete può non vedere schede in modem sleep: riprovare l'IP noto.
- Non fidarsi dell'`ip` restituito da `getInfoHello`: un ESP32 in AP+STA dichiara l'indirizzo dell'AP (192.168.4.1)
  pur rispondendo sull'hotspot. Usare l'indirizzo che ha risposto.
- La decodifica base64 dell'header `Authorization` nel firmware è fatta a mano: l'encoder del core va a capo a
  72 caratteri.
- Modem sleep attivo su entrambi gli ESP32: il primo contatto HTTP diretto falliva; il telecomando lo spegne durante
  l'accoppiamento.

## App Android

- Timeout: Cordova li esprimeva in secondi, CapacitorHttp in millisecondi e sul web li ignora: il proxy di Vite li
  applica tramite gli header `X-Esp32-Timeout` / `X-Esp32-Connect-Timeout`.
- Il debug su telefono aggiunge un commento-marcatore a `network_security_config.xml`: `npm run android:sync` lo
  toglie, lanciarlo prima di un commit.
- ESP32 in AP_MODE (WiFi senza internet): Android può instradare le richieste sui dati mobili. Da verificare.
- L'hotspot deve essere a 2,4 GHz; la sua sottorete è casuale.
- Il minificatore CSS rompe le animazioni dell'omino (`build.cssMinify: false` in `vite.config.ts`).
- `src/controllers/Esp32ConnectionController.ts` contiene codice vecchio escluso da `tsc`.
- Il permesso USB Android si ottiene solo a dispositivo collegato.
- MastroRemote: al reset la USB nativa del C6 ri-enumera, la porta seriale sparisce e ricompare.
