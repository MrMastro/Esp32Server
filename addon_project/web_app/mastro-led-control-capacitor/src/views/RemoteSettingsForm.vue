<template>
  <!-- Campi delle impostazioni di un MastroRemote (main_settings, joystick, wireless): usati dalla finestra
       delle impostazioni e dalla procedura via USB. Modifica direttamente l'oggetto "form" ricevuto. -->
  <div v-for="card in REMOTE_CARDS" :key="card.title" class="card" style="margin: 10px 0; min-width: initial; max-width: initial;">
    <h2>{{ card.title }}</h2>
    <div class="card-body">
      <div v-for="group in card.groups" :key="group.title" class="d-flex flex-column" style="margin: 10px 0;">
        <h4>{{ group.title }}</h4>
        <!-- la gestione delle reti la decide chi usa il modulo (finestra a parte o elenco nella pagina) -->
        <slot v-if="group.wifiNetworks && form.main_settings.wifiNetworks" name="wifi" />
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
            <input v-else-if="f.type === 'color'" :id="id(f)" :value="form[f.section][f.key]" type="color" class="colorInput"
              @input="form[f.section][f.key] = $event.target.value.toUpperCase()" />
            <PasswordInput v-else-if="f.type === 'password'" :id="id(f)" v-model="form[f.section][f.key]" :maxlength="f.maxLength" />
            <input v-else :id="id(f)" v-model="form[f.section][f.key]" :type="f.type" :maxlength="f.maxLength" />
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import PasswordInput from './PasswordInput.vue'
import { isRemoteFieldDisabled, REMOTE_CARDS } from '../models/RemoteSettingModel'

const props = defineProps({ form: { type: Object, required: true } })

const id = (f) => `remote-${f.section}-${f.key}`

// I campi con la singola rete servono solo ai firmware senza la lista; il colore solo a quelli che lo hanno.
const fieldsOf = (group) => (group.wifiNetworks && props.form.main_settings.wifiNetworks ? [] : group.fields)
  .filter((f) => f.type !== 'color' || props.form[f.section][f.key] !== undefined)

const isDisabled = (f) => isRemoteFieldDisabled(props.form, f)
</script>

<style scoped src="./settingsModal.css"></style>
<style scoped>
.colorInput {
  width: 60px;
  height: 32px;
  padding: 0;
  border: none;
  background: none;
}
.fieldHint {
  display: block;
  font-size: 11px;
  line-height: 1.2;
  opacity: 0.7;
}
</style>
