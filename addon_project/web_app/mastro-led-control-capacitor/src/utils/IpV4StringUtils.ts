import TextUtils from "./TextUtils";

export interface LocalNetwork {
    name?: string;
    ip: string;
    prefix: number; // lunghezza della maschera: 24 = 255.255.255.0
    hotspot?: boolean;
}

// Oltre /22 (1022 indirizzi) la scansione durerebbe troppo: si cercano solo i 254 vicini.
const MIN_PREFIX = 22;
const DEFAULT_PREFIX = 24;

// IpV4StringUtils.js
const IpV4StringUtils = (() => {

    //192.168.1.200

    //only for 3 octects for network and 1 octect for host
    const getNumberLastDigit = (adress: any) => {
        let digitAdress = adress;
        digitAdress = digitAdress.split(".");
        return TextUtils.textToIntegerNumber(digitAdress.at(digitAdress.length -1));
    }

    //only for 3 octects for network and 1 octect for host
    const getAdressWithIndexHost = (adress: any, indexHost: any) => {
        let result = "";
        let digitAdress = adress;
        digitAdress = digitAdress.split(".");
        digitAdress[digitAdress.length -1] = new String(indexHost);
        digitAdress.forEach( (digit3: string) => {
            result += digit3 + ".";
        });
        result = result.slice(0,-1);
        return result;
    }

    // Indirizzi da cercare in una rete, esclusi quello di rete, il broadcast e il proprio.
    const getHostsToScan = ({ ip, prefix }: LocalNetwork): string[] => {
        const size = 2 ** (32 - (prefix >= MIN_PREFIX && prefix <= 30 ? prefix : DEFAULT_PREFIX));
        const address = ip.split(".").reduce((value, octet) => value * 256 + Number(octet), 0);
        const first = address - (address % size);
        const hosts: string[] = [];
        for (let host = first + 1; host < first + size - 1; host++) {
            if (host === address) continue;
            hosts.push([2 ** 24, 2 ** 16, 2 ** 8, 1].map((unit) => Math.floor(host / unit) % 256).join("."));
        }
        return hosts;
    }

    return {
        getHostsToScan,
        getNumberLastDigit,
        getAdressWithIndexHost
    };
})();

// Exporta il modulo
export default IpV4StringUtils;