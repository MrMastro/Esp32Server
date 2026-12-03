<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1" aria-label="Effetti">
    <div class="modal-dialog modal-fullscreen" role="document">
      <div class="modal-content page">
        <header class="bar">
          <button class="back" type="button" aria-label="Indietro" @click="askClose">
            <svg viewBox="0 0 24 24"><path d="M15 5l-7 7 7 7" /></svg>
          </button>
          <div class="heading">
            <h1>Effetti</h1>
            <small>{{ deviceName }}</small>
          </div>
          <span class="live" :class="{ on: playing !== null }"><i></i>{{ playing !== null ? 'In prova' : '' }}</span>
        </header>

        <!-- la chiave ricrea il contenuto a ogni apertura: si riparte dall'alto -->
        <div ref="scrollRef" :key="session" class="content">
          <div v-if="remoteInUse" class="banner warn">
            <svg viewBox="0 0 24 24"><path d="M12 4l9 16H3zM12 10v5M12 17.6v.1" /></svg>
            <span>Per provare gli effetti tieni spento il telecomando: muovendo la levetta cambierebbe l'effetto in prova.</span>
          </div>
          <div v-for="text in notices" :key="text" class="banner warn">
            <svg viewBox="0 0 24 24"><path d="M12 4l9 16H3zM12 10v5M12 17.6v.1" /></svg>
            <span>{{ text }}</span>
          </div>

          <section>
            <div class="cardBox initial" :class="{ playing: playing === 'initial' }">
              <div class="hero">
                <span class="heroOrb" :class="{ off: initial.effect === NO_EFFECT }" :style="{ background: initial.effect === NO_EFFECT ? '#2b3644' : gradientOf(initial.colors) }">
                  <svg viewBox="0 0 24 24"><path d="M12 3v8M6.3 6.5a8 8 0 1 0 11.4 0" /></svg>
                </span>
                <div class="heroTexts">
                  <h2>Effetto iniziale</h2>
                  <strong>{{ effectLabel(initial.effect) }}</strong>
                  <span class="startBadge">{{ startText }}</span>
                </div>
              </div>
              <EffectEditor :config="initial" :effects="effects" :strips="strips" allow-none :playing="playing === 'initial'" :busy="sending"
                @preview="(start) => preview(initial, 'initial', start)" />
              <button v-if="initial.effect !== NO_EFFECT" type="button" class="ghost danger removeInitial" @click="initial.effect = NO_EFFECT">
                <svg viewBox="0 0 24 24"><path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13" /></svg>Rimuovi effetto iniziale
              </button>
            </div>
          </section>

          <section>
            <h2>
              <svg viewBox="0 0 24 24"><path d="M12 3l1.9 5.6L19.5 10l-5.6 1.9L12 17.5l-1.9-5.6L4.5 10l5.6-1.4zM19 16v4M17 18h4" /></svg>Preset
              <span class="count">{{ presets.length }}</span>
            </h2>
            <p class="lead">Partono dal joystick, dal telecomando o da un comando</p>

            <div class="memory">
              <button type="button" class="ghost" @click="panel = { mode: 'load' }">
                <svg viewBox="0 0 24 24"><path d="M12 4v11M7 10l5 5 5-5M5 20h14" /></svg>Carica da memoria
              </button>
              <button type="button" class="ghost" :disabled="!presets.length" @click="saveAll">
                <svg viewBox="0 0 24 24"><path d="M12 15V4M7 9l5-5 5 5M5 20h14" /></svg>Salva in memoria
              </button>
            </div>
            <div v-if="loaded" class="undo loadedInfo">
              <span>{{ loaded.text }}</span>
              <button type="button" @click="undoLoad">Annulla</button>
            </div>

            <div v-if="!presets.length" class="empty">Nessun preset su questo dispositivo</div>

            <article v-for="(p, i) in presets" :key="p.key" class="cardBox preset" :class="{ open: opened === p.key, playing: playing === p.key, bad: !infoOf(p) }"
              :data-key="p.key" :style="{ '--accent': accentOf(p) }">
              <button class="summary" type="button" :aria-expanded="opened === p.key" @click="toggle(p.key)">
                <span class="orb" :style="{ background: gradientOf(p.colors) }"></span>
                <span class="texts">
                  <span class="name">{{ effectLabel(p.effect) }}</span>
                  <span class="chips">
                    <span v-for="t in p.triggers" :key="t" class="chip" :class="{ unknown: !isKnownTrigger(t) }">{{ triggerLabel(t) }}</span>
                    <span v-if="!p.triggers.length" class="none">Nessun trigger</span>
                  </span>
                </span>
                <svg class="chevron" viewBox="0 0 24 24"><path d="M6 9l6 6 6-6" /></svg>
              </button>

              <div v-if="opened === p.key" class="details">
                <EffectEditor :config="p" :effects="effects" :strips="strips" :playing="playing === p.key" :busy="sending"
                  @preview="(start) => preview(p, p.key, start)" />
                <div class="triggers">
                  <span class="caption">Trigger</span>
                  <TriggerPicker :preset="p" :presets="presets" />
                  <div v-if="unknownOf(p).length" class="unknownList">
                    <span>Altri trigger nel file:</span>
                    <button v-for="t in unknownOf(p)" :key="t" type="button" class="chip unknown" @click="p.triggers.splice(p.triggers.indexOf(t), 1)">{{ t }} ✕</button>
                  </div>
                </div>
                <div class="foot">
                  <button type="button" class="ghost" @click="duplicate(i)">
                    <svg viewBox="0 0 24 24"><path d="M9 9h11v11H9zM5 15H4V4h11v1" /></svg>Duplica
                  </button>
                  <button type="button" class="ghost memorize" @click="saveOne(p)">
                    <svg viewBox="0 0 24 24"><path d="M12 15V4M7 9l5-5 5 5M5 20h14" /></svg>Memoria
                  </button>
                  <button type="button" class="ghost danger" @click="remove(i)">
                    <svg viewBox="0 0 24 24"><path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13" /></svg>Elimina
                  </button>
                </div>
              </div>
            </article>

            <div v-if="removed" class="undo">
              <span>{{ effectLabel(removed.preset.effect) }} eliminato</span>
              <button type="button" @click="undo">Annulla</button>
            </div>
            <button class="create" type="button" @click="create">
              <svg viewBox="0 0 24 24"><path d="M12 5v14M5 12h14" /></svg>Crea nuovo preset
            </button>
          </section>
        </div>

        <footer class="bottom">
          <div v-if="message" class="banner" :class="message.ok ? 'good' : 'bad'" role="alert"><span>{{ message.text }}</span></div>
          <div v-if="leaving" class="leave" role="alertdialog">
            <span>Uscire senza salvare le modifiche?</span>
            <div>
              <button type="button" class="secondary" @click="leaving = false">Resta</button>
              <button type="button" class="dangerFull" @click="close">Esci</button>
            </div>
          </div>
          <template v-else>
            <small>Salvando, il dispositivo si riavvia</small>
            <div class="buttons">
              <button type="button" class="secondary" @click="askClose">Annulla</button>
              <button type="button" class="primary" :disabled="!changed || sending" @click="onSave">Salva</button>
            </div>
          </template>
        </footer>

        <PresetMemoryPanel v-if="panel" :saving="panel.mode === 'save' ? panel.data : null" :count="presets.length"
          @close="panel = null" @saved="onMemorized" @load="onLoad" />
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, nextTick, onBeforeUnmount, onMounted, reactive, ref, watch } from 'vue'
import { App } from '@capacitor/app'
import { Capacitor } from '@capacitor/core'
import { Modal } from 'bootstrap'
import EffectEditor from './EffectEditor.vue'
import { colorPickerOpen } from '../utils/ColorPickerState'
import PresetMemoryPanel from './PresetMemoryPanel.vue'
import TriggerPicker from './TriggerPicker.vue'
import { cleanConfig, cleanPreset } from '../models/PresetMemory'
import { BUTTON_SUFFIX, effectLabel, fitColors, gradientOf, isKnownTrigger, NO_EFFECT, parsePresets, stripsOf, toHex, validateEffect } from '../models/PresetModel'

// Schermata a parte: preset ed effetto iniziale di un MastroDevice, con un solo salvataggio.
// sendPreview(device, config, strips, start): null se è andata, altrimenti il testo dell'errore.
const props = defineProps({ sendPreview: { type: Function, required: true } })
const emit = defineEmits(['save'])

const modalRef = ref(null)
const scrollRef = ref(null)
let modalInstance = null
let backListener = null
let device = null
let nextKey = 0

const session = ref(0) // cambia a ogni apertura, non dopo un rifiuto
const deviceName = ref('')
const effects = ref([])
const strips = ref({ rgb: false, ws2811: false, matrix: false, pixels: 0 })
const remoteInUse = ref(false)
const notices = ref([])
const initial = reactive({ effect: NO_EFFECT, deltaT: 100, colors: [] })
const presets = reactive([])
const original = ref('')
const opened = ref(null)
const playing = ref(null)
const sending = ref(false)
const message = ref(null)
const leaving = ref(false)
const removed = ref(null)
const panel = ref(null) // memoria: { mode: 'load' } oppure { mode: 'save', data }
const loaded = ref(null) // ultimo caricamento: { text, before }, per annullarlo

const infoOf = (config) => effects.value.find((e) => e.name === config.effect)
const startText = computed(() => (initial.effect === NO_EFFECT ? 'LED spenti all’accensione' : 'Parte all’accensione'))
const accentOf = (config) => (config.effect !== NO_EFFECT && config.colors.length ? toHex(config.colors[0]) : '#56657a')
const unknownOf = (p) => p.triggers.filter((t) => !isKnownTrigger(t))
const triggerLabel = (t) => {
  const button = t.endsWith(BUTTON_SUFFIX)
  return (button ? t.slice(0, -BUTTON_SUFFIX.length) : t).replace('_', ' ') + (button ? ' ●' : '')
}

// Ciò che si salva, senza i campi della sola schermata.
const payload = () => ({
  presets: presets.map(({ effect, deltaT, triggers, colors }) => ({ effect, deltaT, triggers: [...triggers], colors: colors.map((c) => ({ ...c })) })),
  initialEffect: initial.effect,
  initialDeltaT: initial.deltaT,
  initialColors: initial.colors.length ? initial.colors.map((c) => ({ ...c })) : [{ r: 0, g: 0, b: 0 }],
})
const changed = computed(() => JSON.stringify(payload()) !== original.value)

watch(() => JSON.stringify(payload()), () => {
  if (message.value && !message.value.ok) message.value = null
  leaving.value = false
})

const wrap = (preset) => ({ ...preset, key: ++nextKey, originalDelta: preset.deltaT })

function toggle(key) {
  opened.value = opened.value === key ? null : key
  if (opened.value) reveal(key)
}

async function reveal(key) {
  await nextTick()
  const card = scrollRef.value.querySelector(`[data-key="${key}"]`)
  if (card) scrollRef.value.scrollTo({ top: card.offsetTop - scrollRef.value.offsetTop - 8, behavior: 'smooth' })
}

function open(preset, index) {
  presets.splice(index, 0, preset)
  opened.value = preset.key
  removed.value = null
  reveal(preset.key)
}

function create() {
  const info = effects.value.find((e) => e.name === 'MULTICOLOR_CONSTANT_EFFECT') ?? effects.value[0]
  const preset = wrap({ effect: info.name, deltaT: 100, triggers: [], colors: [{ r: 0, g: 98, b: 255 }] })
  fitColors(preset.colors, info)
  open(preset, presets.length)
}

// I trigger restano all'originale: ognuno sta in un solo preset.
const duplicate = (i) => open(wrap({ effect: presets[i].effect, deltaT: presets[i].deltaT, triggers: [], colors: presets[i].colors.map((c) => ({ ...c })) }), i + 1)

function remove(i) {
  const [preset] = presets.splice(i, 1)
  removed.value = { preset, index: i }
  if (playing.value === preset.key) playing.value = null
  opened.value = null
}

// I trigger passati nel frattempo a un altro preset restano lì.
function undo() {
  const { preset, index } = removed.value
  preset.triggers = preset.triggers.filter((t) => !presets.some((p) => p.triggers.includes(t)))
  presets.splice(Math.min(index, presets.length), 0, preset)
  removed.value = null
}

// Memoria del telefono. Caricare cambia solo la schermata: sul dispositivo si scrive con Salva.
const saveAll = () => { panel.value = { mode: 'save', data: { name: deviceName.value, presets: presets.map(cleanPreset), initial: cleanConfig(initial) } } }
const saveOne = (p) => { panel.value = { mode: 'save', data: { name: effectLabel(p.effect), presets: [cleanPreset(p)] } } }

function onMemorized(name) {
  panel.value = null
  message.value = { ok: true, text: `"${name}" salvato nella memoria del telefono` }
  const shown = message.value
  setTimeout(() => { if (message.value === shown) message.value = null }, 3500)
}

const initialCopy = () => ({ ...cleanConfig(initial), originalDelta: initial.originalDelta })

// Un trigger già usato nella schermata resta al suo preset.
function onLoad({ entry, replace, initial: newInitial }) {
  panel.value = null
  const before = { presets: [...presets], triggers: presets.map((p) => [...p.triggers]), initial: initialCopy() }
  const used = new Set(replace ? [] : presets.flatMap((p) => p.triggers))
  let skipped = 0
  const added = entry.presets.map((source) => {
    const preset = wrap(cleanPreset(source))
    preset.triggers = preset.triggers.filter((t) => !used.has(t) && used.add(t))
    skipped += source.triggers.length - preset.triggers.length
    fitColors(preset.colors, infoOf(preset))
    return preset
  })
  presets.splice(replace ? 0 : presets.length, replace ? presets.length : 0, ...added)
  if (newInitial) {
    Object.assign(initial, cleanConfig(newInitial), { originalDelta: newInitial.deltaT })
    fitColors(initial.colors, infoOf(initial))
  }
  const missing = added.filter((p) => !infoOf(p)).length
  opened.value = null
  removed.value = null
  playing.value = null
  loaded.value = {
    before,
    text: [
      `"${entry.name}": ${added.length} preset caricati${newInitial ? ' con l\'effetto iniziale' : ''}.`,
      skipped && `Trigger già occupati, non assegnati: ${skipped}.`,
      missing && `Effetti non disponibili qui: ${missing}.`,
      'Premi Salva per scriverli sul dispositivo.',
    ].filter(Boolean).join(' '),
  }
  if (added.length && !replace) reveal(added[0].key)
}

function undoLoad() {
  const { before } = loaded.value
  before.presets.forEach((p, i) => { p.triggers = before.triggers[i] })
  presets.splice(0, presets.length, ...before.presets)
  Object.assign(initial, before.initial)
  opened.value = null
  removed.value = null
  loaded.value = null
}

// Tasto Indietro: prima chiude il pannello della memoria.
function onBack() {
  if (colorPickerOpen.value) return // si chiude il picker
  if (panel.value) panel.value = null
  else askClose()
}

async function preview(config, key, start) {
  if (sending.value) return
  const error = validateEffect(config, infoOf(config), config.originalDelta)
  if (error) {
    message.value = { ok: false, text: `Prova: ${error}` }
    return
  }
  sending.value = true
  const target = device
  const failure = await props.sendPreview(device, JSON.parse(JSON.stringify(config)), strips.value, start)
  sending.value = false
  if (target !== device) return
  if (failure) message.value = { ok: false, text: failure }
  else {
    message.value = null
    playing.value = start ? key : null
  }
}

function onSave() {
  const failed = (config, label) => {
    const error = validateEffect(config, infoOf(config), config.originalDelta)
    if (error) message.value = { ok: false, text: `${label}: ${error}` }
    return !!error
  }
  if (failed(initial, 'Effetto iniziale')) return
  const bad = presets.find((p) => failed(p, effectLabel(p.effect)))
  if (bad) {
    opened.value = bad.key
    reveal(bad.key)
    return
  }
  emit('save', device, payload())
}

function askClose() {
  if (changed.value) leaving.value = true
  else close()
}
const close = () => { hide() }

// data: { settings, effects, presets, unreadable }. Dopo un rifiuto del firmware si riapre con le modifiche.
async function show(esp32Model, data, error = '') {
  device = esp32Model
  deviceName.value = esp32Model.infoConnection.deviceName
  if (data) {
    session.value++
    const { settings } = data
    effects.value = data.effects
    strips.value = stripsOf(settings)
    const joystick = settings.joystickSettings
    remoteInUse.value = !!joystick?.enableJoystick && joystick.remoteControlWireless
    const parsed = parsePresets(data.presets)
    presets.splice(0, presets.length, ...parsed.presets.map(wrap))
    Object.assign(initial, {
      effect: settings.initialEffect,
      deltaT: settings.initialDeltaT,
      originalDelta: settings.initialDeltaT,
      colors: settings.initialColors.map(({ r, g, b }) => ({ r, g, b })),
    })
    notices.value = [
      data.unreadable && 'Il file dei preset sul dispositivo non è leggibile: salvando verrà sostituito.',
      parsed.unusable > 0 && `Preset incompleti e non utilizzabili: ${parsed.unusable}. Salvando verranno eliminati.`,
      parsed.duplicated > 0 && `Trigger assegnati a più preset: ${parsed.duplicated}. Resta il primo, quello che il dispositivo usava.`,
    ].filter(Boolean)
    original.value = JSON.stringify(payload())
    opened.value = null
    playing.value = null
    removed.value = null
    loaded.value = null
  }
  panel.value = null
  leaving.value = false
  modalInstance?.show()
  if (Capacitor.isNativePlatform()) backListener ??= App.addListener('backButton', onBack)
  await nextTick()
  message.value = error ? { ok: false, text: error } : null
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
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
  modalInstance?.dispose()
})

defineExpose({ show, hide })
</script>

<style scoped>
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
}
section {
  width: 100%;
  max-width: 560px;
  margin: 0 auto 26px;
}
h2 {
  display: flex;
  align-items: center;
  gap: 9px;
  margin: 0;
  font-size: 17px;
  font-weight: 700;
}
h2 svg {
  width: 21px;
  height: 21px;
  color: #56a5ff;
}
.count {
  padding: 1px 9px;
  border-radius: 999px;
  background: #2f8cff33;
  color: #9ccbff;
  font-size: 13px;
}
.lead {
  margin: 2px 0 12px;
  color: #8fa0b4;
  font-size: 13px;
  text-align: left;
}
.cardBox {
  position: relative;
  margin-bottom: 10px;
  border: 1px solid #263241;
  border-radius: 18px;
  background: #1a232e;
  overflow: hidden;
  text-align: left !important;
  transition: border-color 0.2s, box-shadow 0.2s;
}
.cardBox.open {
  border-color: #3a4d66;
}
.cardBox.playing {
  border-color: #25c878;
  box-shadow: 0 0 0 1px #25c878, 0 0 22px #25c87833;
}
.cardBox.bad {
  border-color: #ff6b6b;
}
.initial {
  padding: 18px 16px 16px;
}
.hero {
  display: flex;
  align-items: center;
  gap: 16px;
  margin-bottom: 18px;
  padding-bottom: 16px;
  border-bottom: 1px solid #263241;
}
.heroOrb {
  flex: none;
  display: flex;
  width: 66px;
  height: 66px;
  padding: 17px;
  border: 3px solid #fff;
  border-radius: 50%;
}
.heroOrb svg {
  color: #fff;
  stroke-width: 2.4;
  filter: drop-shadow(0 0 2px #000) drop-shadow(0 0 3px #000a);
}
.heroOrb.off {
  border-color: #56657a;
}
.heroTexts {
  flex: 1;
  min-width: 0;
  text-align: left !important;
}
.heroTexts h2 {
  color: #8fc3ff;
  font-size: 13px;
  letter-spacing: 0.06em;
  text-transform: uppercase;
}
.heroTexts strong {
  display: block;
  margin: 2px 0 7px;
  font-size: 21px;
  line-height: 1.15;
  overflow-wrap: anywhere;
}
.startBadge {
  display: inline-block;
  padding: 2px 10px;
  border-radius: 999px;
  background: #2f8cff33;
  color: #9ccbff;
  font-size: 12px;
  font-weight: 700;
}
.summary {
  display: flex;
  align-items: center;
  gap: 13px;
  width: 100%;
  min-height: 70px;
  padding: 12px 14px;
  border: 0;
  background: none;
  color: inherit;
  text-align: left;
}
.orb {
  flex: none;
  width: 38px;
  height: 38px;
  border: 2px solid #ffffffb3;
  border-radius: 50%;
  box-shadow: 0 0 14px color-mix(in srgb, var(--accent) 55%, transparent);
}
.texts {
  flex: 1;
  min-width: 0;
}
.name {
  display: block;
  margin-bottom: 5px;
  font-size: 15px;
  font-weight: 700;
  line-height: 1.2;
  overflow-wrap: anywhere;
}
.chips {
  display: flex;
  flex-wrap: wrap;
  gap: 5px;
}
.chip {
  padding: 2px 9px;
  border: 0;
  border-radius: 999px;
  background: #2b3a4e;
  color: #cfe0f3;
  font-size: 12px;
  font-weight: 600;
}
.chip.unknown {
  background: #ffc85726;
  color: #ffd27a;
}
.none {
  color: #7f8ea1;
  font-size: 12px;
  font-style: italic;
}
.chevron {
  flex: none;
  width: 24px;
  height: 24px;
  color: #7f8ea1;
  transition: transform 0.2s;
}
.open .chevron {
  transform: rotate(180deg);
}
.details {
  padding: 4px 16px 16px;
}
.triggers {
  margin-top: 18px;
  text-align: left !important;
}
.caption {
  display: block;
  margin-bottom: 8px;
  color: #a9b4c2;
  font-size: 13px;
  font-weight: 600;
}
.unknownList {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 6px;
  margin-top: 10px;
  color: #a9b4c2;
  font-size: 13px;
}
.foot {
  display: flex;
  justify-content: space-between;
  gap: 10px;
  margin-top: 14px;
}
.ghost {
  display: flex;
  align-items: center;
  gap: 8px;
  height: 40px;
  padding: 0 14px;
  border: 1px solid #33414f;
  border-radius: 12px;
  background: none;
  color: #cfe0f3;
  font-size: 14px;
}
.ghost svg {
  width: 18px;
  height: 18px;
}
.removeInitial {
  justify-content: center;
  width: 100%;
  height: 44px;
  margin-top: 10px;
}
.ghost.danger {
  border-color: #6b3240;
  color: #ff8f8f;
}
.memory {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
  margin-bottom: 12px;
}
.memory .ghost,
.foot .ghost {
  justify-content: center;
  padding: 0 8px;
  font-size: 13px;
}
.foot .ghost {
  flex: 1;
  gap: 6px;
}
.ghost:disabled {
  opacity: 0.4;
}
.loadedInfo {
  gap: 8px;
  background: #2f8cff22;
  color: #cfe4ff;
  font-size: 13px;
  line-height: 1.35;
}
.loadedInfo span {
  text-align: left;
}
.empty {
  margin-bottom: 10px;
  padding: 26px 16px;
  border: 1.5px dashed #33414f;
  border-radius: 18px;
  color: #8fa0b4;
}
.create {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 9px;
  width: 100%;
  height: 52px;
  border: 1.5px dashed #2f8cff99;
  border-radius: 18px;
  background: #2f8cff14;
  color: #8fc3ff;
  font-size: 15px;
  font-weight: 600;
}
.create svg {
  width: 20px;
  height: 20px;
}
.undo {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 10px;
  padding: 8px 8px 8px 16px;
  border-radius: 14px;
  background: #2b3644;
  font-size: 14px;
}
.undo button {
  height: 36px;
  padding: 0 14px;
  border: 0;
  border-radius: 10px;
  background: none;
  color: #8fc3ff;
  font-weight: 700;
}
.banner {
  display: flex;
  align-items: flex-start;
  gap: 11px;
  max-width: 560px;
  margin: 0 auto 14px;
  padding: 12px 14px;
  border-radius: 14px;
  font-size: 14px;
  line-height: 1.35;
  text-align: left !important;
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
