import type SettingsModel from './SettingModel'

export interface RgbColor {
  r: number
  g: number
  b: number
}

// Effetto disponibile sul dispositivo (getAvaibleEffects).
export interface EffectInfo {
  name: string
  minColorsNumber: number
  maxColorsNumber: number
  compatibilityRgb?: boolean
  compatibilityWs2811?: boolean
  compatibilityWs2811Matrix?: boolean
}

// Effetto con i suoi parametri: un preset oppure l'effetto iniziale.
export interface EffectConfig {
  effect: string
  deltaT: number
  colors: RgbColor[]
}

// effectPreset.json: gli stessi trigger possono arrivare da joystick, seriale e sendCommand.
export interface Preset extends EffectConfig {
  triggers: string[]
}

export interface PresetData {
  presets: unknown[]
  unreadable: boolean
}

export interface EffectsSave {
  presets: Preset[]
  initialEffect: string
  initialDeltaT: number
  initialColors: RgbColor[]
}

export const NO_EFFECT = 'NO_EFFECT'
export const DELTA_MIN = 50
export const DELTA_MAX = 1000
export const BUTTON_SUFFIX = '_BUTTON'

// Come la levetta: una riga per volta, dall'alto a sinistra.
export const DIRECTIONS: { id: string; rotation: number | null; label: string }[] = [
  { id: 'UP_LEFT', rotation: -45, label: 'Su a sinistra' },
  { id: 'UP', rotation: 0, label: 'Su' },
  { id: 'UP_RIGHT', rotation: 45, label: 'Su a destra' },
  { id: 'LEFT', rotation: -90, label: 'Sinistra' },
  { id: 'CENTER', rotation: null, label: 'Centro' },
  { id: 'RIGHT', rotation: 90, label: 'Destra' },
  { id: 'DOWN_LEFT', rotation: -135, label: 'Giù a sinistra' },
  { id: 'DOWN', rotation: 180, label: 'Giù' },
  { id: 'DOWN_RIGHT', rotation: 135, label: 'Giù a destra' },
]

export const COMMANDS = Array.from({ length: 18 }, (_, i) => `K${i + 1}`)

const KNOWN_TRIGGERS = new Set([...DIRECTIONS.flatMap(({ id }) => [id, id + BUTTON_SUFFIX]), ...COMMANDS])
export const isKnownTrigger = (trigger: string) => KNOWN_TRIGGERS.has(trigger)

export const effectLabel = (name: string) => (name === NO_EFFECT ? 'Nessun effetto' : name.replace(/_EFFECT$/, '').replaceAll('_', ' '))

const isByte = (n: unknown) => Number.isInteger(n) && (n as number) >= 0 && (n as number) <= 255
const isColor = (c: any): c is RgbColor => !!c && isByte(c.r) && isByte(c.g) && isByte(c.b)

// Preset utilizzabili letti dal file; gli altri il firmware non sa eseguirli. Se un trigger compare più volte
// il firmware usa il primo preset che lo contiene: gli altri si tolgono.
export const parsePresets = (raw: unknown[]) => {
  const presets: Preset[] = []
  const used = new Set<string>()
  let unusable = 0
  let duplicated = 0
  for (const item of raw as any[]) {
    if (!item || typeof item.effect !== 'string' || !Number.isInteger(item.deltaT) || item.deltaT < 1 || !Array.isArray(item.triggers) || !Array.isArray(item.colors) || !item.colors.every(isColor)) {
      unusable++
      continue
    }
    const triggers = (item.triggers as unknown[]).filter((t): t is string => typeof t === 'string' && t !== '')
    const own = triggers.filter((t) => !used.has(t) && used.add(t))
    duplicated += triggers.length - own.length
    presets.push({ effect: item.effect, deltaT: item.deltaT, triggers: own, colors: item.colors.map(({ r, g, b }: RgbColor) => ({ r, g, b })) })
  }
  return { presets, unusable, duplicated }
}

// Colori nei limiti dell'effetto: quelli mancanti ripetono l'ultimo.
export const fitColors = (colors: RgbColor[], info?: EffectInfo) => {
  if (!info) return
  while (colors.length > info.maxColorsNumber) colors.pop()
  while (colors.length < info.minColorsNumber) colors.push({ ...(colors.at(-1) ?? { r: 0, g: 98, b: 255 }) })
}

// Strisce abilitate sul dispositivo: sono quelle su cui il firmware avvia i preset.
export const stripsOf = ({ ledSettings: led }: SettingsModel) => ({
  rgb: led.enableStripRgb,
  ws2811: led.enableStripWs2811,
  matrix: led.enableStripWs2811Matrix,
  pixels: Math.max(led.enableStripWs2811 ? led.numLedWs2811 : 0, led.enableStripWs2811Matrix ? led.numLedWs2811Matrix : 0),
})
export type Strips = ReturnType<typeof stripsOf>

// Gli occhi sono disegnati su una matrice 8x8; EYE_HUNGRY usa solo la seconda.
const pixelsNeeded = (effect: string) => (effect === 'EYE_HUNGRY' ? 128 : effect.startsWith('EYE_') ? 64 : 0)

// Perché l'effetto potrebbe non vedersi su questo dispositivo: null se va bene.
export const effectWarning = (effect: string, info: EffectInfo | undefined, strips: Strips): string | null => {
  if (effect === NO_EFFECT || !info) return null
  if (!strips.rgb && !strips.ws2811 && !strips.matrix) return 'Nessuna striscia LED è abilitata nelle impostazioni'
  const ws = strips.ws2811 || strips.matrix
  if (!ws && info.compatibilityRgb === false) return 'Questo effetto non funziona sulla striscia RGB'
  const needed = pixelsNeeded(effect)
  if (ws && strips.pixels < needed) return `Servono almeno ${needed} pixel, questo dispositivo ne ha ${strips.pixels}`
  return null
}

// null se va tutto bene. originalDelta: un tempo fuori dai limiti già salvato si può conservare.
export const validateEffect = (config: EffectConfig, info: EffectInfo | undefined, originalDelta?: number): string | null => {
  if (config.effect === NO_EFFECT) return null
  if (!info) return 'effetto non disponibile su questo dispositivo: scegline un altro'
  const { deltaT } = config
  if (deltaT !== originalDelta && !(Number.isInteger(deltaT) && deltaT >= DELTA_MIN && deltaT <= DELTA_MAX)) return `tempo tra ${DELTA_MIN} e ${DELTA_MAX} ms`
  if (config.colors.length < info.minColorsNumber || config.colors.length > info.maxColorsNumber) return 'numero di colori non valido'
  return null
}

export const toHex = ({ r, g, b }: RgbColor) => '#' + [r, g, b].map((n) => n.toString(16).padStart(2, '0')).join('')
export const fromHex = (hex: string): RgbColor => ({ r: parseInt(hex.slice(1, 3), 16), g: parseInt(hex.slice(3, 5), 16), b: parseInt(hex.slice(5, 7), 16) })

export const gradientOf = (colors: RgbColor[]) =>
  colors.length === 0 ? '#444' : colors.length === 1 ? toHex(colors[0]) : `linear-gradient(135deg, ${colors.map(toHex).join(', ')})`
