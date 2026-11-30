const FrontEndMessage = (() => {

    //titlte of alert for front end
    const titleError = "ERRORE";
    const titleSuccess = "SUCCESSO";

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
    const noActiveDevice = "Devi prima avere un dispositivo online e selezionato";
    const noEffects = "Il dispositivo non ha restituito nessun effetto";
    const genericError = "Errore Generico";
    
    return {
        titleSuccess,
        titleError,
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
        genericError
    };
})();

export default FrontEndMessage;