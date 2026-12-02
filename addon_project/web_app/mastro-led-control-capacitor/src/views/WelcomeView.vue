<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1" aria-label="Carica configurazione da USB">
    <div class="modal-dialog modal-dialog-scrollable" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column" style="text-align: center; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" @click="hide"></button>
          <h1 class="modal-title">Carica configurazione da USB</h1>
          <small v-if="deviceName && step !== 'intro'">{{ deviceName }}</small>
        </div>

        <div class="modal-body">
          <!-- 1. spiegazione e permessi -->
          <div v-if="step === 'intro'" class="guide">
            <p>
              Configura un MastroDevice o un MastroRemote, nuovo o da reimpostare, collegandolo al telefono con un cavo USB.
              La configurazione passa solo dal cavo: non servono Wi-Fi né Bluetooth.
            </p>

            <h4>Cosa serve</h4>
            <ul>
              <li>Un <b>cavo USB dati</b> (non solo di ricarica) tra telefono e dispositivo: USB-C ↔ micro-USB/USB-C, oppure un adattatore <b>OTG</b>.</li>
              <li>Il dispositivo può essere alimentato anche solo dal telefono: durante la procedura le strisce di un MastroDevice <b>restano spente</b> (lampeggia solo il LED sulla scheda).</li>
            </ul>

            <h4>Permessi del telefono</h4>
            <ul>
              <li>
                <b>Accesso al dispositivo USB</b>: quando colleghi il cavo Android chiede
                <i>«Consentire a LedEspert di accedere a USB Serial?»</i>. Tocca <b>OK</b>.
                Se spunti «Apri sempre…» non te lo chiederà più per quel dispositivo.
              </li>
              <li>
                <b>OTG</b>: su alcuni telefoni (per esempio Xiaomi, OPPO, Realme) va attivato nelle Impostazioni,
                di solito in «Impostazioni aggiuntive → OTG». Se dopo aver collegato il cavo non succede nulla, controlla lì.
              </li>
              <li>Nessun altro permesso: l'app non usa posizione, Wi-Fi o Bluetooth per questa procedura.</li>
            </ul>
            <!-- la richiesta di Android compare solo a cavo collegato: qui si conferma prima di collegarlo -->
            <label class="consent">
              <input v-model="consent" type="checkbox" />
              <span>Ho letto i permessi: quando collegherò il cavo consentirò a LedEspert l'accesso al dispositivo USB.</span>
            </label>

            <h4>Come funziona</h4>
            <ol>
              <li>Tocca <b>Inizia procedura</b> e collega il cavo.</li>
              <li>L'app mette il dispositivo in <b>prima configurazione</b> e legge le sue impostazioni.</li>
              <li>Modifica le impostazioni (reti Wi-Fi, nome, password, LED o joystick…) e tocca <b>Salva sul dispositivo</b>.</li>
              <li>Il dispositivo prova le reti Wi-Fi, ti dice a quale si è collegato e si riavvia.</li>
            </ol>
            <p class="note">Se annulli, il dispositivo si riavvia normalmente senza modifiche.</p>
          </div>

          <!-- 2. cavo e aggancio -->
          <div v-else-if="step === 'cable' || step === 'handshake'" class="waiting">
            <svg class="usb" viewBox="0 0 24 24" aria-hidden="true">
              <path d="M12 2v14M12 2l-2.5 3M12 2l2.5 3M12 16a2 2 0 1 0 0 4a2 2 0 0 0 0-4M12 12l-5-3V7M12 10l5-3V5M6 5h2v2H6zM16 3h2v2h-2z" />
            </svg>
            <h4>{{ step === 'cable' ? 'Collega il cavo USB' : 'Collegamento al dispositivo' }}</h4>
            <p v-if="step === 'cable'">Collega il cavo tra il telefono e il dispositivo.</p>
            <div class="spinner-border" role="status"></div>
            <p class="status">{{ status }}</p>
          </div>

          <!-- 3. impostazioni lette dal dispositivo -->
          <template v-else-if="step === 'settings' && form">
            <p class="guide note">
              Impostazioni lette dal {{ label }}. Modificale e tocca <b>Salva sul dispositivo</b>:
              il {{ label }} le controlla, prova le reti Wi-Fi e si riavvia.
            </p>
            <RemoteSettingsForm v-if="remote" :form="form">
              <template #wifi>
                <p class="note">All'avvio il {{ label }} prova le reti dall'alto verso il basso.</p>
                <WifiNetworksEditor :networks="form.main_settings.wifiNetworks" />
              </template>
            </RemoteSettingsForm>
            <SettingsForm v-else :form="form" :original="original">
              <template #wifi>
                <p class="note">All'avvio il {{ label }} prova le reti dall'alto verso il basso.</p>
                <WifiNetworksEditor :networks="form.wifiNetworks" />
              </template>
            </SettingsForm>
          </template>

          <!-- 4. salvataggio e prova delle reti -->
          <div v-else-if="step === 'saving'" class="waiting">
            <div class="spinner-border" role="status"></div>
            <ul class="steps">
              <li v-for="(text, i) in progress" :key="i" :class="{ current: i === progress.length - 1 }">{{ text }}</li>
            </ul>
          </div>

          <!-- 5. esito -->
          <div v-else-if="step === 'done' && result" class="outcome">
            <template v-if="result.communicationMode === 'WIFI_MODE' && result.connected">
              <div class="alert alert-success">
                <b>Collegato alla rete «{{ result.ssid }}»</b>
              </div>
              <dl class="info">
                <div><dt>Indirizzo IP</dt><dd>{{ result.ip }}</dd></div>
                <div><dt>MAC</dt><dd>{{ result.mac }}</dd></div>
              </dl>
              <p>
                Il {{ label }} si sta riavviando: tra qualche secondo sarà raggiungibile su questa rete.
                Per trovarlo dall'app il telefono deve essere collegato alla stessa rete.
              </p>
            </template>
            <template v-else-if="result.communicationMode === 'WIFI_MODE'">
              <div class="alert alert-warning">
                <b>Nessuna rete Wi-Fi ha risposto</b>
              </div>
              <p>
                La configurazione è salvata, ma il {{ label }} non è riuscito a collegarsi a nessuna delle reti.
                Si avvierà come Access Point <b>«{{ result.ssidAP }}»</b>.
              </p>
              <p>Controlla nome e password delle reti (solo reti a 2,4 GHz) e ripeti la procedura.</p>
            </template>
            <template v-else>
              <div class="alert alert-success"><b>Configurazione salvata</b></div>
              <p v-if="result.communicationMode === 'AP_MODE'">
                Il {{ label }} si avvierà come Access Point <b>«{{ result.ssidAP }}»</b>:
                collega il telefono a quella rete per comandarlo.
              </p>
              <p v-else>Il {{ label }} si riavvia in modalità {{ result.communicationMode }}.</p>
            </template>
            <p class="note">Ora puoi scollegare il cavo.</p>
          </div>

          <!-- fallimento -->
          <div v-else-if="step === 'failed'" class="outcome">
            <div class="alert alert-danger">{{ error }}</div>
          </div>
        </div>

        <template v-if="step === 'settings'">
          <div v-if="settingsWarning" class="alert alert-warning mx-3 mb-2 py-2" role="status">{{ settingsWarning }}</div>
          <div v-if="settingsError" class="alert alert-danger mx-3 mb-2 py-2" role="alert">{{ settingsError }}</div>
        </template>

        <div class="modal-footer">
          <template v-if="step === 'intro'">
            <button class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <button class="btn btn-primary" type="button" :disabled="!consent" @click="start">Inizia procedura</button>
          </template>
          <template v-else-if="step === 'cable' || step === 'handshake'">
            <button class="btn btn-light" type="button" @click="cancel">Annulla</button>
          </template>
          <template v-else-if="step === 'settings'">
            <button class="btn btn-light" type="button" @click="cancel">Annulla</button>
            <button class="btn btn-primary" type="button" @click="onSave">Salva sul dispositivo</button>
          </template>
          <template v-else-if="step === 'done'">
            <button v-if="result && !connected" class="btn btn-light" type="button" @click="start">Ripeti procedura</button>
            <button class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <button v-if="connected" class="btn btn-primary" type="button" :disabled="secondsLeft > 0" @click="onSearch">
              {{ secondsLeft > 0 ? `Riavvio in corso… ${secondsLeft}` : 'Cerca il dispositivo' }}
            </button>
          </template>
          <template v-else-if="step === 'failed'">
            <button class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <button class="btn btn-primary" type="button" @click="start">Riprova</button>
          </template>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import { App } from '@capacitor/app'
import { Capacitor } from '@capacitor/core'
import { Modal } from 'bootstrap'
import SettingsForm from './SettingsForm.vue'
import RemoteSettingsForm from './RemoteSettingsForm.vue'
import WifiNetworksEditor from './WifiNetworksEditor.vue'
import { useWelcome } from '../controllers/WelcomeController'
import { prepareSettingsForSave, validateSettings } from '../models/SettingModel'
import { prepareRemoteSettingsForSave, validateRemoteSettings } from '../models/RemoteSettingModel'
import { renumber, validateWifiNetworks } from '../models/WifiNetworkModel'

// Procedura di benvenuto: configurazione di un MastroDevice o di un MastroRemote via cavo USB.
// 'search-ip': a fine procedura, cerca il dispositivo all'IP che ha comunicato.
const emit = defineEmits(['search-ip'])

const welcome = useWelcome()
const { step, status, error, settings, role, progress, result } = welcome

const modalRef = ref(null)
let modalInstance = null
let backListener = null

// copia modificabile e valori letti dal dispositivo
const form = ref(null)
const original = ref(null)
const localError = ref('')
// conferma dei permessi, richiesta ogni volta che si apre la procedura
const consent = ref(false)

// MastroRemote: stesso formato di getSettings ({ main_settings, joystick, wireless, espDevices })
const remote = computed(() => role.value === 'MastroRemote') // lo dice la scheda
const label = computed(() => (remote.value ? 'MastroRemote' : 'MastroDevice'))
// impostazioni principali: nome, modalità e reti
const mainOf = (s) => (remote.value ? s.main_settings : s)

watch(settings, (read) => {
  if (!read) return
  const copy = () => JSON.parse(JSON.stringify(read))
  original.value = copy()
  form.value = copy()
  mainOf(form.value).wifiNetworks ??= []
  localError.value = ''
})

const deviceName = computed(() => (settings.value ? mainOf(settings.value).deviceName : ''))
const settingsError = computed(() => localError.value || error.value)

// In Access Point le reti non si usano; in WiFi senza reti si ripiega in Access Point.
const settingsWarning = computed(() => {
  if (!form.value) return ''
  const s = mainOf(form.value)
  if (s.communicationMode === 'WIFI_MODE' && !s.wifiNetworks.length) return `Nessuna rete Wi-Fi: il ${label.value} si avvierà come Access Point`
  if (s.communicationMode === 'AP_MODE' && s.wifiNetworks.length)
    return 'In Access Point le reti Wi-Fi non vengono usate: per collegarlo a una rete scegli «WiFi» in Tipologia di comunicazione'
  return ''
})

// l'errore vale finché non si modifica qualcosa
watch(() => JSON.stringify(form.value), () => {
  localError.value = ''
  if (step.value === 'settings') error.value = ''
})

function onSave() {
  // sulla copia: modificare il modulo cancellerebbe l'errore appena mostrato
  if (remote.value) {
    // si rimanda tutto, anche espDevices (invariato: si modifica dalla sua finestra)
    const data = prepareRemoteSettingsForSave(form.value, original.value)
    renumber(data.main_settings.wifiNetworks)
    localError.value = validateRemoteSettings(data) ?? ''
    if (!localError.value) welcome.save(data)
    return
  }
  const data = prepareSettingsForSave(form.value, original.value)
  renumber(data.wifiNetworks)
  localError.value = validateWifiNetworks(data.wifiNetworks) ?? validateSettings(data) ?? ''
  if (!localError.value) welcome.save(data)
}

// esito: dopo il riavvio (circa 8 s) si può cercare il dispositivo
const connected = computed(() => result.value?.communicationMode === 'WIFI_MODE' && !!result.value?.connected)
const now = ref(Date.now())
let doneAt = 0
let ticker = null
const secondsLeft = computed(() => Math.max(0, Math.ceil((doneAt + 8000 - now.value) / 1000)))
watch(step, (value) => {
  clearInterval(ticker)
  ticker = null
  if (value !== 'done') return
  doneAt = Date.now()
  now.value = doneAt
  ticker = setInterval(() => {
    now.value = Date.now()
    if (secondsLeft.value === 0) clearInterval(ticker)
  }, 500)
})

async function onSearch() {
  const ip = result.value?.ip
  await hide()
  if (ip) emit('search-ip', ip)
}

const start = () => welcome.start()
const cancel = () => welcome.cancel()

function show() {
  welcome.cancel() // si riparte sempre dalla spiegazione
  consent.value = false
  if (Capacitor.isNativePlatform()) backListener ??= App.addListener('backButton', () => hide())
  modalInstance?.show()
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
function hide() {
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static' })
  // chiudendo, se il dispositivo è in prima configurazione riparte normale
  modalRef.value.addEventListener('hidden.bs.modal', () => {
    welcome.cancel()
    backListener?.then((l) => l.remove())
    backListener = null
  })
})
onBeforeUnmount(() => {
  clearInterval(ticker)
  welcome.cancel()
  modalInstance?.dispose()
})

defineExpose({ show, hide })
</script>

<style scoped>
.guide,
.outcome {
  font-size: 14px;
  line-height: 1.4;
  text-align: left !important;
}
.guide h4 {
  margin: 16px 0 6px;
  font-size: 1.05rem;
  text-align: left;
}
.guide ul,
.guide ol {
  padding-left: 20px;
  text-align: left;
}
.guide li {
  margin-bottom: 6px;
}
.consent {
  display: flex;
  gap: 10px;
  align-items: flex-start;
  margin: 4px 0 8px;
  padding: 10px 12px;
  border: 1px solid var(--bs-warning);
  border-radius: 10px;
  font-weight: 600;
  text-align: left;
}
.consent input {
  flex: none;
  width: 22px;
  height: 22px;
  margin-top: 1px;
}
.note {
  font-size: 13px;
  opacity: 0.8;
  text-align: left;
}
.waiting {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 12px;
  padding: 24px 8px;
  text-align: center;
}
.waiting h4 {
  margin: 0;
}
.usb {
  width: 56px;
  height: 56px;
  fill: none;
  stroke: currentColor;
  stroke-width: 1.5;
  stroke-linecap: round;
  stroke-linejoin: round;
  opacity: 0.85;
}
.status {
  min-height: 2.8em;
  font-size: 13px;
  opacity: 0.85;
}
.steps {
  width: 100%;
  margin: 0;
  padding-left: 20px;
  font-size: 14px;
  text-align: left;
}
.steps li {
  opacity: 0.7;
}
.steps li.current {
  font-weight: bold;
  opacity: 1;
}
.info {
  margin: 0 0 12px;
}
.info > div {
  display: flex;
  justify-content: space-between;
  gap: 16px;
  padding: 6px 0;
}
.info dt {
  font-weight: 500;
}
.info dd {
  margin: 0;
  font-weight: 600;
  overflow-wrap: anywhere;
}
</style>
