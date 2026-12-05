# Setup di un PC nuovo (Windows)

Obiettivo: dopo il clone poter compilare, caricare e debuggare MastroDevice, MastroRemote e App Android come sul
PC attuale. Riferimento: Windows 11, VS Code. Le versioni tra parentesi sono quelle del PC di partenza (2026-12-05):
versioni uguali o più recenti vanno bene salvo dove indicato.

## 1. Programmi

| Programma | Serve a | Note |
| --- | --- | --- |
| **Git** (2.45) | clone | dopo l'installazione: `git config --global core.longpaths true` (le cartelle generate di Cordova superano i 260 caratteri) |
| **VS Code** | tutto | estensioni al punto 2 |
| **Python 3** (3.12) | PlatformIO | di solito lo installa l'estensione PlatformIO da sola |
| **Node.js 24+** (24.8, npm 11.6) | App Android | `package.json` richiede `node >= 24` |
| **Android Studio** | SDK, JDK 21, debug codice nativo | installare nel percorso predefinito `C:\Program Files\Android\Android Studio`: `scripts/gradle.mjs` cerca lì il JDK (`jbr`) |
| Driver **CH340** | porta USB dei MastroDevice (ESP32 DevKit) | il MastroRemote (ESP32-C6, USB nativa) non ne ha bisogno |
| JDK 17 | solo app Cordova (congelata) | facoltativo |

Dall'**SDK Manager** di Android Studio:

- SDK Platforms: **Android API 37** (`compileSdkVersion = 37` in `android/variables.gradle`);
- SDK Tools: Android SDK Build-Tools (36), **Platform-Tools** (adb), Command-line Tools.

Gradle (9.8.2) e il plugin Android (9.4.1) li scarica il wrapper al primo build: non vanno installati.

## 2. Estensioni VS Code

Indispensabili:

- `platformio.platformio-ide` (PlatformIO; installa da sé Python e il core in `%USERPROFILE%\.platformio`)
- `vue.volar` (Vue)
- `anthropic.claude-code`

Utili (presenti sul PC di partenza): `ms-vscode.cpptools`, `marus25.cortex-debug` (debug JTAG),
`vscjava.vscode-gradle`, `redhat.java`, `davidanson.vscode-markdownlint`, `ms-ceintl.vscode-language-pack-it`.

Il debugger Chrome/Edge usato dall'App Android (`"type": "chrome"`) è già incluso in VS Code.

`.vscode/extensions.json` della radice (non versionato, lo crea PlatformIO) sconsiglia `pioarduino.pioarduino-ide`:
non installarla, il MastroRemote usa la piattaforma pioarduino ma con l'estensione PlatformIO normale.

## 3. Variabili d'ambiente (utente)

| Variabile | Valore | Note |
| --- | --- | --- |
| `ANDROID_HOME` | cartella dell'SDK, es. `%LOCALAPPDATA%\Android\Sdk` | obbligatoria: gli script dell'app trovano `adb` da qui |
| `Path` | aggiungere `%ANDROID_HOME%\platform-tools` | per usare `adb` dal terminale |
| `Path` | aggiungere `%USERPROFILE%\.platformio\penv\Scripts` | per usare `pio` da PowerShell fuori dal terminale PlatformIO |
| `CAPACITOR_JAVA_HOME` | JDK 21+ | solo se Android Studio non è nel percorso predefinito |
| `JAVA_HOME` | JDK 17 | solo per Cordova; l'app Capacitor non lo usa se trova un JDK 21 |

Sul PC di partenza SDK e JDK stanno in una cartella personale (`%USERPROFILE%\.jdk_develops\...`): non è un
requisito, basta che le variabili puntino al posto giusto.

## 4. Clone e file locali

```powershell
git clone <url-della-repository> Esp32Server
cd Esp32Server
```

Poi creare i file non versionati seguendo [FILE_LOCALI.md](FILE_LOCALI.md) (OTA, impostazioni delle schede,
config della microSD, firma release, `docs/local/DISPOSITIVI.md`).

## 5. Primo avvio di ogni progetto

Aprire **una cartella alla volta** in VS Code: ogni progetto ha la sua configurazione e PlatformIO riconosce un
progetto solo se `platformio.ini` è nella cartella aperta.

| Progetto | Cartella da aprire | Primo comando |
| --- | --- | --- |
| MastroDevice | radice | `pio run -e Esp32Com` (scarica espressif32 6.8.1 e le librerie) |
| MastroRemote | `addon_project/remote_control_esp32` | `pio run -e esp32-c6-lcd-1_3` da **PowerShell** (scarica pioarduino in `%USERPROFILE%\.platformio-pioarduino`, molti minuti) |
| App Android | `addon_project/web_app/mastro-led-control-capacitor` | `npm ci` |

Le cartelle `.vscode/` dei due firmware sono generate da PlatformIO all'apertura (sono ignorate da git: contengono
percorsi assoluti). Quella dell'App Android invece è versionata (`launch.json`, `tasks.json`) e funziona subito.

## 6. Verifica finale

- [ ] `pio run -e Esp32Com` finisce con `SUCCESS` (radice)
- [ ] `pio run -e esp32-c6-lcd-1_3` finisce con `SUCCESS` (MastroRemote, da PowerShell)
- [ ] `pio device list` mostra le porte COM delle schede collegate
- [ ] un upload OTA su una scheda nota (vedi [FIRMWARE_MASTRODEVICE.md](FIRMWARE_MASTRODEVICE.md#upload-ota))
- [ ] `npm run build` nell'App Android senza errori
- [ ] F5 con "PC (Chrome)" apre l'app nel browser
- [ ] `adb devices` vede il telefono, F5 con "Telefono (USB)" si ferma su un breakpoint
- [ ] attività "Installa app autonoma (senza PC)" installa e avvia "LedEspert Debug"
- [ ] `npm run android:release` (solo se la chiave di firma è stata copiata)

## Programmi che disturbano le porte seriali

Sul PC di partenza **SignalRGB** e **OrcaSlicer** aprono le porte CH340 e possono tenere un ESP32 in reset
("accesso negato" sulla COM, scheda offline, schede bloccate dopo OTA). Chiuderli prima di lavorare via USB.
Anche PuTTY o un monitor seriale aperto bloccano l'upload.
