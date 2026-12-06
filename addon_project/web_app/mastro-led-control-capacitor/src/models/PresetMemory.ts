import LocalStorageService from '../services/LocalStorageService'
import { parsePresets, type EffectConfig, type Preset } from './PresetModel'

// Preset salvati sul telefono, indipendenti dal dispositivo da cui arrivano.
export interface MemoryEntry {
  name: string
  savedAt: number
  presets: Preset[]
  // solo quando si salva tutta la lista
  initial?: EffectConfig
}

export const MEMORY_NAME_MAX = 40

const storage = new LocalStorageService()
const copy = <T>(value: T): T => JSON.parse(JSON.stringify(value))
export const sameName = (a: string, b: string) => a.trim().toLowerCase() === b.trim().toLowerCase()

// Solo i campi del preset: non quelli della schermata.
export const cleanPreset = ({ effect, deltaT, triggers, colors }: Preset): Preset => copy({ effect, deltaT, triggers, colors })
export const cleanConfig = ({ effect, deltaT, colors }: EffectConfig): EffectConfig => copy({ effect, deltaT, colors })

const PresetMemory = {
  // Dal più recente; un elemento rovinato non blocca gli altri.
  list(): MemoryEntry[] {
    return (storage.getPresetMemory() as any[])
      .filter((e) => e && typeof e.name === 'string' && Array.isArray(e.presets))
      .map((e) => {
        const [initial] = e.initial ? parsePresets([{ ...e.initial, triggers: [] }]).presets : []
        return { name: e.name, savedAt: Number(e.savedAt) || 0, presets: parsePresets(e.presets).presets, ...(initial && { initial: cleanConfig(initial) }) }
      })
      .sort((a, b) => b.savedAt - a.savedAt)
  },
  // Stesso nome: sostituisce.
  save(name: string, presets: Preset[], initial?: EffectConfig) {
    const others = PresetMemory.list().filter((e) => !sameName(e.name, name))
    storage.setPresetMemory([...others, { name: name.trim(), savedAt: Date.now(), presets: presets.map(cleanPreset), ...(initial && { initial: cleanConfig(initial) }) }])
  },
  // Il nuovo nome non deve essere già usato.
  rename(name: string, next: string) {
    storage.setPresetMemory(PresetMemory.list().map((e) => (e.name === name ? { ...e, name: next.trim() } : e)))
  },
  remove(name: string) {
    storage.setPresetMemory(PresetMemory.list().filter((e) => e.name !== name))
  },
}

export default PresetMemory
