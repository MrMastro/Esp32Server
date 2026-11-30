import FrontEndMessage from '../constants/FrontEndMessageItalian'
import NoConnectException from '../exceptions/NoConnectException'
import UnauthorizedErrorException from '../exceptions/UnauthorizedErrorException'
import type { Esp32Model } from '../models/Esp32Model'
import type SettingsModel from '../models/SettingModel'
import SettingsService from '../services/SettingsService'
import type { useEsp32Connections } from './Esp32ConnectionController'

type Connections = Pick<ReturnType<typeof useEsp32Connections>, 'run' | 'notify' | 'setOnline' | 'waitReboot'>

interface SettingsUi {
  showLogin(device: Esp32Model, error?: string): void
  hideLogin(): Promise<void>
  showSettings(device: Esp32Model, settings: SettingsModel, error?: string): void
  hideSettings(): Promise<void>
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

  const login = async (device: Esp32Model, password: string) => {
    const { ip, deviceName } = device.infoConnection!
    await ui.hideLogin()
    await run(async () => {
      try {
        await SettingsService.login(ip, deviceName, password)
        const settings = await SettingsService.getSettings(ip)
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

  const save = async (device: Esp32Model, settings: SettingsModel) => {
    await ui.hideSettings()
    await run(async () => {
      try {
        await SettingsService.saveSettings(device.infoConnection!.ip, settings)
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
      const online = await waitReboot(device)
      alertDevice(device, true, online ? FrontEndMessage.settingsSavedOnline : FrontEndMessage.settingsSavedOffline)
    })
  }

  return { login, save }
}
