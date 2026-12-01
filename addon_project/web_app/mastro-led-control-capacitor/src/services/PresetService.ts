import ConstantApiList from '../constants/apiList'
import GenericErrorException from '../exceptions/GenericErrorException'
import type { EffectConfig, EffectsSave, PresetData, Strips } from '../models/PresetModel'
import LedColorRequest from '../models/request/LedColorRequest'
import LedEffectRequest from '../models/request/LedEffectRequest'
import HttpUtils, { type Credentials } from '../utils/HttpUtils'

const PresetService = {
  async getPresets(host: string, credentials: Credentials): Promise<PresetData> {
    const { data } = await HttpUtils.getAuthorized(host, ConstantApiList.getPresetsApi, credentials)
    const presets = (typeof data === 'string' ? JSON.parse(data) : data)?.data
    if (!Array.isArray(presets?.presets)) throw new GenericErrorException('Preset ricevuti non validi')
    return { presets: presets.presets, unreadable: !!presets.unreadable }
  },

  savePresets: (host: string, data: EffectsSave, credentials: Credentials) =>
    HttpUtils.postAuthorized(host, ConstantApiList.savePresetsApi, data, credentials),

  // Prova: lo stesso comando della pagina principale, sulle strisce abilitate. Non salva nulla.
  preview: (host: string, { effect, deltaT, colors }: EffectConfig, strips: Strips, start: boolean) =>
    HttpUtils.postCustom(host, start ? ConstantApiList.sendEffectLedApi : ConstantApiList.sendStopEffectApi, '',
      new LedEffectRequest(effect, colors.map(({ r, g, b }) => new LedColorRequest(r, g, b)), deltaT, strips.rgb, strips.ws2811, strips.matrix)),
}

export default PresetService
