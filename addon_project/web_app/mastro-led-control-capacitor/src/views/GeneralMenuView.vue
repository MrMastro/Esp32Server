<template>
  <div ref="modalRef" class="modal fade" role="dialog" tabindex="-1" aria-label="Impostazioni">
    <div class="modal-dialog modal-dialog-centered modal-dialog-scrollable" role="document">
      <div class="modal-content box">
        <header class="bar">
          <button v-if="page !== 'menu'" class="icon back" type="button" aria-label="Torna al menu" @click="page = 'menu'">
            <svg viewBox="0 0 24 24"><path d="M15 5l-7 7 7 7" /></svg>
          </button>
          <h1>{{ TITLES[page] }}</h1>
          <button class="icon close" type="button" aria-label="Chiudi" @click="hide">
            <svg viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18" /></svg>
          </button>
        </header>

        <div class="content modal-body">
          <nav v-if="page === 'menu'" class="items">
            <button v-for="item in items" :key="item.page" class="item" type="button" :data-page="item.page" @click="item.action ? item.action() : (page = item.page)">
              <span class="badge" :style="{ background: item.color }"><svg viewBox="0 0 24 24"><path :d="item.icon" /></svg></span>
              <span class="texts"><b>{{ TITLES[item.page] }}</b><small>{{ item.text }}</small></span>
              <svg class="go" viewBox="0 0 24 24"><path d="M9 6l6 6-6 6" /></svg>
            </button>
          </nav>

          <PresetMemoryList v-else-if="page === 'memory'" @changed="memoryCount = $event" />

          <dl v-else class="info">
            <div v-for="[label, value] in info" :key="label"><dt>{{ label }}</dt><dd>{{ value }}</dd></div>
          </dl>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { computed, onBeforeUnmount, onMounted, ref } from 'vue'
import { App } from '@capacitor/app'
import { Capacitor } from '@capacitor/core'
import { Modal } from 'bootstrap'
import PresetMemoryList from './PresetMemoryList.vue'
import { colorPickerOpen } from '../utils/ColorPickerState'
import PresetMemory from '../models/PresetMemory'
import { ConnectionInfo, isRemote } from '../models/Esp32Model'
import { version } from '../../package.json'

// Impostazioni generali dell'app: un menu, e le sue pagine nella stessa finestra.
const props = defineProps({ connections: { type: Array, default: () => [] } })

const TITLES = { menu: 'Impostazioni', add: 'Configura dispositivo via USB', memory: 'Preset in memoria', info: 'Info' }

// 'add-device': apre la procedura di benvenuto (prima configurazione via cavo USB)
const emit = defineEmits(['add-device'])

const modalRef = ref(null)
let modalInstance = null
let backListener = null

const page = ref('menu')
const memoryCount = ref(0)
const app = ref({ name: 'LedEspert', id: '', version, build: '' })

const items = computed(() => [
  { page: 'add', color: '#f0a020', text: 'Prima configurazione o modifica delle impostazioni tramite cavo USB', icon: 'M12 5v14M5 12h14',
    action: async () => { await hide(); emit('add-device') } },
  { page: 'memory', color: '#2f8cff', text: memoryCount.value === 1 ? '1 salvataggio sul telefono' : `${memoryCount.value} salvataggi sul telefono`,
    icon: 'M12 3l1.9 5.6L19.5 10l-5.6 1.9L12 17.5l-1.9-5.6L4.5 10l5.6-1.4zM19 16v4M17 18h4' },
  { page: 'info', color: '#1fae68', text: `Versione ${app.value.version}`, icon: 'M12 3a9 9 0 1 0 0 18a9 9 0 0 0 0-18M12 11v5.5M12 7.5v.1' },
])

const summary = (list) => (list.length ? `${list.length}, online ${list.filter((d) => d.connectionState === ConnectionInfo.ONLINE).length}` : 'nessuno')
const info = computed(() => {
  const agent = navigator.userAgent
  const remotes = props.connections.filter(isRemote)
  const devices = props.connections.filter((d) => !isRemote(d))
  return [
    ['App', 'Mastro Connecting 2'],
    ['Versione', app.value.version + (app.value.build ? ` (${app.value.build})` : '')],
    ['Tipo', app.value.id.endsWith('.debug') ? 'debug' : Capacitor.isNativePlatform() ? 'release' : 'browser'],
    ['Android', /Android ([\d.]+)/.exec(agent)?.[1] ?? '-'],
    ['WebView', /Chrome\/([\d.]+)/.exec(agent)?.[1] ?? '-'],
    ['MastroDevice noti', summary(devices)],
    ['MastroRemote noti', summary(remotes)],
    ['Preset in memoria', String(memoryCount.value)],
  ]
})

// Tasto Indietro di Android: dalle pagine al menu, dal menu chiude.
function onBack() {
  if (colorPickerOpen.value) return // si chiude il picker
  if (page.value === 'menu') hide()
  else page.value = 'menu'
}

function show() {
  page.value = 'menu'
  memoryCount.value = PresetMemory.list().length
  if (Capacitor.isNativePlatform()) {
    App.getInfo().then((i) => { app.value = i })
    backListener ??= App.addListener('backButton', onBack)
  }
  modalInstance?.show()
}

// Si risolve a transizione finita, così la modale successiva non si sovrappone.
function hide() {
  modalInstance?.hide()
  return new Promise((resolve) => setTimeout(resolve, 350))
}

onMounted(() => {
  modalInstance = new Modal(modalRef.value)
  // anche toccando fuori dalla finestra
  modalRef.value.addEventListener('hidden.bs.modal', () => {
    backListener?.then((l) => l.remove())
    backListener = null
  })
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

defineExpose({ show, hide })
</script>

<style scoped>
.box {
  border: 1px solid #263241;
  border-radius: 24px;
  background: #121a24;
  color: #f2f6fb;
  overflow: hidden;
}
.bar {
  flex: none;
  display: flex;
  align-items: center;
  gap: 12px;
  padding: 14px 14px 14px 18px;
  border-bottom: 1px solid #243143;
  background: #172130;
}
.bar h1 {
  flex: 1;
  margin: 0;
  font-size: 20px;
  text-align: left;
}
svg {
  fill: none;
  stroke: currentColor;
  stroke-width: 2;
  stroke-linecap: round;
  stroke-linejoin: round;
}
.icon {
  flex: none;
  width: 40px;
  height: 40px;
  padding: 9px;
  border: 0;
  border-radius: 12px;
  background: #223045;
  color: #dbe4ee;
}
.icon svg {
  display: block;
}
.back {
  margin-left: -4px;
}
.content {
  padding: 16px;
}
.items {
  display: grid;
  gap: 10px;
}
.item {
  display: flex;
  align-items: center;
  gap: 14px;
  width: 100%;
  padding: 14px;
  border: 1px solid #263241;
  border-radius: 18px;
  background: #1a232e;
  color: inherit;
  text-align: left;
}
.item:active {
  background: #223045;
}
.badge {
  flex: none;
  display: flex;
  width: 46px;
  height: 46px;
  padding: 11px;
  border-radius: 14px;
  color: #fff;
}
.texts {
  flex: 1;
  min-width: 0;
}
.texts b {
  display: block;
  font-size: 16px;
}
.texts small {
  color: #8fa0b4;
}
.go {
  flex: none;
  width: 22px;
  height: 22px;
  color: #7f8ea1;
}
.info {
  margin: 0;
  border: 1px solid #263241;
  border-radius: 18px;
  background: #1a232e;
}
.info > div {
  display: flex;
  justify-content: space-between;
  gap: 16px;
  padding: 13px 16px;
}
.info > div + div {
  border-top: 1px solid #263241;
}
.info dt {
  flex: none;
  color: #a9b4c2;
  font-weight: 500;
}
.info dd {
  min-width: 0;
  margin: 0;
  font-weight: 600;
  text-align: right;
  overflow-wrap: anywhere;
}
</style>
