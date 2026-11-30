export default class SettingsModel {
    deviceName: string;
    devicePassword: string;
    communicationMode: string;
    debug: boolean;
    initialEffect: string;
    initialDeltaT: number;
    initialColors: { r: number; g: number; b: number }[];
    ssidAP: string;
    passwordAP: string;
    ssidWIFI: string;
    passwordWIFI: string;
    ledSettings: {
        enableStripWs2811: boolean;
        enableStripWs2811Matrix: boolean;
        numLedWs2811: number;
        numLedWs2811Matrix: number;
        pinLedWs2811: number;
        enableStripRgb: boolean;
        pinLedDinRgb: number;
        pinLedCinRgb: number;
        pinLedWs2811Matrix: number;
    };

    constructor(
        deviceName = "", 
        devicePassword = "", 
        communicationMode = "AP_MODE", 
        debug = false, 
        initialEffect = "NO_EFFECT", 
        initialDeltaT = 0, 
        initialColors = [{r: 0, g: 0, b: 0}],
        ssidAP = "",
        passwordAP = "",
        ssidWIFI = "",
        passwordWIFI = "",
        enableStripRgb = false,
        pinLedDinRgb = 19,
        pinLedCinRgb = 18,
        enableStripWs2811 = false,
        enableStripWs2811Matrix = false,
        numLedWs2811 = 32,
        numLedWs2811Matrix = 128,
        pinLedWs2811 = 5,
        pinLedWs2811Matrix = 21
    ) {
        // Inizializza i valori del dispositivo con quelli passati o di default
        this.deviceName = deviceName;
        this.devicePassword = devicePassword;
        this.communicationMode = communicationMode;
        this.debug = debug;
        this.initialEffect = initialEffect;
        this.initialDeltaT = initialDeltaT;
        this.initialColors = initialColors;
        this.ssidAP = ssidAP;
        this.passwordAP = passwordAP;
        this.ssidWIFI = ssidWIFI;
        this.passwordWIFI = passwordWIFI;
        
        // Impostazioni LED
        this.ledSettings = {
            enableStripWs2811: enableStripWs2811,
            enableStripWs2811Matrix: enableStripWs2811Matrix,
            numLedWs2811: numLedWs2811,
            numLedWs2811Matrix: numLedWs2811Matrix,
            pinLedWs2811: pinLedWs2811,
            enableStripRgb: enableStripRgb,
            pinLedDinRgb: pinLedDinRgb,
            pinLedCinRgb: pinLedCinRgb,
            pinLedWs2811Matrix: pinLedWs2811Matrix
        };
    }

    // Metodo per aggiornare le impostazioni del dispositivo
    updateSettings(newSettings: Partial<SettingsModel>) {
        Object.assign(this, newSettings);
    }

    // Metodo per ottenere la configurazione corrente
    getSettings() {
        return this;
    }
}