import ConstantApiList from '../constants/apiList'
import GenericErrorException from '../exceptions/GenericErrorException'
import type SettingsModel from '../models/SettingModel'
import HttpUtils, { type Credentials } from '../utils/HttpUtils'

const SettingsService = {
  // Credenziali errate: UnauthorizedErrorException
  login: (host: string, credentials: Credentials) => HttpUtils.postCustom(host, ConstantApiList.loginApi, '', credentials),

  async getSettings(host: string, credentials: Credentials): Promise<SettingsModel> {
    const { data } = await HttpUtils.getAuthorized(host, ConstantApiList.getSettingsApi, credentials)
    const settings = (typeof data === 'string' ? JSON.parse(data) : data)?.data
    if (!settings?.deviceName || !settings.ledSettings) throw new GenericErrorException('Impostazioni ricevute non valide')
    return settings
  },

  // Il firmware azzera i campi assenti (joystick, OTA...): inviare sempre l'oggetto completo letto dal dispositivo.
  saveSettings: (host: string, settings: SettingsModel, credentials: Credentials) =>
    HttpUtils.postAuthorized(host, ConstantApiList.saveSettigsApi, settings, credentials),
}

export default SettingsService
