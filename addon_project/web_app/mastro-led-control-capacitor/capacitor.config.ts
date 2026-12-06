import type { CapacitorConfig } from '@capacitor/cli'

// Impostata solo da scripts/debug-android.mjs: l'app carica le pagine da Vite.
const devServer = process.env.CAP_DEV_SERVER

const config: CapacitorConfig = {
  appId: 'com.mastroconnect.ledespert',
  appName: 'LedEspert',
  webDir: 'dist',
  ...(devServer && { server: { url: devServer, cleartext: true } }),
}

export default config
