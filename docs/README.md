# Documentazione di sviluppo

Punto di partenza per chi (persona o Claude Code) apre la repository su un PC nuovo, o riprende il lavoro in una
nuova sessione. La documentazione funzionale di ogni progetto resta nel suo README; qui ci sono ambiente,
procedure e note di passaggio.

## Ambiente e procedure

| Documento | Quando leggerlo |
| --- | --- |
| [SETUP_NUOVO_PC.md](SETUP_NUOVO_PC.md) | PC nuovo: programmi da installare, variabili d'ambiente, verifica finale |
| [FILE_LOCALI.md](FILE_LOCALI.md) | Tutti i file non versionati (password, IP, chiavi): da quale modello si creano, cosa copiare dal vecchio PC |
| [FIRMWARE_MASTRODEVICE.md](FIRMWARE_MASTRODEVICE.md) | Build, upload USB/OTA, filesystem, monitor seriale e debug del firmware LED |
| [FIRMWARE_MASTROREMOTE.md](FIRMWARE_MASTROREMOTE.md) | Lo stesso per il telecomando ESP32-C6 |
| [APP_ANDROID.md](APP_ANDROID.md) | App Capacitor: debug su PC, su telefono (USB o wireless), installazione autonoma, release |
| [NUOVI_DISPOSITIVI.md](NUOVI_DISPOSITIVI.md) | Mettere in servizio un ESP32 nuovo o un telefono Android nuovo |
| [TODO.md](TODO.md) | Miglioramenti dell'ambiente rimandati (workspace VS Code, debug JTAG, chiave release, tag) |

## Note di passaggio tra sessioni di Claude Code

Raccolte in [claude/](claude/) (prima erano nella memoria locale di Claude Code, fuori dalla repository):

| Documento | Contenuto |
| --- | --- |
| [claude/REGOLE_UTENTE.md](claude/REGOLE_UTENTE.md) | Come l'utente vuole che si lavori: git, upload, schede da non toccare, stile |
| [claude/STATO_PROGETTI.md](claude/STATO_PROGETTI.md) | Decisioni prese e stato di ogni filone di lavoro (app, wireless, procedura di benvenuto...) |
| [claude/TRAPPOLE.md](claude/TRAPPOLE.md) | Problemi già incontrati e come evitarli |

Aggiornali alla fine di ogni lavoro importante: sono l'unica memoria che passa da un PC all'altro.
Le date sono assolute (AAAA-MM-GG).

## Dati di questo PC (non versionati)

`docs/local/` è ignorata da git. Contiene `DISPOSITIVI.md`: nomi, IP, MAC, porte COM, target OTA e percorsi dei
backup delle schede. Su un PC nuovo si crea da [local.example/DISPOSITIVI.md](local.example/DISPOSITIVI.md)
oppure si copia a mano dal vecchio PC.

## Altri documenti nella repository

- [README.md](../README.md): MastroDevice (preset, modalità file WebDAV, roadmap)
- [addon_project/remote_control_esp32/README.md](../addon_project/remote_control_esp32/README.md): MastroRemote (API, SD, menu, comandi seriali)
- [addon_project/remote_control_esp32/docs/WIRELESS_JOYSTICK.md](../addon_project/remote_control_esp32/docs/WIRELESS_JOYSTICK.md): collegamento telecomando ↔ dispositivi, **fonte di verità** per quel tema
- [addon_project/web_app/mastro-led-control-capacitor/README.md](../addon_project/web_app/mastro-led-control-capacitor/README.md): App Android, uso rapido
