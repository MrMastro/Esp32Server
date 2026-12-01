export const DeviceRole = {
    DEVICE: "MastroDevice", // ESP32 con i LED
    REMOTE: "MastroRemote"  // telecomando
};

export default class InfoEsp32Model {
    deviceName: string;
    ip: string;
    macAdress: string;
    role: string;

    constructor(deviceName = "",ip ="", macAdress="", role=DeviceRole.DEVICE) {
        // Inizializza i valori del dispositivo
        this.deviceName = deviceName;
        this.ip = ip;
        this.macAdress = macAdress;
        this.role = role;
    }

    // Metodo per aggiornare le impostazioni del dispositivo
    updateInfoEsp32(newInfoEsp32: Partial<InfoEsp32Model>) {
        Object.assign(this, newInfoEsp32);
    }

    static validate(object: any){
        if (object === null || typeof object !== "object") return false;
        return (object.hasOwnProperty("deviceName") && object.hasOwnProperty("ip") && object.hasOwnProperty("macAdress"))
    }

    static createModel(object: any){
        if(this.validate(object)){
            // role assente nei firmware più vecchi, che sono solo MastroDevice
            return new InfoEsp32Model(object.deviceName, object.ip, object.macAdress, object.role);
        }else{
            console.error("Cannot create, the object passed isn't InfoEsp32Model");
            return null;
        }
    }
    
}