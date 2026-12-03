import ConstantApiList from '../constants/apiList'
import GenericErrorException from '../exceptions/GenericErrorException'
import type RemoteSettingModel from '../models/RemoteSettingModel'
import type SettingsModel from '../models/SettingModel'
import HttpUtils, { type Credentials } from '../utils/HttpUtils'

// MastroDevice o MastroRemote: stesse API, contenuto diverso.
export type DeviceSettings = SettingsModel | RemoteSettingModel

export const isRemoteSettings = (settings: DeviceSettings): settings is RemoteSettingModel => 'main_settings' in settings

export const devicePasswordOf = (settings: DeviceSettings) =>
  isRemoteSettings(settings) ? settings.main_settings.devicePassword : settings.devicePassword

// Al riavvio il dispositivo prova le reti una alla volta (fino a 10 s ciascuna).
export const rebootTimeoutMs = (settings?: DeviceSettings) => {
  const networks = (settings && (isRemoteSettings(settings) ? settings.main_settings : settings).wifiNetworks?.length) ?? 1
  return 30000 + 10000 * Math.max(0, networks - 1)
}

const SettingsService = {
  // Credenziali errate: UnauthorizedErrorException
  login: (host: string, credentials: Credentials) => HttpUtils.postCustom(host, ConstantApiList.loginApi, '', credentials),

  async getSettings(host: string, credentials: Credentials, remote: boolean): Promise<DeviceSettings> {
    const { data } = await HttpUtils.getAuthorized(host, ConstantApiList.getSettingsApi, credentials)
    const settings = (typeof data === 'string' ? JSON.parse(data) : data)?.data
    const valid = remote
      ? settings?.main_settings?.deviceName && settings.joystick && settings.wireless
      : settings?.deviceName && settings.ledSettings
    if (!valid) throw new GenericErrorException('Impostazioni ricevute non valide')
    return settings
  },

  // Il MastroDevice azzera i campi assenti (joystick, OTA...): inviare sempre l'oggetto completo letto dal dispositivo.
  // Il MastroRemote invece accetta solo le parti da cambiare.
  saveSettings: (host: string, settings: object, credentials: Credentials) =>
    HttpUtils.postAuthorized(host, ConstantApiList.saveSettigsApi, settings, credentials),

  // MastroRemote: avvia la ricerca dei MastroDevices (come RICERCA ESP32 del suo menu). macAdresses: MAC che l'app
  // conosce, che il telecomando cerca anche in unicast (sugli hotspot i dispositivi nuovi in modem sleep non
  // rispondono ai broadcast)
  startDeviceSearch: (host: string, credentials: Credentials, macAdresses: string[] = []) =>
    HttpUtils.postAuthorized(host, ConstantApiList.searchDevicesApi, { macAdresses }, credentials),

  async getDeviceSearch(host: string, credentials: Credentials): Promise<DeviceSearchStatus> {
    const { data } = await HttpUtils.getAuthorized(host, ConstantApiList.searchDevicesApi, credentials)
    const status = (typeof data === 'string' ? JSON.parse(data) : data)?.data
    if (!status?.phase) throw new GenericErrorException('Risposta non valida dal telecomando')
    return status
  },

  // MastroRemote: prova il collegamento con un MastroDevice (dati della finestra, anche non salvati)
  startDeviceTest: (host: string, target: DeviceTestTarget, credentials: Credentials) =>
    HttpUtils.postAuthorized(host, ConstantApiList.testDeviceApi, target, credentials),

  async getDeviceTest(host: string, credentials: Credentials): Promise<DeviceTestStatus> {
    const { data } = await HttpUtils.getAuthorized(host, ConstantApiList.testDeviceApi, credentials)
    const status = (typeof data === 'string' ? JSON.parse(data) : data)?.data
    if (!status?.phase) throw new GenericErrorException('Risposta non valida dal telecomando')
    return status
  },
}

export interface DeviceTestTarget {
  deviceName: string
  ip: string
  macAdress: string
  devicePassword: string
}

// Stato di GET /api/v1/testDevice del MastroRemote
export interface DeviceTestStatus {
  phase: 'IDLE' | 'RUNNING' | 'DONE'
  ok: boolean
  mode: 'ESP_NOW' | 'API_CALL'
  macAdress: string
  message: string
  deviceColor: string // colore riportato dal dispositivo (vuoto se la prova non è riuscita)
}

// Stato di GET /api/v1/searchDevices del MastroRemote
export interface DeviceSearchStatus {
  phase: 'IDLE' | 'WAITING' | 'SCANNING' | 'CHECKING' | 'DONE' | 'FAILED' | 'CANCELLED'
  progress: number
  total: number
  found: number
  updated: number
  added: number
  discarded: number
  missing: number
  saved: boolean // espDevices.json cambiato: il telecomando si riavvia
  error: string
}

export const isSearchFinished = (s: DeviceSearchStatus) => s.phase === 'DONE' || s.phase === 'FAILED' || s.phase === 'CANCELLED'

export default SettingsService
