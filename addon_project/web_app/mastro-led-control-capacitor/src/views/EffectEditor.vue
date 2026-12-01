<template>
  <div class="editor">
    <label class="line">
      <span class="caption">Effetto</span>
      <span class="selectBox">
        <select :value="config.effect" :class="{ missing: !info && !isNone }" @change="onEffect($event.target.value)">
          <option v-if="allowNone" :value="NO_EFFECT">{{ effectLabel(NO_EFFECT) }}</option>
          <option v-if="!info && !isNone" :value="config.effect" disabled>{{ effectLabel(config.effect) }} (non disponibile)</option>
          <option v-for="e in effects" :key="e.name" :value="e.name">{{ effectLabel(e.name) }}</option>
        </select>
        <svg viewBox="0 0 24 24" aria-hidden="true"><path d="M6 9l6 6 6-6" /></svg>
      </span>
    </label>

    <template v-if="!isNone">
      <div class="line">
        <span class="caption">Tempo</span>
        <span class="time">
          <input v-model.number="config.deltaT" class="range" type="range" :min="DELTA_MIN" :max="DELTA_MAX" step="1"
            aria-label="Tempo" :style="{ '--fill': fill }" />
          <input v-model.number="config.deltaT" class="number" type="number" inputmode="numeric" aria-label="Tempo in millisecondi" />
          <span class="unit">ms</span>
        </span>
      </div>

      <div class="line">
        <span class="caption">{{ maxColors > 1 ? 'Colori' : 'Colore' }}</span>
        <span class="colors">
          <label v-for="(c, i) in config.colors" :key="i" class="swatch" :style="{ background: toHex(c), boxShadow: `0 0 12px ${toHex(c)}66` }">
            <input type="color" :value="toHex(c)" :aria-label="`Colore ${i + 1}`" @input="config.colors[i] = fromHex($event.target.value)" />
          </label>
          <button v-if="config.colors.length < maxColors" class="round" type="button" aria-label="Aggiungi colore"
            @click="config.colors.push({ ...(config.colors.at(-1) ?? { r: 255, g: 255, b: 255 }) })">
            <svg viewBox="0 0 24 24"><path d="M12 5v14M5 12h14" /></svg>
          </button>
          <button v-if="config.colors.length > minColors" class="round" type="button" aria-label="Togli l'ultimo colore" @click="config.colors.pop()">
            <svg viewBox="0 0 24 24"><path d="M5 12h14" /></svg>
          </button>
        </span>
      </div>
    </template>

    <p v-if="warning" class="note">{{ warning }}</p>

    <div v-if="!isNone" class="actions">
      <button class="play" type="button" :disabled="!info || busy" @click="$emit('preview', true)">
        <svg viewBox="0 0 24 24"><path d="M7 4.5v15l12-7.5z" /></svg>{{ playing ? 'Riprova' : 'Prova' }}
      </button>
      <button class="stop" type="button" :disabled="!info || busy" @click="$emit('preview', false)">
        <svg viewBox="0 0 24 24"><rect x="6" y="6" width="12" height="12" rx="2" /></svg>Ferma
      </button>
    </div>
  </div>
</template>

<script setup>
import { computed } from 'vue'
import { DELTA_MAX, DELTA_MIN, effectLabel, effectWarning, fitColors, fromHex, NO_EFFECT, toHex } from '../models/PresetModel'

// Modifica direttamente l'oggetto ricevuto: è della copia locale di EffectsView.
const props = defineProps({
  config: { type: Object, required: true },
  effects: { type: Array, required: true },
  strips: { type: Object, required: true },
  allowNone: { type: Boolean, default: false },
  playing: { type: Boolean, default: false },
  busy: { type: Boolean, default: false },
})
defineEmits(['preview'])

const info = computed(() => props.effects.find((e) => e.name === props.config.effect))
const isNone = computed(() => props.config.effect === NO_EFFECT)
const minColors = computed(() => info.value?.minColorsNumber ?? 1)
const maxColors = computed(() => info.value?.maxColorsNumber ?? props.config.colors.length)
const warning = computed(() => effectWarning(props.config.effect, info.value, props.strips))
const fill = computed(() => {
  const part = (Number(props.config.deltaT) - DELTA_MIN) / (DELTA_MAX - DELTA_MIN)
  return `${Math.min(1, Math.max(0, part || 0)) * 100}%`
})

function onEffect(name) {
  props.config.effect = name
  fitColors(props.config.colors, info.value)
}
</script>

<style scoped>
.editor {
  display: flex;
  flex-direction: column;
  gap: 14px;
}
.line {
  display: grid;
  grid-template-columns: 64px minmax(0, 1fr);
  align-items: center;
  gap: 12px;
  margin: 0;
}
.caption {
  font-size: 13px;
  font-weight: 600;
  color: #a9b4c2;
  text-align: left;
}
.selectBox {
  position: relative;
  display: block;
}
.selectBox select {
  width: 100%;
  height: 44px;
  padding: 0 40px 0 14px;
  border: 1px solid #3a4656;
  border-radius: 12px;
  background: #0f161f;
  color: #f2f6fb;
  font-size: 15px;
  appearance: none;
}
.selectBox select.missing {
  border-color: #ff6b6b;
  color: #ff9a9a;
}
.selectBox svg {
  position: absolute;
  top: 12px;
  right: 12px;
  width: 20px;
  height: 20px;
  fill: none;
  stroke: #7f8ea1;
  stroke-width: 2;
  pointer-events: none;
}
.time {
  display: flex;
  align-items: center;
  gap: 10px;
}
.range {
  flex: 1;
  min-width: 0;
  height: 32px;
  margin: 0;
  background: none;
  appearance: none;
}
.range::-webkit-slider-runnable-track {
  height: 6px;
  border-radius: 3px;
  background: linear-gradient(90deg, #2f8cff var(--fill), #2b3644 var(--fill));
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
.number {
  width: 66px;
  height: 36px;
  border: 1px solid #3a4656;
  border-radius: 10px;
  background: #0f161f;
  color: #f2f6fb;
  font-size: 15px;
  text-align: center;
}
.unit {
  font-size: 13px;
  color: #7f8ea1;
}
.colors {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  gap: 10px;
}
.swatch {
  position: relative;
  width: 40px;
  height: 40px;
  margin: 0;
  border: 2px solid #ffffffcc;
  border-radius: 50%;
  overflow: hidden;
}
.swatch input {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  opacity: 0;
}
.round {
  width: 40px;
  height: 40px;
  padding: 9px;
  border: 1.5px dashed #56657a;
  border-radius: 50%;
  background: none;
  color: #a9b4c2;
}
.round svg {
  display: block;
  fill: none;
  stroke: currentColor;
  stroke-width: 2.2;
  stroke-linecap: round;
}
.note {
  margin: 0;
  padding: 9px 12px;
  border-radius: 10px;
  background: #ffc85718;
  color: #ffd27a;
  font-size: 13px;
  line-height: 1.35;
  text-align: left;
}
.actions {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
}
.actions button {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  height: 44px;
  border: 0;
  border-radius: 12px;
  font-size: 15px;
  font-weight: 600;
}
.actions svg {
  width: 18px;
  height: 18px;
  fill: currentColor;
}
.play {
  background: #1fae68;
  color: #fff;
}
.stop {
  background: #2b3644;
  color: #dbe4ee;
}
button:disabled {
  opacity: 0.4;
}
</style>
