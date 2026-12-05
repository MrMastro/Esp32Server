# Dispositivi di questo PC (modello)

Copiare in `docs/local/DISPOSITIVI.md` (ignorato da git) e compilare. **Niente password qui**: stanno in
`ota_local.ini` e nei file di impostazioni locali. Gli IP sull'hotspot del telefono cambiano: annotare la data.

## Schede

| Nome (`deviceName`) | Ruolo | MAC | Ultimo IP (data) | COM | Target OTA | Note |
| --- | --- | --- | --- | --- | --- | --- |
| NomeScheda | MastroDevice | AA:BB:CC:DD:EE:FF | 192.168.x.y (AAAA-MM-GG) | COMx | `esp32_1` (radice) | scheda per le prove |
| NomeTelecomando | MastroRemote | AA:BB:CC:DD:EE:01 | 192.168.x.z | COMy | `esp32_1` (telecomando) | |

## Reti

| Rete | Note |
| --- | --- |
| Nome hotspot | 2,4 GHz, gateway ... |

## Telefoni di prova

| Modello | Android | WebView | Note (debug wireless, cavi) |
| --- | --- | --- | --- |

## Backup fuori dalla repository

| Percorso | Contenuto |
| --- | --- |
| `%USERPROFILE%\...` | backup flash / impostazioni di ... |
