// Conversioni colore per il ColorPicker.
//
// Il MastroDevice lavora solo in RGB a 8 bit per canale (RgbColor di NeoPixelBus, { r, g, b } 0-255 nelle
// richieste, "#RRGGBB" maiuscolo per deviceColor: vedi DeviceColor.h nel firmware). Non ha canale bianco e
// non applica correzione gamma: il valore scelto arriva così com'è al PWM dei LED.

export interface Rgb { r: number; g: number; b: number }
export interface Hsv { h: number; s: number; v: number } // h 0-360, s e v 0-100

const clamp = (n: number, min: number, max: number) => Math.min(max, Math.max(min, n))
const byte = (n: number) => clamp(Math.round(Number(n) || 0), 0, 255)

export function rgbToHex({ r, g, b }: Rgb): string {
  return '#' + [r, g, b].map((n) => byte(n).toString(16).padStart(2, '0')).join('').toUpperCase()
}

// Accetta "#RRGGBB", "RRGGBB", "#RGB", "RGB" (maiuscole o minuscole); null se non valido.
export function parseHex(text: string): Rgb | null {
  let hex = String(text ?? '').trim().replace(/^#/, '')
  if (/^[0-9a-f]{3}$/i.test(hex)) hex = hex.split('').map((c) => c + c).join('')
  if (!/^[0-9a-f]{6}$/i.test(hex)) return null
  return { r: parseInt(hex.slice(0, 2), 16), g: parseInt(hex.slice(2, 4), 16), b: parseInt(hex.slice(4, 6), 16) }
}

export const normalizeHex = (text: string, fallback = '#FFFFFF') => {
  const rgb = parseHex(text)
  return rgb ? rgbToHex(rgb) : fallback
}

export function rgbToHsv({ r, g, b }: Rgb): Hsv {
  const R = byte(r) / 255, G = byte(g) / 255, B = byte(b) / 255
  const max = Math.max(R, G, B), min = Math.min(R, G, B), d = max - min
  let h = 0
  if (d !== 0) {
    if (max === R) h = ((G - B) / d) % 6
    else if (max === G) h = (B - R) / d + 2
    else h = (R - G) / d + 4
    h *= 60
    if (h < 0) h += 360
  }
  return { h, s: max === 0 ? 0 : (d / max) * 100, v: max * 100 }
}

export function hsvToRgb({ h, s, v }: Hsv): Rgb {
  const S = clamp(s, 0, 100) / 100, V = clamp(v, 0, 100) / 100
  const H = (((h % 360) + 360) % 360) / 60
  const c = V * S, x = c * (1 - Math.abs((H % 2) - 1)), m = V - c
  const [r, g, b] = H < 1 ? [c, x, 0] : H < 2 ? [x, c, 0] : H < 3 ? [0, c, x] : H < 4 ? [0, x, c] : H < 5 ? [x, 0, c] : [c, 0, x]
  return { r: byte((r + m) * 255), g: byte((g + m) * 255), b: byte((b + m) * 255) }
}

export const hsvToHex = (hsv: Hsv) => rgbToHex(hsvToRgb(hsv))

// I LED pilotati senza correzione gamma mostrano i valori intermedi molto più chiari dello schermo (che
// applica una gamma ~2.2): 128 sullo schermo è un grigio scuro, sul LED è metà luce, che l'occhio vede chiara.
const GAMMA = 2.2

// Stima di come apparirà sui LED il colore inviato, da mostrare a schermo.
export const ledPreview = ({ r, g, b }: Rgb): Rgb => {
  const f = (c: number) => byte(255 * Math.pow(byte(c) / 255, 1 / GAMMA))
  return { r: f(r), g: f(g), b: f(b) }
}

// Valori da inviare perché i LED somiglino a quello che si vede sullo schermo. Con 8 bit i valori bassi
// collassano a 0 (sotto ~20 il canale si spegne).
export const gammaForLed = ({ r, g, b }: Rgb): Rgb => {
  const f = (c: number) => byte(255 * Math.pow(byte(c) / 255, GAMMA))
  return { r: f(r), g: f(g), b: f(b) }
}

// Assorbimento relativo di un LED RGB (WS2811 o striscia analogica): proporzionale alla somma dei canali.
export const powerPercent = ({ r, g, b }: Rgb) => Math.round(((byte(r) + byte(g) + byte(b)) / 765) * 100)

// Testo leggibile sopra al colore dato.
export const contrastText = ({ r, g, b }: Rgb) => (0.299 * r + 0.587 * g + 0.114 * b > 150 ? '#111' : '#fff')
