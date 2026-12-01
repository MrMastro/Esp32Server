// Telefono collegato (USB o debug wireless) e comandi comuni agli script di debug.
// Con più dispositivi collegati: variabile d'ambiente ANDROID_SERIAL.
import { execFileSync, spawnSync } from 'node:child_process'
import { existsSync } from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'

export const APP = 'com.mastroconnect.ledespert.debug'
export const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..')
const win = process.platform === 'win32'

export const fail = (message) => {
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

export const adb = (...args) => execFileSync(adbPath, ['-s', serial, ...args], { encoding: 'utf8' }).trim()
export const tryAdb = (...args) => {
  try { return adb(...args) } catch { return '' }
}
export const node = (args, env = {}) => {
  const { status } = spawnSync(process.execPath, args, { cwd: root, stdio: 'inherit', env: { ...process.env, ...env } })
  if (status !== 0) process.exit(status ?? 1)
}

export const installDebugApk = () => {
  console.log('Installazione...')
  adb('install', '-r', path.join(root, 'android/app/build/outputs/apk/debug/app-debug.apk'))
  tryAdb('shell', 'am', 'force-stop', APP)
}
export const startApp = () => adb('shell', 'am', 'start', '-W', '-n', `${APP}/com.mastroconnect.ledespert.MainActivity`)
