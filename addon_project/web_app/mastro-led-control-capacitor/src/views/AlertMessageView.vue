<template>
  <div ref="modalRef" id="AlertModalContainer" class="modal fade" role="dialog" tabindex="-1">
    <div class="modal-dialog modal-dialog-centered" role="document">
      <div class="modal-content">
        <div class="modal-header">
          <h4 class="modal-title">{{ title }}</h4>
          <button class="btn-close" type="button" aria-label="Chiudi" data-bs-dismiss="modal"></button>
        </div>
        <div class="modal-body">
          <p v-if="message" class="mb-0">{{ message }}</p>
          <ul v-if="items.length" class="list-unstyled mb-0 text-start">
            <li v-for="(item, index) in items" :key="index" class="resultRow d-flex align-items-start">
              <span class="resultIcon" :class="item.ok ? 'bg-success' : 'bg-danger'" aria-hidden="true">{{ item.ok ? '✓' : '✕' }}</span>
              <div class="resultText">
                <div class="fw-bold">{{ item.name }}</div>
                <div class="small">{{ item.text }}</div>
              </div>
            </li>
          </ul>
        </div>
        <div class="modal-footer">
          <button class="btn btn-light" type="button" data-bs-dismiss="modal">Chiudi</button>
        </div>
      </div>
    </div>
  </div>
</template>

<script setup>
import { ref, onMounted, onBeforeUnmount } from 'vue'
import { Modal } from 'bootstrap'

// Nell'originale il costruttore chiamava subito render("Prova", "ProvaMessage")
// come valori placeholder di debug; qui usiamo stringhe vuote di default.
const props = defineProps({
  initialTitle: { type: String, default: '' },
  initialMessage: { type: String, default: '' },
})

const title = ref(props.initialTitle)
const message = ref(props.initialMessage)
const items = ref([]) // esito per dispositivo: { name, ok, text }
const modalRef = ref(null)
let modalInstance = null

onMounted(() => {
  modalInstance = new Modal(modalRef.value)
})
onBeforeUnmount(() => {
  modalInstance?.dispose()
})

function alertMsg(newTitle, newMessage, newItems = []) {
  title.value = newTitle
  message.value = newMessage
  items.value = newItems
  modalInstance?.show()
}

function show() {
  modalInstance?.show()
}

function hide() {
  modalInstance?.hide()
}

defineExpose({ alert: alertMsg, show, hide })
</script>

<style scoped>
.resultRow {
  padding: 10px 0;
}
.resultRow + .resultRow {
  border-top: 1px solid var(--bs-border-color);
}
.resultIcon {
  flex: 0 0 28px;
  height: 28px;
  margin-right: 12px;
  border-radius: 50%;
  color: white;
  font-weight: bold;
  line-height: 28px;
  text-align: center;
}
/* il CSS globale centra il testo di ogni div */
.resultText,
.resultText > div {
  text-align: left !important;
}
.resultText {
  flex: 1;
  min-width: 0;
  overflow-wrap: anywhere;
}
</style>
