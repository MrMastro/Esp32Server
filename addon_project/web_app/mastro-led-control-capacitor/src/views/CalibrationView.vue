<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1" aria-label="Taratura colori">
    <div class="modal-dialog modal-fullscreen" role="document">
      <div class="modal-content page">
        <header class="bar">
          <button class="back" type="button" aria-label="Indietro" @click="askClose">
            <svg viewBox="0 0 24 24"><path d="M15 5l-7 7 7 7" /></svg>
          </button>
          <div class="heading">
            <h1>Taratura colori</h1>
            <small>{{ deviceName }}</small>
          </div>
          <span class="live" :class="{ on: live }"><i></i>Sui LED</span>
        </header>

        <div :key="session" class="content">
          <div v-if="remoteInUse" class="banner warn">
            <svg viewBox="0 0 24 24"><path d="M12 4l9 16H3zM12 10v5M12 17.6v.1" /></svg>
            <span>Tieni spento il telecomando: muovendo la levetta la taratura si interrompe.</span>
          </div>

          <p class="intro">
            I LED mostrano i colori di prova. Guardali e sistema i valori finché non sembrano giusti: le modifiche si vedono subito.
          </p>

          <div v-if="strips.length > 1" class="tabs" role="tablist">
            <button v-for="s in strips" :key="s.strip" type="button" role="tab" :aria-selected="active === s.strip" :class="{ on: active === s.strip }"
              @click="active = s.strip">{{ s.label }}<span v-if="isChanged(s.strip)" class="dot"></span></button>
          </div>

          <section class="cardBox test">
            <div class="testHead">
              <span class="swatch" :style="{ background: rgb(color), boxShadow: `0 0 28px ${rgb(color)}88` }"></span>
              <div class="testTexts">
                <span class="step">Colore {{ index + 1 }} di {{ TEST_COLORS.length }}</span>
                <strong>{{ color.name }}</strong>
              </div>
            </div>
            <p class="testHint">{{ color.hint }}</p>
            <div class="player">
              <button type="button" class="round" aria-label="Colore precedente" @click="move(-1)">
                <svg viewBox="0 0 24 24"><path d="M15 5l-7 7 7 7" /></svg>
              </button>
              <button type="button" class="play" :class="{ on: auto }" @click="auto = !auto">
                <svg v-if="auto" viewBox="0 0 24 24"><path d="M8 5v14M16 5v14" /></svg>
                <svg v-else viewBox="0 0 24 24"><path d="M7 4l13 8-13 8z" /></svg>
                {{ auto ? 'Pausa' : 'Sequenza automatica' }}
              </button>
              <button type="button" class="round" aria-label="Colore successivo" @click="move(1)">
                <svg viewBox="0 0 24 24"><path d="M9 5l7 7-7 7" /></svg>
              </button>
            </div>
            <div class="palette">
              <button v-for="(c, i) in TEST_COLORS" :key="c.name" type="button" class="chipColor" :class="{ on: i === index }"
                :style="{ background: rgb(c) }" :aria-label="c.name" :title="c.name" @click="pick(i)"></button>
            </div>
          </section>

          <section class="cardBox">
            <h2>Bilanciamento colori</h2>
            <p class="lead">Se un colore tende sempre a un'altra tinta (ad esempio il giallo sembra arancione), abbassa il canale che prevale.</p>
            <div v-for="ch in CHANNELS" :key="ch.key" class="gain">
              <span class="gainLabel">{{ ch.name }}</span>
              <input v-model.number="values[active][ch.key]" class="range" type="range" :min="MIN_GAIN" :max="MAX_GAIN" step="1"
                :aria-label="`${ch.name} in percentuale`" :style="{ '--fill': gainFill(values[active][ch.key]), '--accent': ch.color }" />
              <span class="gainValue">{{ values[active][ch.key] }}%</span>
            </div>
            <button type="button" class="ghost" :disabled="neutralGains" @click="resetGains">
              <svg viewBox="0 0 24 24"><path d="M4 12a8 8 0 1 0 2.4-5.7M4 4v4h4" /></svg>Riporta al 100%
            </button>
          </section>

          <section class="cardBox">
            <h2>Alimentazione</h2>
            <CurrentLimiterField :calibration="values[active]" :pixels="pixels" />
          </section>
        </div>

        <footer class="bottom">
          <div v-if="message" class="banner" :class="message.ok ? 'good' : 'bad'" role="alert"><span>{{ message.text }}</span></div>
          <div v-if="leaving" class="leave" role="alertdialog">
            <span>Uscire senza salvare la taratura?</span>
            <div>
              <button type="button" class="secondary" @click="leaving = false">Resta</button>
              <button type="button" class="dangerFull" @click="close">Esci</button>
            </div>
          </div>
          <template v-else>
            <small>Salvando non serve riavviare. Uscendo riparte l'effetto di prima.</small>
            <div class="buttons">
              <button type="button" class="secondary" @click="askClose">Esci</button>
              <button type="button" class="primary" :disabled="!changed || saving" @click="onSave">Salva</button>
            </div>
          </template>
        </footer>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, nextTick, onBeforeUnmount, onMounted, reactive, ref, watch } from 'vue'
import { App } from '@capacitor/app'
import { Capacitor } from '@capacitor/core'
import { Modal } from 'bootstrap'
import CurrentLimiterField from './CurrentLimiterField.vue'
import { CALIBRATION_KEY, MAX_GAIN, MIN_GAIN, calibrationStrips, neutralCalibration } from '../models/SettingModel'

// Schermata a parte: taratura colori delle strisce WS2811 di un MastroDevice, con anteprima dal vivo sui LED.
// sendPreview(device, strip, calibration, color), sendEnd(device), sendSave(device, strip, calibration):
// null se è andata, altrimenti il testo dell'errore.
const props = defineProps({
  sendPreview: { type: Function, required: true },
  sendEnd: { type: Function, required: true },
  sendSave: { type: Function, required: true },
})
// saved: la taratura di una striscia è sul dispositivo; closed: schermata chiusa (si torna alle impostazioni)
const emit = defineEmits(['saved', 'closed'])

// I colori che più soffrono di alimentazione debole e di LED sbilanciati. Il bianco per ultimo: è il più pesante.
const TEST_COLORS = [
  { name: 'Giallo', r: 255, g: 255, b: 0, hint: 'Deve sembrare giallo limone. Se tende all’arancione, abbassa il Rosso.' },
  { name: 'Arancione', r: 255, g: 128, b: 0, hint: 'Arancione pieno, né rosso né giallo. Se sembra rosso, abbassa il Rosso.' },
  { name: 'Bianco caldo', r: 255, g: 180, b: 100, hint: 'Come una lampadina calda, senza riflessi verdi o rosa.' },
  { name: 'Ciano', r: 0, g: 255, b: 255, hint: 'Azzurro acceso. Se tende al verde abbassa il Verde, se tende al blu abbassa il Blu.' },
  { name: 'Magenta', r: 255, g: 0, b: 255, hint: 'Fucsia. Se tende al rosso abbassa il Rosso, se tende al viola abbassa il Blu.' },
  { name: 'Bianco', r: 255, g: 255, b: 255, hint: 'Il più pesante per l’alimentatore: deve restare bianco. Se ingiallisce, sfarfalla o il dispositivo si riavvia, attiva la protezione dell’alimentatore.' },
]
const CHANNELS = [
  { key: 'gainR', name: 'Rosso', color: '#ff5b5b' },
  { key: 'gainG', name: 'Verde', color: '#3ddc84' },
  { key: 'gainB', name: 'Blu', color: '#4d8dff' },
]
const AUTO_STEP_MS = 3000
// il dispositivo esce da solo dalla taratura dopo 60 s senza anteprime
const KEEP_ALIVE_MS = 20000
const PREVIEW_DEBOUNCE_MS = 120

const modalRef = ref(null)
let modalInstance = null
let backListener = null
let device = null

const session = ref(0)
const deviceName = ref('')
const strips = ref([])
const active = ref('WS2811_MATRIX')
const values = reactive({ WS2811_MATRIX: neutralCalibration(), WS2811: neutralCalibration() })
const originals = reactive({ WS2811_MATRIX: '', WS2811: '' })
const remoteInUse = ref(false)
const index = ref(0)
const auto = ref(false)
const live = ref(false)
const saving = ref(false)
const leaving = ref(false)
const message = ref(null)
let open = false

const color = computed(() => TEST_COLORS[index.value])
const pixels = computed(() => strips.value.find((s) => s.strip === active.value)?.pixels ?? 0)
const neutralGains = computed(() => CHANNELS.every((ch) => values[active.value][ch.key] === MAX_GAIN))
const isChanged = (strip) => JSON.stringify(values[strip]) !== originals[strip]
const changed = computed(() => strips.value.some((s) => isChanged(s.strip)))

const rgb = ({ r, g, b }) => `rgb(${r}, ${g}, ${b})`
const gainFill = (v) => `${((v - MIN_GAIN) / (MAX_GAIN - MIN_GAIN)) * 100}%`
const resetGains = () => CHANNELS.forEach((ch) => { values[active.value][ch.key] = MAX_GAIN })

function move(step) {
  index.value = (index.value + step + TEST_COLORS.length) % TEST_COLORS.length
}
function pick(i) {
  index.value = i
  auto.value = false
}

// Anteprima: una richiesta alla volta, sempre con i valori più recenti
let inFlight = false
let queued = false
let debounce = null
let keepAlive = null
let autoTimer = null

async function sendPreview() {
  if (!open) return
  if (inFlight) {
    queued = true
    return
  }
  inFlight = true
  const target = device
  const { r, g, b } = color.value
  const failure = await props.sendPreview(target, active.value, { ...values[active.value] }, { r, g, b })
  inFlight = false
  if (!open || target !== device) return
  live.value = !failure
  if (failure) message.value = { ok: false, text: failure }
  else if (message.value && !message.value.ok) message.value = null
  if (queued) {
    queued = false
    sendPreview()
  }
}
function schedulePreview() {
  clearTimeout(debounce)
  debounce = setTimeout(sendPreview, PREVIEW_DEBOUNCE_MS)
}

watch([active, index, () => JSON.stringify(values)], () => {
  leaving.value = false
  schedulePreview()
})
watch(auto, (on) => {
  clearInterval(autoTimer)
  if (on) autoTimer = setInterval(() => move(1), AUTO_STEP_MS)
})

async function onSave() {
  if (saving.value) return
  saving.value = true
  for (const { strip, label } of strips.value.filter((s) => isChanged(s.strip))) {
    const calibration = { ...values[strip] }
    const failure = await props.sendSave(device, strip, calibration)
    if (failure) {
      message.value = { ok: false, text: strips.value.length > 1 ? `${label}: ${failure}` : failure }
      saving.value = false
      return
    }
    originals[strip] = JSON.stringify(calibration)
    emit('saved', device, CALIBRATION_KEY[strip], calibration)
  }
  saving.value = false
  message.value = { ok: true, text: 'Taratura salvata' }
  const shown = message.value
  setTimeout(() => { if (message.value === shown) message.value = null }, 3000)
}

function askClose() {
  if (changed.value) leaving.value = true
  else close()
}

function stopTimers() {
  clearTimeout(debounce)
  clearInterval(keepAlive)
  clearInterval(autoTimer)
  auto.value = false
}

async function close() {
  open = false
  stopTimers()
  const target = device
  await hide()
  // l'effetto di prima riparte; se la richiesta non arriva il dispositivo esce comunque da solo dopo 60 s
  props.sendEnd(target)
  emit('closed', target)
}

function onBack() {
  if (leaving.value) leaving.value = false
  else askClose()
}

// settings: impostazioni salvate sul dispositivo (le strisce abilitate lì sono quelle che si possono tarare)
async function show(esp32Model, settings) {
  device = esp32Model
  deviceName.value = esp32Model.infoConnection.deviceName
  session.value++
  strips.value = calibrationStrips(settings)
  active.value = strips.value[0]?.strip ?? 'WS2811_MATRIX'
  for (const strip of ['WS2811_MATRIX', 'WS2811']) {
    values[strip] = { ...neutralCalibration(), ...(settings.ledSettings[CALIBRATION_KEY[strip]] ?? {}) }
    originals[strip] = JSON.stringify(values[strip])
  }
  const joystick = settings.joystickSettings
  remoteInUse.value = !!joystick?.enableJoystick && joystick.remoteControlWireless
  index.value = 0
  auto.value = false
  live.value = false
  leaving.value = false
  saving.value = false
  message.value = null
  open = true
  modalInstance?.show()
  if (Capacitor.isNativePlatform()) backListener ??= App.addListener('backButton', onBack)
  keepAlive = setInterval(sendPreview, KEEP_ALIVE_MS)
  await nextTick()
  sendPreview()
}

function hide() {
  backListener?.then((l) => l.remove())
  backListener = null
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static', keyboard: false })
})
onBeforeUnmount(() => {
  stopTimers()
  modalInstance?.dispose()
})

defineExpose({ show, hide })
</script>

<style scoped>
/* il pannello della corrente sta già dentro una scheda */
:deep(.limiter) {
  margin: 8px 0 0;
  padding: 0;
  border: 0;
}
.page {
  position: relative;
  background: #121a24;
  color: #f2f6fb;
}
.bar {
  flex: none;
  display: flex;
  align-items: center;
  gap: 12px;
  padding: calc(10px + env(safe-area-inset-top)) 14px 10px;
  background: #172130;
  border-bottom: 1px solid #243143;
}
.back {
  flex: none;
  width: 42px;
  height: 42px;
  padding: 9px;
  border: 0;
  border-radius: 12px;
  background: #223045;
  color: #fff;
}
svg {
  fill: none;
  stroke: currentColor;
  stroke-width: 2;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.back svg {
  display: block;
}
.heading {
  flex: 1;
  min-width: 0;
  text-align: left !important;
}
.heading h1 {
  margin: 0;
  font-size: 20px;
  line-height: 1.2;
}
.heading small {
  display: block;
  overflow: hidden;
  color: #8fa0b4;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.live {
  display: none;
  align-items: center;
  gap: 7px;
  padding: 6px 12px;
  border-radius: 999px;
  background: #1fae6826;
  color: #6be3a5;
  font-size: 13px;
  font-weight: 600;
}
.live.on {
  display: inline-flex;
}
.live i {
  width: 9px;
  height: 9px;
  border-radius: 50%;
  background: #25c878;
  animation: pulse 1.2s ease-in-out infinite;
}
@keyframes pulse {
  from { transform: scale(0.7); opacity: 0.5; }
  51% { transform: scale(1.15); opacity: 1; }
  to { transform: scale(0.7); opacity: 0.5; }
}
.content {
  flex: 1;
  min-height: 0;
  padding: 14px 14px 24px;
  overflow-y: auto;
  overscroll-behavior: contain;
  text-align: left !important;
}
.intro {
  max-width: 560px;
  margin: 0 auto 14px;
  color: #b9c6d4;
  font-size: 14px;
}
.tabs {
  display: grid;
  grid-auto-columns: 1fr;
  grid-auto-flow: column;
  gap: 6px;
  max-width: 560px;
  margin: 0 auto 14px;
  padding: 4px;
  border-radius: 14px;
  background: #1a2533;
}
.tabs button {
  position: relative;
  height: 40px;
  border: 0;
  border-radius: 10px;
  background: none;
  color: #b9c6d4;
  font-weight: 600;
}
.tabs button.on {
  background: #2f8cff;
  color: #fff;
}
.dot {
  position: absolute;
  top: 8px;
  right: 10px;
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #ffc857;
}
.cardBox {
  max-width: 560px;
  margin: 0 auto 16px;
  padding: 14px;
  border: 1px solid #243143;
  border-radius: 16px;
  background: #172130;
}
h2 {
  margin: 0 0 4px;
  font-size: 17px;
  font-weight: 700;
}
.lead {
  margin: 0 0 12px;
  color: #a9b7c6;
  font-size: 13px;
}
.testHead {
  display: flex;
  align-items: center;
  gap: 14px;
}
.swatch {
  flex: none;
  width: 64px;
  height: 64px;
  border: 3px solid #ffffff22;
  border-radius: 50%;
  transition: background 0.25s, box-shadow 0.25s;
}
.testTexts {
  display: flex;
  flex-direction: column;
}
.step {
  color: #8fa0b4;
  font-size: 12px;
}
.testTexts strong {
  font-size: 22px;
}
.testHint {
  min-height: 3.9em;
  margin: 10px 0 12px;
  color: #d6e0ea;
  font-size: 14px;
}
.player {
  display: flex;
  align-items: center;
  gap: 10px;
}
.round {
  flex: none;
  width: 44px;
  height: 44px;
  padding: 10px;
  border: 0;
  border-radius: 50%;
  background: #223045;
  color: #fff;
}
.round svg {
  display: block;
}
.play {
  display: flex;
  flex: 1;
  align-items: center;
  justify-content: center;
  gap: 8px;
  height: 44px;
  border: 1px solid #2f8cff;
  border-radius: 12px;
  background: none;
  color: #8fc3ff;
  font-weight: 600;
}
.play svg {
  width: 18px;
  height: 18px;
}
.play.on {
  background: #2f8cff;
  color: #fff;
}
.palette {
  display: flex;
  flex-wrap: wrap;
  gap: 10px;
  margin-top: 14px;
}
.chipColor {
  width: 36px;
  height: 36px;
  border: 2px solid #ffffff22;
  border-radius: 50%;
}
.chipColor.on {
  outline: 3px solid #fff;
  outline-offset: 2px;
}
.gain {
  display: grid;
  grid-template-columns: 52px 1fr 46px;
  align-items: center;
  gap: 10px;
  margin-bottom: 6px;
}
.gainLabel {
  font-size: 14px;
  font-weight: 600;
}
.gainValue {
  font-size: 14px;
  font-variant-numeric: tabular-nums;
  text-align: right;
}
.range {
  width: 100%;
  height: 32px;
  margin: 0;
  background: none;
  appearance: none;
}
.range::-webkit-slider-runnable-track {
  height: 6px;
  border-radius: 3px;
  background: linear-gradient(90deg, var(--accent) var(--fill), #2b3644 var(--fill));
}
.range::-webkit-slider-thumb {
  width: 22px;
  height: 22px;
  margin-top: -8px;
  border: 3px solid #fff;
  border-radius: 50%;
  background: var(--accent);
  appearance: none;
}
.ghost {
  display: inline-flex;
  align-items: center;
  gap: 7px;
  margin-top: 6px;
  padding: 8px 12px;
  border: 1px solid #3a4656;
  border-radius: 10px;
  background: none;
  color: #dbe4ee;
  font-size: 14px;
}
.ghost svg {
  width: 17px;
  height: 17px;
}
.ghost:disabled {
  opacity: 0.4;
}
.banner {
  display: flex;
  max-width: 560px;
  margin: 0 auto 14px;
  padding: 12px 14px;
  border-radius: 14px;
  font-size: 14px;
  line-height: 1.35;
  text-align: left !important;
  gap: 11px;
}
.banner svg {
  flex: none;
  width: 21px;
  height: 21px;
}
.banner.warn {
  background: #ffc85718;
  color: #ffdc9a;
}
.banner.bad {
  margin-bottom: 10px;
  background: #ff5d5d26;
  color: #ffb3b3;
}
.banner.good {
  margin-bottom: 10px;
  background: #1fae6826;
  color: #8ff0bd;
}
.bottom {
  flex: none;
  padding: 10px 14px calc(12px + env(safe-area-inset-bottom));
  border-top: 1px solid #243143;
  background: #172130;
}
.bottom small {
  display: block;
  margin-bottom: 8px;
  color: #8fa0b4;
  text-align: center;
}
.buttons,
.leave > div {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
  max-width: 560px;
  margin: 0 auto;
}
.leave > span {
  display: block;
  margin-bottom: 10px;
  font-weight: 600;
  text-align: center;
}
.bottom button {
  height: 48px;
  border: 0;
  border-radius: 14px;
  font-size: 16px;
  font-weight: 700;
}
.secondary {
  background: #2b3644;
  color: #dbe4ee;
}
.primary {
  background: #2f8cff;
  color: #fff;
}
.primary:disabled {
  opacity: 0.35;
}
.dangerFull {
  background: #e5484d;
  color: #fff;
}
</style>
