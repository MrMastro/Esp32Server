<template>
  <div class="picker">
    <div class="switch" role="tablist">
      <button type="button" role="tab" :aria-selected="!button" :class="{ on: !button }" @click="button = false">Normale</button>
      <button type="button" role="tab" :aria-selected="button" :class="{ on: button }" @click="button = true">Con pulsante</button>
    </div>

    <div class="pad" :class="{ button }">
      <button v-for="d in DIRECTIONS" :key="d.id" type="button" class="key" :class="stateOf(idOf(d))" :data-trigger="idOf(d)"
        :aria-label="d.label + (button ? ' con pulsante' : '')" :aria-pressed="mine(idOf(d))" @click="pick(idOf(d))">
        <svg v-if="d.rotation !== null" viewBox="0 0 24 24" :style="{ transform: `rotate(${d.rotation}deg)` }"><path d="M12 19V5M6 11l6-6 6 6" /></svg>
        <span v-else class="dot"></span>
      </button>
    </div>

    <div class="title">Comandi</div>
    <div class="commands">
      <button v-for="k in COMMANDS" :key="k" type="button" class="key" :class="stateOf(k)" :data-trigger="k" :aria-pressed="mine(k)" @click="pick(k)">{{ k }}</button>
    </div>

    <div class="legend">
      <span><i class="mine"></i>questo preset</span>
      <span><i class="other"></i>altro preset</span>
      <span><i></i>libero</span>
    </div>

    <div v-if="asking" class="ask" role="alertdialog">
      <span><b>{{ asking.trigger }}</b> è di <b>{{ asking.owner }}</b>. Spostarlo qui?</span>
      <div>
        <button type="button" class="no" @click="asking = null">No</button>
        <button type="button" class="yes" @click="move">Sposta</button>
      </div>
    </div>
  </div>
</template>

<script setup>
import { ref } from 'vue'
import { BUTTON_SUFFIX, COMMANDS, DIRECTIONS, effectLabel } from '../models/PresetModel'

// Un trigger sta in un solo preset: sceglierne uno occupato chiede se spostarlo.
const props = defineProps({
  preset: { type: Object, required: true },
  presets: { type: Array, required: true },
})

const button = ref(false)
const asking = ref(null)

const idOf = (d) => (button.value ? d.id + BUTTON_SUFFIX : d.id)
const mine = (t) => props.preset.triggers.includes(t)
const ownerOf = (t) => props.presets.find((p) => p !== props.preset && p.triggers.includes(t))
const stateOf = (t) => (mine(t) ? 'mine' : ownerOf(t) ? 'other' : '')
const remove = (preset, t) => preset.triggers.splice(preset.triggers.indexOf(t), 1)

function pick(t) {
  asking.value = null
  if (mine(t)) return remove(props.preset, t)
  const owner = ownerOf(t)
  if (owner) asking.value = { trigger: t, owner: effectLabel(owner.effect) }
  else props.preset.triggers.push(t)
}

function move() {
  const t = asking.value.trigger
  const owner = ownerOf(t)
  if (owner) remove(owner, t)
  props.preset.triggers.push(t)
  asking.value = null
}
</script>

<style scoped>
.picker {
  padding: 14px;
  border-radius: 14px;
  background: #0f161f;
}
.switch {
  display: grid;
  grid-template-columns: 1fr 1fr;
  padding: 4px;
  border-radius: 12px;
  background: #1a232e;
}
.switch button {
  height: 36px;
  border: 0;
  border-radius: 9px;
  background: none;
  color: #a9b4c2;
  font-size: 14px;
  font-weight: 600;
}
.switch button.on {
  background: #2f8cff;
  color: #fff;
}
.pad {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 8px;
  width: 100%;
  max-width: 228px;
  margin: 14px auto;
  padding: 12px;
  border: 1px solid #263241;
  border-radius: 24px;
  background: radial-gradient(circle at 50% 40%, #1d2835, #131b25);
}
.pad.button {
  border-color: #2f8cff88;
  box-shadow: 0 0 18px #2f8cff22;
}
.key {
  display: flex;
  align-items: center;
  justify-content: center;
  height: 44px;
  padding: 0;
  border: 1.5px solid #2f3d4e;
  border-radius: 12px;
  background: #1a232e;
  color: #8fa0b4;
  font-size: 13px;
  font-weight: 600;
}
.pad .key {
  height: 58px;
  border-radius: 14px;
}
.key svg {
  width: 26px;
  height: 26px;
  fill: none;
  stroke: currentColor;
  stroke-width: 2.4;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.dot {
  width: 18px;
  height: 18px;
  border-radius: 50%;
  background: currentColor;
}
.key.mine {
  border-color: #25c878;
  background: #1fae68;
  color: #fff;
}
.key.other {
  border-color: #b98a2c;
  background: #ffc8571c;
  color: #ffd27a;
}
.title {
  margin-bottom: 8px;
  font-size: 13px;
  font-weight: 600;
  color: #a9b4c2;
  text-align: left !important;
}
.commands {
  display: grid;
  grid-template-columns: repeat(6, 1fr);
  gap: 6px;
}
.commands .key {
  height: 40px;
  border-radius: 10px;
}
.legend {
  display: flex;
  flex-wrap: wrap;
  justify-content: center;
  gap: 6px 14px;
  margin-top: 12px;
  font-size: 12px;
  color: #8fa0b4;
}
.legend span {
  display: inline-flex;
  align-items: center;
  gap: 6px;
}
.legend i {
  width: 12px;
  height: 12px;
  border: 1.5px solid #2f3d4e;
  border-radius: 4px;
  background: #1a232e;
}
.legend .mine {
  border-color: #25c878;
  background: #1fae68;
}
.legend .other {
  border-color: #b98a2c;
  background: #ffc8571c;
}
.ask {
  margin-top: 12px;
  padding: 12px;
  border: 1px solid #b98a2c;
  border-radius: 12px;
  background: #ffc8571c;
  color: #ffe2a8;
  font-size: 14px;
  line-height: 1.35;
  text-align: left !important;
}
.ask > div {
  display: flex;
  justify-content: flex-end;
  gap: 8px;
  margin-top: 10px;
}
.ask button {
  height: 36px;
  padding: 0 16px;
  border: 0;
  border-radius: 10px;
  font-weight: 600;
}
.no {
  background: #2b3644;
  color: #dbe4ee;
}
.yes {
  background: #ffc857;
  color: #2b1f00;
}
</style>
