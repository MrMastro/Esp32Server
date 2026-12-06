const ConstantApiList = (() => {
    // Funzione principale per inviare una richiesta POST
    const saveSettigsApi =      "/api/v1/saveSettings";
    const getSettingsApi =      "/api/v1/getSettings";
    const sendEffectLedApi =    "/api/v2/ws2811SetEffect";
    const sendStopEffectApi=    "/api/v2/ws2811StopEffect";
    const saveInitialEffectApi= "/api/v1/saveInitialEffect";
    const getAvaibleEffects =   "/api/v1/getAvaibleEffects";
    const getPresetsApi =       "/api/v1/getPresets";
    const savePresetsApi =      "/api/v1/savePresets";
    const loginApi =            "/api/v1/login";
    const getInfoEsp32Hello =   "/api/v1/getInfoHello";
    const searchDevicesApi =    "/api/v1/searchDevices"; // MastroRemote: POST avvia la ricerca, GET lo stato
    const testDeviceApi =       "/api/v1/testDevice"; // MastroRemote: POST prova il collegamento con un MastroDevice, GET l'esito
    // MastroDevice: taratura colori delle strisce WS2811 (anteprima dal vivo, fine, salvataggio senza riavvio)
    const calibrationPreviewApi = "/api/v1/calibration/preview";
    const calibrationEndApi =     "/api/v1/calibration/end";
    const calibrationSaveApi =    "/api/v1/calibration/save";
    // Millisecondi (nella versione Cordova erano secondi)
    const timeoutMs = 15000;
    const timeoutForSearchtMs = 3000;
    // Solo da PC: Chrome apre poche connessioni per volta, un'attesa breve accorcia la scansione
    const connectTimeoutForSearchDevMs = 1000;
    const waitWhileEsp32Rebooting = 5000;
    
    return {
        saveSettigsApi,
        getSettingsApi,
        sendEffectLedApi,
        sendStopEffectApi,
        saveInitialEffectApi,
        loginApi,
        getPresetsApi,
        savePresetsApi,
        getInfoEsp32Hello,
        searchDevicesApi,
        testDeviceApi,
        calibrationPreviewApi,
        calibrationEndApi,
        calibrationSaveApi,
        getAvaibleEffects,
        timeoutMs,
        timeoutForSearchtMs,
        connectTimeoutForSearchDevMs,
        waitWhileEsp32Rebooting
    };
})();

export default ConstantApiList;