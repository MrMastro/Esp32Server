const FrontEndMessage = (() => {

    //titlte of alert for front end
    const titleError = "ERRORE";
    const titleSuccess = "SUCCESSO";
    const titlePartial = "COMPLETATO IN PARTE";

    //Message for front end
    const genericSuccessOperation = "Operazione effettuata con successo";
    const updateEffectListSuccess = "Hai aggiornato la lista degli effetti con successo";
    const saveSettingsSuccess = "Impostazioni salvate, il dispositivo sarà riavviato";
    const noConnect = "Impossibile stabilire la connessione con il dispositivo, verifica connessione";
    const unauthorized = "Accesso non autorizzato";
    const unauthorizedWrongCredential = "Impossibile accedere, credenziali errate";
    const unauthorizedRelogin = "Impossibile accedere, prova a rieseguire l'accesso";
    const noLocalNetwork = "Rete locale non trovata: collegati al Wi-Fi, oppure tieni premuta la lente per cercare da un indirizzo IP";
    const localNetworkDenied = "Per cercare i dispositivi consenti all'app l'accesso alla rete locale nelle impostazioni di Android";
    const ipNotPrivate = "Inserisci un indirizzo IP di una rete locale";
    const noActiveDevice = "Devi prima selezionare almeno un dispositivo";
    const noEffects = "Il dispositivo non ha restituito nessun effetto";
    const settingsSavedOnline = "Impostazioni salvate, il dispositivo si è riavviato ed è di nuovo online";
    const settingsSavedOffline = "Impostazioni salvate, ma il dispositivo non è ancora tornato online: attendi e aggiorna lo stato, oppure ripeti la ricerca se hai cambiato rete";
    const settingsUnknown = "Il dispositivo non ha risposto: le impostazioni potrebbero essere state salvate, verifica prima di riprovare";
    const initialEffectRequired = "Il firmware non permette di salvare le impostazioni senza un effetto iniziale: impostane uno e riprova";
    const devicesNotAvailable = "Il telecomando non fornisce la lista dei MastroDevices: aggiorna il firmware o controlla espDevices.json sulla microSD";
    const presetsNotAvailable = "Questo dispositivo non permette ancora di gestire i preset: aggiorna il suo firmware";
    const searchNotAvailable = "Il telecomando non permette ancora di cercare i dispositivi dall'app: aggiorna il suo firmware";
    const searchTimeout = "La ricerca dei dispositivi non è finita in tempo: riapri la lista più tardi";
    const searchUnchanged = "Ricerca finita, nessuna modifica: la lista era già aggiornata";
    const searchSavedOnline = "Dispositivi aggiornati, il telecomando si è riavviato ed è di nuovo online";
    const searchSavedOffline = "Dispositivi aggiornati, ma il telecomando non è ancora tornato online: attendi e riapri la lista";
    const testNotAvailable = "Il telecomando non permette ancora di provare il collegamento: aggiorna il suo firmware";
    const testTimeout = "Il telecomando non ha dato l'esito della prova in tempo: riprova";
    const genericError = "Errore Generico";

    return {
        titleSuccess,
        titleError,
        titlePartial,
        genericSuccessOperation,
        updateEffectListSuccess,
        saveSettingsSuccess,
        noConnect,
        unauthorized,
        unauthorizedWrongCredential,
        unauthorizedRelogin,
        noLocalNetwork,
        localNetworkDenied,
        ipNotPrivate,
        noActiveDevice,
        noEffects,
        settingsSavedOnline,
        settingsSavedOffline,
        settingsUnknown,
        initialEffectRequired,
        devicesNotAvailable,
        presetsNotAvailable,
        searchNotAvailable,
        searchTimeout,
        searchUnchanged,
        searchSavedOnline,
        searchSavedOffline,
        testNotAvailable,
        testTimeout,
        genericError
    };
})();

export default FrontEndMessage;