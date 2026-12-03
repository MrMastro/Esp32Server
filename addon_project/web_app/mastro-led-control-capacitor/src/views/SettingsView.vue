<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column justify-content-xl-center align-items-xl-center" style="text-align: center; display: flex; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
          <h1 class="modal-title d-flex d-xl-flex justify-content-xl-center align-items-xl-center">Impostazioni</h1>
        </div>

        <div class="modal-body d-xl-flex flex-column align-self-stretch justify-content-xl-center align-items-xl-center">

          <SettingsForm :form="form" :original="original" :calibrate="() => $emit('calibrate', esp32Selected)">
            <template #wifi>
              <div class="wifiBox">
                <button class="btn btn-outline-light btn-sm wifiButton" type="button" @click="$emit('manage-wifi', esp32Selected)">
                  Gestisci Reti WIFI ({{ form.wifiNetworks.length }})
                </button>
              </div>
            </template>
          </SettingsForm>
        </div>

        <div v-if="remoteWarnings.length" class="alert alert-warning mx-3 mb-2 py-2" role="status">
          <strong>Attenzione al telecomando</strong>
          <ul class="mb-0 ps-3">
            <li v-for="text in remoteWarnings" :key="text">{{ text }}</li>
          </ul>
        </div>
        <div v-if="wifiWarning" class="alert alert-warning mx-3 mb-2 py-2" role="status">{{ wifiWarning }}</div>
        <div v-if="errorMessage" class="alert alert-danger mx-3 mb-2 py-2" role="alert">{{ errorMessage }}</div>
        <div class="modal-footer">
          <button class="btn btn-light" type="button" data-bs-dismiss="modal">Annulla</button>
          <button class="btn btn-primary" type="button" @click="onSave">Salva</button>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, ref, shallowRef, onMounted, onBeforeUnmount } from 'vue'
import { Modal } from 'bootstrap'
import SettingsForm from './SettingsForm.vue'
import { ignoresEnableJoystick, prepareSettingsForSave, usesWirelessJoystick, validateSettings } from '../models/SettingModel'
import { wifiNetworksWarning } from '../models/WifiNetworkModel'

const emit = defineEmits(['save', 'manage-wifi', 'calibrate'])

const modalRef = ref(null)
let modalInstance = null
const esp32Selected = shallowRef(null)

const emptySettings = () => ({
  deviceName: '',
  devicePassword: '',
  communicationMode: 'AP_MODE',
  debug: false,
  ssidAP: '',
  passwordAP: '',
  ssidWIFI: '',
  passwordWIFI: '',
  initialEffect: '',
  initialDeltaT: 0,
  initialColors: [],
  ledSettings: {},
})

// Copia completa delle impostazioni lette dal dispositivo: i campi che la finestra
// non mostra tornano indietro invariati, altrimenti il firmware li azzererebbe.
const form = ref(emptySettings())
const errorMessage = ref('')
const original = ref(emptySettings()) // valori letti dal dispositivo

const wirelessJoystick = computed(() => usesWirelessJoystick(form.value))

// Impostazioni da cui dipende il telecomando (remote_control_esp32): si avvisa solo se cambiano.
const remoteWarnings = computed(() => {
  const before = original.value
  const now = form.value
  const wasWireless = before.joystickSettings?.enableJoystick && before.joystickSettings.remoteControlWireless
  const isWireless = wirelessJoystick.value
  if (!wasWireless && !isWireless) return []
  const warnings = []
  if (wasWireless && !isWireless) warnings.push('Il telecomando wireless non potrà più comandare questo dispositivo')
  if (isWireless) {
    if (now.deviceName !== before.deviceName) warnings.push('Nome cambiato: aggiornalo anche sul telecomando, o non si accoppierà più')
    if (now.devicePassword !== before.devicePassword) warnings.push('Password cambiata: aggiornala anche sul telecomando, o non si accoppierà più')
    if (now.joystickSettings.wirelessSessionTimeoutS !== before.joystickSettings?.wirelessSessionTimeoutS)
      warnings.push('Il timeout wireless deve restare maggiore di sessionTimeoutS del telecomando')
  }
  return warnings
})

const wifiWarning = computed(() =>
  form.value.wifiNetworks ? wifiNetworksWarning(form.value.communicationMode, form.value.wifiNetworks, original.value.wifiNetworks) : null)

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static' })
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

function onSave() {
  const settings = prepareSettingsForSave(form.value, original.value)
  errorMessage.value = validateSettings(settings) ?? ''
  if (!errorMessage.value) emit('save', esp32Selected.value, settings)
}

function show(esp32Model, settings, error = '') {
  settings = JSON.parse(JSON.stringify(settings))
  // con quei firmware telecomando attivo = joystick in uso, anche se enableJoystick è spento: si mostra la realtà
  if (ignoresEnableJoystick(settings) && settings.joystickSettings?.remoteControlWireless) settings.joystickSettings.enableJoystick = true
  // dopo un rifiuto del firmware si riapre con le modifiche: gli originali restano quelli letti
  if (!error) original.value = JSON.parse(JSON.stringify(settings))
  esp32Selected.value = esp32Model
  form.value = JSON.parse(JSON.stringify(settings))
  errorMessage.value = error
  modalInstance?.show()
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
function hide() {
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

// La finestra delle reti WiFi sostituisce questa: con Annulla si ritrovano le modifiche in corso.
const isDirty = () => JSON.stringify(form.value) !== JSON.stringify(original.value)
const reopen = () => modalInstance?.show()
const getSettings = () => original.value

// Taratura salvata dalla sua schermata (senza riavvio): un Salva successivo non deve riscrivere quella vecchia
function updateCalibration(key, calibration) {
  for (const settings of [form.value, original.value]) {
    if (settings.ledSettings) settings.ledSettings[key] = { ...calibration }
  }
}

defineExpose({ show, hide, reopen, isDirty, getSettings, updateCalibration })
</script>

<style scoped src="./settingsModal.css"></style>
