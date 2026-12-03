<template>
  <!-- Limitatore di corrente di una striscia (taratura colori), spiegato per chi non conosce l'elettronica.
       Modifica direttamente "calibration". -->
  <div class="limiter">
    <label class="head">
      <input v-model="calibration.enableCurrentLimiter" type="checkbox" />
      <span>
        <span class="title">Proteggi l'alimentatore</span>
        <span class="sub">Limita la corrente usata dai LED</span>
      </span>
    </label>

    <p v-if="!calibration.enableCurrentLimiter" class="hint">
      Attivala se con i colori chiari (giallo, bianco) i LED cambiano tono, sfarfallano o il dispositivo si riavvia da solo.
    </p>

    <template v-else>
      <div class="question">Il tuo alimentatore da quanti ampere è?</div>
      <div class="chips">
        <button v-for="a in SUPPLY_AMPS" :key="a" type="button" class="chip" :class="{ active: chosenSupply === a }" @click="pickSupply(a)">
          {{ a }} A
        </button>
      </div>
      <p class="hint small">Lo trovi scritto sull'etichetta, ad esempio "5V 3A". Usiamo l'80%, per stare tranquilli.</p>

      <div class="valueRow">
        <span class="value">{{ formatAmps(value) }}</span>
        <span class="valueLabel">massimo per i LED</span>
      </div>
      <input v-model.number="value" class="range" type="range" :min="range.min" :max="range.max" :step="CURRENT_LIMIT_STEP_MA"
        aria-label="Corrente massima per i LED" :style="{ '--fill': fill }" />
      <div class="scale">
        <span>{{ formatAmps(range.min) }}<br />più debole</span>
        <span>{{ formatAmps(range.max) }}<br />più luminoso</span>
      </div>

      <p class="status" :class="{ off: neverLimits }">
        <template v-if="neverLimits">
          Con {{ pixels }} LED tutti bianchi servono circa {{ formatAmps(fullWhite) }}: con questo valore la protezione non interviene mai.
        </template>
        <template v-else>
          Quando i LED chiedono più di {{ formatAmps(value) }}, la luminosità cala da sola. I colori restano giusti.
        </template>
      </p>
      <ul class="tips">
        <li><b>Colori sbagliati o riavvii?</b> Sposta lo slider a sinistra.</li>
        <li><b>Luci troppo deboli?</b> Spostalo a destra, ma senza superare l'alimentatore.</li>
      </ul>
    </template>
  </div>
</template>

<script setup>
import { computed, watch } from 'vue'
import { CURRENT_LIMIT_STEP_MA, currentLimitRange, formatAmps, fullWhiteCurrentMa } from '../models/SettingModel'

const props = defineProps({
  calibration: { type: Object, required: true },
  pixels: { type: Number, required: true },
})

const SUPPLY_AMPS = [1, 2, 3, 5, 10]
// margine: si usa l'80% della corrente dell'alimentatore
const SUPPLY_MARGIN = 0.8

const range = computed(() => currentLimitRange(props.pixels))
const fullWhite = computed(() => fullWhiteCurrentMa(props.pixels))

const clamp = (ma) => Math.min(range.value.max, Math.max(range.value.min, ma))
const roundStep = (ma) => Math.round(ma / CURRENT_LIMIT_STEP_MA) * CURRENT_LIMIT_STEP_MA

const value = computed({
  get: () => clamp(Number.isInteger(props.calibration.maxCurrentMa) ? props.calibration.maxCurrentMa : range.value.min),
  set: (ma) => { props.calibration.maxCurrentMa = clamp(roundStep(ma)) },
})

const neverLimits = computed(() => value.value >= fullWhite.value)
const fill = computed(() => `${((value.value - range.value.min) / (range.value.max - range.value.min)) * 100}%`)

// pulsante evidenziato se il valore è proprio l'80% di quell'alimentatore
const supplyValue = (a) => clamp(roundStep(a * 1000 * SUPPLY_MARGIN))
const chosenSupply = computed(() => SUPPLY_AMPS.find((a) => supplyValue(a) === props.calibration.maxCurrentMa) ?? null)
const pickSupply = (a) => { props.calibration.maxCurrentMa = supplyValue(a) }

// cambiando i pixel delle strisce il valore resta dentro i limiti consentiti
watch([range, () => props.calibration.enableCurrentLimiter], () => {
  if (props.calibration.enableCurrentLimiter && props.calibration.maxCurrentMa !== value.value) props.calibration.maxCurrentMa = value.value
}, { immediate: true })
</script>

<style scoped>
.limiter {
  margin: 12px 0 4px;
  padding: 12px;
  border: 1px solid rgba(127, 140, 160, 0.35);
  border-radius: 12px;
  text-align: left;
}
.head {
  display: flex;
  align-items: center;
  gap: 12px;
  margin: 0;
  cursor: pointer;
}
.head input {
  flex: none;
  width: 26px;
  height: 26px;
  margin: 0;
}
.title {
  display: block;
  font-size: 15px;
  font-weight: 600;
}
.sub {
  display: block;
  font-size: 12px;
  opacity: 0.7;
}
.hint {
  margin: 8px 0 0;
  font-size: 12.5px;
  opacity: 0.8;
}
.hint.small {
  font-size: 11.5px;
}
.question {
  margin-top: 12px;
  font-size: 13px;
  font-weight: 600;
}
.chips {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-top: 6px;
}
.chip {
  min-width: 52px;
  padding: 6px 10px;
  border: 1px solid rgba(127, 140, 160, 0.5);
  border-radius: 999px;
  background: none;
  color: inherit;
  font-size: 13px;
}
.chip.active {
  border-color: #2f8cff;
  background: #2f8cff;
  color: #fff;
}
.valueRow {
  display: flex;
  align-items: baseline;
  gap: 8px;
  margin-top: 14px;
}
.value {
  font-size: 22px;
  font-weight: 700;
  color: #2f8cff;
}
.valueLabel {
  font-size: 12px;
  opacity: 0.75;
}
.range {
  width: 100%;
  height: 32px;
  margin: 0;
  background: none;
  appearance: none;
}
.range::-webkit-slider-runnable-track {
  height: 6px;
  border-radius: 3px;
  background: linear-gradient(90deg, #2f8cff var(--fill), rgba(127, 140, 160, 0.35) var(--fill));
}
.range::-webkit-slider-thumb {
  width: 22px;
  height: 22px;
  margin-top: -8px;
  border: 3px solid #fff;
  border-radius: 50%;
  background: #2f8cff;
  appearance: none;
}
.scale {
  display: flex;
  justify-content: space-between;
  font-size: 11px;
  line-height: 1.25;
  opacity: 0.7;
}
.scale span:last-child {
  text-align: right;
}
.status {
  margin: 10px 0 0;
  padding: 8px 10px;
  border-radius: 8px;
  background: rgba(47, 140, 255, 0.12);
  font-size: 12.5px;
}
.status.off {
  background: rgba(255, 193, 7, 0.15);
}
.tips {
  margin: 8px 0 0;
  padding-left: 18px;
  font-size: 12px;
  opacity: 0.85;
}
</style>
