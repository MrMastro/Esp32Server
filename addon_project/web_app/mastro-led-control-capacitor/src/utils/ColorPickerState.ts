import { ref } from 'vue'

// true mentre il ColorPicker è aperto. Capacitor chiama TUTTI i listener del tasto indietro: le modali sotto
// al picker (EffectsView, GeneralMenuView, WelcomeView) lo controllano e lasciano che sia il picker a chiudersi.
export const colorPickerOpen = ref(false)
