import ConstantApiList from '../constants/apiList'
import GenericErrorException from '../exceptions/GenericErrorException'
import type SettingsModel from '../models/SettingModel'
import HttpUtils from '../utils/HttpUtils'

const SettingsService = {
  // Credenziali errate: UnauthorizedErrorException
  login: (host: string, deviceName: string, devicePassword: string) =>
    HttpUtils.postCustom(host, ConstantApiList.loginApi, '', { deviceName, devicePassword }),

  async getSettings(host: string): Promise<SettingsModel> {
    const { data } = await HttpUtils.getCustom(host, ConstantApiList.getSettingsApi)
    const settings = (typeof data === 'string' ? JSON.parse(data) : data)?.data
    if (!settings?.deviceName || !settings.ledSettings) throw new GenericErrorException('Impostazioni ricevute non valide')
    return settings
  },

  // Il firmware azzera i campi assenti (joystick, OTA...): inviare sempre l'oggetto completo letto dal dispositivo.
  saveSettings: (host: string, settings: SettingsModel) => HttpUtils.postCustom(host, ConstantApiList.saveSettigsApi, '', settings),
}

export default SettingsService
