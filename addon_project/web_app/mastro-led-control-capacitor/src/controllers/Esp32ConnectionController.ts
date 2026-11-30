import { ref } from 'vue'
import FrontEndMessage from '../constants/FrontEndMessageItalian'
import GenericErrorException from '../exceptions/GenericErrorException'
import { ConnectionInfo, type Esp32Model } from '../models/Esp32Model'
import Esp32ConnectionService from '../services/Esp32ConnectionService'
import LocalNetworkService from '../services/LocalNetworkService'
import LocalStorageService from '../services/LocalStorageService'

const PRIVATE_IP = /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/

// Esito di un comando su un dispositivo.
export interface DeviceResult {
  name: string
  ok: boolean
  text: string
}

interface ControllerUi {
  showWait(): void
  // si risolve quando la finestra di attesa è chiusa
  hideWait(): Promise<void>
  alert(title: string, message: string, items?: DeviceResult[]): void
}

// Ricerca e stato degli ESP32. Login e impostazioni arrivano con la tappa 4.
export const useEsp32Connections = (ui: ControllerUi) => {
  const storage = new LocalStorageService()
  const service = new Esp32ConnectionService(LocalNetworkService.getNetworks)
  const load = (): Esp32Model[] => storage.getEsp32InfoDeviceMem() ?? []
  const connections = ref<Esp32Model[]>(load())
  let busy = false
  let background: Promise<void> | null = null
  let pendingAlert: [string, string, DeviceResult[]] | null = null

  // Gli avvisi si mostrano dopo la chiusura della finestra di attesa: due modali insieme si disturbano.
  const notify = (title: string, message: string, items: DeviceResult[] = []) => {
    pendingAlert = [title, message, items]
  }
  const alertError = (message: string) => notify(FrontEndMessage.titleError, message)

  const execute = async (action: () => Promise<void>) => {
    try {
      if (await LocalNetworkService.ensurePermission()) await action()
      else alertError(FrontEndMessage.localNetworkDenied)
    } catch (error) {
      console.error(error)
      alertError(error instanceof GenericErrorException ? error.message : FrontEndMessage.genericError)
    }
    connections.value = load()
  }

  const showPendingAlert = () => {
    if (pendingAlert) ui.alert(...pendingAlert)
    pendingAlert = null
  }

  // Una sola operazione per volta, anche se la finestra di attesa viene chiusa.
  const run = async (action: () => Promise<void>) => {
    if (busy) return
    busy = true
    ui.showWait()
    await background
    await execute(action)
    await ui.hideWait()
    busy = false
    showPendingAlert()
  }

  // Senza finestra di attesa: un'azione dell'utente aspetta che finisca.
  const runInBackground = (action: () => Promise<void>) => {
    if (busy || background) return
    background = execute(action).finally(() => {
      background = null
      if (!busy) showPendingAlert()
    })
  }

  const search = () =>
    run(async () => {
      if (!(await service.setLinkedDeviceSearch())) alertError(FrontEndMessage.noLocalNetwork)
    })

  const advancedSearch = async (ip: string) => {
    if (!PRIVATE_IP.test(ip)) return ui.alert(FrontEndMessage.titleError, FrontEndMessage.ipNotPrivate)
    await run(() => service.searchLinkedDevice(ip, true))
  }

  const updateStatus = () => run(() => service.updateStatusDevices())
  const updateStatusInBackground = () => runInBackground(() => service.updateStatusDevices())

  const toggle = (device: Esp32Model, active: boolean) => {
    device.active = active
    storage.setEsp32InfoDeviceMem(connections.value)
  }

  // I comandi vanno a tutti i dispositivi selezionati, anche offline: ogni invio è un nuovo tentativo.
  const getActive = () => connections.value.filter((d) => d.active)
  const setOnline = (device: Esp32Model, online: boolean) =>
    service.setDeviceState(device, online ? ConnectionInfo.ONLINE : ConnectionInfo.OFFLINE)

  return { connections, search, advancedSearch, updateStatus, updateStatusInBackground, toggle, run, notify, getActive, setOnline }
}
