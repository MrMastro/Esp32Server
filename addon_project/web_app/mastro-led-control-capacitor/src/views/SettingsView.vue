<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column justify-content-xl-center align-items-xl-center" style="text-align: center; display: flex; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
          <h1 class="modal-title d-flex d-xl-flex justify-content-xl-center align-items-xl-center">Impostazioni</h1>
        </div>

        <div class="modal-body d-xl-flex flex-column align-self-stretch justify-content-xl-center align-items-xl-center">

          <div class="card" style="margin-bottom: 10px; margin-top: 10px; min-width: initial; max-width: initial;">
            <h2>Impostazioni Dispositivo</h2>
            <div class="card-body">
              <div class="d-flex flex-column align-items-xl-center" style="margin-top: 10px; margin-bottom: 10px;">
                <h4>Impostazioni Principali</h4>

                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container d-xl-flex containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Nome Dispositivo</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.deviceName" type="text" style="width: 175px;" />
                    </div>
                  </div>
                </div>

                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container d-xl-flex containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Password Dispositivo</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.devicePassword" type="password" style="width: 175px;" />
                    </div>
                  </div>
                </div>

                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Tipologia di comunicazione</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <select v-model="form.communicationMode" class="border rounded-pill form-select-sm d-flex justify-content-center" style="font-size: 11px; text-align: center; width: 175px;" required>
                        <option value="AP_MODE">Access Point</option>
                        <option value="WIFI_MODE">WiFi</option>
                        <!-- visibile ma non selezionabile: in Bluetooth l'app non raggiunge il dispositivo -->
                        <option value="BLUETOOTH_MODE" disabled>Bluetooth (non disponibile)</option>
                        <!-- modalità non ancora disponibili nel firmware: si mostra solo quella già impostata -->
                        <option v-if="!KNOWN_MODES.includes(form.communicationMode)" :value="form.communicationMode">{{ form.communicationMode }}</option>
                      </select>
                      <small v-if="modeWarning" class="d-block text-warning mt-1">{{ modeWarning }}</small>
                    </div>
                  </div>
                </div>

                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Modalità Debug</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column align-items-xl-center containerOfComponent" style="width: 175px; height: 40px;">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.debug" class="d-xl-flex justify-content-xl-center align-items-xl-start" type="checkbox" style="width: 30px; height: 30px;" />
                    </div>
                  </div>
                </div>

                <div v-if="form.ota_upload !== undefined" class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Aggiornamenti OTA</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model="form.ota_upload" class="form-check-input" type="checkbox" style="width: 30px; height: 30px;" />
                  </div>
                </div>
              </div>

              <!-- Nell'originale queste due sezioni (AP e WIFI) erano sempre
                   entrambe visibili, indipendentemente dal valore di
                   communicationMode selezionato sopra: nessuna logica di
                   show/hide era presente nel codice sorgente. Ho mantenuto lo
                   stesso comportamento 1:1 per fedeltà, ma è un candidato
                   naturale per un v-if="form.communicationMode === 'AP_MODE'"
                   se vuoi migliorarlo. -->
              <div class="d-flex flex-column" style="margin-top: 10px; margin-bottom: 10px;">
                <h4>Impostazioni Connessione AP</h4>
                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Nome Access Point</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.ssidAP" type="text" style="width: 175px;" />
                    </div>
                  </div>
                </div>
                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Password Access Point</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.passwordAP" type="password" style="width: 175px;" />
                    </div>
                  </div>
                </div>
              </div>

              <div class="d-flex flex-column" style="margin-top: 10px; margin-bottom: 10px;">
                <h4>Impostazioni Connessione WIFI</h4>
                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; width: 90px; min-width: 90px;">Nome rete</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.ssidWIFI" type="text" style="width: 175px;" />
                    </div>
                  </div>
                </div>
                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Password rete</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input v-model="form.passwordWIFI" type="password" style="width: 175px;" />
                    </div>
                  </div>
                </div>
              </div>
            </div>
          </div>

          <div class="card" style="margin-top: 10px; margin-bottom: 10px; min-width: initial; max-width: initial;">
            <h2>Impostazioni Luci Led</h2>
            <div class="card-body" style="margin-top: 5px; margin-bottom: 5px;">
              <div style="margin-top: 10px; margin-bottom: 10px;">
                <h4>Impostazioni Strisce led</h4>

                <div class="d-flex d-xl-flex flex-row justify-content-center align-items-center justify-content-xl-center align-items-xl-center ContainAction" style="height: 95px;">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: initial;">Striscia RGB</label>
                  </div>
                  <div class="text-center d-xl-flex flex-row justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px; margin: initial; margin-top: initial; margin-left: initial; margin-right: 0px;">
                      <input v-model="form.ledSettings.enableStripRgb" class="d-xl-flex justify-content-xl-center" type="checkbox" style="width: 50px; height: 30px;" />
                      <label class="form-label">Abilitato</label>
                    </div>
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px;">
                      <input v-model.number="form.ledSettings.pinLedCinRgb" class="d-xl-flex justify-content-xl-center" type="number" style="max-width: 55px; margin-right: 5px; margin-left: 5px;" />
                      <label class="form-label" style="min-width: 72px;">Pin Cin</label>
                    </div>
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px; margin: initial; margin-top: initial; margin-left: initial; margin-right: 0px;">
                      <input v-model.number="form.ledSettings.pinLedDinRgb" class="d-xl-flex justify-content-xl-center" type="number" style="max-width: 53px;" />
                      <label class="form-label">Pin Din</label>
                    </div>
                  </div>
                </div>

                <div class="d-flex d-xl-flex flex-row align-items-center justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center ContainAction" style="height: 95px;">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: initial;">Striscia WS2811</label>
                  </div>
                  <div class="text-center d-flex d-lg-flex d-xl-flex flex-row justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-lg-center align-items-lg-center justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px; margin: initial; margin-top: initial; margin-left: initial; margin-right: 0px;">
                      <input v-model="form.ledSettings.enableStripWs2811" class="d-xl-flex justify-content-xl-center" type="checkbox" style="width: 50px; height: 30px;" />
                      <label class="form-label">Abilitato</label>
                    </div>
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-lg-center align-items-lg-center justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px;">
                      <input v-model.number="form.ledSettings.numLedWs2811" class="d-xl-flex justify-content-xl-center" type="number" style="max-width: 55px;" />
                      <label class="form-label" style="min-width: 72px;">Qt Pixel</label>
                    </div>
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-lg-center align-items-lg-center justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px; margin: initial; margin-top: initial; margin-left: initial; margin-right: 0px;">
                      <input v-model.number="form.ledSettings.pinLedWs2811" class="d-xl-flex justify-content-xl-center" type="number" style="max-width: 53px;" />
                      <label class="form-label">Pin Din</label>
                    </div>
                  </div>
                </div>

                <div class="d-flex d-xl-flex flex-row align-items-center justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center ContainAction" style="height: 95px;">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: initial;">Matrice WS2811</label>
                  </div>
                  <div class="text-center d-flex d-lg-flex d-xl-flex flex-row justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-lg-center align-items-lg-center justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px; margin: initial; margin-top: initial; margin-left: initial; margin-right: 0px;">
                      <input v-model="form.ledSettings.enableStripWs2811Matrix" class="d-xl-flex justify-content-xl-center" type="checkbox" style="width: 50px; height: 30px;" />
                      <label class="form-label">Abilitato</label>
                    </div>
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-lg-center align-items-lg-center justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px;">
                      <input v-model.number="form.ledSettings.numLedWs2811Matrix" class="d-xl-flex justify-content-xl-center" type="number" style="max-width: 55px;" />
                      <label class="form-label" style="min-width: 72px;">Qt Pixel</label>
                    </div>
                    <div class="d-flex d-xl-flex flex-column flex-shrink-1 justify-content-center align-items-center m-auto justify-content-lg-center align-items-lg-center justify-content-xl-end align-items-xl-center" style="width: 88px; height: 65px; margin: initial; margin-top: initial; margin-left: initial; margin-right: 0px;">
                      <input v-model.number="form.ledSettings.pinLedWs2811Matrix" class="d-xl-flex justify-content-xl-center" type="number" style="max-width: 53px;" />
                      <label class="form-label">Pin Din</label>
                    </div>
                  </div>
                </div>
              </div>

              <div class="border rounded-0 d-flex flex-column visible" style="margin-top: 10px; margin-bottom: 10px;">
                <h4>Informazioni effetto iniziale</h4>
                <h6 class="text-center">(Effetto iniziale modificabile altrove)</h6>

                <div class="d-lg-flex d-xl-flex flex-row align-items-lg-center justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Effetto iniziale</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
                      <input :value="form.initialEffect" class="d-lg-flex justify-content-lg-center align-items-lg-center" type="text" style="max-width: 150px; font-size: 11px; text-align: center; width: 150px;" readonly />
                    </div>
                  </div>
                </div>

                <div class="d-lg-flex d-xl-flex flex-row align-items-lg-center justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Tempo di animazione</label>
                  </div>
                  <div class="text-center d-lg-flex d-xl-flex flex-row justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center containerOfComponent">
                    <label class="form-label d-lg-flex d-xl-flex align-items-lg-center align-items-xl-end" style="margin-right: 5px; margin-left: 2px;">{{ form.initialDeltaT }}</label>
                    <label class="form-label d-lg-flex d-xl-flex align-items-lg-center align-items-xl-end" style="margin-right: 5px; margin-left: 2px;">ms</label>
                  </div>
                </div>

                <div class="d-lg-flex d-xl-flex flex-column justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">
                      {{ form.initialColors && form.initialColors.length > 1 ? 'Colori iniziali' : 'Colore iniziale' }}
                    </label>
                  </div>
                  <div class="text-center d-lg-flex d-xl-flex flex-row justify-content-lg-center align-items-lg-center justify-content-xl-center align-items-xl-center containerOfComponent">
                    <GroupColorView
                      :colors="form.initialColors"
                      :min="0"
                      :max="5"
                      :only-read="true"
                      :can-add-or-remove-color="false"
                    />
                  </div>
                </div>
              </div>
            </div>
          </div>

          <div v-if="form.joystickSettings" class="card" style="margin-top: 10px; margin-bottom: 10px; min-width: initial; max-width: initial;">
            <h2>Impostazioni Joystick</h2>
            <div class="card-body">
              <div class="d-flex flex-column align-items-xl-center">

                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Telecomando wireless</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model="form.joystickSettings.remoteControlWireless" class="form-check-input" type="checkbox" style="width: 30px; height: 30px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Timeout wireless (s)</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model.number="form.joystickSettings.wirelessSessionTimeoutS" type="number" min="5" style="width: 80px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Joystick fisico</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input :checked="physicalJoystick" :disabled="form.joystickSettings.remoteControlWireless" @change="form.joystickSettings.enableJoystick = $event.target.checked" class="form-check-input" type="checkbox" style="width: 30px; height: 30px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Pin Switch</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model.number="form.joystickSettings.pinSwitch" :disabled="!physicalJoystick" type="number" min="0" max="39" style="width: 80px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Pin X (analogico)</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model.number="form.joystickSettings.pinAnalogX" :disabled="!physicalJoystick" type="number" min="0" max="39" style="width: 80px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Pin Y (analogico)</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model.number="form.joystickSettings.pinAnalogY" :disabled="!physicalJoystick" type="number" min="0" max="39" style="width: 80px;" />
                  </div>
                </div>

              </div>
            </div>
          </div>

        </div>

        <div v-if="remoteWarnings.length" class="alert alert-warning mx-3 mb-2 py-2" role="status">
          <strong>Attenzione al telecomando</strong>
          <ul class="mb-0 ps-3">
            <li v-for="text in remoteWarnings" :key="text">{{ text }}</li>
          </ul>
        </div>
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
import { computed, ref, onMounted, onBeforeUnmount } from 'vue'
import { Modal } from 'bootstrap'
import GroupColorView from './GroupColorView.vue'
import { validateSettings } from '../models/SettingModel'

const emit = defineEmits(['save'])

const modalRef = ref(null)
let modalInstance = null
let esp32Selected = null

const KNOWN_MODES = ['AP_MODE', 'WIFI_MODE', 'BLUETOOTH_MODE']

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

// Come usePhysicalJoystick() del firmware: il telecomando wireless disattiva il joystick fisico.
// enableJoystick non si tocca, così spegnendo il telecomando torna il valore di prima.
const physicalJoystick = computed(() => {
  const joystick = form.value.joystickSettings
  return !!joystick && joystick.enableJoystick && !joystick.remoteControlWireless
})

// Impostazioni da cui dipende il telecomando (remote_control_esp32): si avvisa solo se cambiano.
const remoteWarnings = computed(() => {
  const before = original.value
  const now = form.value
  const wasWireless = before.joystickSettings?.remoteControlWireless
  const isWireless = now.joystickSettings?.remoteControlWireless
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

const modeWarning = computed(() => {
  if (form.value.communicationMode === original.value.communicationMode) return ''
  return 'Il dispositivo cambierà rete: dopo il riavvio ripeti la ricerca'
})

onMounted(() => {
  modalInstance = new Modal(modalRef.value, { backdrop: 'static' })
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

function onSave() {
  const settings = JSON.parse(JSON.stringify(form.value))
  errorMessage.value = validateSettings(settings) ?? ''
  if (!errorMessage.value) emit('save', esp32Selected, settings)
}

function show(esp32Model, settings, error = '') {
  // dopo un rifiuto del firmware si riapre con le modifiche: gli originali restano quelli letti
  if (!error) original.value = JSON.parse(JSON.stringify(settings))
  esp32Selected = esp32Model
  form.value = JSON.parse(JSON.stringify(settings))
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

<style scoped>
.alert-warning,
.alert-warning li {
  text-align: left !important;
}
input:disabled {
  opacity: 0.4;
  cursor: not-allowed;
}
select option:disabled {
  color: #777;
}
.modal-body .card {
  padding: 12px;
}
.modal-body .card-body {
  padding: 8px 0;
}
.modal-body h2 {
  margin-bottom: 0;
  font-size: 1.3rem;
}
.modal-body h4 {
  margin: 12px 0 8px;
  font-size: 1.05rem;
  opacity: 0.85;
}
/* etichetta a sinistra e campo a destra: il CSS globale centra tutto e fissa le altezze */
.modal-body .ContainAction {
  display: grid !important;
  grid-template-columns: minmax(0, 2fr) minmax(0, 3fr);
  gap: 10px;
  align-items: center;
  width: 100%;
  margin: 0 !important;
  padding: 6px 0;
}
.modal-body .containerLabel {
  width: auto;
  max-height: none !important;
  margin: 0;
  padding: 0;
  text-align: left !important;
}
.modal-body .containerLabel {
  display: block !important;
}
.modal-body .containerLabel > label {
  display: block;
  width: 100%;
  min-width: 0 !important;
  min-height: 0;
  margin: 0;
  font-size: 13px !important;
  text-align: left !important;
}
.modal-body .containerOfComponent {
  width: auto !important;
  min-width: 0;
  height: auto !important;
  margin: 0;
  padding: 0;
}
/* casella, pin e quantità di ogni striscia affiancati, con la didascalia sotto */
.modal-body .containerOfComponent {
  display: flex !important;
  justify-content: flex-start !important;
  align-items: center !important;
  text-align: left !important;
}
.modal-body .containerOfComponent > div {
  width: auto !important;
  height: auto !important;
  margin: 0 !important;
  flex: 1;
  min-width: 0;
}
.modal-body .containerOfComponent input[type='number'] {
  min-width: 0;
  max-width: 80px !important;
  margin: 0 !important;
}
.modal-body .containerOfComponent .form-label {
  min-width: 0 !important;
  min-height: 0;
  margin: 2px 0 0;
  font-size: 12px;
}
.modal-body .containerOfComponent input[type='checkbox'] {
  width: 26px !important;
  height: 26px !important;
  margin: 0;
}
.modal-body .containerOfComponent input[type='text'],
.modal-body .containerOfComponent input[type='password'],
.modal-body .containerOfComponent select {
  width: 100% !important;
}
/* strisce: casella, quantità e pin su tre colonne */
.modal-body .containerOfComponent > div > input.d-xl-flex[type='number'] {
  width: 100% !important;
  max-width: 55px !important;
}
/* schermi stretti */
@media (max-width: 345px) {
  .modal-body {
    padding: 8px;
  }
  .modal-body .card {
    padding: 8px;
  }
  .modal-body .containerOfComponent > div > input[type='number'] {
    width: 44px !important;
  }
}
</style>
