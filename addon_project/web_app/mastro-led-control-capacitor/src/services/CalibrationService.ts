import ConstantApiList from '../constants/apiList'
import type { CalibrationStrip, ColorCalibration } from '../models/SettingModel'
import HttpUtils, { type Credentials } from '../utils/HttpUtils'

// Taratura colori di un MastroDevice (CalibrationController.cpp del firmware).
const CalibrationService = {
  // Mostra 'color' su tutta la striscia con valori non salvati. Il dispositivo esce da solo dalla taratura
  // dopo 60 s senza anteprime: va ripetuta finché la schermata è aperta.
  preview: (host: string, strip: CalibrationStrip, calibration: ColorCalibration, color: { r: number; g: number; b: number }, credentials: Credentials) =>
    HttpUtils.postAuthorized(host, ConstantApiList.calibrationPreviewApi, { strip, calibration, color }, credentials),

  // Esce dalla taratura: torna la taratura salvata e riparte l'effetto di prima
  end: (host: string, credentials: Credentials) => HttpUtils.postAuthorized(host, ConstantApiList.calibrationEndApi, {}, credentials),

  // Scrive la taratura di una striscia in settings.json, senza riavvio
  save: (host: string, strip: CalibrationStrip, calibration: ColorCalibration, credentials: Credentials) =>
    HttpUtils.postAuthorized(host, ConstantApiList.calibrationSaveApi, { strip, calibration }, credentials),
}

export default CalibrationService
