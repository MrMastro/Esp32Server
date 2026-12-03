<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column" style="text-align: center; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
          <h1 class="modal-title">MastroDevices</h1>
          <small>{{ deviceName }}</small>
        </div>
  <div class="modal-body">
    <div class="card known">
      <h2>Noti all'app</h2>
      <p v-if="!compared.length" class="note">Nessun MastroDevice noto: chiudi e cercali con la lente nella schermata principale</p>
      <div v-for="item in compared" :key="item.known.infoConnection.macAdress" class="knownRow">
        <span class="state" :class="'indicator-' + item.known.connectionState"></span>
        <div class="knownText">
          <div class="name">{{ item.known.infoConnection.deviceName }}</div>
          <div class="note">{{ describe(item) }}</div>
        </div>
        <button v-if="item.index < 0" class="btn btn-sm btn-primary" type="button" :disabled="full" @click="apply(item)">Aggiungi</button>
        <button v-else-if="item.changes.length" class="btn btn-sm btn-warning" type="button" @click="apply(item)">Aggiorna</button>
        <span v-else-if="!item.stale.length" class="ok" aria-label="Già aggiornato">✓</span>
      </div>
      <button v-if="pending.length" class="btn btn-outline-light applyAll" type="button" @click="applyAll">
        Aggiungi e aggiorna quelli online ({{ pending.length }})
      </button>
    </div>

    <h2 class="listTitle">Sul telecomando ({{ devices.length }}/{{ ESP_DEVICES_MAX }})</h2>
    <p v-if="!devices.length" class="note center">Nessun MastroDevice: aggiungilo da quelli noti o a mano</p>

    <div v-for="(device, i) in devices" :key="keyOf(device)" class="card device" :class="{ off: !device.enable }">
      <div class="deviceHeader">
        <span class="dot" :style="{ background: device.deviceColor ?? device.color ?? '#FFFFFF' }"
          title="Colore del MastroDevice: si cambia nelle sue impostazioni"></span>
        <span class="name">{{ device.deviceName || 'Nuovo MastroDevice' }}</span>
        <!-- prova dal vivo del collegamento telecomando -> MastroDevice, con i dati scritti qui -->
        <button class="iconButton antenna" type="button" aria-label="Prova il collegamento"
          title="Prova il collegamento del telecomando con questo MastroDevice"
          :class="{ running: testOf(device)?.running }" :disabled="testing || !canTest(device)" @click="runTest(device)">
          <span v-if="testOf(device)?.running" class="spinner-border spinner-border-sm" aria-hidden="true"></span>
          <svg v-else viewBox="0 0 24 24"><path d="M12 12v9M9 21h6M8.5 8.5a5 5 0 0 0 0 7M15.5 8.5a5 5 0 0 1 0 7M5.6 5.6a9 9 0 0 0 0 12.8M18.4 5.6a9 9 0 0 1 0 12.8" /><circle cx="12" cy="12" r="1.5" /></svg>
        </button>
        <button class="iconButton" type="button" aria-label="Rimuovi MastroDevice" @click="devices.splice(i, 1)">
          <svg viewBox="0 0 24 24"><path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5" /></svg>
        </button>
      </div>
      <!-- Nome, IP e MAC di un dispositivo già sul telecomando non si modificano: li aggiorna "Aggiorna i dispositivi" -->
      <label class="field">
        <span>Nome</span>
        <span v-if="isSaved(device)" class="value">{{ device.deviceName }}</span>
        <input v-else v-model.trim="device.deviceName" type="text" maxlength="32" autocomplete="off" autocapitalize="off" autocorrect="off" spellcheck="false" />
      </label>
      <label class="field">
        <span>Indirizzo IP</span>
        <span v-if="isSaved(device)" class="value">{{ device.ip }}</span>
        <input v-else v-model.trim="device.ip" type="text" inputmode="decimal" maxlength="15" placeholder="192.168.1.50" autocomplete="off" />
      </label>
      <label class="field">
        <span>MAC</span>
        <span v-if="isSaved(device)" class="value">{{ device.macAdress }}</span>
        <input v-else v-model.trim="device.macAdress" type="text" maxlength="17" placeholder="AA:BB:CC:DD:EE:FF" autocomplete="off"
          autocapitalize="characters" autocorrect="off" spellcheck="false" @change="device.macAdress = normalizeMac(device.macAdress)" />
      </label>
      <div class="field">
        <span>Password</span>
        <PasswordInput v-model="device.devicePassword" maxlength="64" aria-label="Password" />
      </div>
      <label class="field">
        <span>Abilitato</span>
        <input v-model="device.enable" class="form-check-input enable" type="checkbox" />
      </label>
      <small v-if="!device.devicePassword && !testOf(device)" class="missing">Inserire la password e provare il collegamento</small>
      <small v-if="testOf(device)?.running" class="testResult">Prova del collegamento in corso…</small>
      <small v-else-if="testOf(device)" class="testResult" :class="testOf(device).ok ? 'good' : 'bad'">
        {{ testOf(device).ok ? '✓' : '✗' }} {{ testOf(device).text }}
      </small>
    </div>

    <button class="btn btn-outline-light add" type="button" :disabled="full" @click="add">
      {{ full ? `Massimo ${ESP_DEVICES_MAX} MastroDevices` : '+ Aggiungi a mano' }}
    </button>
    <button class="btn btn-outline-info search" type="button" :disabled="changed" @click="emit('search-devices', esp32Selected, knownDevices.map((k) => k.infoConnection.macAdress))">
      Aggiorna i dispositivi
    </button>
    <small class="note searchNote">
      {{ changed ? 'Salva o annulla le modifiche per aggiornare i dispositivi'
        : 'Il telecomando cerca i MastroDevices sulla rete e aggiorna nome, IP e colore; se cambia qualcosa si riavvia' }}
    </small>
  </div>

  <div v-if="noticeMessage" class="alert alert-info mx-3 mb-2 py-2" role="status">{{ noticeMessage }}</div>
  <div v-if="errorMessage" class="alert alert-danger mx-3 mb-2 py-2" role="alert">{{ errorMessage }}</div>
  <div class="modal-footer">
    <small class="hint">Salvando, il dispositivo si riavvia</small>
    <button class="btn btn-light" type="button" data-bs-dismiss="modal">Annulla</button>
    <button class="btn btn-primary" type="button" :disabled="!changed" @click="onSave">Salva</button>
  </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, nextTick, onBeforeUnmount, onMounted, reactive, ref, toRaw, watch } from 'vue'
import { Modal } from 'bootstrap'
import PasswordInput from './PasswordInput.vue'
import { ConnectionInfo } from '../models/Esp32Model'
import { DEVICE_COLOR_DEFAULT } from '../models/InfoEsp32Model'
import { applyKnown, compareKnown, ESP_DEVICES_MAX, normalizeMac, validateEspDevices } from '../models/EspDeviceModel'

// Dispositivi comandati da un MastroRemote: finestra con salvataggio indipendente dalle impostazioni.
const { knownDevices, passwordOf, testDevice } = defineProps({
  knownDevices: { type: Array, required: true },
  passwordOf: { type: Function, required: true },
  // (remote, device) => Promise<{ ok, text, deviceColor? }>: prova del collegamento dal telecomando
  testDevice: { type: Function, required: true },
})
const emit = defineEmits(['save', 'cancel', 'search-devices'])

const devices = reactive([])

const errorMessage = ref('')
const noticeMessage = ref('') // esito della ricerca
// l'errore e l'esito valgono finché non si modifica qualcosa
watch(() => JSON.stringify(devices), () => { errorMessage.value = ''; noticeMessage.value = '' })

// Righe lette dal telecomando (per riga, non per MAC: una riga nuova con un MAC già presente resta modificabile):
// di queste nome, IP e MAC non si modificano
const savedKeys = ref(new Set())
const isSaved = (device) => savedKeys.value.has(keyOf(device))

const full = computed(() => devices.length >= ESP_DEVICES_MAX)
const opened = ref(0) // le password note non sono reattive: si rileggono a ogni apertura
const passwordFor = (known) => (opened.value, passwordOf(known.infoConnection.macAdress))
const compare = (known) => compareKnown(known, devices, passwordFor(known))
const compared = computed(() => knownDevices.map(compare))
// Di un dispositivo offline l'app potrebbe conoscere un IP vecchio: si aggiorna solo a mano.
const pending = computed(() =>
  compared.value.filter((c) => c.known.connectionState === ConnectionInfo.ONLINE && (c.changes.length > 0 || (c.index < 0 && !full.value))))

const describe = (item) => {
  if (item.index < 0) return full.value ? 'Non presente, lista piena' : `Non presente (${item.known.infoConnection.ip})`
  const parts = [...item.changes]
  if (item.stale.length) parts.push(`${item.stale.join(', ')} (usa "Aggiorna i dispositivi")`)
  return parts.length ? parts.join(', ') : 'Già aggiornato'
}

const apply = (item) => applyKnown(item, devices, passwordFor(item.known))

function applyAll() {
  for (const { known } of pending.value.slice()) {
    const item = compare(known) // gli indici possono essere cambiati
    if (item.index >= 0 || devices.length < ESP_DEVICES_MAX) apply(item)
  }
}

// chiave stabile per riga: rimuovendone una, i campi (e l'occhietto) delle altre non si spostano
const keys = new WeakMap()
let nextKey = 0
const keyOf = (device) => {
  const raw = toRaw(device)
  if (!keys.has(raw)) keys.set(raw, nextKey++)
  return keys.get(raw)
}

// Esito della prova del collegamento, per riga: vale finché nome, IP, MAC e password restano quelli provati
const tests = reactive({})
const testing = ref(false) // il telecomando fa una prova alla volta
const testSignature = (d) => JSON.stringify([d.deviceName, d.ip, normalizeMac(d.macAdress ?? ''), d.devicePassword])
const testOf = (device) => {
  const test = tests[keyOf(device)]
  return test && test.signature === testSignature(device) ? test : null
}
const canTest = (d) => !!(d.deviceName && d.ip && d.macAdress)

async function runTest(device) {
  const key = keyOf(device)
  device.macAdress = normalizeMac(device.macAdress)
  const signature = testSignature(device)
  testing.value = true
  tests[key] = { signature, running: true }
  try {
    const result = await testDevice(esp32Selected, { ...toRaw(device) })
    tests[key] = { signature, running: false, ok: result.ok, text: result.text }
    // un dispositivo nuovo prende il colore che ha comunicato (quelli già salvati li aggiorna il telecomando)
    if (result.ok && result.deviceColor && !isSaved(device)) device.deviceColor = result.deviceColor
  } finally {
    testing.value = false
  }
}

async function add() {
  devices.push({ deviceName: '', ip: '', macAdress: '', deviceColor: DEVICE_COLOR_DEFAULT, devicePassword: '', enable: true })
  await nextTick()
  const cards = document.querySelectorAll('.modal.show .device')
  const last = cards[cards.length - 1]
  last?.scrollIntoView({ block: 'center' })
  last?.querySelector('input[type=text]')?.focus()
}

const modalRef = ref(null)
const deviceName = ref('')
let modalInstance = null
let esp32Selected = null
let hiding = false // chiusa per salvare, non annullata

const original = ref('[]')
const changed = computed(() => JSON.stringify(devices) !== original.value)

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static' })
  modalRef.value.addEventListener('hidden.bs.modal', () => { if (!hiding) emit('cancel', esp32Selected) })
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

function onSave() {
  devices.forEach((d) => { d.macAdress = normalizeMac(d.macAdress) })
  errorMessage.value = validateEspDevices(devices) ?? ''
  if (!errorMessage.value) emit('save', esp32Selected, JSON.parse(JSON.stringify(devices)))
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
function hide() {
  hiding = true
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

// Dopo un rifiuto del firmware si riapre con le modifiche: l'originale resta quello letto.
function show(esp32Model, list, error = '', notice = '') {
  hiding = false
  opened.value++
  esp32Selected = esp32Model
  deviceName.value = esp32Model.infoConnection.deviceName
  devices.splice(0, devices.length, ...JSON.parse(JSON.stringify(list)))
  if (!error) {
    original.value = JSON.stringify(devices)
    savedKeys.value = new Set(devices.map(keyOf))
  } else {
    // riaperta dopo un rifiuto: le righe sono copie nuove, si riconoscono dal MAC tra quelle lette
    const saved = new Set(JSON.parse(original.value).map((d) => normalizeMac(d.macAdress ?? '')))
    const seen = new Set()
    savedKeys.value = new Set(devices.filter((d) => {
      const mac = normalizeMac(d.macAdress ?? '')
      if (!saved.has(mac) || seen.has(mac)) return false
      seen.add(mac)
      return true
    }).map(keyOf))
  }
  modalInstance?.show()
  nextTick(() => { errorMessage.value = error; noticeMessage.value = notice })
}

defineExpose({ show, hide })
</script>

<style scoped>
h2 {
  margin: 0 0 8px;
  font-size: 1.15rem;
  text-align: center;
}
.listTitle {
  margin-top: 18px;
}
.note,
.hint {
  margin: 0;
  font-size: 12px;
  line-height: 1.3;
  opacity: 0.8;
  text-align: left !important;
  overflow-wrap: anywhere;
}
.note.center {
  margin-bottom: 12px;
  text-align: center !important;
}
.hint {
  flex: 1;
}
.card {
  margin: 0 0 12px;
  padding: 10px;
  min-width: 0;
  max-width: none;
}
.knownRow,
.deviceHeader {
  display: flex;
  align-items: center;
  gap: 8px;
}
.knownRow {
  padding: 6px 0;
}
.knownText {
  flex: 1;
  min-width: 0;
  text-align: left !important;
}
.name {
  font-weight: bold;
  text-align: left !important;
  overflow-wrap: anywhere;
}
.deviceHeader {
  margin-bottom: 8px;
}
.deviceHeader .name {
  flex: 1;
  min-width: 0;
}
.state,
.dot {
  flex: none;
  width: 15px;
  height: 15px;
  border-radius: 50%;
}
.dot {
  width: 20px;
  height: 20px;
  border: 1px solid white;
}
.ok {
  flex: none;
  color: #4ad27a;
  font-size: 1.2rem;
}
.field input.enable {
  width: 26px;
  height: 26px;
  margin: 0;
}
.off .field,
.off .dot {
  opacity: 0.5;
}
.iconButton {
  flex: none;
  width: 38px;
  height: 38px;
  padding: 8px;
  border: 1px solid var(--bs-border-color);
  border-radius: 8px;
  background: none;
  color: #ff7b7b;
}
.iconButton svg {
  display: block;
  width: 100%;
  height: 100%;
  fill: none;
  stroke: currentColor;
  stroke-width: 2;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.field {
  display: grid;
  grid-template-columns: minmax(0, 2fr) minmax(0, 3fr);
  gap: 10px;
  align-items: center;
  padding: 4px 0;
  font-size: 13px;
  text-align: left !important;
}
.field > span {
  font-weight: bold;
}
.field input {
  width: 100%;
  font-size: 1rem;
}
.field input[type='color'] {
  width: 60px;
  height: 32px;
  padding: 2px;
}
.missing {
  color: #ffc857;
  text-align: left;
}
.iconButton.antenna {
  color: #7fd3ff;
}
.iconButton:disabled {
  opacity: 0.4;
}
.iconButton.running {
  opacity: 1;
  display: flex;
  align-items: center;
  justify-content: center;
}
.testResult {
  display: block;
  margin-top: 4px;
  text-align: left;
  overflow-wrap: anywhere;
}
.testResult.good {
  color: #4ad27a;
}
.testResult.bad {
  color: #ff7b7b;
}
.field > .value {
  font-weight: normal;
  overflow-wrap: anywhere;
}
.add,
.search,
.applyAll {
  width: 100%;
}
.search {
  margin-top: 8px;
}
.searchNote {
  display: block;
  margin-top: 4px;
}
.applyAll {
  margin-top: 8px;
}
</style>
