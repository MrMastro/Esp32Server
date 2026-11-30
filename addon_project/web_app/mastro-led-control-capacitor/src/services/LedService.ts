import ConstantApiList from '../constants/apiList'
import FrontEndMessage from '../constants/FrontEndMessageItalian'
import GenericErrorException from '../exceptions/GenericErrorException'
import InitialSettingSaveModel from '../models/InitialSettingSaveModel'
import type LedMainModel from '../models/LedMainModel'
import LedEffectRequest from '../models/request/LedEffectRequest'
import HttpUtils, { describe } from '../utils/HttpUtils'

export interface LedEffect {
  name: string
  minColorsNumber: number
  maxColorsNumber: number
}

const toRequest = (m: LedMainModel) =>
  new LedEffectRequest(m.effect, m.colors as LedEffectRequest['colors'], m.deltaT, m.rgbCheck, m.ws2811Check, m.ws2811MatrixCheck)

// Ogni comando restituisce la descrizione inviata dal firmware, se c'è.
const post = async (host: string, path: string, body: unknown) => describe(await HttpUtils.postCustom(host, path, '', body))

const LedService = {
  startEffect: (host: string, model: LedMainModel) => post(host, ConstantApiList.sendEffectLedApi, toRequest(model)),
  stopEffect: (host: string, model: LedMainModel) => post(host, ConstantApiList.sendStopEffectApi, toRequest(model)),
  saveInitialEffect: (host: string, model: LedMainModel) =>
    post(host, ConstantApiList.saveInitialEffectApi, new InitialSettingSaveModel(model.effect, model.deltaT, model.colors)),
  clearInitialEffect: (host: string) => post(host, ConstantApiList.saveInitialEffectApi, new InitialSettingSaveModel()),

  async getAvailableEffects(host: string): Promise<LedEffect[]> {
    const { data } = await HttpUtils.getCustom(host, ConstantApiList.getAvaibleEffects)
    const effects = (typeof data === 'string' ? JSON.parse(data) : data)?.effects
    if (!Array.isArray(effects) || effects.length === 0) throw new GenericErrorException(FrontEndMessage.noEffects)
    return effects
  },
}

export default LedService
