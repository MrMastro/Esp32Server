import HttpUtils, { useDevProxy } from '../utils/HttpUtils';
import IpV4StringUtils, { type LocalNetwork } from '../utils/IpV4StringUtils';
import ConstantApiList from '../constants/apiList';
import LocalStorageService from './LocalStorageService';
import InfoEsp32Model from '../models/InfoEsp32Model';
import TextUtils from '../utils/TextUtils';
import TimeUtils from '../utils/TimeUtils';
import { ConnectionInfo, Esp32Model } from '../models/Esp32Model';

// Restituisce le reti locali: più di una se, per esempio, Wi-Fi e hotspot sono attivi insieme.
export type NetworkProvider = () => Promise<LocalNetwork[]>;

type DeviceFoundCallback = (device: Esp32Model) => void;

// Richieste contemporanee durante la scansione della rete.
const MAX_PARALLEL_REQUESTS = 64;

export default class Esp32ConnectionService {
    private networks: LocalNetwork[] = [];
    private linkedDeviceSearch: Esp32Model[] = [];
    private localStorageService = new LocalStorageService();
    private getNetworks: NetworkProvider;

    constructor(getNetworks: NetworkProvider = async () => []) {
        this.getNetworks = getNetworks;
    }

    getIP() {
        return this.localStorageService.getLocalIp();
    }

    async setLocalIP() {
        this.networks = await this.getNetworks();
        this.localStorageService.setLocalIp(this.networks[0]?.ip ?? null);
    }

    private async askInfo(ip: string): Promise<InfoEsp32Model | null> {
        const response = await HttpUtils.getCustom(ip, ConstantApiList.getInfoEsp32Hello, '', ConstantApiList.timeoutForSearchtMs,
            useDevProxy ? ConstantApiList.connectTimeoutForSearchDevMs : ConstantApiList.timeoutForSearchtMs);
        let data = response.data;
        if (typeof data === "string") {
            if (!TextUtils.isJSON(data)) return null;
            data = JSON.parse(data);
        }
        const info = InfoEsp32Model.createModel(data);
        // Vale l'indirizzo a cui ha risposto: un ESP32 in modalità AP + Wi-Fi dichiara quello del suo access point.
        info?.updateInfoEsp32({ ip });
        return info;
    }

    // Restituisce false se non c'è nessuna rete da cercare.
    async setLinkedDeviceSearch(callBackWhenDeviceFound: DeviceFoundCallback | null = null): Promise<boolean> {
        await this.setLocalIP();
        const useKnown = this.networks.length === 0; // nessuna rete rilevata: prova quelle conosciute
        const known: string[] = this.localStorageService.getIpListKnown() || [];
        const targets = useKnown ? known.map((ip) => ({ ip, prefix: 24 })) : this.networks;
        const found: Esp32Model[] = [];
        const scanned = new Set<string>();
        for (const network of targets) {
            // un indirizzo già cercato non si ripete, anche se le reti si sovrappongono
            const hosts = IpV4StringUtils.getHostsToScan(network).filter((host) => !scanned.has(host));
            hosts.forEach((host) => scanned.add(host));
            await this.scanHosts(hosts, found, callBackWhenDeviceFound);
            if (useKnown && found.length > 0) break; //ho trovato almeno 1 dispositivo nella rete, interrompo
        }
        this.saveSearchResult(found);
        return targets.length > 0;
    }

    async searchLinkedDevice(ipV4: string, addIpToListKnown: boolean, callBackWhenDeviceFound: DeviceFoundCallback | null = null) {
        const found: Esp32Model[] = [];
        // a differenza della ricerca automatica, l'IP scritto a mano può essere proprio quello dell'ESP32
        const hosts = [ipV4, ...IpV4StringUtils.getHostsToScan({ ip: ipV4, prefix: 24 })];
        await this.scanHosts(hosts, found, callBackWhenDeviceFound);
        if (addIpToListKnown && found.length > 0) {
            this.updateIpListKnown(ipV4);
        }
        this.saveSearchResult(found);
    }

    private async scanHosts(hosts: string[], found: Esp32Model[], callBackWhenDeviceFound: DeviceFoundCallback | null) {
        let next = 0;
        const worker = async () => {
            while (next < hosts.length) {
                const address = hosts[next++];
                let info: InfoEsp32Model | null = null;
                try {
                    info = await this.askInfo(address);
                } catch {
                    // nessun ESP32 a questo indirizzo
                }
                // lo stesso ESP32 può rispondere su due reti: il MAC lo identifica
                if (info === null || found.some((d) => d.infoConnection?.macAdress === info.macAdress)) continue;
                const device = new Esp32Model(ConnectionInfo.ONLINE, info);
                found.push(device);
                callBackWhenDeviceFound?.(device);
            }
        };
        await Promise.all(Array.from({ length: MAX_PARALLEL_REQUESTS }, worker));
    }

    // Una ricerca a vuoto non cancella i dispositivi già noti: li segna solo offline.
    private saveSearchResult(found: Esp32Model[]) {
        if (found.length > 0) {
            this.linkedDeviceSearch = found;
        } else {
            const known: Esp32Model[] = this.localStorageService.getEsp32InfoDeviceMem() || [];
            this.linkedDeviceSearch = known.map((d) => this.applyState(d, ConnectionInfo.OFFLINE));
        }
        this.localStorageService.setEsp32InfoDeviceMem(this.linkedDeviceSearch);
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

    setDeviceState(device: Esp32Model, state: string) {
        const list: Esp32Model[] = this.localStorageService.getEsp32InfoDeviceMem() || [];
        list.filter((d) => d.infoConnection?.macAdress === device.infoConnection?.macAdress) //confronto su mac adress perchè è univoco
            .forEach((d) => this.applyState(d, state));
        this.linkedDeviceSearch = list;
        this.localStorageService.setEsp32InfoDeviceMem(list);
    }

    // Un dispositivo disconnesso perde la selezione, ma l'utente può rimetterla per ritentare.
    // Tornare online non la rimette: potrebbe averla tolta l'utente.
    private applyState(device: Esp32Model, state: string) {
        device.connectionState = state;
        if (state === ConnectionInfo.OFFLINE) device.active = false;
        return device;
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
            this.applyState(esp32, info !== null ? ConnectionInfo.ONLINE : ConnectionInfo.OFFLINE);
            if (info !== null) {
                esp32.infoConnection = info; // aggiorno l'esp 32 se ha cambiato le info di connessione
            }
        }));
        this.linkedDeviceSearch = updateList;
        this.localStorageService.setEsp32InfoDeviceMem(this.linkedDeviceSearch);
    }

    // Il firmware si riavvia circa 1 s dopo il salvataggio, poi deve ricollegarsi alla rete.
    async waitReboot(device: Esp32Model, maxMs = 30000): Promise<boolean> {
        const mac = device.infoConnection?.macAdress;
        const ip = device.infoConnection?.ip ?? "";
        await TimeUtils.wait(ConstantApiList.waitWhileEsp32Rebooting);
        let info: InfoEsp32Model | null = null;
        for (const start = Date.now(); info === null && Date.now() - start < maxMs;) {
            try {
                const reply = await this.askInfo(ip);
                if (reply?.macAdress === mac) info = reply; // allo stesso IP potrebbe rispondere un altro dispositivo
            } catch {
                // ancora in riavvio
            }
            if (info === null) await TimeUtils.wait(1000);
        }
        const list: Esp32Model[] = this.localStorageService.getEsp32InfoDeviceMem() || [];
        list.filter((d) => d.infoConnection?.macAdress === mac).forEach((d) => {
            this.applyState(d, info ? ConnectionInfo.ONLINE : ConnectionInfo.OFFLINE);
            if (info) d.infoConnection = info;
        });
        this.linkedDeviceSearch = list;
        this.localStorageService.setEsp32InfoDeviceMem(list);
        return info !== null;
    }

    // Dopo la prima configurazione via cavo: aspetta che il dispositivo risponda all'IP che ha comunicato
    // (con il suo MAC) e lo aggiunge ai dispositivi noti, o li aggiorna. null se entro maxMs non risponde.
    async findConfiguredDevice(ip: string, mac: string, maxMs: number): Promise<Esp32Model | null> {
        let info: InfoEsp32Model | null = null;
        for (const start = Date.now(); info === null && Date.now() - start < maxMs;) {
            try {
                const reply = await this.askInfo(ip);
                if (reply?.macAdress?.toUpperCase() === mac.toUpperCase()) info = reply;
            } catch {
                // ancora in riavvio o non raggiungibile
            }
            if (info === null) await TimeUtils.wait(1000);
        }
        if (info === null) return null;
        const device = new Esp32Model(ConnectionInfo.ONLINE, info);
        const list: Esp32Model[] = this.localStorageService.getEsp32InfoDeviceMem() || [];
        const index = list.findIndex((d) => d.infoConnection?.macAdress === info!.macAdress);
        if (index >= 0) {
            device.active = list[index].active;
            list[index] = device;
        } else list.push(device);
        this.updateIpListKnown(ip);
        this.linkedDeviceSearch = list;
        this.localStorageService.setEsp32InfoDeviceMem(list);
        return device;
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