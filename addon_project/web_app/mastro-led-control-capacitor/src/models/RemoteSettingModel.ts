import type { EspDevice } from './EspDeviceModel'
import { validateWifiNetworks, type WifiNetwork } from './WifiNetworkModel'
import { isDeviceColor } from './InfoEsp32Model'

// Impostazioni del MastroRemote: i tre file JSON della sua microSD (remote_control_esp32).
// Stessi nomi e stessi limiti di RemoteSettingsStore.cpp.
export interface RemoteMainSettings {
  mode: string
  deviceName: string
  devicePassword: string
  // #RRGGBB; assente nei firmware più vecchi
  deviceColor?: string
  communicationMode: string
  debug: boolean
  ssidAP: string
  passwordAP: string
  wifiNetworks?: WifiNetwork[]
  // firmware senza la lista delle reti
  ssidWIFI?: string
  passwordWIFI?: string
  ota_upload: boolean
  commandTransportMode: string
}

export interface RemoteJoystickSettings {
  enableJoystick: boolean
  pinSwitch: number
  pinAnalogX: number
  pinAnalogY: number
  autoCalibrate: boolean
  centerX: number
  centerY: number
  deadZone: number
  reverseAnalog: boolean
}

export interface RemoteWirelessSettings {
  sessionTimeoutS: number
  heartbeatActiveMs: number
  heartbeatIdleS: number
  missedHeartbeats: number
  rediscoveryS: number
  pairAttempts: number
  pairTimeoutS: number
  fastRetryS: number
  longPressS: number
  remoteModemSleep: boolean
}

export default interface RemoteSettingModel {
  main_settings: RemoteMainSettings
  joystick: RemoteJoystickSettings
  wireless: RemoteWirelessSettings
  // MastroDevices comandati; assente nei firmware più vecchi o se il file è illeggibile
  espDevices?: EspDevice[]
}

type RemoteSection = 'main_settings' | 'joystick' | 'wireless'

export interface RemoteField {
  section: RemoteSection
  key: string
  label: string
  type: 'text' | 'password' | 'checkbox' | 'number' | 'select' | 'color'
  min?: number
  max?: number
  maxLength?: number
  options?: { value: string; label: string }[]
  hint?: string
}

export interface RemoteCard {
  title: string
  // wifiNetworks: al posto dei campi c'è la gestione delle reti, se il firmware ha la lista
  groups: { title: string; fields: RemoteField[]; wifiNetworks?: boolean }[]
}

type Extra = Partial<RemoteField>
const field = (section: RemoteSection) => (key: string, label: string, type: RemoteField['type'], extra: Extra = {}): RemoteField =>
  ({ section, key, label, type, ...extra })
const main = field('main_settings')
const joystick = field('joystick')
const wireless = field('wireless')
const number = (make: ReturnType<typeof field>, key: string, label: string, min: number, max: number, hint?: string) =>
  make(key, label, 'number', { min, max, hint })

// Una scheda per file, come nella finestra del MastroDevice.
export const REMOTE_CARDS: RemoteCard[] = [
  {
    title: 'Impostazioni Telecomando',
    groups: [
      {
        title: 'Impostazioni Principali',
        fields: [
          main('deviceName', 'Nome Dispositivo', 'text', { maxLength: 32 }),
          main('devicePassword', 'Password Dispositivo', 'password', { maxLength: 64 }),
          main('deviceColor', 'Colore Dispositivo', 'color'),
          main('mode', 'Funzione', 'select', { options: [{ value: 'remote_control', label: 'Telecomando' }] }),
          main('communicationMode', 'Tipologia di comunicazione', 'select', {
            options: [
              { value: 'AP_MODE', label: 'Access Point' },
              { value: 'WIFI_MODE', label: 'WiFi' },
            ],
          }),
          main('commandTransportMode', 'Invio dei comandi', 'select', {
            options: [
              { value: 'ESP_NOW', label: 'ESP-NOW' },
              { value: 'API_CALL', label: 'API-CALL' },
            ],
          }),
          main('debug', 'Modalità Debug', 'checkbox'),
          main('ota_upload', 'Aggiornamenti OTA', 'checkbox'),
        ],
      },
      {
        title: 'Impostazioni Connessione AP',
        fields: [
          main('ssidAP', 'Nome Access Point', 'text', { maxLength: 32 }),
          main('passwordAP', 'Password Access Point', 'password', { maxLength: 63 }),
        ],
      },
      {
        title: 'Impostazioni Connessione WIFI',
        wifiNetworks: true,
        fields: [
          main('ssidWIFI', 'Nome rete', 'text', { maxLength: 32 }),
          main('passwordWIFI', 'Password rete', 'password', { maxLength: 63 }),
        ],
      },
    ],
  },
  {
    title: 'Impostazioni Joystick',
    groups: [
      {
        title: 'Collegamento',
        fields: [
          joystick('enableJoystick', 'Joystick abilitato', 'checkbox'),
          number(joystick, 'pinSwitch', 'Pin Switch', 0, 23),
          number(joystick, 'pinAnalogX', 'Pin X (analogico)', 0, 3),
          number(joystick, 'pinAnalogY', 'Pin Y (analogico)', 0, 3),
        ],
      },
      {
        title: 'Calibrazione',
        fields: [
          joystick('autoCalibrate', 'Calibrazione all\'avvio', 'checkbox', { hint: 'Non toccare la levetta durante l\'avvio' }),
          number(joystick, 'centerX', 'Centro X', 0, 4095, 'Usato senza calibrazione all\'avvio'),
          number(joystick, 'centerY', 'Centro Y', 0, 4095, 'Usato senza calibrazione all\'avvio'),
          number(joystick, 'deadZone', 'Zona morta', 1, 2000),
          joystick('reverseAnalog', 'Inverti gli assi', 'checkbox'),
        ],
      },
    ],
  },
  {
    title: 'Impostazioni Wireless',
    groups: [
      {
        title: 'Sessione ed heartbeat',
        fields: [
          number(wireless, 'sessionTimeoutS', 'Fine sessione (s)', 1, 3600, 'Secondi senza movimenti'),
          number(wireless, 'heartbeatActiveMs', 'Heartbeat in uso (ms)', 100, 60000),
          number(wireless, 'heartbeatIdleS', 'Heartbeat a riposo (s)', 1, 3600),
          number(wireless, 'missedHeartbeats', 'Heartbeat persi', 1, 255, 'Prima di considerarlo scollegato'),
        ],
      },
      {
        title: 'Accoppiamento',
        fields: [
          number(wireless, 'pairAttempts', 'Tentativi', 1, 20),
          number(wireless, 'pairTimeoutS', 'Attesa per tentativo (s)', 2, 60),
          number(wireless, 'fastRetryS', 'Primo nuovo tentativo (s)', 5, 3600),
          number(wireless, 'rediscoveryS', 'Riscoperta (s)', 5, 3600, 'Attesa massima tra due tentativi'),
        ],
      },
      {
        title: 'Altro',
        fields: [
          number(wireless, 'longPressS', 'Pressione lunga SW (s)', 0, 60, 'Connette / disconnette; 0 la disattiva'),
          wireless('remoteModemSleep', 'Risparmio energetico WiFi', 'checkbox'),
        ],
      },
    ],
  },
]

// Valori che il telecomando non usa: pin a joystick spento, centro con la calibrazione automatica.
export const isRemoteFieldDisabled = (s: RemoteSettingModel, f: Pick<RemoteField, 'section' | 'key'>) =>
  f.section === 'joystick' &&
  ((f.key.startsWith('pin') && !s.joystick.enableJoystick) || (f.key.startsWith('center') && s.joystick.autoCalibrate))

// Copia da inviare: un campo disabilitato e lasciato non valido non deve bloccare il salvataggio.
export const prepareRemoteSettingsForSave = (form: RemoteSettingModel, original: RemoteSettingModel): RemoteSettingModel => {
  const settings: RemoteSettingModel = JSON.parse(JSON.stringify(form))
  for (const f of REMOTE_CARDS.flatMap((c) => c.groups.flatMap((g) => g.fields))) {
    if (f.type !== 'number' || !isRemoteFieldDisabled(form, f)) continue
    ;(settings[f.section] as unknown as Record<string, unknown>)[f.key] = (original[f.section] as unknown as Record<string, unknown>)[f.key]
  }
  return settings
}

const FREE_PINS = [0, 1, 2, 3, 16, 17, 18, 19, 20, 23]
const bytes = (text: string) => new TextEncoder().encode(text).length

// Controlli prima dell'invio: null se va tutto bene.
export const validateRemoteSettings = (s: RemoteSettingModel): string | null => {
  for (const { section, key, label, type, min = 0, max = 0, maxLength = 0 } of REMOTE_CARDS.flatMap((c) => c.groups.flatMap((g) => g.fields))) {
    if (s.main_settings.wifiNetworks && (key === 'ssidWIFI' || key === 'passwordWIFI')) continue
    const value = (s[section] as unknown as Record<string, unknown>)[key]
    if (type === 'color') {
      // assente nei firmware più vecchi: il campo non si mostra
      if (value !== undefined && !isDeviceColor(value)) return `${label}: non valido (#RRGGBB)`
      continue
    }
    if (type === 'number' && !(Number.isInteger(value) && (value as number) >= min && (value as number) <= max)) {
      return `${label}: inserire un numero intero tra ${min} e ${max}`
    }
    if (type === 'text' || type === 'password') {
      const text = String(value ?? '')
      const length = bytes(text) // il firmware conta i byte
      const network = key === 'passwordAP' || key === 'passwordWIFI'
      if (length === 0 && !network) return `${label}: campo obbligatorio`
      if (network && length > 0 && length < 8) return `${label}: vuota (rete aperta) o almeno 8 caratteri`
      if (length > maxLength) return `${label}: al massimo ${maxLength} caratteri`
    }
  }
  const wifiError = validateWifiNetworks(s.main_settings.wifiNetworks ?? [])
  if (wifiError) return wifiError
  const { enableJoystick, pinSwitch, pinAnalogX, pinAnalogY } = s.joystick
  if (enableJoystick) {
    if (!FREE_PINS.includes(pinSwitch)) return 'Pin Switch: pin non valido (0-3, 16-20, 23)'
    if (new Set([pinSwitch, pinAnalogX, pinAnalogY]).size < 3) return 'I pin del joystick devono essere tutti diversi'
  }
  if (s.wireless.fastRetryS > s.wireless.rediscoveryS) return 'Primo nuovo tentativo: non deve superare Riscoperta'
  return null
}
