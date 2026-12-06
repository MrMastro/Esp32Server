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
              @devices-click="onOpenDevices"
              @effects-click="onOpenEffects"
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
      <SettingsView ref="settingsViewRef" @save="onSaveSettings" @manage-wifi="onManageWifi" @calibrate="onCalibrate" />
      <CalibrationView ref="calibrationViewRef" :send-preview="calibrationPreview" :send-end="calibrationEnd" :send-save="calibrationSave"
        @saved="(device, key, calibration) => settingsViewRef?.updateCalibration(key, calibration)" @closed="() => settingsViewRef?.reopen()" />
      <RemoteSettingsView ref="remoteSettingsViewRef" @save="onSaveSettings" @manage-wifi="onManageWifi" />
      <WifiNetworksView ref="wifiViewRef" @save="saveWifi" @cancel="(device) => settingsViewOf(device).reopen()" />
      <EspDevicesView ref="devicesViewRef" :known-devices="knownDevices" :password-of="passwordOf" :test-device="testDevice" @save="saveDevices" @search-devices="searchDevices" />
      <EffectsView ref="effectsViewRef" :send-preview="preview" @save="saveEffects" />
      <LoginView ref="loginViewRef" @login="onLogin" />
      <GeneralMenuView ref="menuViewRef" :connections="connections" @add-device="onAddDevice" />
      <WelcomeView ref="welcomeViewRef" :find-device="findConfigured" @search-ip="onAdvancedSearch" @edit-settings="onWelcomeEditSettings" />
      <WaitView ref="waitViewRef" />
      <AlertMessageView ref="alertViewRef" />
  
      <!-- Era: <footer id="FooterViewContainer"> -->
      <FooterView />
  
    </div>
  </div>
</template>

<script setup>
import { computed, onMounted, ref } from 'vue';
import { useEsp32Connections } from '../controllers/Esp32ConnectionController'
import { useLedCommands } from '../controllers/LedController'
import { useDeviceSettings } from '../controllers/SettingsController'
import { isRemote } from '../models/Esp32Model'

import HeaderView from '../views/HeaderView.vue'
import Esp32ConnectionView from '../views/Esp32ConnectionView.vue'
import MainView from '../views/MainView.vue'
import SettingsView from '../views/SettingsView.vue'
import RemoteSettingsView from '../views/RemoteSettingsView.vue'
import WifiNetworksView from '../views/WifiNetworksView.vue'
import EffectsView from '../views/EffectsView.vue'
import CalibrationView from '../views/CalibrationView.vue'
import EspDevicesView from '../views/EspDevicesView.vue'
import LoginView from '../views/LoginView.vue'
import GeneralMenuView from '../views/GeneralMenuView.vue'
import WelcomeView from '../views/WelcomeView.vue'
import WaitView from '../views/WaitView.vue'
import AlertMessageView from '../views/AlertMessageView.vue'
import FooterView from '../views/FooterView.vue'

// Refs per componenti figli futuri
const mainViewRef = ref(null);
const settingsViewRef = ref(null);
const remoteSettingsViewRef = ref(null);
const wifiViewRef = ref(null);
const devicesViewRef = ref(null);
const effectsViewRef = ref(null);
const calibrationViewRef = ref(null);

// Ogni ruolo ha la sua finestra: MastroDevice e MastroRemote hanno configurazioni diverse.
const settingsViewOf = (device) => (isRemote(device) ? remoteSettingsViewRef : settingsViewRef).value;
const loginViewRef = ref(null);
const waitViewRef = ref(null);
const menuViewRef = ref(null);
const welcomeViewRef = ref(null);
const alertViewRef = ref(null);

const esp32 = useEsp32Connections({
  showWait: () => waitViewRef.value?.show(),
  hideWait: async () => { await waitViewRef.value?.hide(); },
  alert: (title, message, items) => alertViewRef.value?.alert(title, message, items),
});

const { connections, search, advancedSearch, updateStatus, updateStatusInBackground, toggle, findConfigured } = esp32;
const { effects, updateEffects, startEffect, stopEffect, saveInitialEffect, clearInitialEffect } = useLedCommands(esp32);

const { login, save, saveWifi, saveDevices, searchDevices, testDevice, saveEffects, preview, passwordOf, calibrationPreview, calibrationEnd, calibrationSave } = useDeviceSettings(esp32, {
  showLogin: (device, error) => loginViewRef.value?.show(device, error),
  hideLogin: async () => { await loginViewRef.value?.hide(); },
  forgetPassword: (macAdress) => loginViewRef.value?.forgetPassword(macAdress),
  showSettings: (device, settings, error) => settingsViewOf(device)?.show(device, settings, error),
  showDevices: (device, devices, error, notice) => devicesViewRef.value?.show(device, devices, error, notice),
  hideDevices: async () => { await devicesViewRef.value?.hide(); },
  showWifi: (device, networks, error) => wifiViewRef.value?.show(device, networks, { error }),
  hideWifi: async () => { await wifiViewRef.value?.hide(); },
  showEffects: (device, data, error) => effectsViewRef.value?.show(device, data, error),
  hideEffects: async () => { await effectsViewRef.value?.hide(); },
  hideSettings: async (device) => { await settingsViewOf(device)?.hide(); },
});

// MastroDevices noti all'app, da proporre al telecomando
const knownDevices = computed(() => connections.value.filter((d) => !isRemote(d)));

// L'accesso porta alle impostazioni, ai MastroDevices del telecomando o agli effetti di un MastroDevice.
let loginTarget = 'settings';
const onOpenLogin = (device) => {
  loginTarget = 'settings';
  loginViewRef.value?.show(device, '', 'Impostazioni');
};
const onOpenDevices = (device) => {
  loginTarget = 'devices';
  loginViewRef.value?.show(device, '', 'MastroDevices');
};
const onOpenEffects = (device) => {
  loginTarget = 'effects';
  loginViewRef.value?.show(device, '', 'Effetti');
};
const onLogin = (device, password) => login(device, password, loginTarget);
// Le reti WiFi hanno la loro finestra, che prende il posto delle impostazioni.
const onManageWifi = async (device) => {
  const view = settingsViewOf(device);
  const { wifiNetworks, communicationMode } = view.getSettings();
  await view.hide();
  wifiViewRef.value?.show(device, wifiNetworks, { communicationMode, dirty: view.isDirty() });
};
const onSaveSettings = (device, settings) => save(device, settings);
// La taratura colori prende il posto delle impostazioni; chiudendola si ritrovano le modifiche in corso.
const onCalibrate = async (device) => {
  const settings = settingsViewRef.value.getSettings();
  await settingsViewRef.value.hide();
  calibrationViewRef.value?.show(device, settings);
};
// Impostazioni generali dell'app: quelle di un dispositivo si aprono dalla sua riga.
const onOpenSettings = () => menuViewRef.value?.show();
// Procedura di benvenuto: prima configurazione di un MastroDevice via cavo USB.
const onAddDevice = () => welcomeViewRef.value?.show();
// Dopo la prima configurazione le altre impostazioni si cambiano via rete, con la password letta dal cavo.
const onWelcomeEditSettings = (device, password) => {
  loginTarget = 'settings';
  login(device, password, 'settings');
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