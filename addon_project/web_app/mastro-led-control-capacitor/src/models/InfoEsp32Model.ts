export const DeviceRole = {
    DEVICE: "MastroDevice", // ESP32 con i LED
    REMOTE: "MastroRemote"  // telecomando
};

// Colore di un dispositivo ("deviceColor" nelle impostazioni e in getInfoHello): "#RRGGBB", se manca bianco.
export const DEVICE_COLOR_DEFAULT = "#FFFFFF";
export const isDeviceColor = (color: unknown): color is string => typeof color === "string" && /^#[0-9a-f]{6}$/i.test(color);
export const normalizeDeviceColor = (color: unknown) => (isDeviceColor(color) ? color.toUpperCase() : DEVICE_COLOR_DEFAULT);

export default class InfoEsp32Model {
    deviceName: string;
    ip: string;
    macAdress: string;
    role: string;
    deviceColor: string;

    constructor(deviceName = "",ip ="", macAdress="", role=DeviceRole.DEVICE, deviceColor = DEVICE_COLOR_DEFAULT) {
        // Inizializza i valori del dispositivo
        this.deviceName = deviceName;
        this.ip = ip;
        this.macAdress = macAdress;
        this.role = role;
        this.deviceColor = deviceColor;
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
            // role e deviceColor assenti nei firmware più vecchi (role: sono solo MastroDevice)
            return new InfoEsp32Model(object.deviceName, object.ip, object.macAdress, object.role, normalizeDeviceColor(object.deviceColor));
        }else{
            console.error("Cannot create, the object passed isn't InfoEsp32Model");
            return null;
        }
    }

}
