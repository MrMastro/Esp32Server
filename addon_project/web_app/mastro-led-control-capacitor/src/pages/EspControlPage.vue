<template>
  <div class="bg-dark text-white">
    <div class="bodyContainers clean-form dark ">
      <!-- Era: <header id="HeaderViewContainer"> generato da HeaderView -->
      <HeaderView @open-settings="onOpenSettings" />
      <section class="py-xl-5 clean-block dark" style="padding-top: 20px; margin-top: 0; padding-bottom: 20px;">
        <div
          class="text-white bg-primary border rounded border-0 p-4 py-5"
          style="margin-right: 10px; margin-left: 10px; margin-top: 0; margin-bottom: 10px; background: rgb(49,94,197);"
        >
          <div class="d-lg-flex containerAction">
  
            <!-- Era: <div id="Esp32ConnectionViewContainer"> -->
            <Esp32ConnectionView
              class="ContainAction"
              :connections="connections"
              @toggle-connection="onToggleConnection"
              @info-click="onOpenLogin"
              @update-status="onUpdateStatus"
              @search="onSearch"
              @advanced-search="onAdvancedSearch"
            />
  
            <!-- Era: <div id="MainViewContainer"> -->
            <MainView
              ref="mainViewRef"
              class="ContainAction"
              :list-effects="effects"
              @update-effects="onUpdateEffects"
              @save-initial-effect="onSaveInitialEffect"
              @clear-initial-effect="onClearInitialEffect"
              @send-effect="onSendEffect"
              @stop-effect="onStopEffect"
            />
  
          </div>
  
          <div class="character-container ">
            <div class="character"></div>
          </div>
        </div>
      </section>
  
      <!-- Le modali/overlay: nell'originale erano pilotate imperativamente
           (show()/hide()) dai vari controller. Qui manteniamo la stessa API
           imperativa tramite template ref + defineExpose, invece di forzare
           tutto a v-if/v-model, per restare più fedeli al comportamento
           originale (bootstrap.Modal gestisce le sue transizioni). -->
      <SettingsView ref="settingsViewRef" @save="onSaveSettings" />
      <RemoteSettingsView ref="remoteSettingsViewRef" @save="onSaveSettings" />
      <LoginView ref="loginViewRef" @login="onLogin" />
      <WaitView ref="waitViewRef" />
      <AlertMessageView ref="alertViewRef" />
  
      <!-- Era: <footer id="FooterViewContainer"> -->
      <FooterView />
  
    </div>
  </div>
</template>

<script setup>
import { onMounted, ref } from 'vue';
import { useEsp32Connections } from '../controllers/Esp32ConnectionController'
import { useLedCommands } from '../controllers/LedController'
import { useDeviceSettings } from '../controllers/SettingsController'
import { isRemote } from '../models/Esp32Model'
import FrontEndMessage from '../constants/FrontEndMessageItalian'

import HeaderView from '../views/HeaderView.vue'
import Esp32ConnectionView from '../views/Esp32ConnectionView.vue'
import MainView from '../views/MainView.vue'
import SettingsView from '../views/SettingsView.vue'
import RemoteSettingsView from '../views/RemoteSettingsView.vue'
import LoginView from '../views/LoginView.vue'
import WaitView from '../views/WaitView.vue'
import AlertMessageView from '../views/AlertMessageView.vue'
import FooterView from '../views/FooterView.vue'

// Refs per componenti figli futuri
const mainViewRef = ref(null);
const settingsViewRef = ref(null);
const remoteSettingsViewRef = ref(null);

// Ogni ruolo ha la sua finestra: MastroDevice e MastroRemote hanno configurazioni diverse.
const settingsViewOf = (device) => (isRemote(device) ? remoteSettingsViewRef : settingsViewRef).value;
const loginViewRef = ref(null);
const waitViewRef = ref(null);
const alertViewRef = ref(null);

const esp32 = useEsp32Connections({
  showWait: () => waitViewRef.value?.show(),
  hideWait: async () => { await waitViewRef.value?.hide(); },
  alert: (title, message, items) => alertViewRef.value?.alert(title, message, items),
});

const { connections, search, advancedSearch, updateStatus, updateStatusInBackground, toggle } = esp32;
const { effects, updateEffects, startEffect, stopEffect, saveInitialEffect, clearInitialEffect } = useLedCommands(esp32);

const { login, save } = useDeviceSettings(esp32, {
  showLogin: (device, error) => loginViewRef.value?.show(device, error),
  hideLogin: async () => { await loginViewRef.value?.hide(); },
  forgetPassword: (macAdress) => loginViewRef.value?.forgetPassword(macAdress),
  showSettings: (device, settings, error) => settingsViewOf(device)?.show(device, settings, error),
  hideSettings: async (device) => { await settingsViewOf(device)?.hide(); },
});

const onOpenLogin = (device) => loginViewRef.value?.show(device);
const onLogin = (device, password) => login(device, password);
const onSaveSettings = (device, settings) => save(device, settings);
// Dal menu: se è selezionato un solo dispositivo si apre il suo accesso.
const onOpenSettings = () => {
  const active = esp32.getActive();
  if (active.length === 1) onOpenLogin(active[0]);
  else alertViewRef.value?.alert(FrontEndMessage.titleError, FrontEndMessage.selectOneDevice);
};

const onUpdateEffects = () => updateEffects();
const onSendEffect = (model) => startEffect(model);
const onStopEffect = () => stopEffect(mainViewRef.value.getModel());
const onSaveInitialEffect = () => saveInitialEffect(mainViewRef.value.getModel());
const onClearInitialEffect = () => clearInitialEffect();

const onToggleConnection = (device, active) => toggle(device, active);
const onUpdateStatus = () => updateStatus();
const onSearch = () => search();
const onAdvancedSearch = (ip) => advancedSearch(ip);

// All'avvio aggiorna lo stato dei dispositivi già noti, senza finestra di attesa.
onMounted(() => {
  if (connections.value.length > 0) updateStatusInBackground();
});

defineExpose({
  settingsViewRef,
  loginViewRef,
  waitViewRef,
  alertViewRef
});
</script>

<style scoped>
</style>