# Esp32Server: istruzioni per Claude Code

Repository con tre progetti che lavorano insieme. Nomi usati dall'utente (sono anche i valori di `role` in `getInfoHello`):

| Nome | Cartella | Cosa è |
| --- | --- | --- |
| **MastroDevice** | `/` (radice: `src/`, `data/`, `platformio.ini`) | Firmware ESP32 classico con i LED |
| **MastroRemote** | `addon_project/remote_control_esp32` | Firmware telecomando ESP32-C6 con display |
| **App Android** | `addon_project/web_app/mastro-led-control-capacitor` | App Capacitor 9 + Vue 3 + TS |

`addon_project/web_app/mastro-led-control-cordova` è la vecchia app: **congelata, non modificarla**.

## Prima di tutto

Leggi [docs/README.md](docs/README.md): indice della documentazione di ambiente, build, debug e delle note di
passaggio tra sessioni (`docs/claude/`). Se esiste, leggi anche `docs/local/DISPOSITIVI.md` (non versionato:
IP, MAC, porte COM e target OTA delle schede di questo PC).

## Regole fisse (dettagli in docs/claude/REGOLE_UTENTE.md)

- **Git**: chiedi sempre il permesso prima di qualsiasi comando git, anche di sola lettura. I commit li fa l'utente.
- **Dati sensibili**: mai password, IP, MAC o percorsi personali nei file versionati. Vanno nei file locali
  ignorati (elenco in [docs/FILE_LOCALI.md](docs/FILE_LOCALI.md)); nella repo solo i modelli `.example` / `default_*`.
- **Un solo `.gitignore`**, quello della radice (eccezione: quello che PlatformIO rigenera nel MastroRemote).
- **Build e upload firmware da PowerShell**, mai da Git Bash.
- Su schede e telefono: se serve un intervento fisico (BOOT, cavo, conferma a schermo) chiedilo all'utente e
  aspetta il suo via, invece di riprovare.
- Prima di cambiare un'API del MastroDevice, controlla se la usa il MastroRemote e in quel caso avvisa l'utente.
- Rispondi in italiano.
