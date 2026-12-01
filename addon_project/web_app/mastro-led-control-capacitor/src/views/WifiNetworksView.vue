<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column" style="text-align: center; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
          <h1 class="modal-title">Reti WIFI</h1>
          <small>{{ deviceName }}</small>
        </div>
  <div class="modal-body">
    <p class="intro">
      All'avvio il dispositivo prova le reti dall'alto verso il basso. Se nessuna è disponibile diventa Access Point.
    </p>

    <p v-if="!networks.length" class="empty">Nessuna rete: aggiungine una</p>

    <div v-for="(network, i) in networks" :key="keyOf(network)" class="card network">
      <div class="networkHeader">
        <span class="priority" :title="`Priorità ${i + 1}`">{{ i + 1 }}</span>
        <span class="networkName">{{ network.ssid || 'Nuova rete' }}</span>
        <button class="iconButton" type="button" aria-label="Aumenta priorità" :disabled="i === 0" @click="move(i, -1)">
          <svg viewBox="0 0 24 24"><path d="M12 19V5M6 11l6-6 6 6" /></svg>
        </button>
        <button class="iconButton" type="button" aria-label="Diminuisci priorità" :disabled="i === networks.length - 1" @click="move(i, 1)">
          <svg viewBox="0 0 24 24"><path d="M12 5v14M6 13l6 6 6-6" /></svg>
        </button>
        <button class="iconButton remove" type="button" aria-label="Rimuovi rete" @click="remove(i)">
          <svg viewBox="0 0 24 24"><path d="M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5" /></svg>
        </button>
      </div>
      <label class="field">
        <span>Nome rete</span>
        <input v-model="network.ssid" type="text" maxlength="32" autocomplete="off" autocapitalize="off" autocorrect="off" spellcheck="false" />
      </label>
      <div class="field">
        <span>Password rete</span>
        <PasswordInput v-model="network.password" maxlength="63" aria-label="Password rete" placeholder="vuota = rete aperta" />
      </div>
    </div>

    <button class="btn btn-outline-light add" type="button" :disabled="networks.length >= WIFI_NETWORKS_MAX" @click="add">
      {{ networks.length >= WIFI_NETWORKS_MAX ? `Massimo ${WIFI_NETWORKS_MAX} reti` : '+ Aggiungi rete' }}
    </button>
  </div>

  <div v-if="errorMessage" class="alert alert-danger mx-3 mb-2 py-2" role="alert">{{ errorMessage }}</div>
  <div v-if="warning" class="alert alert-warning mx-3 mb-2 py-2" role="status">{{ warning }}</div>
  <div v-if="changed && unsavedSettings" class="alert alert-warning mx-3 mb-2 py-2" role="status">
    Salvando le reti si perdono le modifiche alle impostazioni non ancora salvate
  </div>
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
import { renumber, validateWifiNetworks, WIFI_NETWORKS_MAX, wifiNetworksWarning } from '../models/WifiNetworkModel'

// Finestra con salvataggio indipendente dalle impostazioni generali.
const emit = defineEmits(['save', 'cancel'])

const networks = reactive([])

const errorMessage = ref('')
// l'errore vale finché non si modifica qualcosa
watch(() => JSON.stringify(networks), () => { errorMessage.value = '' })

// chiave stabile per riga: spostandola, i campi (e l'occhietto) la seguono
const keys = new WeakMap()
let nextKey = 0
const keyOf = (network) => {
  const raw = toRaw(network)
  if (!keys.has(raw)) keys.set(raw, nextKey++)
  return keys.get(raw)
}

function move(i, step) {
  const [network] = networks.splice(i, 1)
  networks.splice(i + step, 0, network)
  renumber(networks)
}

function remove(i) {
  networks.splice(i, 1)
  renumber(networks)
}

async function add() {
  networks.push({ ssid: '', password: '', priority: networks.length + 1 })
  await nextTick()
  const fields = document.querySelectorAll('.modal.show .network')
  const last = fields[fields.length - 1]
  last?.scrollIntoView({ block: 'center' })
  last?.querySelector('input')?.focus()
}

const modalRef = ref(null)
const deviceName = ref('')
let modalInstance = null
let esp32Selected = null
let hiding = false // chiusa per salvare, non annullata

const original = ref('[]')
const changed = computed(() => JSON.stringify(networks) !== original.value)

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static' })
  modalRef.value.addEventListener('hidden.bs.modal', () => { if (!hiding) emit('cancel', esp32Selected) })
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

function onSave() {
  renumber(networks)
  errorMessage.value = validateWifiNetworks(networks) ?? ''
  if (!errorMessage.value) emit('save', esp32Selected, JSON.parse(JSON.stringify(networks)))
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
function hide() {
  hiding = true
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

const mode = ref('')
const unsavedSettings = ref(false)
const warning = computed(() => wifiNetworksWarning(mode.value, networks, JSON.parse(original.value)))

// Dopo un rifiuto del firmware si riapre con le modifiche: l'originale resta quello letto.
function show(esp32Model, list, options = {}) {
  const { communicationMode = mode.value, dirty = unsavedSettings.value, error = '' } = options
  hiding = false
  esp32Selected = esp32Model
  deviceName.value = esp32Model.infoConnection.deviceName
  mode.value = communicationMode
  unsavedSettings.value = dirty
  networks.splice(0, networks.length, ...JSON.parse(JSON.stringify(list)))
  if (!error) original.value = JSON.stringify(networks)
  modalInstance?.show()
  nextTick(() => { errorMessage.value = error })
}

defineExpose({ show, hide })
</script>

<style scoped>
.intro,
.empty,
.hint {
  font-size: 13px;
  line-height: 1.3;
  opacity: 0.8;
  text-align: left;
}
.empty {
  text-align: center;
}
.hint {
  flex: 1;
  margin: 0;
}
.network {
  margin: 0 0 12px;
  padding: 10px;
  min-width: 0;
  max-width: none;
}
.networkHeader {
  display: flex;
  align-items: center;
  gap: 6px;
  margin-bottom: 8px;
}
.priority {
  flex: none;
  width: 28px;
  height: 28px;
  border-radius: 50%;
  background: var(--bs-primary);
  color: white;
  font-weight: bold;
  line-height: 28px;
  text-align: center;
}
.networkName {
  flex: 1;
  min-width: 0;
  font-weight: bold;
  text-align: left;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.iconButton {
  flex: none;
  width: 38px;
  height: 38px;
  padding: 8px;
  border: 1px solid var(--bs-border-color);
  border-radius: 8px;
  background: none;
  color: inherit;
}
.iconButton:disabled {
  opacity: 0.3;
}
.iconButton.remove {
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
.add {
  width: 100%;
}
</style>
