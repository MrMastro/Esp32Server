import { ref } from 'vue'
import FrontEndMessage from '../constants/FrontEndMessageItalian'
import NoConnectException from '../exceptions/NoConnectException'
import UnauthorizedErrorException from '../exceptions/UnauthorizedErrorException'
import { ConnectionInfo, type Esp32Model } from '../models/Esp32Model'
import type LedMainModel from '../models/LedMainModel'
import LedService, { type LedEffect } from '../services/LedService'
import LocalStorageService from '../services/LocalStorageService'
import type { useEsp32Connections } from './Esp32ConnectionController'

type Connections = Pick<ReturnType<typeof useEsp32Connections>, 'run' | 'notify' | 'getActive' | 'setOnline'>

const errorMessage = (error: unknown) => {
  if (error instanceof NoConnectException) return FrontEndMessage.noConnect
  if (error instanceof UnauthorizedErrorException) return FrontEndMessage.unauthorized
  return (error instanceof Error && error.message) || FrontEndMessage.genericError
}

// Comandi LED, inviati insieme a tutti i dispositivi attivi.
export const useLedCommands = ({ run, notify, getActive, setOnline }: Connections) => {
  const storage = new LocalStorageService()
  if (!storage.checkExistenceEffectList()) storage.formatEffectList()
  const effects = ref<LedEffect[]>(storage.getLedEffectList())

  const withActiveDevices = (action: (devices: Esp32Model[]) => Promise<void>) =>
    run(async () => {
      const devices = getActive()
      if (devices.length === 0) notify(FrontEndMessage.titleError, FrontEndMessage.noActiveDevice)
      else await action(devices)
    })

  const ipOf = (device: Esp32Model) => device.infoConnection?.ip ?? ''
  const nameOf = (device: Esp32Model) => device.infoConnection?.deviceName ?? ipOf(device)

  // Un solo avviso con l'esito di ogni dispositivo; chi risponde, anche rifiutando, è online.
  const sendToAll = (command: (ip: string) => Promise<string | undefined>, useDescription = false) =>
    withActiveDevices(async (devices) => {
      const results = await Promise.all(
        devices.map(async (device) => {
          try {
            const description = await command(ipOf(device))
            return { ok: true, device, text: (useDescription && description) || FrontEndMessage.genericSuccessOperation, offline: false }
          } catch (error) {
            console.error(nameOf(device), error)
            return { ok: false, device, text: errorMessage(error), offline: error instanceof NoConnectException }
          }
        }),
      )
      results.forEach((r) => setOnline(r.device, !r.offline))
      notify(
        results.every((r) => r.ok)
          ? FrontEndMessage.titleSuccess
          : results.some((r) => r.ok)
            ? FrontEndMessage.titlePartial
            : FrontEndMessage.titleError,
        '',
        results.map((r) => ({ name: nameOf(r.device), ok: r.ok, text: r.text })),
      )
    })

  const updateEffects = () =>
    withActiveDevices(async (devices) => {
      // meglio chiedere la lista a un dispositivo che risulta online
      const device = devices.find((d) => d.connectionState === ConnectionInfo.ONLINE) ?? devices[0]
      try {
        const list = await LedService.getAvailableEffects(ipOf(device))
        setOnline(device, true)
        storage.setEffectList(list)
        effects.value = list
        notify(FrontEndMessage.titleSuccess, FrontEndMessage.updateEffectListSuccess)
      } catch (error) {
        console.error(nameOf(device), error)
        setOnline(device, !(error instanceof NoConnectException))
        notify(FrontEndMessage.titleError, '', [{ name: nameOf(device), ok: false, text: errorMessage(error) }])
      }
    })

  return {
    effects,
    updateEffects,
    startEffect: (model: LedMainModel) => sendToAll((ip) => LedService.startEffect(ip, model)),
    stopEffect: (model: LedMainModel) => sendToAll((ip) => LedService.stopEffect(ip, model)),
    saveInitialEffect: (model: LedMainModel) => sendToAll((ip) => LedService.saveInitialEffect(ip, model), true),
    clearInitialEffect: () => sendToAll((ip) => LedService.clearInitialEffect(ip), true),
  }
}
