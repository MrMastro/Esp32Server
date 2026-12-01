import FrontEndMessage from '../constants/FrontEndMessageItalian'
import NoConnectException from '../exceptions/NoConnectException'
import UnauthorizedErrorException from '../exceptions/UnauthorizedErrorException'
import { isRemote, type Esp32Model } from '../models/Esp32Model'
import type { EffectConfig, EffectInfo, EffectsSave, PresetData, Strips } from '../models/PresetModel'
import type SettingsModel from '../models/SettingModel'
import LedService from '../services/LedService'
import PresetService from '../services/PresetService'
import SettingsService, { devicePasswordOf, isRemoteSettings, rebootTimeoutMs, type DeviceSettings } from '../services/SettingsService'
import type { EspDevice } from '../models/EspDeviceModel'
import type { WifiNetwork } from '../models/WifiNetworkModel'
import type { Credentials } from '../utils/HttpUtils'
import type { useEsp32Connections } from './Esp32ConnectionController'

type Connections = Pick<ReturnType<typeof useEsp32Connections>, 'run' | 'notify' | 'setOnline' | 'waitReboot'>

export interface EffectsData extends PresetData {
  settings: SettingsModel
  effects: EffectInfo[]
}

interface SettingsUi {
  showLogin(device: Esp32Model, error?: string): void
  hideLogin(): Promise<void>
  forgetPassword(macAdress: string): void
  showSettings(device: Esp32Model, settings: DeviceSettings, error?: string): void
  hideSettings(device: Esp32Model): Promise<void>
  showDevices(device: Esp32Model, devices: EspDevice[], error?: string): void
  hideDevices(): Promise<void>
  showWifi(device: Esp32Model, networks: WifiNetwork[], error: string): void
  hideWifi(): Promise<void>
  // data assente: si riapre con le modifiche in corso
  showEffects(device: Esp32Model, data: EffectsData | null, error?: string): void
  hideEffects(): Promise<void>
}

const describeError = (error: unknown) => {
  const message = (error instanceof Error && error.message) || FrontEndMessage.genericError
  return message.includes('Initial effect') ? FrontEndMessage.initialEffectRequired : message
}

// Accesso e impostazioni di un singolo dispositivo.
export const useDeviceSettings = ({ run, notify, setOnline, waitReboot }: Connections, ui: SettingsUi) => {
  const alertDevice = (device: Esp32Model, ok: boolean, text: string) =>
    notify(ok ? FrontEndMessage.titleSuccess : FrontEndMessage.titleError, '', [
      { name: device.infoConnection?.deviceName ?? '', ok, text },
    ])

  // Solo in memoria, per dispositivo (MAC): servono a ogni richiesta protetta.
  const credentialsByMac = new Map<string, Credentials>()
  const settingsByMac = new Map<string, DeviceSettings>() // ultime lette

  // null: firmware senza le API dei preset
  const getPresets = async (ip: string, credentials: Credentials) => {
    try {
      return await PresetService.getPresets(ip, credentials)
    } catch (error) {
      if (error instanceof NoConnectException || error instanceof UnauthorizedErrorException) throw error
      console.error(error)
      return null
    }
  }

  const login = async (device: Esp32Model, password: string, target: 'settings' | 'devices' | 'effects' = 'settings') => {
    const { ip, deviceName, macAdress } = device.infoConnection!
    const credentials = { deviceName, devicePassword: password }
    await ui.hideLogin()
    await run(async () => {
      try {
        await SettingsService.login(ip, credentials)
        const settings = await SettingsService.getSettings(ip, credentials, isRemote(device))
        credentialsByMac.set(macAdress, credentials)
        settingsByMac.set(macAdress, settings)
        setOnline(device, true)
        if (target === 'settings') return () => ui.showSettings(device, settings)
        if (target === 'effects') {
          const presets = await getPresets(ip, credentials)
          if (!presets) return alertDevice(device, false, FrontEndMessage.presetsNotAvailable)
          const effects = await LedService.getAvailableEffects(ip)
          return () => ui.showEffects(device, { ...presets, effects, settings: settings as SettingsModel })
        }
        const devices = isRemoteSettings(settings) ? settings.espDevices : undefined
        if (devices) return () => ui.showDevices(device, devices)
        alertDevice(device, false, FrontEndMessage.devicesNotAvailable)
      } catch (error) {
        if (error instanceof UnauthorizedErrorException) {
          setOnline(device, true)
          return () => ui.showLogin(device, FrontEndMessage.unauthorizedWrongCredential)
        }
        if (error instanceof NoConnectException) {
          setOnline(device, false)
          alertDevice(device, false, FrontEndMessage.noConnect)
        } else alertDevice(device, false, describeError(error))
      }
    })
  }

  // Invia 'build()', poi aspetta il riavvio. 'reopen': finestra da riaprire, con le modifiche, se il firmware rifiuta.
  const submit = async (
    device: Esp32Model,
    build: (credentials: Credentials) => object | Promise<object>,
    reopen: (error: string) => void,
    next?: DeviceSettings, // solo se possono cambiare nome e password
    send: (ip: string, data: any, credentials: Credentials) => Promise<unknown> = SettingsService.saveSettings,
  ) => {
    const { ip, macAdress } = device.infoConnection!
    const credentials = credentialsByMac.get(macAdress)
    if (!credentials) return ui.showLogin(device, FrontEndMessage.unauthorizedRelogin)
    await run(async () => {
      try {
        await send(ip, await build(credentials), credentials)
      } catch (error) {
        if (error instanceof UnauthorizedErrorException) return () => ui.showLogin(device, FrontEndMessage.unauthorizedRelogin)
        if (error instanceof NoConnectException) {
          setOnline(device, false)
          alertDevice(device, false, FrontEndMessage.settingsUnknown)
          return
        }
        // rifiutate dal firmware: si riapre la finestra senza perdere le modifiche
        return () => reopen(describeError(error))
      }
      const previous = settingsByMac.get(macAdress)
      if (next) {
        const { deviceName } = isRemoteSettings(next) ? next.main_settings : next
        const samePassword = devicePasswordOf(next) === credentials.devicePassword
        if (!samePassword) ui.forgetPassword(macAdress)
        if (!samePassword || deviceName !== credentials.deviceName) credentialsByMac.delete(macAdress)
      }
      const online = await waitReboot(device, rebootTimeoutMs(previous))
      alertDevice(device, true, online ? FrontEndMessage.settingsSavedOnline : FrontEndMessage.settingsSavedOffline)
    })
  }

  const save = async (device: Esp32Model, settings: DeviceSettings) => {
    await ui.hideSettings(device)
    await submit(device, () => settings, (error) => ui.showSettings(device, settings, error), settings)
  }

  // Solo le reti WiFi: il resto della configurazione non cambia.
  const saveWifi = async (device: Esp32Model, wifiNetworks: WifiNetwork[]) => {
    await ui.hideWifi()
    const build = async (credentials: Credentials) => {
      // il riavvio può dover scorrere la lista nuova
      const previous = settingsByMac.get(device.infoConnection!.macAdress)
      if (previous) (isRemoteSettings(previous) ? previous.main_settings : previous).wifiNetworks = wifiNetworks
      if (isRemote(device)) return { main_settings: { wifiNetworks } }
      // il MastroDevice vuole l'oggetto completo: si rilegge, così non si riscrivono valori vecchi
      return { ...(await SettingsService.getSettings(device.infoConnection!.ip, credentials, false)), wifiNetworks }
    }
    await submit(device, build, (error) => ui.showWifi(device, wifiNetworks, error))
  }

  // Solo i MastroDevices di un telecomando.
  const saveDevices = async (device: Esp32Model, espDevices: EspDevice[]) => {
    await ui.hideDevices()
    await submit(device, () => ({ espDevices }), (error) => ui.showDevices(device, espDevices, error))
  }

  // Preset ed effetto iniziale di un MastroDevice.
  const saveEffects = async (device: Esp32Model, data: EffectsSave) => {
    await ui.hideEffects()
    await submit(device, () => data, (error) => ui.showEffects(device, null, error), undefined, PresetService.savePresets)
  }

  // Prova di un effetto, senza finestra di attesa: null se è andata, altrimenti il motivo.
  const preview = async (device: Esp32Model, config: EffectConfig, strips: Strips, start: boolean) => {
    try {
      await PresetService.preview(device.infoConnection!.ip, config, strips, start)
      return null
    } catch (error) {
      console.error(error)
      return error instanceof NoConnectException ? FrontEndMessage.noConnect : describeError(error)
    }
  }

  // password già usata con successo da quando l'app è aperta
  const passwordOf = (macAdress: string) => credentialsByMac.get(macAdress)?.devicePassword ?? ''

  return { login, save, saveWifi, saveDevices, saveEffects, preview, passwordOf }
}
