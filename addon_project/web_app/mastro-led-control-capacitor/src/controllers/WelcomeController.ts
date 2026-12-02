import { ref, shallowRef } from 'vue'
import type { PluginListenerHandle } from '@capacitor/core'
import UsbSerialService, { type UsbSerialDevice } from '../services/UsbSerialService'
import type SettingsModel from '../models/SettingModel'
import type RemoteSettingModel from '../models/RemoteSettingModel'

// Configurazione letta: MastroDevice (settings.json) o MastroRemote (stesso formato di getSettings)
export type WelcomeSettings = SettingsModel | RemoteSettingModel
export type WelcomeRole = 'MastroDevice' | 'MastroRemote'

// Procedura di benvenuto ("Configura dispositivo via USB"), lato app. Ogni scheda puo' avere l'uno o l'altro
// firmware: e' la scheda a dire chi e'. Protocollo (src/welcome/WelcomeMode.h nei due firmware),
// righe "@welcome <evento> <json>":
//   app: "@welcome" ripetuto        -> "ok" {"role","settings"}
//                                      oppure "restarting" {"role"}: si riavvia in prima configurazione, poi "ok"
//   app: "@welcome save {settings}" -> "error" oppure "saved", "connecting"..., "result", "bye"
//   app: "@welcome exit"            -> "bye" (riavvio senza modifiche)
// L'app non riavvia la scheda: se la porta USB sparisce e ricompare (riavvio di una scheda con USB nativa)
// la riapre.

export type WelcomeStep = 'intro' | 'cable' | 'handshake' | 'settings' | 'saving' | 'done' | 'failed'

export interface WelcomeResult {
  communicationMode: string
  connected?: boolean // solo in WIFI_MODE
  ssid?: string
  ip?: string
  mac?: string
  ssidAP?: string
}

interface Message {
  event: string
  data: any
}

const POLL_CABLE_MS = 1000
const HELLO_EVERY_MS = 150
// la scheda puo' essere ancora in avvio (attesa del monitor seriale, collegamento WiFi)
const HANDSHAKE_TIMEOUT_MS = 30000
const RESTART_TIMEOUT_MS = 20000 // dopo "restarting" o dopo aver riaperto la porta
const MAX_RECONNECTS = 2
const SAVE_TIMEOUT_MS = 10000
const NETWORK_TIMEOUT_MS = 15000 // il firmware prova ogni rete al massimo per 10 s

export const parseWelcomeLine = (line: string): Message | null => {
  const match = /^@welcome (\S+)(?: (.*))?$/.exec(line.trim())
  if (!match) return null
  try {
    return { event: match[1], data: match[2] ? JSON.parse(match[2]) : {} }
  } catch {
    return null
  }
}

class Cancelled extends Error {}
class Disconnected extends Error {}

const sleep = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms))

const describe = (error: unknown) => {
  const code = (error as { code?: string })?.code
  if (code === 'PERMISSION_DENIED') return 'Permesso USB negato: ripeti la procedura e tocca OK quando Android chiede l\'accesso al dispositivo USB.'
  if (code === 'NOT_FOUND') return 'Il cavo è stato scollegato prima di aprire la comunicazione: ricollegalo e riprova.'
  return (error instanceof Error && error.message) || 'Errore imprevisto durante la procedura'
}

export const useWelcome = () => {
  const step = ref<WelcomeStep>('intro')
  const status = ref('') // cosa sta succedendo nel passo in corso
  const error = ref('') // motivo del fallimento, o configurazione rifiutata dal firmware
  const settings = shallowRef<WelcomeSettings | null>(null) // letta dal dispositivo
  const role = ref<WelcomeRole | null>(null) // detto dalla scheda
  const progress = ref<string[]>([])
  const result = shallowRef<WelcomeResult | null>(null)

  let session = 0 // ogni avvio o annullamento invalida le attese precedenti
  let portOpen = false
  let listeners: PluginListenerHandle[] = []
  let queue: Message[] = []
  let waiter: { events: string[]; resolve: (m: Message) => void; reject: (e: Error) => void } | null = null

  const check = (id: number) => {
    if (id !== session) throw new Cancelled()
  }

  const rejectWaiter = (reason: Error) => {
    const current = waiter
    waiter = null
    current?.reject(reason)
  }

  const onMessage = (message: Message) => {
    if (waiter) {
      // si scarta cio' che non si sta aspettando (es. "ok" in piu' dopo l'aggancio)
      if (!waiter.events.includes(message.event)) return
      const current = waiter
      waiter = null
      current.resolve(message)
    } else queue.push(message)
  }

  // Primo messaggio tra 'events' (gia' arrivato o in arrivo entro timeoutMs).
  const next = (events: string[], timeoutMs: number, timeoutMessage: string) => {
    const index = queue.findIndex((m) => events.includes(m.event))
    if (index >= 0) {
      const [message] = queue.splice(0, index + 1).slice(-1)
      return Promise.resolve(message)
    }
    queue = []
    return new Promise<Message>((resolve, reject) => {
      const timer = setTimeout(() => {
        waiter = null
        reject(new Error(timeoutMessage))
      }, timeoutMs)
      waiter = {
        events,
        resolve: (m) => { clearTimeout(timer); resolve(m) },
        reject: (e) => { clearTimeout(timer); reject(e) },
      }
    })
  }

  const attachListeners = async () => {
    await detachListeners()
    listeners = [
      await UsbSerialService.onLine((text) => {
        const message = parseWelcomeLine(text)
        if (message) onMessage(message)
      }),
      await UsbSerialService.onDisconnected(() => {
        portOpen = false
        rejectWaiter(new Disconnected('Cavo scollegato: ricollegalo e ripeti la procedura.'))
      }),
    ]
  }

  const detachListeners = async () => {
    const old = listeners
    listeners = []
    await Promise.all(old.map((l) => l.remove()))
  }

  const closePort = async () => {
    if (!portOpen) return
    portOpen = false
    try {
      await UsbSerialService.close()
    } catch (e) {
      console.error(e)
    }
  }

  const fail = async (message: string) => {
    error.value = message
    step.value = 'failed'
    await closePort()
    await detachListeners()
  }

  const waitCable = async (id: number): Promise<UsbSerialDevice> => {
    for (;;) {
      const devices = await UsbSerialService.listDevices()
      check(id)
      if (devices.length) return devices[0]
      await sleep(POLL_CABLE_MS)
      check(id)
    }
  }

  // Manda "@welcome" di continuo finche' la scheda non risponde "ok" (con "restarting" in mezzo, se si riavvia).
  const handshake = async (id: number, timeoutMs: number) => {
    let sending = true
    const sender = (async () => {
      while (sending && id === session && portOpen) {
        try {
          await UsbSerialService.write('@welcome\n')
        } catch (e) {
          console.error(e)
        }
        await sleep(HELLO_EVERY_MS)
      }
    })()
    try {
      let answer = await next(['ok', 'restarting'], timeoutMs,
        'Il dispositivo non risponde. Controlla il cavo (deve essere un cavo dati, non solo di ricarica) e che il firmware supporti la configurazione via USB, poi riprova.')
      if (answer.event === 'restarting') {
        check(id)
        role.value = answer.data?.role ?? 'MastroDevice'
        status.value = `${role.value} trovato: si riavvia in prima configurazione…`
        answer = await next(['ok'], RESTART_TIMEOUT_MS, `Il ${role.value} non è ripartito in prima configurazione: riprova.`)
      }
      return answer
    } finally {
      sending = false
      await sender
    }
  }

  // Aspetta il cavo e apre la porta (Android chiede il permesso se serve).
  const connect = async (id: number) => {
    const device = await waitCable(id)
    status.value = 'Cavo collegato: se Android lo chiede, consenti l\'accesso al dispositivo USB'
    await UsbSerialService.open(device.deviceId)
    portOpen = true
    check(id)
  }

  const start = async () => {
    const id = ++session
    error.value = ''
    progress.value = []
    result.value = null
    settings.value = null
    role.value = null
    queue = []
    step.value = 'cable'
    status.value = 'In attesa del cavo…'
    try {
      if (!UsbSerialService.available()) throw new Error('La procedura via cavo funziona solo nell\'app Android.')
      await attachListeners()
      await connect(id)
      step.value = 'handshake'
      let ok: Message
      for (let reconnects = 0; ; reconnects++) {
        status.value = 'In attesa della risposta del dispositivo (se si sta accendendo può volerci qualche secondo)…'
        try {
          queue = []
          ok = await handshake(id, reconnects ? RESTART_TIMEOUT_MS : HANDSHAKE_TIMEOUT_MS)
          break
        } catch (e) {
          // la porta USB e' sparita: scheda con USB nativa che si riavvia (o cavo staccato)
          if (!(e instanceof Disconnected) || reconnects >= MAX_RECONNECTS) throw e
          check(id)
          await closePort()
          status.value = 'Il dispositivo si sta riavviando: lo ricollego (Android potrebbe chiedere di nuovo l\'accesso USB)…'
          await sleep(500)
          await connect(id)
        }
      }
      check(id)
      // firmware senza "role" (prime versioni del MastroDevice): la configurazione e' tutto il messaggio
      const data = ok.data?.settings ?? ok.data
      role.value = ok.data?.role ?? ('main_settings' in data ? 'MastroRemote' : 'MastroDevice')
      settings.value = data as WelcomeSettings
      step.value = 'settings'
    } catch (e) {
      if (e instanceof Cancelled || id !== session) return
      console.error(e)
      await fail(describe(e))
    }
  }

  // Invia la configurazione; se il firmware la rifiuta si torna alle impostazioni con l'errore.
  const save = async (data: WelcomeSettings) => {
    const id = session
    error.value = ''
    progress.value = ['Invio la configurazione…']
    step.value = 'saving'
    try {
      queue = []
      await UsbSerialService.write(`@welcome save ${JSON.stringify(data)}\n`)
      const answer = await next(['saved', 'error'], SAVE_TIMEOUT_MS, 'Il dispositivo non ha confermato il salvataggio: ripeti la procedura.')
      check(id)
      if (answer.event === 'error') {
        error.value = answer.data?.message ?? 'Configurazione rifiutata dal dispositivo'
        step.value = 'settings'
        return
      }
      progress.value = [...progress.value, 'Configurazione salvata sul dispositivo']
      for (;;) {
        const message = await next(['connecting', 'result'], NETWORK_TIMEOUT_MS, 'Il dispositivo non ha comunicato l\'esito della connessione.')
        check(id)
        if (message.event === 'connecting') {
          progress.value = [...progress.value, `Provo la rete «${message.data?.ssid ?? ''}»…`]
          continue
        }
        result.value = message.data as WelcomeResult
        break
      }
      await next(['bye'], 3000, '').catch(() => null) // poi si riavvia
      await closePort()
      await detachListeners()
      step.value = 'done'
    } catch (e) {
      if (e instanceof Cancelled || id !== session) return
      console.error(e)
      await fail(describe(e))
    }
  }

  // Annulla in qualsiasi momento: se la scheda e' in prima configurazione la si fa ripartire normale.
  const cancel = async () => {
    session++
    rejectWaiter(new Cancelled())
    if (portOpen && (step.value === 'handshake' || step.value === 'settings')) {
      try {
        await UsbSerialService.write('@welcome exit\n')
      } catch (e) {
        console.error(e)
      }
    }
    await closePort()
    await detachListeners()
    step.value = 'intro'
    status.value = ''
    error.value = ''
  }

  return { step, status, error, settings, role, progress, result, start, save, cancel }
}
