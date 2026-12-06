import { Capacitor, registerPlugin, type PluginListenerHandle } from '@capacitor/core'

// Seriale USB (cavo OTG) verso un ESP32: plugin nativo UsbSerialPlugin.java. Solo nell'app Android.
export interface UsbSerialDevice {
  deviceId: number
  vendorId: number
  productId: number
  name: string
  hasPermission: boolean
}

interface UsbSerialPlugin {
  listDevices(): Promise<{ devices: UsbSerialDevice[] }>
  // se serve, Android chiede il permesso: rifiutato = errore con code PERMISSION_DENIED
  open(options: { deviceId?: number; baudRate?: number }): Promise<{ deviceId: number; name: string }>
  // riavvia la scheda con il circuito di auto-reset (RTS)
  reset(): Promise<void>
  write(options: { text: string }): Promise<void>
  close(): Promise<void>
  addListener(event: 'line', listener: (event: { text: string }) => void): Promise<PluginListenerHandle>
  addListener(event: 'disconnected', listener: (event: { reason: string }) => void): Promise<PluginListenerHandle>
}

const plugin = registerPlugin<UsbSerialPlugin>('UsbSerial')

const UsbSerialService = {
  available: () => Capacitor.getPlatform() === 'android',
  async listDevices(): Promise<UsbSerialDevice[]> {
    return (await plugin.listDevices()).devices
  },
  open: (deviceId?: number, baudRate = 115200) => plugin.open({ deviceId, baudRate }),
  reset: () => plugin.reset(),
  write: (text: string) => plugin.write({ text }),
  close: () => plugin.close(),
  onLine: (listener: (text: string) => void) => plugin.addListener('line', (event) => listener(event.text)),
  onDisconnected: (listener: (reason: string) => void) => plugin.addListener('disconnected', (event) => listener(event.reason)),
}

export default UsbSerialService
