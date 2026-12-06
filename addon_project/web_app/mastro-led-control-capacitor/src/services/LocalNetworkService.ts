import { Capacitor, registerPlugin } from '@capacitor/core'
import { useDevProxy } from '../utils/HttpUtils'
import type { LocalNetwork } from '../utils/IpV4StringUtils'

interface LocalNetworkPlugin {
  // reti Wi-Fi e hotspot del telefono, escluse rete mobile, VPN e tethering USB/Bluetooth
  getNetworks(): Promise<{ networks: LocalNetwork[] }>
  // Android 17+: chiede l'accesso alla rete locale; sulle versioni precedenti è sempre concesso
  ensurePermission(): Promise<{ granted: boolean }>
}

const plugin = registerPlugin<LocalNetworkPlugin>('LocalNetwork')

const readNetworks = async (): Promise<LocalNetwork[]> => {
  if (Capacitor.isNativePlatform()) return (await plugin.getNetworks()).networks
  if (!useDevProxy) return []
  const response = await fetch('/__esp32/networks', { headers: { 'X-Esp32-Proxy': '1' } })
  return (await response.json()).networks
}

const LocalNetworkService = {
  // L'hotspot è il caso d'uso principale: viene per primo.
  async getNetworks(): Promise<LocalNetwork[]> {
    return (await readNetworks()).sort((a, b) => Number(b.hotspot ?? false) - Number(a.hotspot ?? false))
  },
  async ensurePermission(): Promise<boolean> {
    return !Capacitor.isNativePlatform() || (await plugin.ensurePermission()).granted
  },
}

export default LocalNetworkService
