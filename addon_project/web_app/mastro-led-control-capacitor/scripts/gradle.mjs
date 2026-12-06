// Lancia Gradle con un JDK 21+ senza toccare JAVA_HOME (Cordova usa il JDK 17).
// Per scegliere un JDK diverso: variabile d'ambiente CAPACITOR_JAVA_HOME.
import { spawnSync } from 'node:child_process'
import { existsSync, readFileSync } from 'node:fs'
import path from 'node:path'
import { fileURLToPath } from 'node:url'

const win = process.platform === 'win32'

const major = (home) => {
  const release = path.join(home, 'release')
  if (!existsSync(release)) return 0
  return Number(/JAVA_VERSION="(\d+)/.exec(readFileSync(release, 'utf8'))?.[1] ?? 0)
}

const javaHome = [
  process.env.CAPACITOR_JAVA_HOME,
  win && 'C:\\Program Files\\Android\\Android Studio\\jbr',
  process.env.JAVA_HOME,
].filter(Boolean).find((home) => major(home) >= 21)

if (!javaHome) {
  console.error('Serve un JDK 21 o superiore: installalo e imposta CAPACITOR_JAVA_HOME.')
  process.exit(1)
}

const { status, error } = spawnSync(win ? '.\\gradlew.bat' : './gradlew', process.argv.slice(2), {
  cwd: path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../android'),
  stdio: 'inherit',
  shell: win,
  env: { ...process.env, JAVA_HOME: javaHome },
})
if (error) console.error(error.message)
process.exit(status ?? 1)
