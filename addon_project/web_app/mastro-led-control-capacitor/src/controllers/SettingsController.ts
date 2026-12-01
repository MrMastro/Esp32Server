import FrontEndMessage from '../constants/FrontEndMessageItalian'
import NoConnectException from '../exceptions/NoConnectException'
import UnauthorizedErrorException from '../exceptions/UnauthorizedErrorException'
import { isRemote, type Esp32Model } from '../models/Esp32Model'
import SettingsService, { devicePasswordOf, rebootTimeoutMs, type DeviceSettings } from '../services/SettingsService'
import type { Credentials } from '../utils/HttpUtils'
import type { useEsp32Connections } from './Esp32ConnectionController'

type Connections = Pick<ReturnType<typeof useEsp32Connections>, 'run' | 'notify' | 'setOnline' | 'waitReboot'>

interface SettingsUi {
  showLogin(device: Esp32Model, error?: string): void
  hideLogin(): Promise<void>
  forgetPassword(macAdress: string): void
  showSettings(device: Esp32Model, settings: DeviceSettings, error?: string): void
  hideSettings(device: Esp32Model): Promise<void>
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

  const login = async (device: Esp32Model, password: string) => {
    const { ip, deviceName, macAdress } = device.infoConnection!
    const credentials = { deviceName, devicePassword: password }
    await ui.hideLogin()
    await run(async () => {
      try {
        await SettingsService.login(ip, credentials)
        const settings = await SettingsService.getSettings(ip, credentials, isRemote(device))
        credentialsByMac.set(macAdress, credentials)
        setOnline(device, true)
        return () => ui.showSettings(device, settings)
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

  const save = async (device: Esp32Model, settings: DeviceSettings) => {
    const { ip, macAdress } = device.infoConnection!
    const credentials = credentialsByMac.get(macAdress)
    await ui.hideSettings(device)
    if (!credentials) return ui.showLogin(device, FrontEndMessage.unauthorizedRelogin)
    await run(async () => {
      try {
        await SettingsService.saveSettings(ip, settings, credentials)
      } catch (error) {
        if (error instanceof UnauthorizedErrorException) return () => ui.showLogin(device, FrontEndMessage.unauthorizedRelogin)
        if (error instanceof NoConnectException) {
          setOnline(device, false)
          alertDevice(device, false, FrontEndMessage.settingsUnknown)
          return
        }
        // rifiutate dal firmware: si riapre la finestra senza perdere le modifiche
        return () => ui.showSettings(device, settings, describeError(error))
      }
      // nome o password potrebbero essere cambiati
      credentialsByMac.delete(macAdress)
      if (devicePasswordOf(settings) !== credentials.devicePassword) ui.forgetPassword(macAdress)
      const online = await waitReboot(device, rebootTimeoutMs(settings))
      alertDevice(device, true, online ? FrontEndMessage.settingsSavedOnline : FrontEndMessage.settingsSavedOffline)
    })
  }

  return { login, save }
}
