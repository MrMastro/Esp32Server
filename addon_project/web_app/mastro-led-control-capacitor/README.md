# LedEspert (Capacitor)

App Android per gli ESP32 di Esp32Server: Vue 3, TypeScript, Vite, Capacitor 9.
Sostituirà `mastro-led-control-cordova`, che resta la versione stabile di riferimento.

## Requisiti

- Node 24+
- Android SDK con Platform 37, variabile `ANDROID_HOME`
- JDK 21+: quello di Android Studio, oppure `CAPACITOR_JAVA_HOME`. `JAVA_HOME` può restare al JDK 17 di Cordova.

Prima volta: `npm ci`

## Debug

Aprire **questa cartella** in VS Code, scegliere la configurazione in "Esegui e debug" e premere F5.
Le modifiche al codice si vedono subito, senza reinstallare.

- **PC (Chrome)**: senza telefono. Le chiamate agli ESP32 passano da un proxy di Vite. Le funzioni native Android non ci sono.
- **Telefono (USB)**: breakpoint in VS Code, app sul telefono. Serve il debug USB attivo.
  L'app "LedEspert Debug" si installa accanto a quella release e funziona solo con il PC collegato.
- **Senza PC**: menu Terminale > Esegui attività > "Installa app autonoma (senza PC)", oppure `npm run android:install`.
  Le pagine sono dentro l'app. Usa la stessa app di "Telefono (USB)": l'ultima installata sostituisce l'altra.

I breakpoint sul codice di avvio scattano ricaricando la pagina (icona di riavvio nella barra di debug).
Il codice nativo (Java/Kotlin) si debugga da Android Studio: `npm run android:open`.

## Build release

Una volta sola, creare la chiave fuori dal repository:

```powershell
mkdir $HOME\keystores -Force
& "$env:JAVA_HOME\bin\keytool.exe" -genkeypair -v -keystore "$HOME\keystores\ledespert.jks" -alias ledespert -keyalg RSA -keysize 4096 -validity 10000
```

e il file `android/release-signing.properties` (ignorato da git), con le barre `/` nel percorso:

```properties
storeFile=C:/Users/NOME/keystores/ledespert.jks
storePassword=...
keyAlias=ledespert
keyPassword=...
```

**Conservare una copia di chiave e password**: senza, non si può aggiornare l'app già installata.

Poi, per ogni versione: aggiornare `version` in `package.json` e lanciare `npm run android:release`.
L'APK finisce in `release/`.
