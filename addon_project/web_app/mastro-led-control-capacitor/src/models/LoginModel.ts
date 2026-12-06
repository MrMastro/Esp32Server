export default class LoginModel {
    deviceName: string;
    devicePassword: string;

    constructor() {
        // Inizializza i valori del dispositivo
        this.deviceName = "";
        this.devicePassword = "";
    }

    // Metodo per aggiornare le impostazioni del dispositivo
    updateSettings(newSettings: Partial<LoginModel>) {
        Object.assign(this, newSettings);
    }

    // Metodo per ottenere la configurazione corrente
    getSettings() {
        return {
            deviceName: this.deviceName,
            devicePassword: this.devicePassword,
        };
    }
}