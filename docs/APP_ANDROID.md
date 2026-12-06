# App Android (`addon_project/web_app/mastro-led-control-capacitor`)

Vue 3 + TypeScript + Vite + Capacitor 9. App ID `com.mastroconnect.ledespert`; la variante debug ha il suffisso
`.debug` e il nome "LedEspert Debug", quindi convive con la release e con la vecchia app Cordova.
Distribuzione: APK installato a mano, compilato solo sul PC.

Aprire in VS Code **la cartella dell'app** (non la radice): `launch.json` e `tasks.json` versionati stanno in
`.vscode/` di quella cartella e funzionano solo così.

## Requisiti

- Node 24+; prima volta `npm ci`.
- `ANDROID_HOME` impostata, SDK Platform 37, Platform-Tools (vedi [SETUP_NUOVO_PC.md](SETUP_NUOVO_PC.md)).
- JDK 21+: `scripts/gradle.mjs` lo cerca in quest'ordine: `CAPACITOR_JAVA_HOME`,
  `C:\Program Files\Android\Android Studio\jbr`, `JAVA_HOME`. Così `JAVA_HOME` può restare al JDK 17 di Cordova.
- TypeScript resta alla 6: `vue-tsc` non supporta ancora la 7.

## Script npm

| Script | Cosa fa |
| --- | --- |
| `npm run dev` | Vite su `127.0.0.1:5173` (porta fissa) |
| `npm run build` | typecheck + build in `dist/` |
| `npm run android:sync` | build + `cap sync android` (riporta anche `network_security_config.xml` com'era: lanciarlo prima di un commit dopo il debug) |
| `npm run android:debug` | prepara il debug su telefono (lo usa F5) |
| `npm run android:install` | installa la versione debug **autonoma** |
| `npm run android:release` | APK release firmato in `release/LedEspert-<versione>.apk` |
| `npm run android:open` | apre il progetto in Android Studio |

## I tre modi di debug

### PC (Chrome) — senza telefono

F5 con la configurazione **"PC (Chrome)"**: avvia Vite e apre Chrome in una finestra stretta. Le chiamate agli
ESP32 passano dal proxy di Vite (`/__esp32/<ip>/...`, solo IP privati) perché gli ESP32 non mandano header CORS. Il
proxy elenca anche le reti del PC per la ricerca dispositivi. Le funzioni native (seriale USB, rete Android) non ci
sono. Il PC deve essere sulla stessa rete delle schede.

### Telefono (USB o wireless) — breakpoint in VS Code

F5 con **"Telefono (USB)"**. L'attività "Prepara telefono" avvia Vite ed esegue `scripts/debug-android.mjs`:

1. build se manca `dist/`, `cap sync` con `CAP_DEV_SERVER=http://localhost:5173` (l'app carica le pagine da Vite);
2. Gradle `assembleDebug`, installazione dell'APK, `adb reverse tcp:5173`;
3. avvia l'app, trova il socket DevTools della WebView e lo inoltra su `127.0.0.1:9333`, dove si attacca VS Code.

Le modifiche al codice si vedono subito senza reinstallare. Per i breakpoint nel codice di avvio: ricaricare la
pagina (icona di riavvio nella barra di debug). In questo modo l'app funziona **solo** con il PC collegato.
Il codice nativo (Java: `LocalNetworkPlugin`, `UsbSerialPlugin`) si debugga da Android Studio.

Con più dispositivi adb collegati: `$env:ANDROID_SERIAL = "<id>"` (lo mostra `adb devices`); gli emulatori vengono
scartati se c'è un telefono vero.

### Senza PC — app autonoma

Terminale → Esegui attività → **"Installa app autonoma (senza PC)"**, oppure `npm run android:install`. Fa typecheck,
build, `cap sync` senza dev server, `assembleDebug`, installa, toglie `adb reverse` e avvia. Le pagine sono dentro
l'APK: si può scollegare il telefono e usare l'app sul campo (hotspot, schede vere). Il PC serve solo per
installarla. Usa lo stesso ID della variante "Telefono (USB)": l'ultima installata sostituisce l'altra.

## Debug wireless (senza cavo)

Sul telefono: Opzioni sviluppatore → **Debug wireless**.

- Telefono nuovo, **prima volta**: "Associa dispositivo con codice di accoppiamento", poi dal PC
  `adb pair <ip>:<porta-di-associazione> <codice>`.
- Ogni volta: `adb connect <ip>:<porta>` (la porta è quella mostrata in "Debug wireless" e cambia a ogni attivazione).
- Se `adb devices` resta vuoto:

  ```powershell
  adb kill-server
  $env:ADB_MDNS_OPENSCREEN = "1"; adb start-server
  adb mdns services
  adb connect <ip>:<porta>
  ```

Telefono e PC devono stare sulla stessa rete. Se il telefono fa da hotspot, il PC si collega al suo hotspot.

## Release

Chiave e `android/release-signing.properties` come da [README dell'app](../addon_project/web_app/mastro-led-control-capacitor/README.md#build-release)
e [FILE_LOCALI.md](FILE_LOCALI.md#la-chiave-di-firma-release). Per ogni versione: aggiornare `version` in
`package.json` (da qui derivano `versionName` e `versionCode` = M·10000 + m·100 + p) e lanciare
`npm run android:release`. La release è minificata (R8/ProGuard): provarla su telefono prima di distribuirla.

## Note di rete

- `network_security_config.xml` permette HTTP in chiaro ovunque: gli ESP32 parlano solo HTTP con IP non noti.
- Il caso d'uso principale è l'**hotspot del telefono** (2,4 GHz, le schede non vedono il 5 GHz). La sottorete
  dell'hotspot cambia: mai IP fissi nel codice.
- Altre trappole note in [claude/TRAPPOLE.md](claude/TRAPPOLE.md#app-android).

## Struttura del codice

`src/App.vue` e `src/pages/EspControlPage.vue` (pagina unica); `src/views/` componenti e modali;
`src/controllers/` composable (`useEsp32Connections`, `useLedCommands`, `useDeviceSettings`...); `src/services/` HTTP,
rete locale, seriale USB, preset, taratura; `src/models/` modelli che rispecchiano il firmware (fonte di verità: il
firmware MastroDevice, non Cordova). Plugin nativi in `android/app/src/main/java/com/mastroconnect/ledespert/`.
