<template>
  <!-- Campi della configurazione di un MastroDevice (settings.json): usati dalla finestra delle impostazioni
       e dalla procedura di benvenuto. Modifica direttamente l'oggetto "form" ricevuto. -->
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

        <!-- assente nei firmware più vecchi -->
        <div v-if="form.deviceColor !== undefined" class="d-xl-flex flex-row justify-content-xl-center align-items-xl-center ContainAction">
          <div class="container d-xl-flex containerLabel" style="height: auto; max-height: 25px;">
            <label class="form-label form-label-title" for="device-color" style="font-size: 12px; text-align: left; min-width: 90px;">Colore Dispositivo</label>
          </div>
          <div class="text-center d-xl-flex flex-column justify-content-xl-center align-items-xl-center containerOfComponent">
            <div class="text-center d-xl-flex justify-content-xl-center align-items-xl-center">
              <ColorPicker id="device-color" v-model="form.deviceColor" class="colorInput" title="Colore dispositivo" :led="false" />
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
        <!-- la gestione delle reti la decide chi usa il modulo (finestra a parte o elenco nella pagina) -->
        <slot v-if="form.wifiNetworks" name="wifi" />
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

        <!-- assente nei firmware più vecchi; solo dove chi usa il modulo apre la schermata (non nel benvenuto) -->
        <div v-if="calibrate && hasCalibration(original)" class="calibrationBox">
          <button class="btn btn-outline-light btn-sm calibrationButton" type="button" :disabled="!calibrationStrips(original).length" @click="calibrate">
            Taratura colori
          </button>
          <small v-if="!calibrationStrips(original).length">Abilita e salva una striscia WS2811 o la matrice per tararne i colori.</small>
          <small v-else-if="stripsChanged">Le strisce modificate qui si potranno tarare dopo aver salvato.</small>
          <small v-else>Colori sbagliati (il giallo sembra arancione) o riavvii con i colori chiari? Sistemali guardando i LED.</small>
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
</template>

<script setup>
import { computed } from 'vue'
import PasswordInput from './PasswordInput.vue'
import GroupColorView from './GroupColorView.vue'
import ColorPicker from './ColorPicker.vue'
import { calibrationStrips, hasCalibration, usesPhysicalJoystick, usesWirelessJoystick } from '../models/SettingModel'

const props = defineProps({
  form: { type: Object, required: true },
  // valori letti dal dispositivo: per gli avvisi sulle modifiche
  original: { type: Object, required: true },
  // apre la taratura colori; assente: pulsante nascosto
  calibrate: { type: Function, default: null },
})

// strisce abilitate o pixel cambiati e non ancora salvati: la taratura usa quelle del dispositivo
const stripsChanged = computed(() => {
  const keys = ['enableStripWs2811Matrix', 'numLedWs2811Matrix', 'enableStripWs2811', 'numLedWs2811']
  return keys.some((k) => props.form.ledSettings[k] !== props.original.ledSettings?.[k])
})

const KNOWN_MODES = ['AP_MODE', 'WIFI_MODE', 'BLUETOOTH_MODE']

const physicalJoystick = computed(() => usesPhysicalJoystick(props.form))
const wirelessJoystick = computed(() => usesWirelessJoystick(props.form))

const modeWarning = computed(() => {
  if (props.form.communicationMode === props.original.communicationMode) return ''
  return 'Il dispositivo cambierà rete: dopo il riavvio ripeti la ricerca'
})
</script>

<style scoped src="./settingsModal.css"></style>
<style scoped>
.calibrationBox {
  display: flex;
  flex-direction: column;
  gap: 6px;
  margin: 12px 0 4px;
  text-align: left;
}
.calibrationButton {
  width: 100%;
}
.calibrationBox small {
  font-size: 12px;
  opacity: 0.8;
}
.colorInput {
  width: 60px;
  height: 32px;
  padding: 0;
  border: none;
  background: none;
}
</style>
