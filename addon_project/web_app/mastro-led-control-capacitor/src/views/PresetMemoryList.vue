<template>
  <p v-if="!entries.length" class="empty">Nessun preset in memoria.<br />Salvali dalla schermata Effetti di un MastroDevice.</p>

  <article v-for="e in entries" :key="e.name" class="entry" :class="{ open: opened === e.name }">
    <button class="summary" type="button" :aria-expanded="opened === e.name" @click="toggle(e.name)">
      <span class="texts">
        <span class="name">{{ e.name }}</span>
        <span v-if="e.initial" class="startBadge">Con effetto iniziale</span>
        <span class="info">{{ e.presets.length }} preset · {{ dateOf(e.savedAt) }}</span>
      </span>
      <svg class="chevron" viewBox="0 0 24 24"><path d="M6 9l6 6 6-6" /></svg>
    </button>

    <div v-if="opened === e.name" class="details">
      <div v-for="(row, i) in rowsOf(e)" :key="i" class="row-item" :class="{ start: row.start }">
        <span class="orb" :style="{ background: gradientOf(row.colors) }"></span>
        <span class="texts">
          <span class="effect">{{ effectLabel(row.effect) }}<small> · {{ row.deltaT }} ms</small></span>
          <span class="info">{{ row.where }}</span>
        </span>
      </div>

      <form v-if="action === 'rename'" class="ask" @submit.prevent="rename(e)">
        <input v-model="name" type="text" :maxlength="MEMORY_NAME_MAX" aria-label="Nuovo nome" autocomplete="off" autocorrect="off" spellcheck="false" />
        <p v-if="taken(e)" class="note">Esiste già un salvataggio con questo nome</p>
        <div class="two">
          <button class="secondary" type="button" @click="action = ''">Annulla</button>
          <button class="primary" type="submit" :disabled="!name.trim() || taken(e)">Rinomina</button>
        </div>
      </form>
      <div v-else-if="action === 'remove'" class="ask" role="alertdialog">
        <p class="question">Eliminare "{{ e.name }}" dalla memoria?</p>
        <div class="two">
          <button class="secondary" type="button" @click="action = ''">No</button>
          <button class="danger" type="button" @click="remove(e)">Elimina</button>
        </div>
      </div>
      <div v-else class="two">
        <button class="secondary" type="button" @click="startRename(e)">Rinomina</button>
        <button class="secondary red" type="button" @click="action = 'remove'">Elimina</button>
      </div>
    </div>
  </article>

  <p v-if="entries.length" class="hint">Per usarli apri gli Effetti di un MastroDevice e scegli "Carica da memoria".</p>
</template>

<script setup>
import { ref } from 'vue'
import PresetMemory, { MEMORY_NAME_MAX } from '../models/PresetMemory'
import { effectLabel, gradientOf } from '../models/PresetModel'

// Consultazione della memoria, senza un dispositivo: caricare si fa dalla schermata Effetti.
const emit = defineEmits(['changed'])

const entries = ref(PresetMemory.list())
const opened = ref(null)
const action = ref('')
const name = ref('')

const dateOf = (time) => new Date(time).toLocaleDateString('it-IT', { day: '2-digit', month: 'short', year: 'numeric' })
const rowsOf = (e) => [
  ...(e.initial ? [{ ...e.initial, start: true, where: 'Effetto iniziale' }] : []),
  ...e.presets.map((p) => ({ ...p, where: p.triggers.join(', ') || 'Nessun trigger' })),
]
const taken = (e) => PresetMemory.list().some((o) => o.name !== e.name && o.name.toLowerCase() === name.value.trim().toLowerCase())

function refresh() {
  entries.value = PresetMemory.list()
  action.value = ''
  emit('changed', entries.value.length)
}

function toggle(entry) {
  opened.value = opened.value === entry ? null : entry
  action.value = ''
}

function startRename(e) {
  name.value = e.name
  action.value = 'rename'
}

function rename(e) {
  if (!name.value.trim() || taken(e)) return
  PresetMemory.rename(e.name, name.value)
  opened.value = name.value.trim()
  refresh()
}

function remove(e) {
  PresetMemory.remove(e.name)
  opened.value = null
  refresh()
}
</script>

<style scoped>
.empty {
  margin: 0;
  padding: 30px 16px;
  border: 1.5px dashed #33414f;
  border-radius: 18px;
  color: #8fa0b4;
  line-height: 1.5;
  text-align: center;
}
.hint {
  margin: 4px 0 0;
  color: #8fa0b4;
  font-size: 13px;
  text-align: center;
}
.entry {
  margin-bottom: 10px;
  border: 1px solid #263241;
  border-radius: 16px;
  background: #1a232e;
}
.entry.open {
  border-color: #3a4d66;
}
.summary {
  display: flex;
  align-items: center;
  gap: 12px;
  width: 100%;
  padding: 14px 16px;
  border: 0;
  background: none;
  color: inherit;
  text-align: left;
}
.texts {
  flex: 1;
  min-width: 0;
  text-align: left;
}
.name,
.effect {
  display: block;
  font-size: 15px;
  font-weight: 700;
  overflow-wrap: anywhere;
}
.effect {
  font-size: 14px;
}
.effect small,
.info {
  color: #8fa0b4;
  font-size: 12px;
  font-weight: 400;
  overflow-wrap: anywhere;
}
.chevron {
  flex: none;
  width: 24px;
  height: 24px;
  fill: none;
  stroke: #7f8ea1;
  stroke-width: 2;
  stroke-linecap: round;
  stroke-linejoin: round;
  transition: transform 0.2s;
}
.open .chevron {
  transform: rotate(180deg);
}
.details {
  padding: 0 16px 14px;
}
.row-item {
  display: flex;
  align-items: center;
  gap: 12px;
  padding: 7px 0;
}
.startBadge {
  display: block;
  color: #8fa0b4;
  font-size: 12px;
}
.row-item.start {
  margin-bottom: 4px;
  border-bottom: 1px solid #263241;
}
.row-item.start .info {
  color: #cfe0f3;
}
.orb {
  flex: none;
  width: 28px;
  height: 28px;
  border: 2px solid #ffffff99;
  border-radius: 50%;
}
.two {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
  margin-top: 10px;
}
.two button {
  height: 44px;
  border: 0;
  border-radius: 12px;
  font-size: 15px;
  font-weight: 700;
}
.primary {
  background: #2f8cff;
  color: #fff;
}
.primary:disabled {
  opacity: 0.35;
}
.secondary {
  background: #2b3644;
  color: #dbe4ee;
}
.secondary.red {
  color: #ff8f8f;
}
.danger {
  background: #e5484d;
  color: #fff;
}
.ask {
  margin-top: 10px;
}
.ask input {
  width: 100%;
  height: 46px;
  padding: 0 14px;
  border: 1px solid #3a4656;
  border-radius: 12px;
  background: #0f161f;
  color: #f2f6fb;
  font-size: 16px;
}
.question {
  margin: 0;
  font-weight: 600;
  overflow-wrap: anywhere;
}
.note {
  margin: 8px 0 0;
  color: #ffd27a;
  font-size: 13px;
}
</style>
