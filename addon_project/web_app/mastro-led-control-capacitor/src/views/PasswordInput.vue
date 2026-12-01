<template>
  <div ref="rootRef" class="passwordBox">
    <input v-bind="$attrs" v-model="model" :type="visible ? 'text' : 'password'" autocomplete="off" autocapitalize="off"
      autocorrect="off" spellcheck="false" />
    <button class="eye" type="button" :aria-label="visible ? 'Nascondi password' : 'Mostra password'" :aria-pressed="visible"
      @mousedown.prevent @click="visible = !visible">
      <svg viewBox="0 0 24 24" width="20" height="20" fill="none" stroke="currentColor" stroke-width="1.8"
        stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
        <path d="M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z" />
        <circle cx="12" cy="12" r="3" />
        <path v-if="visible" d="M4 20 20 4" />
      </svg>
    </button>
  </div>
</template>

<script setup>
import { onBeforeUnmount, onMounted, ref } from 'vue'

// id, class, required, maxlength... vanno al campo, non al contenitore
defineOptions({ inheritAttrs: false })
const model = defineModel({ type: String, default: '' })

const rootRef = ref(null)
const visible = ref(false)
let modal = null

// Chiusa la finestra la password torna nascosta.
const hide = () => { visible.value = false }
onMounted(() => {
  modal = rootRef.value.closest('.modal')
  modal?.addEventListener('hidden.bs.modal', hide)
})
onBeforeUnmount(() => modal?.removeEventListener('hidden.bs.modal', hide))
</script>

<style scoped>
.passwordBox {
  position: relative;
  width: 100%;
}
.passwordBox > input {
  width: 100%;
  padding-right: 40px !important;
}
/* l'icona di validazione di Bootstrap finirebbe sotto l'occhietto (sugli altri campi cambierebbe il bordo nativo) */
.passwordBox > input.form-control {
  background-image: none !important;
}
.eye {
  position: absolute;
  top: 0;
  right: 0;
  bottom: 0;
  width: 40px;
  padding: 0;
  display: flex;
  align-items: center;
  justify-content: center;
  border: 0;
  background: none;
  color: inherit;
  opacity: 0.8;
}
</style>
