// Installa la versione debug autonoma: le pagine sono nell'app, il PC serve solo per installarla.
import { adb, installDebugApk, node, startApp, tryAdb } from './adb.mjs'

console.log(`${adb('shell', 'getprop', 'ro.product.model')}, Android ${adb('shell', 'getprop', 'ro.build.version.release')}.`)
node(['node_modules/vue-tsc/bin/vue-tsc.js', '--noEmit'])
node(['node_modules/vite/bin/vite.js', 'build', '--logLevel', 'warn'])
// senza CAP_DEV_SERVER: la configurazione non punta a Vite
node(['node_modules/@capacitor/cli/bin/capacitor', 'sync', 'android'], { CAP_DEV_SERVER: '' })
node(['scripts/gradle.mjs', 'assembleDebug', '--console=plain', '-q'])
installDebugApk()
tryAdb('reverse', '--remove', 'tcp:5173')
startApp()
console.log('Installata: puoi scollegare il telefono.')
