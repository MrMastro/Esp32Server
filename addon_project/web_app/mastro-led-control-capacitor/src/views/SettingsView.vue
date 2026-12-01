<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog" role="document">
      <div class="modal-content">
        <div class="modal-header d-flex flex-column justify-content-xl-center align-items-xl-center" style="text-align: center; display: flex; position: relative;">
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
          <h1 class="modal-title d-flex d-xl-flex justify-content-xl-center align-items-xl-center">{{ managingWifi ? 'Reti WIFI' : 'Impostazioni' }}</h1>
        </div>

        <WifiNetworksView v-if="managingWifi" :networks="form.wifiNetworks" @done="closeWifi" />
        <template v-else>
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
                      <PasswordInput v-model="form.devicePassword" />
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
                      <PasswordInput v-model="form.passwordAP" />
                    </div>
                  </div>
                </div>
              </div>

              <div class="d-flex flex-column" style="margin-top: 10px; margin-bottom: 10px;">
                <h4>Impostazioni Connessione WIFI</h4>
                <div v-if="form.wifiNetworks" class="wifiBox">
                  <button class="btn btn-outline-light btn-sm wifiButton" type="button" @click="openWifi">
                    Gestisci Reti WIFI ({{ form.wifiNetworks.length }})
                  </button>
                </div>
                <template v-else>
                <!-- firmware precedenti: una sola rete -->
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
                      <PasswordInput v-model="form.passwordWIFI" />
                    </div>
                  </div>
                </div>
                </template>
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
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Joystick abilitato</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input id="enableJoystick" v-model="form.joystickSettings.enableJoystick" class="form-check-input" type="checkbox" style="width: 30px; height: 30px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Telecomando wireless</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input :checked="wirelessJoystick" :disabled="!form.joystickSettings.enableJoystick" @change="form.joystickSettings.remoteControlWireless = $event.target.checked" class="form-check-input" type="checkbox" style="width: 30px; height: 30px;" />
                  </div>
                </div>


                <div class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
                  <div class="container containerLabel" style="height: auto; max-height: 25px;">
                    <label class="form-label text-center form-label-title" style="font-size: 12px; text-align: left; min-width: 90px;">Timeout wireless (s)</label>
                  </div>
                  <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
                    <input v-model.number="form.joystickSettings.wirelessSessionTimeoutS" :disabled="!form.joystickSettings.enableJoystick" type="number" min="5" style="width: 80px;" />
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
        <div v-if="wifiWarning" class="alert alert-warning mx-3 mb-2 py-2" role="status">{{ wifiWarning }}</div>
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
import GroupColorView from './GroupColorView.vue'
import WifiNetworksView from './WifiNetworksView.vue'
import { validateSettings } from '../models/SettingModel'
import { wifiNetworksWarning } from '../models/WifiNetworkModel'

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
const physicalJoystick = computed(() => {
  const joystick = form.value.joystickSettings
  return !!joystick && joystick.enableJoystick && !joystick.remoteControlWireless
})

// I firmware precedenti alla lista delle reti WiFi ignorano enableJoystick se il telecomando è attivo.
const ignoresEnableJoystick = (settings) => !settings.wifiNetworks

// enableJoystick abilita tutto il joystick, anche il telecomando wireless: la scelta del telecomando
// si conserva, riabilitando il joystick torna quella di prima.
const wirelessJoystick = computed(() => {
  const joystick = form.value.joystickSettings
  return !!joystick && joystick.enableJoystick && joystick.remoteControlWireless
})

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

const wifiWarning = computed(() =>
  form.value.wifiNetworks ? wifiNetworksWarning(form.value.communicationMode, form.value.wifiNetworks, original.value.wifiNetworks) : null)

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
  const joystick = settings.joystickSettings
  if (joystick) {
    const before = original.value.joystickSettings
    // i campi disattivati e lasciati non validi tornano al valore letto
    const disabled = [...(physicalJoystick.value ? [] : ['pinSwitch', 'pinAnalogX', 'pinAnalogY']), ...(joystick.enableJoystick ? [] : ['wirelessSessionTimeoutS'])]
    disabled.filter((key) => !Number.isInteger(joystick[key])).forEach((key) => { joystick[key] = before[key] })
    // per disattivare tutto va spento anche il telecomando
    if (ignoresEnableJoystick(settings)) joystick.remoteControlWireless = wirelessJoystick.value
  }
  errorMessage.value = validateSettings(settings) ?? ''
  if (!errorMessage.value) emit('save', esp32Selected, settings)
}

function show(esp32Model, settings, error = '') {
  settings = JSON.parse(JSON.stringify(settings))
  // con quei firmware telecomando attivo = joystick in uso, anche se enableJoystick è spento: si mostra la realtà
  if (ignoresEnableJoystick(settings) && settings.joystickSettings?.remoteControlWireless) settings.joystickSettings.enableJoystick = true
  // dopo un rifiuto del firmware si riapre con le modifiche: gli originali restano quelli letti
  if (!error) original.value = JSON.parse(JSON.stringify(settings))
  esp32Selected = esp32Model
  managingWifi.value = false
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

<style scoped src="./settingsModal.css"></style>
