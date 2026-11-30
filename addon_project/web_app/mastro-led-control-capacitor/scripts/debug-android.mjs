// Prepara il debug su telefono: compila e installa la versione debug, la collega a Vite
// via USB e apre la porta 9333, a cui si attacca il debugger di VS Code.
// Con più dispositivi collegati: variabile d'ambiente ANDROID_SERIAL.
import { execFileSync, spawnSync } from 'node:child_process'
import { existsSync } from 'node:fs'
import path from 'node:path'
import { setTimeout as sleep } from 'node:timers/promises'
import { fileURLToPath } from 'node:url'

const APP = 'com.mastroconnect.ledespert.debug'
const VITE = 5173
const DEBUG = 9333
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..')
const win = process.platform === 'win32'

const fail = (message) => {
  console.error(`ERRORE: ${message}`)
  process.exit(1)
}

const sdk = process.env.ANDROID_HOME ?? process.env.ANDROID_SDK_ROOT
const adbPath = sdk && path.join(sdk, 'platform-tools', win ? 'adb.exe' : 'adb')
if (!adbPath || !existsSync(adbPath)) fail('adb non trovato: imposta ANDROID_HOME.')

const rows = execFileSync(adbPath, ['devices'], { encoding: 'utf8' })
  .split(/\r?\n/).slice(1).map((r) => r.split('\t')).filter((r) => r.length === 2)
if (rows.some(([, state]) => state === 'unauthorized')) console.warn('Un dispositivo attende la conferma del debug USB sullo schermo.')
const ready = rows.filter(([, state]) => state === 'device').map(([id]) => id)
const phones = ready.filter((id) => !id.startsWith('emulator-'))
const choices = phones.length ? phones : ready
const serial = process.env.ANDROID_SERIAL ?? (choices.length === 1 ? choices[0] : undefined)
if (!serial) fail(choices.length ? `più dispositivi: imposta ANDROID_SERIAL (${choices.join(', ')}).` : 'nessun dispositivo: collega il telefono e attiva il debug USB.')
if (!ready.includes(serial)) fail(`il dispositivo ${serial} non è pronto.`)

const adb = (...args) => execFileSync(adbPath, ['-s', serial, ...args], { encoding: 'utf8' }).trim()
const tryAdb = (...args) => {
  try { return adb(...args) } catch { return '' }
}
const node = (args, env = {}) => {
  const { status } = spawnSync(process.execPath, args, { cwd: root, stdio: 'inherit', env: { ...process.env, ...env } })
  if (status !== 0) process.exit(status ?? 1)
}

const webview = tryAdb('shell', 'dumpsys webviewupdate').match(/Current WebView package[^\n]*/)?.[0]
console.log(`${adb('shell', 'getprop', 'ro.product.model')}, Android ${adb('shell', 'getprop', 'ro.build.version.release')}. ${webview ?? ''}`)

if (!existsSync(path.join(root, 'dist/index.html'))) node(['node_modules/vite/bin/vite.js', 'build'])
node(['node_modules/@capacitor/cli/bin/capacitor', 'sync', 'android'], { CAP_DEV_SERVER: `http://localhost:${VITE}` })
node(['scripts/gradle.mjs', 'assembleDebug', '--console=plain', '-q'])

console.log('Installazione...')
adb('install', '-r', path.join(root, 'android/app/build/outputs/apk/debug/app-debug.apk'))
adb('reverse', `tcp:${VITE}`, `tcp:${VITE}`)
tryAdb('shell', 'am', 'force-stop', APP)
adb('shell', 'am', 'start', '-W', '-n', `${APP}/com.mastroconnect.ledespert.MainActivity`)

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
