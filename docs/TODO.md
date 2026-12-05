# Da fare (ambiente di sviluppo)

Idee rimandate dall'utente. Non farle di iniziativa: proporle solo quando l'utente ne parla.

- [ ] **Workspace VS Code multi-cartella** (`Esp32Server.code-workspace` versionato) che apre insieme MastroDevice,
  MastroRemote e App Android con build e debug già funzionanti. Per ora l'utente apre in VS Code la cartella del
  progetto su cui lavora (2026-12-05).
- [ ] **Debug JTAG dei firmware** con breakpoint: ESP32 classico con sonda esterna (es. ESP-Prog,
  `debug_tool = esp-prog`), ESP32-C6 con la sonda integrata (`debug_tool = esp-builtin`). Per ora si usa il log
  seriale.
- [ ] **Chiave di firma release** dell'App Android: da creare quando l'app uscirà dallo sviluppo, con una copia di
  chiave e password conservata fuori dal PC (vedi [FILE_LOCALI.md](FILE_LOCALI.md#la-chiave-di-firma-release)).
- [ ] **Tag git locali dei vecchi prototipi** dell'app (`archive/capacitor-proto-1`, `archive/capacitor-proto-2`):
  esistono solo sul PC di partenza. Decidere se pubblicarli (`git push origin <tag>`) o lasciarli perdere.
