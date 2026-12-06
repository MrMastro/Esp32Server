import { ref } from 'vue'
import FrontEndMessage from '../constants/FrontEndMessageItalian'
import GenericErrorException from '../exceptions/GenericErrorException'
import { ConnectionInfo, isRemote, type Esp32Model } from '../models/Esp32Model'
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

// L'azione può restituire una funzione da eseguire a finestra di attesa chiusa (es. aprire un'altra modale).
type Action = () => Promise<(() => void) | void>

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

  const execute = async (action: Action) => {
    let after: (() => void) | void = undefined
    try {
      if (await LocalNetworkService.ensurePermission()) after = await action()
      else alertError(FrontEndMessage.localNetworkDenied)
    } catch (error) {
      console.error(error)
      alertError(error instanceof GenericErrorException ? error.message : FrontEndMessage.genericError)
    }
    connections.value = load()
    return after
  }

  const showPendingAlert = () => {
    if (pendingAlert) ui.alert(...pendingAlert)
    pendingAlert = null
  }

  // Una sola operazione per volta, anche se la finestra di attesa viene chiusa.
  const run = async (action: Action) => {
    if (busy) return
    busy = true
    ui.showWait()
    await background
    const after = await execute(action)
    await ui.hideWait()
    busy = false
    showPendingAlert()
    after?.()
  }

  // Senza finestra di attesa: un'azione dell'utente aspetta che finisca.
  const runInBackground = (action: () => Promise<void>) => {
    if (busy || background) return
    background = execute(action).then(() => {}).finally(() => {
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
  // Mai ai telecomandi.
  const getActive = () => connections.value.filter((d) => d.active && !isRemote(d))
  const setOnline = (device: Esp32Model, online: boolean) =>
    service.setDeviceState(device, online ? ConnectionInfo.ONLINE : ConnectionInfo.OFFLINE)

  // Attende il riavvio del dispositivo e ne aggiorna i dati (nome compreso): false se non torna online.
  const waitReboot = (device: Esp32Model, maxMs?: number) => service.waitReboot(device, maxMs)

  // Prima configurazione via cavo: il dispositivo è raggiungibile dall'app sulla rete locale?
  // Senza finestra di attesa (la procedura ha la sua). null se non risponde entro maxMs.
  const findConfigured = async (ip: string, mac: string, maxMs = 40000) => {
    if (!(await LocalNetworkService.ensurePermission())) return null
    const device = await service.findConfiguredDevice(ip, mac, maxMs)
    connections.value = load()
    return device
  }

  return { connections, search, advancedSearch, updateStatus, updateStatusInBackground, toggle, run, notify, getActive, setOnline, waitReboot, findConfigured }
}
