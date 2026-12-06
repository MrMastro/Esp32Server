<template>
  <!-- Un solo elemento radice: classi, stile e scope del genitore finiscono sul pulsante. -->
  <button ref="triggerRef" type="button" class="cpTrigger" :disabled="disabled" :aria-label="`${title}: ${current}`" @click="open">
    <span class="cpSwatch" :style="{ background: current }" />
    <Teleport v-if="isOpen" :to="target">
      <div class="cpOverlay" @pointerdown.self="cancel">
        <div class="cpSheet" role="dialog" aria-modal="true" :aria-label="title">
          <header class="cpHead">
            <span class="cpTitle">{{ title }}</span>
            <div class="cpCompare">
              <button type="button" class="cpOld" :style="{ background: original, color: textOn(original) }" title="Torna al colore di partenza"
                @click="setHex(original)">
                <small>Prima</small>{{ original }}
              </button>
              <div class="cpNew" :style="{ background: hex, color: textOn(hex) }"><small>Nuovo</small>{{ hex }}</div>
            </div>
          </header>

          <div class="cpBody">
            <div ref="padRef" class="cpPad" :style="{ '--hue': hueHex }" @pointerdown="padDown" @pointermove="padMove"
              @pointerup="padUp" @pointercancel="padUp">
              <span class="cpPadThumb" :style="{ left: `${hsv.s}%`, top: `${100 - hsv.v}%`, background: hex }" />
            </div>

            <input class="cpSlider cpHue" type="range" min="0" max="360" step="1" :value="Math.round(hsv.h)"
              aria-label="Tonalità" :style="{ '--thumb': hueHex }" @input="setHsv({ h: +$event.target.value })" />

            <div class="cpHexRow">
              <label class="cpHexLabel" :for="hexId">HEX</label>
              <input :id="hexId" ref="hexRef" class="cpHex" :class="{ invalid: hexInvalid }" :value="hexText" maxlength="7"
                autocomplete="off" autocapitalize="characters" spellcheck="false" @input="onHexInput" @blur="onHexBlur"
                @keydown.enter="$event.target.blur()" />
              <button type="button" class="cpIconBtn" :class="{ starred: isFavorite }"
                :aria-label="isFavorite ? 'Togli dai preferiti' : 'Aggiungi ai preferiti'" :aria-pressed="isFavorite" @click="toggleFavorite">
                <svg viewBox="0 0 24 24"><path d="M12 3.5l2.6 5.3 5.9.9-4.3 4.1 1 5.8-5.2-2.7-5.2 2.7 1-5.8-4.3-4.1 5.9-.9z" /></svg>
              </button>
              <button type="button" class="cpIconBtn" :aria-label="copied ? 'Copiato' : 'Copia il codice HEX'" @click="copyHex">
                <svg v-if="!copied" viewBox="0 0 24 24"><rect x="9" y="9" width="11" height="11" rx="2" /><path d="M5 15V6a2 2 0 0 1 2-2h9" /></svg>
                <svg v-else viewBox="0 0 24 24"><path d="M5 12.5l4.5 4.5L19 7.5" /></svg>
              </button>
            </div>

            <div class="cpTabs" role="tablist">
              <button v-for="m in MODES" :key="m" type="button" role="tab" :aria-selected="mode === m" :class="{ active: mode === m }"
                @click="mode = m">{{ m.toUpperCase() }}</button>
            </div>

            <div v-for="ch in channels" :key="ch.key" class="cpChannel">
              <span class="cpChLabel">{{ ch.label }}</span>
              <input class="cpSlider" type="range" :min="0" :max="ch.max" step="1" :value="ch.value" :aria-label="ch.name"
                :style="{ '--track': ch.track, '--thumb': hex }" @input="ch.set(+$event.target.value)" />
              <input class="cpNum" type="number" inputmode="numeric" :min="0" :max="ch.max" :value="ch.value" :aria-label="ch.name"
                @input="onNumber(ch, $event)" @blur="$event.target.value = ch.value" />
            </div>

            <section v-if="led" class="cpLed">
              <div class="cpLedRow">
                <span class="cpLedSw"><i :style="{ background: hex }" />Schermo</span>
                <span class="cpLedSw"><i :style="{ background: ledHex }" />Sui LED (stima)</span>
                <span class="cpPower" title="Assorbimento rispetto al bianco pieno #FFFFFF">
                  <b :style="{ width: `${power}%` }" />Consumo {{ power }}%
                </span>
              </div>
              <p v-if="power === 0" class="cpHint">#000000: i LED restano spenti.</p>
              <p v-else class="cpHint">Il dispositivo invia i valori RGB così come sono, senza correzione gamma: le tinte
                scure e pastello sui LED risultano più chiare che sullo schermo.</p>
              <button type="button" class="cpGhost" :disabled="power === 0" @click="setRgb(gammaForLed(rgb))">
                Adatta ai LED<small>scurisce i valori intermedi perché il LED somigli allo schermo</small>
              </button>
            </section>

            <section v-for="g in groups" :key="g.name" class="cpGroup">
              <span class="cpGroupTitle">{{ g.name }}</span>
              <p v-if="!g.colors.length" class="cpHint">{{ g.empty }}</p>
              <div class="cpChips">
                <button v-for="(c, i) in g.colors" :key="c" type="button" class="cpChip" :class="{ active: c === hex }"
                  :style="{ background: c }" :aria-label="g.labels?.[i] ?? c" :title="g.labels?.[i] ?? c" @click="setHex(c)" />
              </div>
            </section>
          </div>

          <footer class="cpFoot">
            <button type="button" class="cpBtn" @click="cancel">Annulla</button>
            <button type="button" class="cpBtn primary" @click="apply">Applica</button>
          </footer>
        </div>
      </div>
    </Teleport>
  </button>
</template>

<script setup>
// Selettore colore avanzato: sostituisce <input type="color">, che su Android apre il selettore di sistema.
// v-model: "#RRGGBB" maiuscolo, lo stesso formato di deviceColor nel firmware (DeviceColor.h); chi lavora con
// { r, g, b } converte con toHex/fromHex. Il valore cambia solo con "Applica".
import { computed, onBeforeUnmount, reactive, ref, useId, watch } from 'vue'
import { App } from '@capacitor/app'
import { Capacitor } from '@capacitor/core'
import { colorPickerOpen } from '../utils/ColorPickerState'
import { contrastText, gammaForLed, hsvToHex, hsvToRgb, ledPreview, normalizeHex, parseHex, powerPercent, rgbToHex, rgbToHsv } from '../utils/ColorMath'

const props = defineProps({
  modelValue: { type: String, default: '#FFFFFF' },
  title: { type: String, default: 'Colore' },
  disabled: { type: Boolean, default: false },
  // colore inviato ai LED del MastroDevice: mostra stima sui LED, consumo e correzione gamma
  led: { type: Boolean, default: true },
})
const emit = defineEmits(['update:modelValue', 'change'])

const MODES = ['rgb', 'hsv']
const RECENT_KEY = 'colorPickerRecent'
const RECENT_MAX = 14
const FAVORITES_KEY = 'colorPickerFavorites'
const FAVORITES_MAX = 40

// I colori più usati sulle strisce LED: i bianchi (i più richiesti) e i colori base di telecomandi e app.
// Valori pensati per LED pilotati senza correzione gamma, come fa il MastroDevice: sono i colori "da schermo"
// passati per gammaForLed, altrimenti arancio, rosa e bianchi caldi sui LED virano al giallo o al bianco.
const KNOWN_COLORS = [
  ['#FFFFFF', 'Bianco'], ['#FFA55F', 'Bianco neutro'], ['#FF6518', 'Bianco caldo'],
  ['#FF0000', 'Rosso'], ['#FF3800', 'Arancione'], ['#FF8700', 'Ambra'], ['#FFFF00', 'Giallo'],
  ['#00FF00', 'Verde'], ['#00FFFF', 'Ciano'], ['#0038FF', 'Azzurro'], ['#0000FF', 'Blu'],
  ['#3800FF', 'Viola'], ['#FF00FF', 'Magenta'], ['#FF2477', 'Rosa'],
]

const mode = ref(sessionMode)
watch(mode, (m) => { sessionMode = m })

const triggerRef = ref(null)
const padRef = ref(null)
const hexRef = ref(null)
const hexId = useId()
const isOpen = ref(false)
const target = ref('body')
const original = ref('#FFFFFF')
const hsv = reactive({ h: 0, s: 0, v: 100 })
const hexText = ref('#FFFFFF')
const hexInvalid = ref(false)
const copied = ref(false)
const recent = ref([])
const favorites = ref([])

const current = computed(() => normalizeHex(props.modelValue))
const rgb = computed(() => hsvToRgb(hsv))
const hex = computed(() => rgbToHex(rgb.value))
const hueHex = computed(() => hsvToHex({ h: hsv.h, s: 100, v: 100 }))
const ledHex = computed(() => rgbToHex(ledPreview(rgb.value)))
const power = computed(() => powerPercent(rgb.value))
const textOn = (h) => contrastText(parseHex(h) ?? { r: 255, g: 255, b: 255 })

// Il campo HEX segue il colore, tranne mentre ci si scrive dentro.
watch(hex, (h) => {
  if (document.activeElement !== hexRef.value) {
    hexText.value = h
    hexInvalid.value = false
  }
})

function setHsv(part) {
  Object.assign(hsv, part)
}

// Da RGB la tonalità (e la saturazione col nero) non è determinata: si tiene quella che c'era.
function setRgb(value) {
  const next = rgbToHsv(value)
  if (next.v === 0) Object.assign(hsv, { v: 0 })
  else if (next.s === 0) Object.assign(hsv, { s: 0, v: next.v })
  else Object.assign(hsv, next)
}

function setHex(text) {
  const value = parseHex(text)
  if (value) setRgb(value)
}

const channels = computed(() => {
  const { r, g, b } = rgb.value
  const css = (x, y, z) => `rgb(${x}, ${y}, ${z})`
  if (mode.value === 'rgb') {
    return [
      { key: 'r', label: 'R', name: 'Rosso', max: 255, value: r, track: `linear-gradient(90deg, ${css(0, g, b)}, ${css(255, g, b)})`, set: (n) => setRgb({ r: n, g, b }) },
      { key: 'g', label: 'G', name: 'Verde', max: 255, value: g, track: `linear-gradient(90deg, ${css(r, 0, b)}, ${css(r, 255, b)})`, set: (n) => setRgb({ r, g: n, b }) },
      { key: 'b', label: 'B', name: 'Blu', max: 255, value: b, track: `linear-gradient(90deg, ${css(r, g, 0)}, ${css(r, g, 255)})`, set: (n) => setRgb({ r, g, b: n }) },
    ]
  }
  return [
    { key: 'h', label: 'H', name: 'Tonalità (gradi)', max: 360, value: Math.round(hsv.h), track: 'var(--hues)', set: (n) => setHsv({ h: n }) },
    { key: 's', label: 'S', name: 'Saturazione (%)', max: 100, value: Math.round(hsv.s), track: `linear-gradient(90deg, ${hsvToHex({ ...hsv, s: 0 })}, ${hsvToHex({ ...hsv, s: 100 })})`, set: (n) => setHsv({ s: n }) },
    { key: 'v', label: 'V', name: 'Luminosità (%)', max: 100, value: Math.round(hsv.v), track: `linear-gradient(90deg, #000, ${hsvToHex({ ...hsv, v: 100 })})`, set: (n) => setHsv({ v: n }) },
  ]
})

// Recenti: gli ultimi colori applicati. Preferiti: quelli salvati con la stella, finché non si tolgono.
const groups = computed(() => [
  { name: 'Colori noti', colors: KNOWN_COLORS.map((k) => k[0]), labels: KNOWN_COLORS.map((k) => `${k[1]} ${k[0]}`) },
  ...(recent.value.length ? [{ name: 'Recenti', colors: recent.value }] : []),
  { name: 'Preferiti', colors: favorites.value, empty: 'Tocca la stella accanto al codice HEX per salvare il colore qui.' },
])

const isFavorite = computed(() => favorites.value.includes(hex.value))

function toggleFavorite() {
  const color = hex.value
  const list = isFavorite.value ? favorites.value.filter((c) => c !== color) : [...favorites.value, color].slice(-FAVORITES_MAX)
  favorites.value = list
  localStorage.setItem(FAVORITES_KEY, JSON.stringify(list))
}

// --- area saturazione/luminosità ---
let dragging = false
function padAt(e) {
  const box = padRef.value.getBoundingClientRect()
  const x = Math.min(box.width, Math.max(0, e.clientX - box.left))
  const y = Math.min(box.height, Math.max(0, e.clientY - box.top))
  setHsv({ s: (x / box.width) * 100, v: 100 - (y / box.height) * 100 })
}
function padDown(e) {
  dragging = true
  padRef.value.setPointerCapture?.(e.pointerId)
  padAt(e)
}
function padMove(e) {
  if (dragging) padAt(e)
}
function padUp() {
  dragging = false
}

// --- campi di testo ---
function onHexInput(e) {
  const text = e.target.value.toUpperCase()
  hexText.value = text
  const value = parseHex(text)
  hexInvalid.value = !value && text.replace('#', '').length > 0
  if (value) setRgb(value)
}
function onHexBlur() {
  hexText.value = hex.value
  hexInvalid.value = false
}
function onNumber(ch, e) {
  if (e.target.value === '') return
  const n = Math.round(Number(e.target.value))
  if (Number.isFinite(n)) ch.set(Math.min(ch.max, Math.max(0, n)))
}

async function copyHex() {
  try {
    await navigator.clipboard.writeText(hex.value)
    copied.value = true
    setTimeout(() => { copied.value = false }, 1200)
  } catch {
    hexRef.value?.select()
  }
}

// --- apertura e chiusura ---
let backListener = null
const onKey = (e) => { if (e.key === 'Escape') cancel() }

function loadList(key, max) {
  try {
    const list = JSON.parse(localStorage.getItem(key) ?? '[]')
    return Array.isArray(list) ? [...new Set(list.map((c) => normalizeHex(c, '')).filter(Boolean))].slice(0, max) : []
  } catch {
    return []
  }
}
const loadRecent = () => loadList(RECENT_KEY, RECENT_MAX)

function saveRecent(color) {
  const list = [color, ...loadRecent().filter((c) => c !== color)].slice(0, RECENT_MAX)
  localStorage.setItem(RECENT_KEY, JSON.stringify(list))
}

function open() {
  if (props.disabled || isOpen.value) return
  // Dentro una modale Bootstrap si resta nella modale: il suo focus trap toglierebbe il fuoco al campo HEX.
  target.value = triggerRef.value?.closest('.modal') ?? 'body'
  original.value = current.value
  Object.assign(hsv, { h: 0, s: 0, v: 100 })
  setHex(original.value)
  hexText.value = hex.value
  hexInvalid.value = false
  recent.value = loadRecent()
  favorites.value = loadList(FAVORITES_KEY, FAVORITES_MAX)
  isOpen.value = true
  colorPickerOpen.value = true
  window.addEventListener('keydown', onKey)
  // Il rinvio lascia passare prima i listener delle modali sotto, che vedono il picker ancora aperto.
  if (Capacitor.isNativePlatform()) backListener ??= App.addListener('backButton', () => setTimeout(cancel))
}

function close() {
  if (!isOpen.value) return
  isOpen.value = false
  dragging = false
  window.removeEventListener('keydown', onKey)
  backListener?.then((l) => l.remove())
  backListener = null
  // dopo gli altri listener del tasto indietro (vedi open)
  setTimeout(() => { colorPickerOpen.value = false })
}

function cancel() {
  close()
}

function apply() {
  const value = hex.value
  saveRecent(value)
  close()
  if (value !== current.value) {
    emit('update:modelValue', value)
    emit('change', value)
  }
}

onBeforeUnmount(close)
</script>

<script>
// Ultima modalità usata (RGB/HSV), condivisa fra tutti i picker finché l'app resta aperta.
let sessionMode = 'rgb'
</script>

<style scoped>
/* Come <input type="color">: il riquadro colore col filo grigio del selettore nativo. Cornice, misure e
   angoli li decide chi lo usa (form-control, .swatch, ...); --cp-swatch-* cambiano il riquadro interno. */
:where(.cpTrigger) {
  display: inline-block;
  width: 50px;
  height: 36px;
  padding: 0;
  border: 0;
  background: none;
  cursor: pointer;
}
.cpSwatch {
  display: block;
  width: 100%;
  height: 100%;
  border: var(--cp-swatch-border, 1px solid #777);
  border-radius: var(--cp-swatch-radius, 0);
}
.cpTrigger:disabled {
  cursor: default;
  opacity: 1;
}

.cpOverlay {
  --hues: linear-gradient(90deg, #f00 0%, #ff0 16.66%, #0f0 33.33%, #0ff 50%, #00f 66.66%, #f0f 83.33%, #f00 100%);
  position: fixed;
  inset: 0;
  z-index: 2000;
  display: flex;
  align-items: flex-end;
  justify-content: center;
  padding: env(safe-area-inset-top, 0px) env(safe-area-inset-right, 0px) 0 env(safe-area-inset-left, 0px);
  background: rgba(0, 0, 0, 0.6);
  text-align: left;
  cursor: default;
}
@media (min-height: 700px) and (min-width: 520px) {
  .cpOverlay {
    align-items: center;
  }
  .cpSheet {
    border-radius: 20px !important;
  }
}
.cpSheet {
  display: flex;
  flex-direction: column;
  width: 100%;
  max-width: 440px;
  max-height: 100%;
  border: 1px solid #2b3644;
  border-radius: 20px 20px 0 0;
  background: #151d27;
  color: #f2f6fb;
  box-shadow: 0 -10px 40px rgba(0, 0, 0, 0.5);
}
.cpSheet div,
.cpSheet section {
  color: inherit;
  text-align: left;
}

.cpHead {
  padding: 14px 16px 10px;
}
.cpTitle {
  display: block;
  margin-bottom: 10px;
  font-size: 15px;
  font-weight: 700;
}
.cpCompare {
  display: grid;
  grid-template-columns: 1fr 1fr;
  height: 56px;
  overflow: hidden;
  border: 2px solid #ffffff22;
  border-radius: 14px;
}
.cpOld,
.cpNew {
  display: flex;
  flex-direction: column;
  justify-content: center;
  padding: 0 12px;
  border: 0;
  font-family: monospace;
  font-size: 15px;
  font-weight: 700;
  text-align: left;
}
.cpOld small,
.cpNew small {
  font-family: inherit;
  font-size: 10px;
  font-weight: 600;
  letter-spacing: 0.06em;
  text-transform: uppercase;
  opacity: 0.75;
}

.cpBody {
  flex: 1;
  min-height: 0;
  padding: 4px 16px 12px;
  overflow-y: auto;
  overscroll-behavior: contain;
}

.cpPad {
  position: relative;
  height: 190px;
  border-radius: 14px;
  background: linear-gradient(to top, #000, transparent), linear-gradient(to right, #fff, var(--hue));
  touch-action: none;
  cursor: crosshair;
}
.cpPadThumb {
  position: absolute;
  width: 26px;
  height: 26px;
  border: 3px solid #fff;
  border-radius: 50%;
  box-shadow: 0 0 0 1px #0008, 0 2px 6px #0008;
  transform: translate(-50%, -50%);
  pointer-events: none;
}

.cpSlider {
  --track: #2b3644;
  --thumb: #fff;
  display: block;
  width: 100%;
  height: 30px;
  margin: 0;
  background: none;
  appearance: none;
  -webkit-appearance: none;
}
.cpSlider::-webkit-slider-runnable-track {
  height: 14px;
  border-radius: 7px;
  background: var(--track);
  box-shadow: inset 0 0 0 1px #ffffff1f;
}
.cpSlider::-webkit-slider-thumb {
  width: 26px;
  height: 26px;
  margin-top: -6px;
  border: 3px solid #fff;
  border-radius: 50%;
  background: var(--thumb);
  box-shadow: 0 1px 4px #000a;
  -webkit-appearance: none;
}
.cpSlider::-moz-range-track {
  height: 14px;
  border-radius: 7px;
  background: var(--track);
}
.cpSlider::-moz-range-thumb {
  width: 20px;
  height: 20px;
  border: 3px solid #fff;
  border-radius: 50%;
  background: var(--thumb);
}
.cpHue {
  --track: var(--hues);
  margin-top: 10px;
}

.cpHexRow {
  display: flex;
  align-items: center;
  gap: 8px;
  margin-top: 10px;
}
.cpHexLabel {
  margin: 0;
  font-size: 12px;
  font-weight: 700;
  color: #a9b4c2;
}
.cpHex {
  flex: 1;
  min-width: 0;
  height: 42px;
  padding: 0 12px;
  border: 1px solid #3a4656;
  border-radius: 12px;
  background: #0f161f;
  color: #f2f6fb;
  font-family: monospace;
  font-size: 18px;
  font-weight: 700;
  letter-spacing: 0.08em;
}
.cpHex:focus {
  border-color: #2f8cff;
  outline: none;
}
.cpHex.invalid {
  border-color: #ff6b6b;
  color: #ff9a9a;
}
.cpIconBtn {
  width: 42px;
  height: 42px;
  padding: 9px;
  border: 1px solid #3a4656;
  border-radius: 12px;
  background: #0f161f;
  color: #a9b4c2;
}
.cpIconBtn.starred {
  border-color: #ffb020;
  color: #ffb020;
}
.cpIconBtn.starred svg {
  fill: currentColor;
}
.cpIconBtn svg {
  display: block;
  fill: none;
  stroke: currentColor;
  stroke-width: 2;
  stroke-linecap: round;
  stroke-linejoin: round;
}

.cpTabs {
  display: inline-flex;
  margin: 14px 0 6px;
  padding: 3px;
  border-radius: 10px;
  background: #0f161f;
}
.cpTabs button {
  min-width: 64px;
  height: 30px;
  border: 0;
  border-radius: 8px;
  background: none;
  color: #a9b4c2;
  font-size: 12px;
  font-weight: 700;
}
.cpTabs button.active {
  background: #2f8cff;
  color: #fff;
}

.cpChannel {
  display: grid;
  grid-template-columns: 18px minmax(0, 1fr) 62px;
  align-items: center;
  gap: 10px;
}
.cpChLabel {
  font-size: 13px;
  font-weight: 700;
  color: #a9b4c2;
}
.cpNum {
  width: 62px;
  height: 34px;
  padding: 0 6px;
  border: 1px solid #3a4656;
  border-radius: 10px;
  background: #0f161f;
  color: #f2f6fb;
  font-family: monospace;
  font-size: 14px;
  text-align: center;
}

.cpLed {
  margin-top: 14px;
  padding: 12px;
  border: 1px solid #2b3644;
  border-radius: 14px;
  background: #0f161f;
}
.cpLedRow {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 8px 14px;
  font-size: 12px;
  color: #a9b4c2;
}
.cpLedSw {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.cpLedSw i {
  width: 22px;
  height: 22px;
  border: 2px solid #ffffff33;
  border-radius: 50%;
}
.cpPower {
  position: relative;
  flex: 1;
  min-width: 110px;
  height: 22px;
  padding: 0 8px;
  overflow: hidden;
  border-radius: 11px;
  background: #2b3644;
  color: #f2f6fb;
  font-size: 11px;
  line-height: 22px;
  text-align: center;
}
.cpPower b {
  position: absolute;
  inset: 0 auto 0 0;
  background: linear-gradient(90deg, #2f8cff, #ffb020);
  opacity: 0.55;
}
.cpHint {
  margin: 8px 0;
  font-size: 11.5px;
  line-height: 1.35;
  color: #8796a8;
}
.cpGhost {
  display: flex;
  flex-direction: column;
  width: 100%;
  padding: 8px 12px;
  border: 1px solid #3a4656;
  border-radius: 10px;
  background: none;
  color: #f2f6fb;
  font-size: 13px;
  font-weight: 700;
  text-align: left;
}
.cpGhost small {
  font-size: 11px;
  font-weight: 400;
  color: #8796a8;
}
.cpGhost:disabled {
  opacity: 0.4;
}

.cpGroup {
  margin-top: 14px;
}
.cpGroupTitle {
  display: block;
  margin-bottom: 6px;
  font-size: 12px;
  font-weight: 700;
  color: #a9b4c2;
}
.cpChips {
  display: flex;
  flex-wrap: wrap;
  gap: 7px;
}
.cpChip {
  width: 30px;
  height: 30px;
  padding: 0;
  border: 2px solid #ffffff33;
  border-radius: 50%;
}
.cpChip.active {
  border-color: #fff;
  box-shadow: 0 0 0 2px #2f8cff;
}

.cpFoot {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
  padding: 10px 16px calc(12px + env(safe-area-inset-bottom, 0px));
  border-top: 1px solid #2b3644;
}
.cpBtn {
  height: 46px;
  border: 1px solid #3a4656;
  border-radius: 12px;
  background: none;
  color: #f2f6fb;
  font-size: 15px;
  font-weight: 700;
}
.cpBtn.primary {
  border-color: #2f8cff;
  background: #2f8cff;
}
</style>
