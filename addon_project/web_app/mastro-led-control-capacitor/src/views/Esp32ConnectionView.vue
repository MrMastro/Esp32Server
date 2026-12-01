<template>
  <div>
    <div class="container containerLabel" style="height: auto; max-height: 25px;">
      <label class="form-label form-label-title"
        style="padding-top: 0px; padding-right: 0px; padding-bottom: 0px; padding-left: 0px;">Connessioni Esp32</label>

      <svg class="bi bi-search fs-4 border rounded-circle btn btn-dark" xmlns="http://www.w3.org/2000/svg" width="1em"
        height="1em" fill="currentColor" viewBox="0 0 16 16" data-bs-toggle="tooltip" data-bss-tooltip
        title="Cerca dispositivi" style="padding-top: 0px; padding-right: 0px; padding-bottom: 0px; padding-left: 0px;"
        @click="onSearchClick" @pointerdown="onSearchPointerDown" @pointerup="onSearchPointerUp"
        @pointerleave="onSearchPointerLeave">
        <path
          d="M11.742 10.344a6.5 6.5 0 1 0-1.397 1.398h-.001c.03.04.062.078.098.115l3.85 3.85a1 1 0 0 0 1.415-1.414l-3.85-3.85a1.007 1.007 0 0 0-.115-.1zM12 6.5a5.5 5.5 0 1 1-11 0 5.5 5.5 0 0 1 11 0">
        </path>
      </svg>

      <svg class="bi bi-arrow-clockwise fs-4 border rounded-circle btn btn-dark" xmlns="http://www.w3.org/2000/svg"
        width="1em" height="1em" fill="currentColor" viewBox="0 0 16 16" data-bs-toggle="tooltip" data-bss-tooltip
        title="Aggiorna effetti" style="padding-top: 0px; padding-right: 0px; padding-bottom: 0px; padding-left: 0px;"
        @click="$emit('update-status')">
        <path fill-rule="evenodd" d="M8 3a5 5 0 1 0 4.546 2.914.5.5 0 0 1 .908-.417A6 6 0 1 1 8 2z"></path>
        <path d="M8 4.466V.534a.25.25 0 0 1 .41-.192l2.36 1.966c.12.1.12.284 0 .384L8.41 4.658A.25.25 0 0 1 8 4.466">
        </path>
      </svg>
    </div>

    <div class="panelConnections d-flex dark justify-content-center"
      style="width: auto; --bs-body-bg: #2b3035; background: var(--bs-body-bg); min-width: auto;">
      <div class="d-flex d-lg-flex flex-column align-items-center justify-content-center align-items-center"
        style="margin: 10px; flex: 1; min-width: 0;">

        <template v-if="connections.length > 0">
          <div v-for="(esp32, index) in sortedConnections" :key="index"
            class="esp32PanelConnection deviceRow d-flex align-items-center">
            <!-- un telecomando non si seleziona: lo spazio resta per allineare le righe -->
            <span v-if="isRemote(esp32)" class="elementEsp32" style="width: 25px;"></span>
            <input v-else type="checkbox" class="elementEsp32" style="width: 25px; height: 25px;" :checked="esp32.active"
              @change="$emit('toggle-connection', esp32, $event.target.checked)" />
            <span class="ms-2 elementEsp32" :class="'indicator-' + esp32.connectionState"
              style="width: 15px; height: 15px; border-radius: 50%; margin-right: 5px;"></span>
            <RoleIconView :role="esp32.infoConnection.role" />
            <span class="deviceName text-start">{{ esp32.infoConnection.deviceName }}</span>
            <svg v-if="isRemote(esp32)" class="devicesButton border rounded-circle" viewBox="0 0 24 24" fill="none" stroke="currentColor"
              stroke-width="2" stroke-linecap="round" stroke-linejoin="round" role="button" aria-label="Gestisci MastroDevices"
              @click="$emit('devices-click', esp32)">
              <title>Gestisci MastroDevices</title>
              <!-- lampadina con elenco -->
              <path d="M6.5 14.5c0-1.6-2.3-2.4-2.3-5.2a4.3 4.3 0 0 1 8.6 0c0 2.8-2.3 3.6-2.3 5.2zM7 17.7h3" />
              <path d="M16 7.5h4M16 12h4M14 16.5h6" />
            </svg>
            <svg v-else class="devicesButton effectsButton border rounded-circle" viewBox="0 0 24 24" fill="none" stroke="currentColor"
              stroke-width="2" stroke-linecap="round" stroke-linejoin="round" role="button" aria-label="Gestisci effetti"
              @click="$emit('effects-click', esp32)">
              <title>Gestisci effetti</title>
              <!-- scintille -->
              <path d="M10.5 5l1.7 4.8L17 11.5l-4.8 1.7L10.5 18l-1.7-4.8L4 11.5l4.8-1.7zM18.5 4v4M16.5 6h4M18.5 16v3M17 17.5h3" />
            </svg>
            <svg class="bi bi-tools border rounded-circle" xmlns="http://www.w3.org/2000/svg" width="1em" height="1em"
              fill="currentColor" viewBox="0 0 16 16" style="width: 25px; height: 25px;"
              @click="$emit('info-click', esp32)">
              <path
                d="M1 0 0 1l2.2 3.081a1 1 0 0 0 .815.419h.07a1 1 0 0 1 .708.293l2.675 2.675-2.617 2.654A3.003 3.003 0 0 0 0 13a3 3 0 1 0 5.878-.851l2.654-2.617.968.968-.305.914a1 1 0 0 0 .242 1.023l3.27 3.27a.997.997 0 0 0 1.414 0l1.586-1.586a.997.997 0 0 0 0-1.414l-3.27-3.27a1 1 0 0 0-1.023-.242L10.5 9.5l-.96-.96 2.68-2.643A3.005 3.005 0 0 0 16 3c0-.269-.035-.53-.102-.777l-2.14 2.141L12 4l-.364-1.757L13.777.102a3 3 0 0 0-3.675 3.68L7.462 6.46 4.793 3.793a1 1 0 0 1-.293-.707v-.071a1 1 0 0 0-.419-.814zm9.646 10.646a.5.5 0 0 1 .708 0l2.914 2.915a.5.5 0 0 1-.707.707l-2.915-2.914a.5.5 0 0 1 0-.708M3 11l.471.242.529.026.287.445.445.287.026.529L5 13l-.242.471-.026.529-.445.287-.287.445-.529.026L3 15l-.471-.242L2 14.732l-.287-.445L1.268 14l-.026-.529L1 13l.242-.471.026-.529.445-.287.287-.445.529-.026z">
              </path>
            </svg>
          </div>
        </template>
        <template v-else>
          <label class="form-label text-white">Nessun Dispositivo disponibile.<br />Cerca dispositivi cliccando sulla
            lente di ingrandimento</label>
          <label v-if="debugMessage" class="labelWrong">{{ debugMessage }}</label>
        </template>

        <div class="panelAdvancedSearch d-flex flex-column justify-content-center align-items-center"
          :class="{ hidden: !advancedSearchMode }">
          <div class="border rounded d-flex justify-content-between align-items-center esp32PanelConnection"
            style="margin: 10px 10px 0px 0px;">
            <input v-model="ipInput" class="fieldIp" type="text" minlength="7" maxlength="15" size="15"
              pattern="^((\d{1,2}|1\d\d|2[0-4]\d|25[0-5])\.){3}(\d{1,2}|1\d\d|2[0-4]\d|25[0-5])$" @input="onIpInput" />
            <svg v-show="ipValid" class="bi bi-search btn btn_svg_icon searchAdvanceEsp32" xmlns="http://www.w3.org/2000/svg"
              fill="currentColor" viewBox="0 0 16 16" style="width: 25px; height: 25px;"
              @click="$emit('advanced-search', ipInput)">
              <path
                d="M11.742 10.344a6.5 6.5 0 1 0-1.397 1.398h-.001c.03.04.062.078.098.115l3.85 3.85a1 1 0 0 0 1.415-1.414l-3.85-3.85a1.007 1.007 0 0 0-.115-.1zM12 6.5a5.5 5.5 0 1 1-11 0 5.5 5.5 0 0 1 11 0">
              </path>
            </svg>
            <svg v-show="!ipValid" class="bi bi-search btn disabled btn_svg_icon" viewBox="0 0 16 16"
              fill="currentColor" style="width: 25px; height: 25px;">
              <path
                d="M11.742 10.344a6.5 6.5 0 1 0-1.397 1.398h-.001c.03.04.062.078.098.115l3.85 3.85a1 1 0 0 0 1.415-1.414l-3.85-3.85a1.007 1.007 0 0 0-.115-.1zM12 6.5a5.5 5.5 0 1 1-11 0 5.5 5.5 0 0 1 11 0" />
              <line x1="2" y1="2" x2="11" y2="11" stroke="white" stroke-width="1" />
              <line x1="2" y1="11" x2="11" y2="2" stroke="white" stroke-width="1" />
            </svg>
          </div>
          <small class="label-ip" :class="ipLabelClass">{{ ipLabel }}</small>
        </div>

      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, ref } from 'vue'
import { isRemote } from '../models/Esp32Model'
import RoleIconView from './RoleIconView.vue'

// connections: array di { infoConnection, connectionState, active, espConnection }
// sostituisce l'array interno this.arrayConnections dell'originale, che
// veniva ricostruito ad ogni render() interrogando il DOM: qui il DOM
// diventa una semplice proiezione dei dati passati via prop.
const props = defineProps({
  connections: { type: Array, default: () => [] },
  debugMessage: { type: String, default: '' },
})
const emit = defineEmits(['toggle-connection', 'info-click', 'devices-click', 'effects-click', 'update-status', 'search', 'advanced-search'])

// Telecomandi sempre in cima; tra dispositivi dello stesso ruolo resta l'ordine della ricerca.
const sortedConnections = computed(() => [...props.connections].sort((a, b) => Number(isRemote(b)) - Number(isRemote(a))))

const advancedSearchMode = ref(false)
const ipInput = ref('')
const ipValid = ref(false)
const ipLabel = ref('Inserisci un indirizzo ip della rete wifi')
const ipLabelClass = ref('labelIpNeutral')

let pressTimer = null
let isLongPress = false

// Stessa logica press-and-hold di 1s dell'originale (bindLongButtonSearchEsp32)
// per aprire il pannello di ricerca avanzata; un click rapido emette 'search'.
function onSearchPointerDown() {
  isLongPress = false
  pressTimer = setTimeout(() => {
    isLongPress = true
    advancedSearchMode.value = true
  }, 1000)
}
function onSearchPointerUp() {
  clearTimeout(pressTimer)
  if (!isLongPress) {
    advancedSearchMode.value = false
  }
}
// la pressione lunga apre solo il pannello: il click che la segue non avvia la ricerca
function onSearchClick() {
  if (!isLongPress) emit('search')
}
function onSearchPointerLeave() {
  clearTimeout(pressTimer)
}

function onIpInput() {
  const test = /^((\d{1,2}|1\d\d|2[0-4]\d|25[0-5])\.){3}(\d{1,2}|1\d\d|2[0-4]\d|25[0-5])$/.test(ipInput.value)
  if (!ipInput.value) {
    ipLabel.value = 'Inserisci un indirizzo ip della rete wifi'
    ipLabelClass.value = 'labelIpNeutral'
    ipValid.value = false
  } else if (test) {
    ipLabel.value = 'Clicca sulla lente per iniziare la ricerca'
    ipLabelClass.value = 'labelIpRight'
    ipValid.value = true
  } else {
    ipLabel.value = 'Inserisci un indirizzo ip della rete wifi valido'
    ipLabelClass.value = 'labelIpWrong'
    ipValid.value = false
  }
}

</script>

<style scoped>
.deviceRow {
  width: 100%;
  max-width: 320px;
  padding: 0 2px;
}
/* solo il nome si adatta: casella, stato e icona non si restringono */
.deviceRow > * {
  flex: none;
}
.devicesButton {
  width: 25px;
  height: 25px;
  padding: 2px;
  margin-right: 5px;
}
.deviceRow > .deviceName {
  flex: 1;
  min-width: 0;
  margin: 0 4px;
  font-size: 0.82rem;
  line-height: 1.2;
  overflow-wrap: anywhere;
}
</style>
