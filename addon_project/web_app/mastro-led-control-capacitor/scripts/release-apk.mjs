// Compila l'APK release firmato e lo copia in release/ con il numero di versione.
import { spawnSync } from 'node:child_process'
import { copyFileSync, mkdirSync, readFileSync, existsSync } from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..')
const { version } = JSON.parse(readFileSync(path.join(root, 'package.json'), 'utf8'))
const signing = process.env.RELEASE_SIGNING_FILE ?? path.join(root, 'android/release-signing.properties')
if (!existsSync(signing)) {
  console.error(`Manca ${signing}: vedi "Build release" nel README.`)
  process.exit(1)
}

const env = { ...process.env }
delete env.CAP_DEV_SERVER
for (const args of [
  ['node_modules/vue-tsc/bin/vue-tsc.js', '--noEmit'],
  ['node_modules/vite/bin/vite.js', 'build'],
  ['node_modules/@capacitor/cli/bin/capacitor', 'sync', 'android'],
  ['scripts/gradle.mjs', 'assembleRelease'],
]) {
  const { status } = spawnSync(process.execPath, args, { cwd: root, stdio: 'inherit', env })
  if (status !== 0) process.exit(status ?? 1)
}

mkdirSync(path.join(root, 'release'), { recursive: true })
const out = path.join(root, 'release', `LedEspert-${version}.apk`)
copyFileSync(path.join(root, 'android/app/build/outputs/apk/release/app-release.apk'), out)
console.log(`\nAPK pronto: ${out}`)
