# Stato dei progetti e decisioni

Riassunto delle sessioni precedenti (fino al 2026-12-05). Quello che è "non committato" qui potrebbe esserlo nel
frattempo: controllare con l'utente (e chiedere prima di lanciare git). Aggiornare questo file a fine lavoro.

## Nomi

MastroDevice = firmware radice (LED) · MastroRemote = `remote_control_esp32` · App Android = app Capacitor.
Sono anche i valori di `role` di `getInfoHello` (campo assente = firmware MastroDevice vecchio).
"Ingranaggio delle impostazioni" = l'icona attrezzi già presente nell'app.

## App Android: migrazione Cordova → Capacitor

Decisa il 2026-11-30: l'app Capacitor sostituirà quella Cordova, che resta la versione stabile di riferimento ed è
congelata.

| Fase | Stato |
| --- | --- |
| 1 Base | fatta, committata |
| Setup debug/release | fatto; F5 + breakpoint su telefono via USB verificati (Xiaomi M2101K7BNY, Android 13, WebView 132); debug wireless funzionante |
| 2 Rete (HTTP, IP locale, ricerca ESP32) | fatta, committata. Plugin `LocalNetworkPlugin`, `LocalNetworkService`, `useEsp32Connections`. Un tocco sulla lente rileva la rete da solo, hotspot per primo (`LocalNetwork.getNetworks`). Ricerca trovata in ~14 s con parallelismo 64 (se spariscono dispositivi provare 32) |
| 3 Comandi LED | fatta (`LedService`, `useLedCommands`); start/stop/lista effetti verificati su due schede in hotspot |
| 4 Login e impostazioni | fatta (`SettingsService`, `useDeviceSettings`, `SettingModel.ts`); verificata su MastroDeviceDebug |
| 5 Confronto con Cordova su schede vere | rimandata dall'utente: per ora solo correzioni |

Decisioni:

- Il salvataggio delle impostazioni rimanda **tutto** il JSON letto dalla scheda: il firmware azzera i campi mancanti
  (`joystickSettings`, `ota_upload`): bug presente in Cordova.
- Dal 2026-12-01 `getSettings` / `saveSettings` del MastroDevice richiedono
  `Authorization: Basic base64(deviceName:devicePassword)`; l'app Cordova non riesce più a leggere/salvare le
  impostazioni con il firmware nuovo.
- Connessione instabile: un dispositivo trovato disconnesso viene tolto dalla selezione ma resta selezionabile; i
  comandi vanno a tutti i selezionati anche se offline (riselezionare = riprovare); una risposta lo rimette online
  ma non lo riseleziona (tranne quando lo trova una ricerca).
- La lista dispositivi viene sostituita da ogni ricerca riuscita (l'utente: lasciare così per ora).
- Impostazioni MastroRemote nell'app (fatte e provate 2026-12-01): `main_settings`, `joystick`, `wireless`,
  `espDevices` (modale a parte, pulsante a sinistra dell'ingranaggio). Reti WiFi e MastroDevices hanno ciascuna il
  proprio Salva. Telecomandi sempre in cima alla lista; dispositivi riconosciuti per MAC.
- Preset degli effetti: API `getPresets` / `savePresets` (16 KB, nessun limite sul numero), schermata `EffectsView`
  dal pulsante scintille. L'effetto iniziale non è un preset (sta in `settings.json`) ma si modifica nella stessa
  schermata; il vecchio menu "Gestisci Effetto Iniziale" e `saveInitialEffect` non autenticato restano com'erano.
  K1-K18 sono comandi semplici.
- Taratura colori (2026-12-03): per striscia, `ledSettings.colorCalibrationWs2811Matrix` / `colorCalibrationWs2811`
  `{enableCurrentLimiter, maxCurrentMa, gainR/G/B 30-100}`; assente = neutra (limitatore spento). API
  `/api/v1/calibration/preview|end|save`. Pulsante "Taratura colori" → `CalibrationView`. API verificate da PC;
  interfaccia e resa dei LED non ancora controllate dall'utente; deve funzionare anche sulla striscia WS2811.
- Effetto predefinito del firmware: `MULTICOLOR_CONSTANT_EFFECT`.

Non ancora provato: aggiornamento online/offline e ricerca avanzata da telefono, hotspot con dati mobili accesi,
hotspot + WiFi insieme, hotspot di altri telefoni, ESP32 in AP_MODE, permessi Android 17, APK release.

Icona e splash sono ancora quelli predefiniti di Capacitor.

## Procedura di benvenuto

Nome in codice **welcome**; nell'interfaccia "Configura dispositivo via USB" (prima voce del menu generale).
Decisa il 2026-12-02 dopo aver scartato provisioning AP e SmartConfig.

- Il firmware apre una finestra seriale di 1 s all'avvio: una riga `@welcome` entra in modalità benvenuto prima di
  LED, server, OTA e joystick. MastroDevice: strisce spente, LED di stato lampeggiante.
- Ogni risposta `ok` è `{"role":"MastroDevice"|"MastroRemote","settings":{...}}`. Un MastroDevice già avviato
  risponde `restarting {"role"}` e si riavvia in benvenuto (flag NVS); il MastroRemote entra in benvenuto senza
  riavvio. L'app non usa DTR/RTS né il VID USB; riapre la porta (max 2 volte) se sparisce durante l'handshake.
- Salvataggio: `@welcome save {json}`, il firmware valida, prova le reti, risponde `result` (ssid, ip) e si riavvia.
- Dopo il consenso due pulsanti: "Modifica impostazioni" (form completo) e "Prima configurazione" (solo reti WiFi,
  forza WIFI_MODE, poi verifica via HTTP `getInfoHello` all'IP + MAC, aggiunge il dispositivo).
- Verificato su MastroRemote e MastroDeviceDebug (anche con cavo già collegato e scheda in funzione).
- Non provato: passaggio AP → WIFI su scheda davvero in AP_MODE, scheda irraggiungibile, riconnessione della porta,
  errore di validazione, Annulla, risultati "nessuna rete" e AP_MODE, APK release.

## Joystick wireless (MastroRemote → MastroDevice)

Fonte di verità: `addon_project/remote_control_esp32/docs/WIRELESS_JOYSTICK.md`. Fasi 0-5 fatte e verificate.

- Accoppiamento HTTP `POST /api/v1/remote/pair`, poi direzioni via ESP-NOW unicast firmate (HMAC), heartbeat,
  sessioni con modem sleep, timeout di sicurezza 30 s sul dispositivo.
- Modalità `API_CALL` alternativa (`commandTransportMode`): niente ESP-NOW, ogni direzione è un
  `POST /api/v1/sendCommand`.
- SW tenuto > 5 s: **disconnette** tutti (non è una pausa); ripremere riconnette come all'accensione. Se solo alcuni
  sono disconnessi, riconnette quelli.
- Hotspot del telefono: non consegna i broadcast ARP ai client in modem sleep; il telecomando imposta voci ARP
  statiche e manda ARP unicast prima di ogni chiamata HTTP (`espDevicesPrepareArp`).
- `enableJoystick = false` sul MastroDevice disattiva sia il joystick fisico sia il telecomando (pair risponde 403);
  `sendCommand` in API_CALL passa comunque (va bene così).

## Reti WiFi

`wifiNetworks: [{ssid, password, priority}]` (1 = provata per prima, max 10) ha sostituito `ssidWIFI` /
`passwordWIFI` (migrati al caricamento). `WifiNetworks.h` identico nei due firmware. Se nessuna risponde: AP_MODE; in
AP il MastroDevice continua a provare in background solo la rete 1. Fallback AP non provato sull'hardware.

## Altro

- `saveSettings` sul MastroDevice: riavvio 3 s dopo il salvataggio, solo se riuscito.
- Aperto, da non toccare per ora: `sendCommand` non autenticato (con `microsd` / `change_communication_mode` /
  `debug` / `prod` si possono esporre o cambiare le impostazioni).
- I sorgenti di un vecchio prototipo (`led-espert_2`) non sono mai stati in git; prototipi precedenti nei tag locali
  `archive/capacitor-proto-1` e `-2` (tag locali: **non** esistono su un clone nuovo).
