<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column justify-content-xl-center align-items-xl-center" style="text-align: center; display: flex; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
          <h1 class="modal-title d-flex d-xl-flex justify-content-xl-center align-items-xl-center">{{ managingWifi ? 'Reti WIFI' : 'Impostazioni' }}</h1>
        </div>

        <WifiNetworksView v-if="form && managingWifi" :networks="form.main_settings.wifiNetworks" @done="closeWifi" />
        <template v-else>
        <div v-if="form" class="modal-body d-xl-flex flex-column align-self-stretch justify-content-xl-center align-items-xl-center">
          <div v-for="card in REMOTE_CARDS" :key="card.title" class="card" style="margin: 10px 0; min-width: initial; max-width: initial;">
            <h2>{{ card.title }}</h2>
            <div class="card-body">
              <div v-for="group in card.groups" :key="group.title" class="d-flex flex-column" style="margin: 10px 0;">
                <h4>{{ group.title }}</h4>
                <div v-if="group.wifiNetworks && form.main_settings.wifiNetworks" class="wifiBox">
                  <button class="btn btn-outline-light btn-sm wifiButton" type="button" @click="openWifi">
                    Gestisci Reti WIFI ({{ form.main_settings.wifiNetworks.length }})
                  </button>
                </div>
                <div v-for="f in fieldsOf(group)" :key="f.key" class="ContainAction">
                  <div class="container containerLabel">
                    <label class="form-label form-label-title" :for="id(f)">{{ f.label }}</label>
                    <small v-if="f.hint" class="fieldHint">{{ f.hint }}</small>
                  </div>
                  <div class="containerOfComponent">
                    <input v-if="f.type === 'checkbox'" :id="id(f)" v-model="form[f.section][f.key]" class="form-check-input" type="checkbox" />
                    <input v-else-if="f.type === 'number'" :id="id(f)" v-model.number="form[f.section][f.key]" type="number"
                      :min="f.min" :max="f.max" :disabled="isDisabled(f)" style="width: 80px;" />
                    <select v-else-if="f.type === 'select'" :id="id(f)" v-model="form[f.section][f.key]"
                      class="border rounded-pill form-select-sm" style="font-size: 11px; text-align: center;">
                      <option v-for="o in f.options" :key="o.value" :value="o.value">{{ o.label }}</option>
                    </select>
                    <PasswordInput v-else-if="f.type === 'password'" :id="id(f)" v-model="form[f.section][f.key]" :maxlength="f.maxLength" />
                    <input v-else :id="id(f)" v-model="form[f.section][f.key]" :type="f.type" :maxlength="f.maxLength" />
                  </div>
                </div>
              </div>
            </div>
          </div>
        </div>

        <div v-if="warnings.length" class="alert alert-warning mx-3 mb-2 py-2" role="status">
          <strong>Attenzione</strong>
          <ul class="mb-0 ps-3">
            <li v-for="text in warnings" :key="text">{{ text }}</li>
          </ul>
        </div>
        <div v-if="errorMessage" class="alert alert-danger mx-3 mb-2 py-2" role="alert">{{ errorMessage }}</div>
        <div class="modal-footer">
          <button class="btn btn-light" type="button" data-bs-dismiss="modal">Annulla</button>
          <button class="btn btn-primary" type="button" @click="onSave">Salva</button>
        </div>
        </template>
      </div>
    </div>
  </div>
</template>

<script setup>
import PasswordInput from './PasswordInput.vue'
import { computed, nextTick, ref, onMounted, onBeforeUnmount } from 'vue'
import { Modal } from 'bootstrap'
import WifiNetworksView from './WifiNetworksView.vue'
import { wifiNetworksWarning } from '../models/WifiNetworkModel'
import { REMOTE_CARDS, validateRemoteSettings } from '../models/RemoteSettingModel'

const emit = defineEmits(['save'])

const modalRef = ref(null)
let modalInstance = null
let esp32Selected = null

const form = ref(null)
const original = ref(null) // valori letti dal telecomando
const errorMessage = ref('')

const copy = (value) => JSON.parse(JSON.stringify(value))
const id = (f) => `remote-${f.section}-${f.key}`

// Reti WiFi: pannello al posto del modulo, nella stessa finestra.
const managingWifi = ref(false)
let formScroll = 0
function openWifi() {
  formScroll = modalRef.value.scrollTop
  managingWifi.value = true
  modalRef.value.scrollTop = 0
}
async function closeWifi() {
  managingWifi.value = false
  await nextTick()
  modalRef.value.scrollTop = formScroll
}

// I campi con la singola rete servono solo ai firmware senza la lista.
const fieldsOf = (group) => (group.wifiNetworks && form.value.main_settings.wifiNetworks ? [] : group.fields)

// Valori che il telecomando non usa: pin a joystick spento, centro con la calibrazione automatica.
const isDisabled = (f) =>
  f.section === 'joystick' &&
  ((f.key.startsWith('pin') && !form.value.joystick.enableJoystick) ||
    (f.key.startsWith('center') && form.value.joystick.autoCalibrate))

// Si avvisa solo se il valore cambia.
const warnings = computed(() => {
  if (!form.value || !original.value) return []
  const changed = (section, ...keys) => keys.some((k) => form.value[section][k] !== original.value[section][k])
  const main = form.value.main_settings
  const wifi = main.communicationMode === 'WIFI_MODE'
  const list = []
  if (changed('main_settings', 'communicationMode') || (wifi ? !main.wifiNetworks && changed('main_settings', 'ssidWIFI', 'passwordWIFI') : changed('main_settings', 'ssidAP', 'passwordAP')))
    list.push('Il telecomando cambierà rete: dopo il riavvio ripeti la ricerca')
  const wifiWarning = main.wifiNetworks && wifiNetworksWarning(main.communicationMode, main.wifiNetworks, original.value.main_settings.wifiNetworks)
  if (wifiWarning) list.push(wifiWarning)
  if (changed('main_settings', 'devicePassword', 'deviceName')) list.push('Nome e password valgono anche per gli aggiornamenti OTA')
  if (changed('main_settings', 'ota_upload') && !main.ota_upload) list.push('Senza OTA il telecomando si aggiorna solo via USB')
  if (changed('joystick', 'enableJoystick') && !form.value.joystick.enableJoystick)
    list.push('Senza joystick il telecomando non potrà inviare comandi')
  if (changed('wireless', 'sessionTimeoutS'))
    list.push('Fine sessione deve restare minore del timeout wireless dei dispositivi')
  return list
})

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static' })
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

function onSave() {
  const settings = copy(form.value)
  // un campo disabilitato e lasciato non valido non deve bloccare il salvataggio
  for (const f of REMOTE_CARDS.flatMap((c) => c.groups.flatMap((g) => g.fields))) {
    if (f.type === 'number' && isDisabled(f)) settings[f.section][f.key] = original.value[f.section][f.key]
  }
  errorMessage.value = validateRemoteSettings(settings) ?? ''
  if (!errorMessage.value) emit('save', esp32Selected, settings)
}

function show(esp32Model, settings, error = '') {
  // dopo un rifiuto del firmware si riapre con le modifiche: gli originali restano quelli letti
  if (!error) original.value = copy(settings)
  esp32Selected = esp32Model
  managingWifi.value = false
  form.value = copy(settings)
  errorMessage.value = error
  modalInstance?.show()
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
function hide() {
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

defineExpose({ show, hide })
</script>

<style scoped src="./settingsModal.css"></style>
<style scoped>
.fieldHint {
  display: block;
  font-size: 11px;
  line-height: 1.2;
  opacity: 0.7;
}
</style>
