export default class InfoEsp32Model {
    deviceName: string;
    ip: string;
    macAdress: string;

    constructor(deviceName = "",ip ="", macAdress="") {
        // Inizializza i valori del dispositivo
        this.deviceName = deviceName;
        this.ip = ip;
        this.macAdress = macAdress;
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
            return new InfoEsp32Model(object.deviceName, object.ip, object.macAdress);
        }else{
            console.error("Cannot create, the object passed isn't InfoEsp32Model");
            return null;
        }
    }
    
}