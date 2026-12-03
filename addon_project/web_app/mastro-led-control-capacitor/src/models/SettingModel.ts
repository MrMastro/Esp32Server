import { validateWifiNetworks, type WifiNetwork } from './WifiNetworkModel'
import { isDeviceColor } from './InfoEsp32Model'

// Rispecchia src/models/settingModel/SettingsModel.h del firmware Esp32Server.
export interface LedSettings {
  enableStripWs2811Matrix: boolean
  numLedWs2811Matrix: number
  pinLedWs2811Matrix: number
  enableStripWs2811: boolean
  numLedWs2811: number
  pinLedWs2811: number
  enableStripRgb: boolean
  pinLedDinRgb: number
  pinLedCinRgb: number
  // taratura colori per striscia; assenti nei firmware più vecchi
  colorCalibrationWs2811Matrix?: ColorCalibration
  colorCalibrationWs2811?: ColorCalibration
}

// Rispecchia ColorCalibrationModel.h del firmware
export interface ColorCalibration {
  enableCurrentLimiter: boolean
  maxCurrentMa: number
  // bilanciamento dei canali in percentuale (100 = invariato)
  gainR: number
  gainG: number
  gainB: number
}

export type CalibrationStrip = 'WS2811_MATRIX' | 'WS2811'
export const CALIBRATION_KEY: Record<CalibrationStrip, 'colorCalibrationWs2811Matrix' | 'colorCalibrationWs2811'> = {
  WS2811_MATRIX: 'colorCalibrationWs2811Matrix',
  WS2811: 'colorCalibrationWs2811',
}
export const MIN_GAIN = 30
export const MAX_GAIN = 100
export const neutralCalibration = (): ColorCalibration => ({ enableCurrentLimiter: false, maxCurrentMa: 2000, gainR: 100, gainG: 100, gainB: 100 })

export const hasCalibration = (s: SettingsModel) => s.ledSettings?.colorCalibrationWs2811Matrix !== undefined

// Strisce che si possono tarare: quelle abilitate nelle impostazioni salvate sul dispositivo
export const calibrationStrips = (s: SettingsModel) => {
  const led = s.ledSettings
  const strips: { strip: CalibrationStrip; label: string; pixels: number }[] = []
  if (led.enableStripWs2811Matrix) strips.push({ strip: 'WS2811_MATRIX', label: 'Matrice', pixels: led.numLedWs2811Matrix })
  if (led.enableStripWs2811) strips.push({ strip: 'WS2811', label: 'Striscia', pixels: led.numLedWs2811 })
  return strips
}

export interface JoystickSettings {
  enableJoystick: boolean
  pinSwitch: number
  pinAnalogX: number
  pinAnalogY: number
  remoteControlWireless: boolean
  wirelessSessionTimeoutS: number
}

export default interface SettingsModel {
  deviceName: string
  devicePassword: string
  // #RRGGBB; assente nei firmware più vecchi
  deviceColor?: string
  communicationMode: string
  debug: boolean
  initialEffect: string
  initialDeltaT: number
  initialColors: { r: number; g: number; b: number }[]
  ssidAP: string
  passwordAP: string
  // assente nei firmware più vecchi, che hanno una sola rete (ssidWIFI, passwordWIFI)
  wifiNetworks?: WifiNetwork[]
  ssidWIFI?: string
  passwordWIFI?: string
  ledSettings: LedSettings
  // assenti nei firmware più vecchi
  ota_upload?: boolean
  joystickSettings?: JoystickSettings
}

// Come usePhysicalJoystick() del firmware: il telecomando wireless disattiva il joystick fisico.
export const usesPhysicalJoystick = (s: SettingsModel) => {
  const joystick = s.joystickSettings
  return !!joystick && joystick.enableJoystick && !joystick.remoteControlWireless
}

// enableJoystick abilita tutto il joystick, anche il telecomando wireless: la scelta del telecomando
// si conserva, riabilitando il joystick torna quella di prima.
export const usesWirelessJoystick = (s: SettingsModel) => {
  const joystick = s.joystickSettings
  return !!joystick && joystick.enableJoystick && joystick.remoteControlWireless
}

// I firmware precedenti alla lista delle reti WiFi ignorano enableJoystick se il telecomando è attivo.
export const ignoresEnableJoystick = (s: SettingsModel) => !s.wifiNetworks

// Copia da inviare al firmware: i campi del joystick disattivati e lasciati non validi tornano al valore letto.
export const prepareSettingsForSave = (form: SettingsModel, original: SettingsModel): SettingsModel => {
  const settings: SettingsModel = JSON.parse(JSON.stringify(form))
  const joystick = settings.joystickSettings
  if (joystick) {
    const before = original.joystickSettings as unknown as Record<string, number> | undefined
    const values = joystick as unknown as Record<string, number>
    const disabled = [...(usesPhysicalJoystick(form) ? [] : ['pinSwitch', 'pinAnalogX', 'pinAnalogY']), ...(joystick.enableJoystick ? [] : ['wirelessSessionTimeoutS'])]
    disabled.filter((key) => !Number.isInteger(values[key])).forEach((key) => { values[key] = before?.[key] as number })
    // per disattivare tutto va spento anche il telecomando
    if (ignoresEnableJoystick(settings)) joystick.remoteControlWireless = usesWirelessJoystick(form)
  }
  return settings
}

const MIN_WIRELESS_TIMEOUT_S = 5
// Limitatore di corrente: stesse regole del firmware (LedSettingsModel.h e DriverLed).
// Stima per pixel: 1 mA a riposo + 20 mA per canale (R, G, B) a piena luminosità.
const MA_IDLE_PER_PIXEL = 1
const MA_FULL_WHITE_PER_PIXEL = MA_IDLE_PER_PIXEL + 3 * 20
// margine minimo per i colori oltre al consumo a riposo: sotto questo i LED sarebbero spenti
const MIN_COLOR_BUDGET_MA = 200
export const CURRENT_LIMIT_STEP_MA = 100
export const MAX_CURRENT_LIMIT_MA = 20000
const roundUpStep = (ma: number) => Math.ceil(ma / CURRENT_LIMIT_STEP_MA) * CURRENT_LIMIT_STEP_MA

// Corrente stimata con tutti i LED della striscia accesi bianchi al massimo
export const fullWhiteCurrentMa = (pixels: number) => pixels * MA_FULL_WHITE_PER_PIXEL

// Il limite vale per ciascuna striscia: il minimo dipende dai suoi pixel (sotto, i LED resterebbero spenti)
export const currentLimitRange = (pixels: number) => {
  const min = roundUpStep(pixels * MA_IDLE_PER_PIXEL + MIN_COLOR_BUDGET_MA)
  const max = Math.min(MAX_CURRENT_LIMIT_MA, Math.max(roundUpStep(fullWhiteCurrentMa(pixels)), min + CURRENT_LIMIT_STEP_MA))
  return { min, max }
}

// mA -> "2,4 A"
export const formatAmps = (ma: number) => `${(ma / 1000).toLocaleString('it-IT', { minimumFractionDigits: 1, maximumFractionDigits: 1 })} A`

// Controlli sui valori prima dell'invio: null se va tutto bene. I primi sono gli stessi del firmware (validators.cpp).
export const validateSettings = (s: SettingsModel): string | null => {
  const required: [string, string | undefined][] = [
    ['Nome Dispositivo', s.deviceName],
    ['Password Dispositivo', s.devicePassword],
    ['Nome Access Point', s.ssidAP],
    ['Password Access Point', s.passwordAP],
  ]
  if (!s.wifiNetworks) required.push(['Nome rete', s.ssidWIFI], ['Password rete', s.passwordWIFI])
  const empty = required.find(([, value]) => !value)
  if (empty) return `${empty[0]}: campo obbligatorio`
  if (s.deviceColor !== undefined && !isDeviceColor(s.deviceColor)) return 'Colore Dispositivo: non valido (#RRGGBB)'
  const wifiError = validateWifiNetworks(s.wifiNetworks ?? [])
  if (wifiError) return wifiError
  // WPA2: con una password più corta l'access point non parte
  if (s.passwordAP.length < 8) return 'Password Access Point: almeno 8 caratteri'

  // Solo per ciò che è abilitato. GPIO 6-11: flash dell'ESP32, usarli blocca l'avvio.
  const pins: [string, number][] = []
  const counts: [string, number][] = []
  const led = s.ledSettings
  if (led.enableStripRgb) pins.push(['Striscia RGB, Pin Cin', led.pinLedCinRgb], ['Striscia RGB, Pin Din', led.pinLedDinRgb])
  if (led.enableStripWs2811) {
    pins.push(['Striscia WS2811, Pin Din', led.pinLedWs2811])
    counts.push(['Striscia WS2811, Qt Pixel', led.numLedWs2811])
  }
  if (led.enableStripWs2811Matrix) {
    pins.push(['Matrice WS2811, Pin Din', led.pinLedWs2811Matrix])
    counts.push(['Matrice WS2811, Qt Pixel', led.numLedWs2811Matrix])
  }
  const outputs = pins.length
  const joystick = s.joystickSettings
  if (joystick?.enableJoystick && !joystick.remoteControlWireless) {
    pins.push(['Joystick, Pin Switch', joystick.pinSwitch], ['Joystick, Pin X', joystick.pinAnalogX], ['Joystick, Pin Y', joystick.pinAnalogY])
  }
  for (const [index, [label, pin]] of pins.entries()) {
    if (!Number.isInteger(pin) || pin < 0 || pin > 39 || (pin >= 6 && pin <= 11)) return `${label}: pin non valido (0-5 o 12-39)`
    if (index < outputs && pin >= 34) return `${label}: i pin 34-39 sono solo ingressi`
    const other = pins.slice(0, index).find(([, p]) => p === pin)
    if (other) return `${label}: pin ${pin} già usato da ${other[0]}`
  }
  const badCount = counts.find(([, n]) => !Number.isInteger(n) || n < 1)
  if (badCount) return `${badCount[0]}: inserire un numero maggiore di 0`
  if (joystick?.enableJoystick && !(Number.isInteger(joystick.wirelessSessionTimeoutS) && joystick.wirelessSessionTimeoutS >= MIN_WIRELESS_TIMEOUT_S)) {
    return `Timeout wireless: almeno ${MIN_WIRELESS_TIMEOUT_S} secondi`
  }
  return null
}
