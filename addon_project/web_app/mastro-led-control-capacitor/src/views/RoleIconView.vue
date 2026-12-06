<template>
  <svg v-if="role === DeviceRole.REMOTE" class="roleIcon remote" viewBox="0 0 24 24" fill="none" stroke="currentColor"
    stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" role="img" aria-label="Telecomando">
    <title>Telecomando</title>
    <!-- gamepad: croce direzionale e tasti -->
    <path d="M7.5 6h9c3 0 4.4 2 5 5.2l.9 4.6c.6 3-2.4 4.2-4.2 2.1L15.8 15H8.2l-2.4 2.9c-1.8 2.1-4.8.9-4.2-2.1l.9-4.6C3.1 8 4.5 6 7.5 6z"
      fill="currentColor" fill-opacity="0.3" />
    <path d="M8 8.5v4M6 10.5h4" />
    <path d="M15 11.8h.01M17.4 9.4h.01" stroke-width="2.6" />
  </svg>
  <svg v-else class="roleIcon device" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8"
    stroke-linecap="round" stroke-linejoin="round" role="img" aria-label="Dispositivo LED">
    <title>Dispositivo LED</title>
    <!-- lampadina accesa -->
    <path d="M9 17.5c0-2-3-3.2-3-7a6 6 0 0 1 12 0c0 3.8-3 5-3 7z" fill="currentColor" fill-opacity="0.3" />
    <path d="M9.5 20h5M10.8 22.4h2.4" />
    <path d="M12 2V1M4.6 4.6l-.8-.8M19.4 4.6l.8-.8M3 11H1.8M21 11h1.2" />
  </svg>
</template>

<script setup>
import { DeviceRole } from '../models/InfoEsp32Model'

defineProps({ role: { type: String, default: DeviceRole.DEVICE } })
</script>

<style scoped>
.roleIcon {
  width: 24px;
  height: 24px;
  flex: none;
  margin-left: 4px;
}
.device {
  color: #ffd54a;
}
.remote {
  color: #5cc8ff;
}
</style>
