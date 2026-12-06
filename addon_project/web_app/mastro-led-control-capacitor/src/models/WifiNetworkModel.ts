// Reti WiFi conosciute dal dispositivo: stesso formato e stessi limiti di WifiNetworks.h nei firmware.
export interface WifiNetwork {
  ssid: string
  password: string
  priority: number // 1 = la prima da provare
}

export const WIFI_NETWORKS_MAX = 10

const bytes = (text: string) => new TextEncoder().encode(text).length // il firmware conta i byte

// La posizione nella lista è la priorità.
export const renumber = (networks: WifiNetwork[]) => networks.forEach((n, i) => { n.priority = i + 1 })

// null se va tutto bene
export const validateWifiNetworks = (networks: WifiNetwork[]): string | null => {
  if (networks.length > WIFI_NETWORKS_MAX) return `Reti WiFi: al massimo ${WIFI_NETWORKS_MAX}`
  for (const [i, { ssid, password }] of networks.entries()) {
    const label = `Rete ${i + 1}`
    if (!ssid) return `${label}: inserire il nome della rete`
    if (bytes(ssid) > 32) return `${label}: il nome può avere al massimo 32 caratteri`
    if (password && (bytes(password) < 8 || bytes(password) > 63)) return `${label}: password vuota (rete aperta) o da 8 a 63 caratteri`
    const other = networks.findIndex((n) => n.ssid === ssid)
    if (other < i) return `${label}: la rete "${ssid}" è già in posizione ${other + 1}`
  }
  return null
}

// Avvisi per le impostazioni: solo se la lista è cambiata o non basta a collegarsi.
export const wifiNetworksWarning = (mode: string, now: WifiNetwork[], before: WifiNetwork[] = []): string | null => {
  if (mode !== 'WIFI_MODE') return null
  if (now.length === 0) return 'Nessuna rete WiFi: il dispositivo si avvierà come Access Point'
  if (JSON.stringify(now) !== JSON.stringify(before)) return 'Reti WiFi cambiate: dopo il riavvio il dispositivo potrebbe collegarsi a un\'altra rete'
  return null
}
