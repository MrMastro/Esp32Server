import FrontEndMessage from '../constants/FrontEndMessageItalian'
import NoConnectException from '../exceptions/NoConnectException'
import UnauthorizedErrorException from '../exceptions/UnauthorizedErrorException'
import { isRemote, type Esp32Model } from '../models/Esp32Model'
import type { EffectConfig, EffectInfo, EffectsSave, PresetData, Strips } from '../models/PresetModel'
import type SettingsModel from '../models/SettingModel'
import { CALIBRATION_KEY, type CalibrationStrip, type ColorCalibration } from '../models/SettingModel'
import CalibrationService from '../services/CalibrationService'
import LedService from '../services/LedService'
import PresetService from '../services/PresetService'
import SettingsService, { devicePasswordOf, isRemoteSettings, isSearchFinished, rebootTimeoutMs, type DeviceSearchStatus, type DeviceSettings, type DeviceTestStatus } from '../services/SettingsService'
import TimeUtils from '../utils/TimeUtils'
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
  // notice: esito da mostrare nella finestra (es. della ricerca)
  showDevices(device: Esp32Model, devices: EspDevice[], error?: string, notice?: string): void
  hideDevices(): Promise<void>
  showWifi(device: Esp32Model, networks: WifiNetwork[], error: string): void
  hideWifi(): Promise<void>
  // data assente: si riapre con le modifiche in corso
  showEffects(device: Esp32Model, data: EffectsData | null, error?: string): void
  hideEffects(): Promise<void>
}

// Ricerca dei MastroDevices dal telecomando: ogni quanto chiederne lo stato e attesa massima (prova fino a 254
// indirizzi, due giri di ARP e poi getInfoHello a ciascuno: di solito meno di un minuto).
const SEARCH_POLL_MS = 1500
const SEARCH_MAX_MS = 240000
// Il telecomando si riavvia 8 s dopo la fine della ricerca (SEARCH_REBOOT_MS nel suo main.cpp).
const SEARCH_REBOOT_WAIT_MS = 9000
// Prova del collegamento: il telecomando aspetta il dispositivo fino a 12 s (connessione + risposta)
const TEST_POLL_MS = 1000
const TEST_MAX_MS = 20000

export interface DeviceTestResult {
  ok: boolean
  text: string
  deviceColor?: string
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

  // Il telecomando cerca i MastroDevices sulla rete e aggiorna da sé espDevices.json (nome, IP, colore; i nuovi senza
  // password); se il file cambia si riavvia. Finita, si riapre la lista riletta, con l'esito.
  // knownMacs: MastroDevices noti all'app, che il telecomando cerca anche se non sono nella sua lista
  const searchDevices = async (device: Esp32Model, knownMacs: string[] = []) => {
    const { ip, macAdress } = device.infoConnection!
    const credentials = credentialsByMac.get(macAdress)
    if (!credentials) return ui.showLogin(device, FrontEndMessage.unauthorizedRelogin)
    await ui.hideDevices()
    await run(async () => {
      const reopen = async (notice: string) => {
        const settings = await SettingsService.getSettings(ip, credentials, true)
        settingsByMac.set(macAdress, settings)
        const devices = isRemoteSettings(settings) ? settings.espDevices ?? [] : []
        return () => ui.showDevices(device, devices, '', notice)
      }
      try {
        try {
          await SettingsService.startDeviceSearch(ip, credentials, knownMacs)
        } catch (error) {
          // firmware senza l'API: risponde "endpoint non trovato"
          if (error instanceof Error && /non trovato|HTTP 404/.test(error.message)) return alertDevice(device, false, FrontEndMessage.searchNotAvailable)
          throw error
        }
        // durante la scansione ARP il telecomando può non rispondere per un po' (tabella ARP piena): si riprova
        let status: DeviceSearchStatus | null = null
        const start = Date.now()
        do {
          await TimeUtils.wait(SEARCH_POLL_MS)
          try {
            status = await SettingsService.getDeviceSearch(ip, credentials)
          } catch (error) {
            if (!(error instanceof NoConnectException)) throw error
          }
        } while (!(status && isSearchFinished(status)) && Date.now() - start < SEARCH_MAX_MS)
        if (!status || !isSearchFinished(status)) return alertDevice(device, false, FrontEndMessage.searchTimeout)
        if (status.phase !== 'DONE') return await reopen(`Ricerca non riuscita: ${status.error || 'annullata'}`)
        const summary = `Trovati ${status.found}, aggiornati ${status.updated}, nuovi ${status.added}, non trovati ${status.missing}` +
          (status.discarded ? `, scartati (lista piena) ${status.discarded}` : '')
        if (!status.saved) return await reopen(`${FrontEndMessage.searchUnchanged}. ${summary}`)
        // il telecomando si riavvia qualche secondo dopo la fine: prima di allora risponderebbe ancora quello vecchio
        await TimeUtils.wait(SEARCH_REBOOT_WAIT_MS)
        if (!(await waitReboot(device, rebootTimeoutMs(settingsByMac.get(macAdress))))) {
          return alertDevice(device, false, `${FrontEndMessage.searchSavedOffline}. ${summary}`)
        }
        return await reopen(`${FrontEndMessage.searchSavedOnline}. ${summary}`)
      } catch (error) {
        if (error instanceof UnauthorizedErrorException) return () => ui.showLogin(device, FrontEndMessage.unauthorizedRelogin)
        if (error instanceof NoConnectException) {
          setOnline(device, false)
          return alertDevice(device, false, FrontEndMessage.noConnect)
        }
        alertDevice(device, false, describeError(error))
      }
    })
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

  // Prova del collegamento telecomando -> MastroDevice (pulsante con l'antenna), senza finestra di attesa: l'esito
  // si mostra sotto il dispositivo. In ESP-NOW il telecomando fa l'accoppiamento vero con la password scritta.
  const testDevice = async (remote: Esp32Model, target: EspDevice): Promise<DeviceTestResult> => {
    const { ip, macAdress } = remote.infoConnection!
    const credentials = credentialsByMac.get(macAdress)
    if (!credentials) return { ok: false, text: FrontEndMessage.unauthorizedRelogin }
    const request = {
      deviceName: target.deviceName ?? '',
      ip: target.ip ?? '',
      macAdress: target.macAdress ?? '',
      devicePassword: target.devicePassword ?? '',
    }
    try {
      try {
        await SettingsService.startDeviceTest(ip, request, credentials)
      } catch (error) {
        if (error instanceof Error && /non trovato|HTTP 404/.test(error.message)) return { ok: false, text: FrontEndMessage.testNotAvailable }
        throw error
      }
      const start = Date.now()
      do {
        await TimeUtils.wait(TEST_POLL_MS)
        let status: DeviceTestStatus | null = null
        try {
          status = await SettingsService.getDeviceTest(ip, credentials)
        } catch (error) {
          if (!(error instanceof NoConnectException)) throw error
        }
        if (status?.phase === 'DONE' && status.macAdress.toUpperCase() === request.macAdress.toUpperCase()) {
          const mode = status.mode === 'ESP_NOW' ? 'ESP-NOW' : 'API-CALL'
          return {
            ok: status.ok,
            text: status.ok ? `Collegamento riuscito (${mode})` : `Collegamento non riuscito (${mode}): ${status.message}`,
            deviceColor: status.deviceColor || undefined,
          }
        }
      } while (Date.now() - start < TEST_MAX_MS)
      return { ok: false, text: FrontEndMessage.testTimeout }
    } catch (error) {
      console.error(error)
      if (error instanceof UnauthorizedErrorException) return { ok: false, text: FrontEndMessage.unauthorizedRelogin }
      if (error instanceof NoConnectException) return { ok: false, text: FrontEndMessage.noConnect }
      return { ok: false, text: describeError(error) }
    }
  }

  // Taratura colori: senza finestra di attesa, null se è andata, altrimenti il motivo.
  const withCredentials = async (device: Esp32Model, action: (ip: string, credentials: Credentials) => Promise<unknown>) => {
    const { ip, macAdress } = device.infoConnection!
    const credentials = credentialsByMac.get(macAdress)
    if (!credentials) return FrontEndMessage.unauthorizedRelogin
    try {
      await action(ip, credentials)
      setOnline(device, true)
      return null
    } catch (error) {
      console.error(error)
      if (error instanceof UnauthorizedErrorException) return FrontEndMessage.unauthorizedRelogin
      if (error instanceof NoConnectException) return FrontEndMessage.noConnect
      return describeError(error)
    }
  }
  const calibrationPreview = (device: Esp32Model, strip: CalibrationStrip, calibration: ColorCalibration, color: { r: number; g: number; b: number }) =>
    withCredentials(device, (ip, credentials) => CalibrationService.preview(ip, strip, calibration, color, credentials))
  const calibrationEnd = (device: Esp32Model) => withCredentials(device, (ip, credentials) => CalibrationService.end(ip, credentials))
  const calibrationSave = async (device: Esp32Model, strip: CalibrationStrip, calibration: ColorCalibration) => {
    const error = await withCredentials(device, (ip, credentials) => CalibrationService.save(ip, strip, calibration, credentials))
    // le impostazioni in memoria seguono il dispositivo: un salvataggio successivo non riscrive i valori vecchi
    const settings = settingsByMac.get(device.infoConnection!.macAdress) as SettingsModel | undefined
    if (!error && settings?.ledSettings) settings.ledSettings[CALIBRATION_KEY[strip]] = { ...calibration }
    return error
  }

  // password già usata con successo da quando l'app è aperta
  const passwordOf = (macAdress: string) => credentialsByMac.get(macAdress)?.devicePassword ?? ''

  return { login, save, saveWifi, saveDevices, searchDevices, testDevice, saveEffects, preview, passwordOf, calibrationPreview, calibrationEnd, calibrationSave }
}
