<template>
  <div class="shade" @click.self="$emit('close')">
    <div class="sheet" role="dialog" :aria-label="title">
      <div class="top">
        <h3>{{ title }}</h3>
        <button class="x" type="button" aria-label="Chiudi" @click="$emit('close')"><svg viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18" /></svg></button>
      </div>

      <!-- salvataggio -->
      <div v-if="saving" ref="listRef" class="list">
        <p class="lead">{{ saving.presets.length === 1 ? '1 preset' : `${saving.presets.length} preset` }}{{ saving.initial ? ' e l\'effetto iniziale' : '' }}, sul telefono</p>

        <form class="save" @submit.prevent="onSave">
          <div class="label">Nuovo salvataggio</div>
          <input ref="nameRef" v-model="name" type="text" :maxlength="MEMORY_NAME_MAX" placeholder="Nome" aria-label="Nome" autocomplete="off"
            autocorrect="off" spellcheck="false" @input="overwriting = null" />
          <p v-if="existing && overwriting !== existing" class="note">Nome già in uso</p>
          <div v-if="fromInput" class="ask" role="alertdialog">
            <span>Sovrascrivere "{{ overwriting }}"?</span>
            <div>
              <button class="secondary" type="button" @click="overwriting = null">No</button>
              <button class="danger" type="button" @click="save(overwriting)">Sovrascrivi</button>
            </div>
          </div>
          <button v-else class="primary" type="submit" :disabled="!name.trim()">Salva in memoria</button>
        </form>
        <p v-if="error" class="note error">{{ error }}</p>

        <template v-if="entries.length">
          <div class="label">Oppure sovrascrivi un salvataggio</div>
          <article v-for="e in entries" :key="e.name" class="entry" :class="{ open: overwriting === e.name && !fromInput }">
            <button class="summary" type="button" @click="choose(e.name)">
              <span class="orbs"><i v-for="(p, i) in e.presets.slice(0, 3)" :key="i" :style="{ background: gradientOf(p.colors) }"></i></span>
              <span class="texts">
                <span class="name">{{ e.name }}</span>
                <span v-if="e.initial" class="startBadge">Con effetto iniziale</span>
                <span class="info">{{ e.presets.length }} preset · {{ dateOf(e.savedAt) }}</span>
              </span>
            </button>
            <div v-if="overwriting === e.name && !fromInput" class="details ask" role="alertdialog">
              <span>Sovrascrivere "{{ e.name }}"?</span>
              <div>
                <button class="secondary" type="button" @click="overwriting = null">No</button>
                <button class="danger" type="button" @click="save(e.name)">Sovrascrivi</button>
              </div>
            </div>
          </article>
        </template>
      </div>

      <!-- elenco -->
      <div v-else class="list">
        <p v-if="!entries.length" class="empty">Nessun preset in memoria.<br />Usa "Salva in memoria" per aggiungerne.</p>
        <article v-for="e in entries" :key="e.name" class="entry" :class="{ open: opened === e.name }">
          <button class="summary" type="button" :aria-expanded="opened === e.name" @click="toggle(e.name)">
            <span class="orbs"><i v-for="(p, i) in e.presets.slice(0, 3)" :key="i" :style="{ background: gradientOf(p.colors) }"></i></span>
            <span class="texts">
              <span class="name">{{ e.name }}</span>
              <span v-if="e.initial" class="startBadge">Con effetto iniziale</span>
              <span class="info">{{ e.presets.length }} preset · {{ dateOf(e.savedAt) }}</span>
            </span>
            <svg class="chevron" viewBox="0 0 24 24"><path d="M6 9l6 6 6-6" /></svg>
          </button>

          <div v-if="opened === e.name" class="details">
            <div class="effects">
              <span v-for="(p, i) in e.presets" :key="i"><i :style="{ background: gradientOf(p.colors) }"></i>{{ effectLabel(p.effect) }}</span>
            </div>
            <label v-if="e.initial" class="check">
              <input v-model="withInitial" type="checkbox" /> Carica anche l'effetto iniziale ({{ effectLabel(e.initial.effect) }})
            </label>
            <div v-if="asking" class="ask" role="alertdialog">
              <span>{{ asking === 'remove' ? `Eliminare "${e.name}" dalla memoria?` : `Sostituire i ${count} preset della schermata?` }}</span>
              <div>
                <button class="secondary" type="button" @click="asking = ''">No</button>
                <button :class="asking === 'remove' ? 'danger' : 'primary'" type="button" @click="confirm(e)">{{ asking === 'remove' ? 'Elimina' : 'Sostituisci' }}</button>
              </div>
            </div>
            <template v-else>
              <div class="two">
                <button class="primary" type="button" @click="load(e, false)">Aggiungi</button>
                <button class="secondary" type="button" @click="count ? (asking = 'replace') : load(e, true)">Sostituisci</button>
              </div>
              <button class="link" type="button" @click="asking = 'remove'">Elimina dalla memoria</button>
            </template>
          </div>
        </article>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, nextTick, onMounted, ref, watch } from 'vue'
import PresetMemory, { MEMORY_NAME_MAX, sameName } from '../models/PresetMemory'
import { effectLabel, gradientOf } from '../models/PresetModel'

// saving: { name, presets, initial? } da salvare; assente = elenco da cui caricare.
// Caricare modifica solo la schermata: sul dispositivo si scrive con il suo Salva.
const props = defineProps({
  saving: { type: Object, default: null },
  count: { type: Number, default: 0 },
})
const emit = defineEmits(['close', 'saved', 'load'])

const title = computed(() => (props.saving ? 'Salva in memoria' : 'Preset in memoria'))
const nameRef = ref(null)
const listRef = ref(null)
const name = ref(props.saving?.name.slice(0, MEMORY_NAME_MAX) ?? '')
const error = ref('')
const entries = ref(PresetMemory.list())
const opened = ref(null)
const asking = ref('')
const withInitial = ref(false)

// Salvare sopra un set esistente chiede sempre conferma, sia scrivendone il nome sia toccandolo.
const overwriting = ref(null)
const fromInput = ref(false)
const existing = computed(() => entries.value.find((e) => sameName(e.name, name.value))?.name ?? null)

async function choose(entry) {
  fromInput.value = false
  overwriting.value = overwriting.value === entry ? null : entry
  // in fondo all'elenco la domanda resterebbe nascosta
  await nextTick()
  listRef.value?.querySelector('.entry .ask')?.scrollIntoView({ block: 'nearest', behavior: 'smooth' })
}
const dateOf = (time) => new Date(time).toLocaleDateString('it-IT', { day: '2-digit', month: 'short', year: 'numeric' })

function onSave() {
  if (!name.value.trim()) return
  if (!existing.value) return save(name.value.trim())
  overwriting.value = existing.value
  fromInput.value = true
}

function save(target) {
  try {
    PresetMemory.save(target, props.saving.presets, props.saving.initial)
  } catch (e) {
    console.error(e)
    error.value = 'Memoria del telefono piena: elimina qualche preset salvato'
    return
  }
  emit('saved', target)
}

function toggle(entry) {
  opened.value = opened.value === entry ? null : entry
  asking.value = ''
  withInitial.value = true // l'effetto iniziale, se c'è, si carica salvo toglierne la spunta
}

const load = (entry, replace) => emit('load', { entry, replace, initial: withInitial.value ? entry.initial : null })

function confirm(entry) {
  if (asking.value === 'replace') return load(entry, true)
  PresetMemory.remove(entry.name)
  entries.value = PresetMemory.list()
  toggle(null)
}

watch(overwriting, (entry) => { if (!entry) fromInput.value = false })
onMounted(() => nameRef.value?.select())
</script>

<style scoped>
.shade {
  position: absolute;
  inset: 0;
  z-index: 5;
  display: flex;
  align-items: flex-end;
  background: #060a10b3;
}
.sheet {
  display: flex;
  flex-direction: column;
  width: 100%;
  max-width: 600px;
  max-height: 88%;
  margin: 0 auto;
  padding: 8px 16px calc(18px + env(safe-area-inset-bottom));
  border-radius: 24px 24px 0 0;
  background: #172130;
  box-shadow: 0 -12px 40px #0008;
  animation: up 0.2s ease-out;
}
@keyframes up {
  from { transform: translateY(40px); opacity: 0; }
  to { transform: none; opacity: 1; }
}
.top {
  flex: none;
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 8px 0 12px;
}
h3 {
  margin: 0;
  font-size: 18px;
  font-weight: 700;
}
svg {
  fill: none;
  stroke: currentColor;
  stroke-width: 2;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.x {
  width: 38px;
  height: 38px;
  padding: 9px;
  border: 0;
  border-radius: 12px;
  background: #223045;
  color: #dbe4ee;
}
.x svg {
  display: block;
}
.lead,
.note {
  margin: 0 0 12px;
  color: #a9b4c2;
  font-size: 14px;
  text-align: left;
}
.note {
  color: #ffd27a;
}
.note.error {
  color: #ffb3b3;
}
.save {
  margin-bottom: 18px;
}
.label {
  margin-bottom: 8px;
  color: #a9b4c2;
  font-size: 13px;
  font-weight: 600;
  text-align: left !important;
}
.save input {
  width: 100%;
  height: 48px;
  margin-bottom: 12px;
  padding: 0 14px;
  border: 1px solid #3a4656;
  border-radius: 12px;
  background: #0f161f;
  color: #f2f6fb;
  font-size: 16px;
}
.primary,
.secondary,
.danger {
  width: 100%;
  height: 46px;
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
.danger {
  background: #e5484d;
  color: #fff;
}
.list {
  min-height: 0;
  overflow-y: auto;
  overscroll-behavior: contain;
}
.empty {
  margin: 0;
  padding: 30px 16px;
  border: 1.5px dashed #33414f;
  border-radius: 18px;
  color: #8fa0b4;
  line-height: 1.5;
  text-align: center;
}
.entry {
  margin-bottom: 10px;
  border: 1px solid #263241;
  border-radius: 16px;
  background: #1c2735;
}
.entry.open {
  border-color: #3a4d66;
}
.summary {
  display: flex;
  align-items: center;
  gap: 12px;
  width: 100%;
  padding: 12px 14px;
  border: 0;
  background: none;
  color: inherit;
  text-align: left;
}
.orbs {
  flex: none;
  display: flex;
  min-width: 28px;
}
.orbs i,
.effects i {
  width: 28px;
  height: 28px;
  border: 2px solid #1c2735;
  border-radius: 50%;
}
.orbs i + i {
  margin-left: -12px;
}
.texts {
  flex: 1;
  min-width: 0;
}
.name {
  display: block;
  font-size: 15px;
  font-weight: 700;
  overflow-wrap: anywhere;
}
.info {
  color: #8fa0b4;
  font-size: 12px;
}
.chevron {
  flex: none;
  width: 24px;
  height: 24px;
  color: #7f8ea1;
  transition: transform 0.2s;
}
.open .chevron {
  transform: rotate(180deg);
}
.details {
  padding: 0 14px 12px;
}
.effects {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-bottom: 12px;
}
.effects span {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 3px 10px 3px 4px;
  border-radius: 999px;
  background: #2b3a4e;
  color: #cfe0f3;
  font-size: 12px;
}
.effects i {
  width: 16px;
  height: 16px;
  border-color: #ffffff88;
}
.startBadge {
  display: block;
  color: #8fa0b4;
  font-size: 12px;
}
.check {
  display: flex;
  align-items: center;
  gap: 10px;
  margin-bottom: 12px;
  font-size: 14px;
  text-align: left;
}
.check input {
  flex: none;
  width: 22px;
  height: 22px;
  accent-color: #2f8cff;
}
.two,
.ask > div {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 10px;
}
.ask > span {
  display: block;
  margin-bottom: 10px;
  font-weight: 600;
  overflow-wrap: anywhere;
}
.link {
  width: 100%;
  height: 40px;
  margin-top: 4px;
  border: 0;
  background: none;
  color: #ff8f8f;
  font-size: 14px;
}
</style>
