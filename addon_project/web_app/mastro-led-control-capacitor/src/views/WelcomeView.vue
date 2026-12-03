<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1" aria-label="Configura dispositivo via USB">
    <div class="modal-dialog modal-dialog-scrollable" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column" style="text-align: center; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" @click="hide"></button>
          <h1 class="modal-title">Configura dispositivo via USB</h1>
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
              <li>
                Il cavo va nella <b>porta USB dati della scheda ESP32</b>, quella da cui la scheda comunica e si programma,
                non in un connettore di sola alimentazione. Se la scheda ha due porte USB e il dispositivo non risponde, prova l'altra.
              </li>
              <li>Il dispositivo è alimentato dal telefono: durante la procedura le strisce di un MastroDevice <b>restano spente</b>.</li>
            </ul>

            <h4>Come funziona</h4>
            <p>Tocca uno dei due pulsanti e collega il cavo: l'app mette il dispositivo in <b>prima configurazione</b> e legge le sue impostazioni.</p>
            <ul>
              <li>
                <b>Prima configurazione</b>: imposti solo le reti Wi-Fi. Il dispositivo le prova, si riavvia collegato alla rete
                e l'app controlla di raggiungerlo sulla rete locale. Poi puoi modificare le altre impostazioni via rete.
              </li>
              <li>
                <b>Modifica impostazioni</b>: modifichi tutte le impostazioni (reti Wi-Fi, nome, password, LED o joystick…);
                il dispositivo prova le reti Wi-Fi, ti dice a quale si è collegato e si riavvia.
              </li>
            </ul>
            <p class="note">Se annulli, il dispositivo si riavvia normalmente senza modifiche.</p>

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
            <!-- avviso di sicurezza: il dispositivo va alimentato solo dal telefono -->
            <div class="power-warning" role="alert">
              <h4>⚠️ Importante: alimenta il dispositivo solo dal telefono</h4>
              <p>
                L'alimentazione deve arrivare da <b>una e una sola fonte</b>, altrimenti la scheda, il telefono o l'alimentatore
                possono danneggiarsi. Durante la procedura quella fonte è il <b>telefono</b>.
              </p>
              <p>
                <b>Stacca la spina</b> dell'alimentatore delle strisce LED e scollega batterie, power bank, caricatori, PC e altri cavi USB.
              </p>
              <p class="mb-0">
                La procedura si esegue sotto la <b>responsabilità dell'utente</b>: lo sviluppatore di LedEspert non risponde
                di danni a persone o cose derivanti dal mancato rispetto di queste indicazioni o da un uso improprio
                di cavi, adattatori e dispositivi.
              </p>
            </div>
            <!-- disegno: collegamento giusto (solo telefono) e sbagliato (alimentazione esterna in più) -->
            <div class="wiring">
              <figure class="wiring-case ok">
                <figcaption>✅ Così: solo il telefono, nella porta USB dati della scheda ESP32</figcaption>
                <svg viewBox="0 0 400 124" role="img" aria-label="Telefono collegato con il solo cavo USB alla porta USB dati della scheda ESP32">
                  <g class="draw">
                    <rect x="20" y="20" width="44" height="80" rx="7" />
                    <rect x="25" y="28" width="34" height="58" rx="2" />
                    <circle cx="42" cy="93" r="2" />
                    <path d="M42 100v8h0M42 108H120q10 0 10-10V72h71" />
                    <rect x="182" y="40" width="104" height="64" rx="5" />
                    <rect x="214" y="54" width="40" height="36" rx="2" />
                    <path d="M222 54v-5M234 54v-5M246 54v-5M222 90v5M234 90v5M246 90v5" />
                    <path d="M207 18v44" class="pointer" />
                  </g>
                  <rect x="201" y="64" width="13" height="16" rx="2" class="port" />
                  <text x="234" y="76" class="chip">ESP32</text>
                  <text x="207" y="13" class="lbl port-text">porta USB dati</text>
                  <text x="120" y="62" class="lbl">cavo USB dati</text>
                  <text x="42" y="13" class="lbl">Telefono</text>
                  <text x="234" y="120" class="lbl">Scheda ESP32</text>
                  <g class="mark">
                    <circle cx="350" cy="72" r="22" />
                    <path d="M339 72l8 8l15-16" />
                  </g>
                </svg>
              </figure>
              <figure class="wiring-case ko">
                <figcaption>❌ Mai: nessun'altra alimentazione insieme al telefono</figcaption>
                <svg viewBox="0 0 400 124" role="img" aria-label="Sbagliato: scheda ESP32 collegata al telefono e anche a un alimentatore">
                  <g class="draw">
                    <rect x="20" y="20" width="44" height="80" rx="7" />
                    <rect x="25" y="28" width="34" height="58" rx="2" />
                    <circle cx="42" cy="93" r="2" />
                    <path d="M42 100v8h0M42 108H120q10 0 10-10V72h71" />
                    <rect x="182" y="40" width="104" height="64" rx="5" />
                    <rect x="214" y="54" width="40" height="36" rx="2" />
                    <path d="M222 54v-5M234 54v-5M246 54v-5M222 90v5M234 90v5M246 90v5" />
                  </g>
                  <rect x="201" y="64" width="13" height="16" rx="2" class="port" />
                  <text x="234" y="76" class="chip">ESP32</text>
                  <text x="42" y="13" class="lbl">Telefono</text>
                  <text x="234" y="120" class="lbl">Scheda ESP32</text>
                  <!-- alimentazione esterna, barrata -->
                  <g class="draw bad">
                    <path d="M286 72h40" />
                    <rect x="326" y="50" width="42" height="44" rx="5" />
                    <path d="M368 64h12M368 80h12" />
                  </g>
                  <text x="347" y="76" class="lbl bad-text">5V</text>
                  <text x="350" y="120" class="lbl bad-text">Alimentatore</text>
                  <g class="mark">
                    <path d="M292 58l28 28M320 58l-28 28" />
                  </g>
                </svg>
              </figure>
            </div>
            <label class="consent">
              <input v-model="consent" type="checkbox" />
              <span>
                Ho letto l'avviso: il dispositivo è scollegato da ogni altra alimentazione, lo collegherò solo al telefono
                e mi assumo la responsabilità dell'operazione.
              </span>
            </label>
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
          <template v-else-if="step === 'settings' && form && firstSetup">
            <p class="guide note">
              Reti Wi-Fi del {{ label }}: aggiungi quella a cui collegarlo (solo reti a 2,4 GHz) e tocca <b>Salva e prova</b>.
              Il {{ label }} le prova dall'alto verso il basso, poi l'app controlla di raggiungerlo sulla rete locale.
              Il telefono deve essere collegato alla stessa rete.
            </p>
            <WifiNetworksEditor :networks="mainOf(form).wifiNetworks" />
          </template>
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
            <!-- prima configurazione: il dispositivo si raggiunge dall'app via rete? -->
            <template v-if="firstSetup && connected">
              <div class="alert alert-success mb-2">
                <b>Collegato alla rete «{{ result.ssid }}»</b> ({{ result.ip }})
              </div>
              <div v-if="reach === 'checking'" class="waiting py-2">
                <div class="spinner-border" role="status"></div>
                <p class="status">Il {{ label }} si sta riavviando: controllo che l'app lo raggiunga sulla rete locale…</p>
              </div>
              <template v-else-if="reach === 'ok'">
                <div class="alert alert-success">
                  <b>Il {{ label }} «{{ found?.infoConnection?.deviceName }}» è raggiungibile dall'app</b>
                </div>
                <p>È stato aggiunto ai dispositivi dell'app. Con <b>Altre impostazioni</b> puoi modificare il resto della configurazione via rete, senza cavo.</p>
              </template>
              <template v-else-if="reach === 'unreachable'">
                <div class="alert alert-warning">
                  <b>Il {{ label }} è collegato al Wi-Fi ma l'app non lo raggiunge</b>
                </div>
                <ul>
                  <li>Il telefono deve essere collegato alla rete <b>«{{ result.ssid }}»</b> (non ai dati mobili né a un'altra rete).</li>
                  <li>Nelle reti ospiti i dispositivi di solito non si vedono tra loro.</li>
                  <li>Se il {{ label }} è ancora in riavvio, riprova tra qualche secondo.</li>
                </ul>
              </template>
            </template>
            <template v-else-if="result.communicationMode === 'WIFI_MODE' && result.connected">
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
            <p v-if="!firstSetup || reach !== 'checking'" class="note">Ora puoi scollegare il cavo.</p>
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

        <div class="modal-footer" :class="{ 'one-row': step === 'intro' || step === 'settings' ||(step === 'done' && firstSetup && reach === 'ok') }">
          <template v-if="step === 'intro'">
            <button class="btn btn-primary" type="button" :disabled="!consent" @click="start(true)">Prima configurazione</button>
            <button class="btn btn-outline-primary" type="button" :disabled="!consent" @click="start(false)">Modifica impostazioni</button>
          </template>
          <template v-else-if="step === 'cable' || step === 'handshake'">
            <button class="btn btn-light" type="button" @click="cancel">Annulla</button>
          </template>
          <template v-else-if="step === 'settings'">
            <button class="btn btn-light" type="button" @click="cancel">Annulla</button>
            <button class="btn btn-primary" type="button" @click="onSave">{{ firstSetup ? 'Salva e prova' : 'Salva sul dispositivo' }}</button>
          </template>
          <template v-else-if="step === 'done' && firstSetup && connected">
            <button v-if="reach === 'unreachable'" class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <button v-if="reach === 'unreachable'" class="btn btn-primary" type="button" @click="checkReach">Riprova la verifica</button>
            <button v-if="reach === 'checking'" class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <template v-if="reach === 'ok'">
              <button class="btn btn-light" type="button" @click="hide">Torna alla home</button>
              <button class="btn btn-primary" type="button" @click="onEditOthers">Altre impostazioni</button>
            </template>
          </template>
          <template v-else-if="step === 'done'">
            <button v-if="result && !connected" class="btn btn-light" type="button" @click="start(firstSetup)">Ripeti procedura</button>
            <button class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <button v-if="connected" class="btn btn-primary" type="button" :disabled="secondsLeft > 0" @click="onSearch">
              {{ secondsLeft > 0 ? `Riavvio in corso… ${secondsLeft}` : 'Cerca il dispositivo' }}
            </button>
          </template>
          <template v-else-if="step === 'failed'">
            <button class="btn btn-light" type="button" @click="hide">Chiudi</button>
            <button class="btn btn-primary" type="button" @click="start(firstSetup)">Riprova</button>
          </template>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, ref, shallowRef, watch } from 'vue'
import { App } from '@capacitor/app'
import { Capacitor } from '@capacitor/core'
import { Modal } from 'bootstrap'
import SettingsForm from './SettingsForm.vue'
import RemoteSettingsForm from './RemoteSettingsForm.vue'
import WifiNetworksEditor from './WifiNetworksEditor.vue'
import { colorPickerOpen } from '../utils/ColorPickerState'
import { useWelcome } from '../controllers/WelcomeController'
import { prepareSettingsForSave, validateSettings } from '../models/SettingModel'
import { prepareRemoteSettingsForSave, validateRemoteSettings } from '../models/RemoteSettingModel'
import { renumber, validateWifiNetworks } from '../models/WifiNetworkModel'

// Procedura di benvenuto: configurazione di un MastroDevice o di un MastroRemote via cavo USB.
// 'search-ip': a fine procedura, cerca il dispositivo all'IP che ha comunicato.
// 'edit-settings' (device, password): dopo la prima configurazione, apre le impostazioni via rete.
// findDevice(ip, mac): il dispositivo risponde all'app sulla rete locale? (Esp32Model, aggiunto ai noti, o null)
const props = defineProps({ findDevice: { type: Function, required: true } })
const emit = defineEmits(['search-ip', 'edit-settings'])

const welcome = useWelcome()
const { step, status, error, settings, role, progress, result } = welcome

const modalRef = ref(null)
let modalInstance = null
let backListener = null

// copia modificabile e valori letti dal dispositivo
const form = ref(null)
const original = ref(null)
const localError = ref('')
// conferma: dispositivo collegato solo al telefono, richiesta ogni volta che si apre la procedura
const consent = ref(false)
// Prima configurazione: solo reti Wi-Fi, poi verifica che l'app raggiunga il dispositivo via rete
const firstSetup = ref(false)
const reach = ref('idle') // idle | checking | ok | unreachable
const found = shallowRef(null) // Esp32Model trovato via rete
let devicePassword = ''
let reachToken = 0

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
  if (!form.value || firstSetup.value) return '' // in prima configurazione la modalità passa da sola a WiFi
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
  if (firstSetup.value && !mainOf(form.value).wifiNetworks.length) {
    localError.value = 'Aggiungi almeno una rete Wi-Fi'
    return
  }
  // sulla copia: modificare il modulo cancellerebbe l'errore appena mostrato
  // si rimanda tutto; al MastroRemote anche espDevices (invariato: si modifica dalla sua finestra)
  const data = remote.value ? prepareRemoteSettingsForSave(form.value, original.value) : prepareSettingsForSave(form.value, original.value)
  const main = mainOf(data)
  // prima configurazione: le reti servono solo in modalità WiFi (senza reti raggiungibili ripiega in Access Point)
  if (firstSetup.value && main.communicationMode === 'AP_MODE') main.communicationMode = 'WIFI_MODE'
  renumber(main.wifiNetworks)
  localError.value = (remote.value ? validateRemoteSettings(data) : validateWifiNetworks(data.wifiNetworks) ?? validateSettings(data)) ?? ''
  if (localError.value) return
  devicePassword = mainOf(form.value).devicePassword ?? ''
  welcome.save(data)
}

// Il dispositivo appena configurato risponde all'app sulla rete locale?
async function checkReach() {
  const token = ++reachToken
  reach.value = 'checking'
  found.value = null
  const device = await props.findDevice(result.value.ip, result.value.mac).catch((e) => {
    console.error(e)
    return null
  })
  if (token !== reachToken) return
  found.value = device
  reach.value = device ? 'ok' : 'unreachable'
}

async function onEditOthers() {
  const device = found.value
  await hide()
  if (device) emit('edit-settings', device, devicePassword)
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
  if (firstSetup.value && connected.value) checkReach()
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

const start = (first) => {
  firstSetup.value = first
  reachToken++
  reach.value = 'idle'
  found.value = null
  welcome.start()
}
const cancel = () => welcome.cancel()

function show() {
  welcome.cancel() // si riparte sempre dalla spiegazione
  consent.value = false
  firstSetup.value = false
  reach.value = 'idle'
  if (Capacitor.isNativePlatform()) backListener ??= App.addListener('backButton', () => { if (!colorPickerOpen.value) hide() })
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
    reachToken++ // la verifica via rete in corso non tocca più la modale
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
.power-warning {
  margin: 16px 0 10px;
  padding: 12px 14px;
  border: 2px solid var(--bs-danger);
  border-radius: 10px;
  background: rgba(var(--bs-danger-rgb), 0.12);
  text-align: left;
}
.power-warning h4 {
  margin: 0 0 8px;
  color: var(--bs-danger);
  font-weight: 700;
}
.power-warning p {
  margin-bottom: 6px;
}
.wiring {
  display: flex;
  flex-direction: column;
  gap: 10px;
  margin: 0 0 10px;
}
.wiring-case {
  margin: 0;
  padding: 8px 10px 6px;
  border: 2px solid var(--case-color);
  border-radius: 10px;
}
.wiring-case.ok {
  --case-color: var(--bs-success);
}
.wiring-case.ko {
  --case-color: var(--bs-danger);
}
.wiring-case figcaption {
  margin-bottom: 4px;
  color: var(--case-color);
  font-weight: 700;
}
.wiring-case svg {
  display: block;
  width: 100%;
  height: auto;
}
.wiring-case .draw {
  fill: none;
  stroke: currentColor;
  stroke-width: 2.5;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.wiring-case .draw .pointer {
  stroke-width: 1.5;
  stroke-dasharray: 3 3;
}
/* porta USB dati della scheda, evidenziata */
.wiring-case .port {
  fill: var(--bs-success);
  stroke: currentColor;
  stroke-width: 2;
}
.wiring-case text.port-text {
  fill: var(--bs-success);
  font-weight: 700;
}
.wiring-case .draw.bad {
  stroke: var(--bs-danger);
  stroke-dasharray: 6 4;
}
.wiring-case text {
  fill: currentColor;
  font-size: 13px;
  text-anchor: middle;
}
.wiring-case text.chip {
  font-size: 11px;
  font-weight: 700;
}
.wiring-case text.bad-text {
  fill: var(--bs-danger);
  font-weight: 700;
}
.wiring-case .mark {
  fill: none;
  stroke: var(--case-color);
  stroke-width: 6;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.wiring-note {
  margin: 4px 0 0;
  font-size: 13px;
}
.consent {
  display: flex;
  gap: 10px;
  align-items: flex-start;
  margin: 4px 0 8px;
  padding: 10px 12px;
  border: 1px solid var(--bs-danger);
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
/* due pulsanti affiancati e centrati, anche su schermi stretti */
.modal-footer.one-row {
  flex-wrap: nowrap;
  justify-content: center;
}
/* stessa larghezza; se il testo non ci sta va a capo dentro il pulsante, senza uscire */
.modal-footer.one-row .btn {
  flex: 1 1 0;
  min-width: 0;
  max-width: 12rem;
  padding-inline: 0.6rem;
  font-size: 0.9rem;
  line-height: 1.2;
  white-space: normal;
  overflow-wrap: anywhere;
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
