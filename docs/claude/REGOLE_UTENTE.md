# Regole dell'utente

Indicazioni date dall'utente nelle sessioni precedenti. Valgono finché l'utente non dice altro.
I nomi delle schede sono in `docs/local/DISPOSITIVI.md` (IP, MAC, COM); qui solo il nome.

## Git

- **Chiedere il permesso prima di qualsiasi comando git** (anche `status`, `stash`, `checkout`): spiegare cosa fa e
  perché, aspettare l'ok. Motivo: il 2026-11-17 un `git stash` / `stash pop` lanciato di iniziativa; l'utente vuole
  il controllo della repository.
- I commit li fa l'utente.
- Un solo `.gitignore`, alla radice. Mai dati sensibili nei file versionati.

## Upload del firmware

- **MastroDevice**: preferire **OTA** (ambiente `Esp32Server`, `$env:OTA_TARGET`). USB solo se l'OTA non va.
- **MastroRemote**: USB o OTA, indifferente.
- Sempre da **PowerShell**, mai da Git Bash.
- Prima di un OTA verso un MastroDevice: una richiesta HTTP dal PC alla scheda (es. `getInfoHello`).
- Porte COM occupate (PuTTY, monitor seriale, SignalRGB, OrcaSlicer): **chiedere all'utente di chiuderle** invece di
  riprovare.
- Schede che richiedono BOOT + RESET: è l'utente a metterle in download; poi esptool con `--before no_reset`.
  **Chiedere aiuto fisico e aspettare il via**, non riprovare in automatico.

## Schede da trattare con cura

- **SanSightDevice**: non fare prove su questa scheda, solo aggiornamenti (e solo con l'ok dell'utente). **Mai**
  salvare, cancellare o avviare l'effetto iniziale (l'utente non vuole doverlo reimpostare). Eccezione decisa
  dall'utente il 2026-12-03: la taratura colori si sviluppa su questa scheda (batteria stabile, matrice buona).
- **HeiligBogen** (ex vecchio MastroDevice): aggiornamenti con l'ok dell'utente; mai `uploadfs` (in `data/` ci sono le
  impostazioni di un'altra scheda).
- **MastroDeviceDebug**: è la scheda per le prove vere (impostazioni, salvataggi).
- Cercare le schede per **MAC**: gli IP sull'hotspot cambiano; una scansione può non vedere schede in modem sleep,
  riprovare l'IP noto.

## Firmware

- Prima di cambiare una funzione/API del MastroDevice confrontare con il MastroRemote; se il telecomando la usa,
  **dirlo all'utente prima**. Il telecomando usa `getInfoHello`, `sendCommand` e `remote/pair`.
- Fonte di verità del formato delle impostazioni: il firmware MastroDevice (non Cordova, non il telecomando).
- `WIRELESS_JOYSTICK.md`: tenere aggiornate la tabella di stato e "Come verificare" dopo ogni modifica al
  collegamento wireless: l'utente la usa per sapere cosa funziona.

## App

- **Mai modificare l'app Cordova**.
- Interfaccia: finestre modali separate, una aperta alla volta, mai una sopra l'altra.
- L'utente non vuole lunghi stress test: basta verificare che funzioni.
- Durante le prove i consensi e i permessi Android li dà l'utente sul telefono.
- L'utente ha pochi cavi USB: spesso usa il debug wireless.

## Proposte già scartate (non riproporre se non chieste)

- Permesso USB prima di collegare il cavo / filtro "Usa sempre" / ritardo dell'effetto iniziale nel firmware
  (2026-12-02, "lasciamo stare").
- "Usa la WiFi attuale del telefono" nella configurazione.
- SmartConfig / ESP-Touch e provisioning via AP al posto del cavo USB.
- Autenticazione su `sendCommand`: aperta, ma l'utente ha detto di non toccarla per ora (2026-12-01).
