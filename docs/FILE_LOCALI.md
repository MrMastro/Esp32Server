# File locali (non versionati)

Password, IP, MAC e chiavi non stanno in git. Ogni file qui sotto è ignorato dal `.gitignore` della radice; nella
repository c'è il suo modello. Su un PC nuovo: copiare il modello, compilarlo, oppure copiare il file dal vecchio PC
(chiavetta, cloud personale: **non** via git).

## Elenco

| File locale | Modello versionato | Contenuto | Se manca |
| --- | --- | --- | --- |
| `ota_local.ini` (radice) | `ota_local.ini.example` | target OTA dei MastroDevice: `[ota] target`, sezioni `[ota_<nome>]` con `ip` e `password` | l'OTA usa il default di `platformio.ini` (192.168.4.1, AP) |
| `addon_project/remote_control_esp32/ota_local.ini` | `ota_local.ini.example` (stessa cartella) | lo stesso per il MastroRemote | come sopra |
| `data/settings/settings.json` | `data/settings/defaultSettings.json` | impostazioni di **una** scheda MastroDevice (WiFi, password, LED) | finisce nell'immagine LittleFS solo se si fa `uploadfs`; la scheda senza file crea i default da sola |
| `data/settings/mySettings.json`, `effectPreset_sans.json` e simili | — | copie personali delle impostazioni di altre schede | nessun effetto, sono archivio |
| `addon_project/remote_control_esp32/sd_card/config/main_settings.json` | `default_main_settings.json` (stessa cartella) | impostazioni del MastroRemote, da copiare sulla microSD | il telecomando usa i default |
| `addon_project/remote_control_esp32/sd_card/config/espDevices.json` | `espDevices.json.example` | dispositivi conosciuti dal telecomando (IP, MAC, password) | lista vuota; si riempie con RICERCA ESP32 o dall'app |
| `addon_project/web_app/mastro-led-control-capacitor/android/release-signing.properties` | esempio nel README dell'app | percorso e password della chiave di firma release | `npm run android:release` si ferma con un errore; debug e installazione autonoma funzionano |
| chiave `ledespert.jks` (fuori dalla repo, es. `%USERPROFILE%\keystores\`) | — | chiave di firma release | vedi sotto |
| `addon_project/web_app/mastro-led-control-capacitor/android/local.properties` | — | percorso SDK, generato da Android Studio | gli script usano `ANDROID_HOME` |
| `docs/local/DISPOSITIVI.md` | `docs/local.example/DISPOSITIVI.md` | inventario schede: nomi, IP, MAC, COM, target OTA, backup | Claude non conosce le schede: va chiesto all'utente |

Sul MastroRemote la configurazione vera vive sulla **microSD**, non nel PC: i file in `sd_card/config/` sono la
copia di lavoro. La microSD si legge/scrive anche via WiFi (modalità SD, vedi README del telecomando).

## La chiave di firma release

Stato al 2026-12-05: sul PC di partenza **la chiave non è ancora stata creata** (nessun `keystores\ledespert.jks`,
nessun `release-signing.properties`). Quando verrà creata:

- conservarne una copia fuori dal PC insieme alle password: senza la stessa chiave Android rifiuta l'aggiornamento
  dell'app già installata (bisogna disinstallarla e si perdono i suoi dati);
- sul PC nuovo copiare `ledespert.jks` e scrivere `release-signing.properties` con il percorso nuovo (barre `/`).

In alternativa al file nella cartella `android/` si può indicare il percorso con la variabile d'ambiente
`RELEASE_SIGNING_FILE`.

## Backup delle schede (fuori dalla repository)

Sul PC di partenza ci sono backup completi della flash e delle impostazioni di alcune schede (cartelle in
`%USERPROFILE%`, elencate in `docs/local/DISPOSITIVI.md`). Non sono necessari per sviluppare, ma servono per
ripristinare una scheda: copiarli sul PC nuovo insieme agli altri file locali.

## Attenzione a `uploadfs`

`pio run -t uploadfs` (MastroDevice) riscrive **tutta** la partizione LittleFS con il contenuto di `data/`,
compreso `data/settings/settings.json` del PC: su una scheda diversa da quella per cui è stato scritto sovrascrive
WiFi, password e LED. Per cambiare le impostazioni di una scheda già in servizio usare l'App Android o la modalità
file (WebDAV), non `uploadfs`. Dettagli in [FIRMWARE_MASTRODEVICE.md](FIRMWARE_MASTRODEVICE.md#filesystem-littlefs).
