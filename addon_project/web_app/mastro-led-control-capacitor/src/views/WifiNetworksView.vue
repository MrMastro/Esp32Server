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

    <WifiNetworksEditor :networks="networks" />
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
import { computed, nextTick, onBeforeUnmount, onMounted, reactive, ref, watch } from 'vue'
import { Modal } from 'bootstrap'
import WifiNetworksEditor from './WifiNetworksEditor.vue'
import { renumber, validateWifiNetworks, wifiNetworksWarning } from '../models/WifiNetworkModel'

// Finestra con salvataggio indipendente dalle impostazioni generali.
const emit = defineEmits(['save', 'cancel'])

const networks = reactive([])

const errorMessage = ref('')
// l'errore vale finché non si modifica qualcosa
watch(() => JSON.stringify(networks), () => { errorMessage.value = '' })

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
.hint {
  font-size: 13px;
  line-height: 1.3;
  opacity: 0.8;
  text-align: left;
}
.hint {
  flex: 1;
  margin: 0;
}
</style>
