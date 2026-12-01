// Prepara il debug su telefono: compila e installa la versione debug, la collega a Vite
// via USB e apre la porta 9333, a cui si attacca il debugger di VS Code.
import { existsSync } from 'node:fs'
import path from 'node:path'
import { setTimeout as sleep } from 'node:timers/promises'
import { APP, adb, fail, installDebugApk, node, root, startApp, tryAdb } from './adb.mjs'

const VITE = 5173
const DEBUG = 9333

const webview = tryAdb('shell', 'dumpsys webviewupdate').match(/Current WebView package[^\n]*/)?.[0]
console.log(`${adb('shell', 'getprop', 'ro.product.model')}, Android ${adb('shell', 'getprop', 'ro.build.version.release')}. ${webview ?? ''}`)

if (!existsSync(path.join(root, 'dist/index.html'))) node(['node_modules/vite/bin/vite.js', 'build'])
node(['node_modules/@capacitor/cli/bin/capacitor', 'sync', 'android'], { CAP_DEV_SERVER: `http://localhost:${VITE}` })
node(['scripts/gradle.mjs', 'assembleDebug', '--console=plain', '-q'])

installDebugApk()
adb('reverse', `tcp:${VITE}`, `tcp:${VITE}`)
startApp()

for (let i = 0; ; i++) {
  if (i === 60) fail("l'app non ha aperto il canale di debug: controlla che sia avviata sul telefono.")
  const pid = tryAdb('shell', 'pidof', APP)
  if (pid && tryAdb('shell', 'cat', '/proc/net/unix').includes(`webview_devtools_remote_${pid}`)) {
    adb('forward', `tcp:${DEBUG}`, `localabstract:webview_devtools_remote_${pid}`)
    const targets = await fetch(`http://127.0.0.1:${DEBUG}/json`).then((r) => r.json()).catch(() => [])
    if (targets.some((t) => t.url?.startsWith(`http://localhost:${VITE}`))) break
  }
  await sleep(500)
}
console.log('Pronto per il debug.')
