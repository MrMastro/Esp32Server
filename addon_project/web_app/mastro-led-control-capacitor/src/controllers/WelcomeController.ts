import { ref, shallowRef } from 'vue'
import type { PluginListenerHandle } from '@capacitor/core'
import UsbSerialService, { type UsbSerialDevice } from '../services/UsbSerialService'
import type SettingsModel from '../models/SettingModel'

// Procedura di benvenuto (prima configurazione via cavo USB), lato app.
// Protocollo del firmware (src/welcome/WelcomeMode.h): righe "@welcome <evento> <json>".
//   app: "@welcome" ripetuto dopo il riavvio della scheda   -> "ok" + configurazione attuale
//   app: "@welcome save {configurazione}"                    -> "error" oppure "saved", "connecting"..., "result", "bye"
//   app: "@welcome exit"                                     -> "bye" (riavvio senza modifiche)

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
const HANDSHAKE_TIMEOUT_MS = 12000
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
  const settings = shallowRef<SettingsModel | null>(null) // letta dal dispositivo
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
        rejectWaiter(new Error('Cavo scollegato: ricollegalo e ripeti la procedura.'))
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

  // Manda "@welcome" di continuo finche' la scheda, riavviata, non risponde "ok".
  const handshake = async (id: number) => {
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
      return await next(['ok'], HANDSHAKE_TIMEOUT_MS,
        'Il MastroDevice non risponde. Controlla il cavo (deve essere un cavo dati, non solo di ricarica) e che il firmware supporti la procedura di benvenuto, poi riprova.')
    } finally {
      sending = false
      await sender
    }
  }

  const start = async () => {
    const id = ++session
    error.value = ''
    progress.value = []
    result.value = null
    settings.value = null
    queue = []
    step.value = 'cable'
    status.value = 'In attesa del cavo…'
    try {
      if (!UsbSerialService.available()) throw new Error('La procedura via cavo funziona solo nell\'app Android.')
      await attachListeners()
      const device = await waitCable(id)
      status.value = 'Cavo collegato: se Android lo chiede, consenti l\'accesso al dispositivo USB'
      await UsbSerialService.open(device.deviceId)
      portOpen = true
      check(id)
      step.value = 'handshake'
      status.value = 'Riavvio il MastroDevice in modalità prima configurazione…'
      queue = []
      await UsbSerialService.reset()
      status.value = 'In attesa della risposta del MastroDevice…'
      const ok = await handshake(id)
      check(id)
      settings.value = ok.data as SettingsModel
      step.value = 'settings'
    } catch (e) {
      if (e instanceof Cancelled || id !== session) return
      console.error(e)
      await fail(describe(e))
    }
  }

  // Invia la configurazione; se il firmware la rifiuta si torna alle impostazioni con l'errore.
  const save = async (data: SettingsModel) => {
    const id = session
    error.value = ''
    progress.value = ['Invio la configurazione…']
    step.value = 'saving'
    try {
      queue = []
      await UsbSerialService.write(`@welcome save ${JSON.stringify(data)}\n`)
      const answer = await next(['saved', 'error'], SAVE_TIMEOUT_MS, 'Il MastroDevice non ha confermato il salvataggio: ripeti la procedura.')
      check(id)
      if (answer.event === 'error') {
        error.value = answer.data?.message ?? 'Configurazione rifiutata dal MastroDevice'
        step.value = 'settings'
        return
      }
      progress.value = [...progress.value, 'Configurazione salvata sul MastroDevice']
      for (;;) {
        const message = await next(['connecting', 'result'], NETWORK_TIMEOUT_MS, 'Il MastroDevice non ha comunicato l\'esito della connessione.')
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

  return { step, status, error, settings, progress, result, start, save, cancel }
}
