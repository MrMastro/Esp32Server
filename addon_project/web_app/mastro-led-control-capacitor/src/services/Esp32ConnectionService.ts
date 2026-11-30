import HttpUtils from '../utils/HttpUtils';
import IpV4StringUtils from '../utils/IpV4StringUtils';
import ConstantApiList from '../constants/apiList';
import LocalStorageService from './LocalStorageService';
import InfoEsp32Model from '../models/InfoEsp32Model';
import TextUtils from '../utils/TextUtils';
import { ConnectionInfo, Esp32Model } from '../models/Esp32Model';

// Restituisce l'IPv4 del telefono sulla rete locale, null se non disponibile.
// L'implementazione nativa Android arriva con la tappa "Rete".
export type LocalIpProvider = () => Promise<string | null>;

type DeviceFoundCallback = (device: Esp32Model) => void;

// Richieste contemporanee durante la scansione della rete.
const MAX_PARALLEL_REQUESTS = 32;

export default class Esp32ConnectionService {
    private referenceHost: string | null = null;
    private linkedDeviceSearch: Esp32Model[] = [];
    private localStorageService = new LocalStorageService();
    private getLocalIp: LocalIpProvider;

    constructor(getLocalIp: LocalIpProvider = async () => null) {
        this.getLocalIp = getLocalIp;
    }

    getIP() {
        return this.localStorageService.getLocalIp();
    }

    async setLocalIP() {
        this.referenceHost = await this.getLocalIp();
        this.localStorageService.setLocalIp(this.referenceHost);
    }

    private async askInfo(ip: string): Promise<InfoEsp32Model | null> {
        const response = await HttpUtils.getCustom(ip, ConstantApiList.getInfoEsp32Hello, '', ConstantApiList.timeoutForSearchtMs);
        let data = response.data;
        if (typeof data === "string") {
            if (!TextUtils.isJSON(data)) return null;
            data = JSON.parse(data);
        }
        return InfoEsp32Model.createModel(data);
    }

    async setLinkedDeviceSearch(callBackWhenDeviceFound: DeviceFoundCallback | null = null) {
        await this.setLocalIP();
        if (this.referenceHost) {
            await this.searchLinkedDevice(this.referenceHost, false, callBackWhenDeviceFound);
            return;
        }
        // IP locale non disponibile: prova le reti conosciute
        for (const ip of this.localStorageService.getIpListKnown() || []) {
            await this.searchLinkedDevice(ip, true, callBackWhenDeviceFound);
            if (this.linkedDeviceSearch.length > 0) { //ho trovato almeno 1 dispositivo nella rete, interrompo
                break;
            }
        }
    }

    async searchLinkedDevice(ipV4: string, addIpToListKnown: boolean, callBackWhenDeviceFound: DeviceFoundCallback | null = null) {
        const found: Esp32Model[] = [];
        this.linkedDeviceSearch = found;
        this.localStorageService.setEsp32InfoDeviceMem(found);

        let nextHost = 1;
        const worker = async () => {
            while (nextHost < 255) {
                const address = IpV4StringUtils.getAdressWithIndexHost(ipV4, nextHost++);
                let info: InfoEsp32Model | null = null;
                try {
                    info = await this.askInfo(address);
                } catch {
                    // nessun ESP32 a questo indirizzo
                }
                if (info === null) continue;
                const device = new Esp32Model(ConnectionInfo.ONLINE, info);
                found.push(device);
                if (addIpToListKnown) {
                    this.updateIpListKnown(ipV4);
                }
                callBackWhenDeviceFound?.(device);
            }
        };
        await Promise.all(Array.from({ length: MAX_PARALLEL_REQUESTS }, worker));

        this.localStorageService.setEsp32InfoDeviceMem(found);
    }

    updateIpListKnown(ip: any) {
        let list = this.localStorageService.getIpListKnown();
        let found = false;
        if(!Array.isArray(list)){
            list = [];
        }
        list.forEach((ipEl: any) => {
            if(ip == ipEl){
                found = true;
                return;
            }            
        });
        if(!found){
            list.push(ip);
        }
        this.localStorageService.setIpListKnown(list);
    }

    async getLinkedDeviceSearch() {
        return this.linkedDeviceSearch;
    }

    setSingleDeviceOffline(espConnection: { infoConnection: { macAdress: any; }; }) {
        let updateList = this.localStorageService.getEsp32InfoDeviceMem();
        updateList.forEach((esp32: { infoConnection: { macAdress: any; }; connectionState: string; active: boolean; }, i: any) => {
            if (esp32.infoConnection.macAdress == espConnection.infoConnection.macAdress) {//confronto su mac adress perchè è univoco
                esp32.connectionState = ConnectionInfo.OFFLINE;
                esp32.active = false;
            }
        });
        this.linkedDeviceSearch = updateList;
        this.localStorageService.setEsp32InfoDeviceMem(this.linkedDeviceSearch);
    }

    async updateStatusDevices() {
        const updateList = this.localStorageService.getEsp32InfoDeviceMem();
        if (!Array.isArray(updateList)) {
            return;
        }
        await Promise.all(updateList.map(async (esp32) => {
            let info: InfoEsp32Model | null = null;
            try {
                info = await this.askInfo(esp32.infoConnection.ip);
            } catch {
                // dispositivo non raggiungibile
            }
            esp32.active = info !== null;
            esp32.connectionState = info !== null ? ConnectionInfo.ONLINE : ConnectionInfo.OFFLINE;
            if (info !== null) {
                esp32.infoConnection = info; // aggiorno l'esp 32 se ha cambiato le info di connessione
            }
        }));
        this.linkedDeviceSearch = updateList;
        this.localStorageService.setEsp32InfoDeviceMem(this.linkedDeviceSearch);
    }

    async createFakeEsp32(name: string, ip: string, mac: string) {
        let json = {
            "deviceName": name,
            "ip": ip,
            "macAdress": mac
        };
        let esp32InfoFound = InfoEsp32Model.createModel(json);
        if (esp32InfoFound != null) {
            let esp32Found = new Esp32Model(ConnectionInfo.ONLINE, esp32InfoFound);
            this.linkedDeviceSearch.push(esp32Found);
        }
    }

    async createFakeVector() {
        this.createFakeEsp32("MastroDevice", "192.168.64.63", "08:D1:F9:E1:8C:00");
        this.createFakeEsp32("MastroDevice2", "192.168.64.64", "08:D1:F9:E1:8C:22");
        this.createFakeEsp32("MastroDevice3", "192.168.64.65", "08:D1:F9:E1:8C:33");
    }
}