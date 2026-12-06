import type { Esp32Model } from './Esp32Model'
import { normalizeDeviceColor } from './InfoEsp32Model'

// MastroDevice comandato dal telecomando: espDevices.json. Stessi limiti di RemoteSettingsStore.cpp.
export interface EspDevice {
  deviceName: string
  ip: string
  macAdress: string
  // pallino sullo schermo del telecomando, #RRGGBB: non si modifica qui, è il colore delle impostazioni del
  // MastroDevice, che il telecomando riceve a ogni accoppiamento (per un dispositivo nuovo si invia quello noto all'app)
  deviceColor?: string
  devicePassword: string
  enable: boolean
}

export const ESP_DEVICES_MAX = 10

const bytes = (text: string) => new TextEncoder().encode(text).length // il firmware conta i byte
const IP = /^((\d|[1-9]\d|1\d\d|2[0-4]\d|25[0-5])(\.(?!$)|$)){4}$/
const MAC = /^([0-9A-F]{2}:){5}[0-9A-F]{2}$/

export const normalizeMac = (mac: string) => mac.trim().toUpperCase()

// null se va tutto bene
export const validateEspDevices = (devices: EspDevice[]): string | null => {
  if (devices.length > ESP_DEVICES_MAX) return `MastroDevices: al massimo ${ESP_DEVICES_MAX}`
  for (const [i, d] of devices.entries()) {
    const label = d.deviceName || `MastroDevice ${i + 1}`
    if (!d.deviceName) return `${label}: inserire il nome`
    if (bytes(d.deviceName) > 32) return `${label}: il nome può avere al massimo 32 caratteri`
    if (!IP.test(d.ip) || d.ip === '0.0.0.0') return `${label}: indirizzo IP non valido`
    if (!MAC.test(normalizeMac(d.macAdress))) return `${label}: MAC non valido (AA:BB:CC:DD:EE:FF)`
    if (bytes(d.devicePassword) > 64) return `${label}: la password può avere al massimo 64 caratteri`
    const other = devices.findIndex((o) => normalizeMac(o.macAdress) === normalizeMac(d.macAdress))
    if (other < i) return `${label}: stesso MAC di ${devices[other].deviceName || `MastroDevice ${other + 1}`}`
  }
  return null
}

export interface KnownDevice {
  known: Esp32Model
  index: number // posizione nella lista del telecomando, -1 se manca
  changes: string[] // cosa cambierebbe aggiornandolo (solo la password)
  stale: string[] // nome e IP diversi da quelli noti all'app: li aggiorna la ricerca del telecomando, non l'app
}

// Confronta un dispositivo noto all'app con la lista del telecomando: il MAC lo identifica.
export const compareKnown = (known: Esp32Model, devices: EspDevice[], password: string): KnownDevice => {
  const info = known.infoConnection!
  const index = devices.findIndex((d) => normalizeMac(d.macAdress) === normalizeMac(info.macAdress))
  const device = devices[index]
  const changes: string[] = []
  const stale: string[] = []
  if (device) {
    if (device.deviceName !== info.deviceName) stale.push(`nome: ${device.deviceName || '-'} → ${info.deviceName}`)
    if (device.ip !== info.ip) stale.push(`IP: ${device.ip || '-'} → ${info.ip}`)
    if (password && device.devicePassword !== password) changes.push('password')
  }
  return { known, index, changes, stale }
}

// Aggiunge (con il colore noto all'app) o aggiorna: di un dispositivo già presente cambia solo la password,
// se l'app la conosce. Nome, IP, MAC e colore non si modificano dall'app.
export const applyKnown = ({ known, index }: KnownDevice, devices: EspDevice[], password: string) => {
  const { deviceName, ip, macAdress, deviceColor } = known.infoConnection!
  if (index < 0) {
    devices.push({ deviceName, ip, macAdress: normalizeMac(macAdress), deviceColor: normalizeDeviceColor(deviceColor), devicePassword: password, enable: true })
  } else if (password) {
    devices[index].devicePassword = password
  }
}
