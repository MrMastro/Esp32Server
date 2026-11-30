import { ref } from 'vue'
import FrontEndMessage from '../constants/FrontEndMessageItalian'
import type { Esp32Model } from '../models/Esp32Model'
import Esp32ConnectionService from '../services/Esp32ConnectionService'
import LocalNetworkService from '../services/LocalNetworkService'
import LocalStorageService from '../services/LocalStorageService'

const PRIVATE_IP = /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/

interface ControllerUi {
  showWait(): void
  hideWait(): void
  alert(title: string, message: string): void
}

// Ricerca e stato degli ESP32. Login e impostazioni arrivano con la tappa 4.
export const useEsp32Connections = (ui: ControllerUi) => {
  const storage = new LocalStorageService()
  const service = new Esp32ConnectionService(LocalNetworkService.getNetworks)
  const load = (): Esp32Model[] => storage.getEsp32InfoDeviceMem() ?? []
  const connections = ref<Esp32Model[]>(load())
  let busy = false

  const alertError = (message: string) => ui.alert(FrontEndMessage.titleError, message)

  // Una sola operazione di rete per volta, anche se la finestra di attesa viene chiusa.
  const run = async (action: () => Promise<void>, showWait = true) => {
    if (busy) return
    busy = true
    if (showWait) ui.showWait()
    try {
      if (await LocalNetworkService.ensurePermission()) await action()
      else alertError(FrontEndMessage.localNetworkDenied)
    } catch (error) {
      console.error(error)
      alertError(FrontEndMessage.genericError)
    } finally {
      connections.value = load()
      busy = false
      if (showWait) ui.hideWait()
    }
  }

  const search = () =>
    run(async () => {
      if (!(await service.setLinkedDeviceSearch())) alertError(FrontEndMessage.noLocalNetwork)
    })

  const advancedSearch = async (ip: string) => {
    if (!PRIVATE_IP.test(ip)) return alertError(FrontEndMessage.ipNotPrivate)
    await run(() => service.searchLinkedDevice(ip, true))
  }

  const updateStatus = (showWait = true) => run(() => service.updateStatusDevices(), showWait)

  const toggle = (device: Esp32Model, active: boolean) => {
    device.active = active
    storage.setEsp32InfoDeviceMem(connections.value)
  }

  return { connections, search, advancedSearch, updateStatus, toggle }
}
