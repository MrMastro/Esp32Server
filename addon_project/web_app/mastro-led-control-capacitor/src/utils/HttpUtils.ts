import { Capacitor, CapacitorHttp, type HttpResponse } from '@capacitor/core'
import ConstantApiList from '../constants/apiList'
import GenericErrorException from '../exceptions/GenericErrorException'
import NoConnectException from '../exceptions/NoConnectException'
import UnauthorizedErrorException from '../exceptions/UnauthorizedErrorException'

export interface Credentials {
  deviceName: string
  devicePassword: string
}

// Basic con testo UTF-8 (btoa da solo accetta solo Latin-1).
const basicAuth = ({ deviceName, devicePassword }: Credentials) =>
  'Basic ' + btoa(String.fromCharCode(...new TextEncoder().encode(`${deviceName}:${devicePassword}`)))

// Da PC (npm run dev) si passa dal proxy di vite.config.ts, perché gli ESP32 non inviano CORS.
export const useDevProxy = import.meta.env.DEV && !Capacitor.isNativePlatform()

// Spiegazione dell'esito inviata dal firmware, se c'è.
export const describe = (response: HttpResponse): string | undefined => {
  try {
    const data = typeof response.data === 'string' ? JSON.parse(response.data) : response.data
    // comandi: status.description; login: description; OTA in corso: message
    return data?.status?.description || data?.description || data?.message || undefined
  } catch {
    return undefined
  }
}

// Richieste HTTP native verso gli ESP32 (nessun vincolo CORS su Android).
// Qualsiasi esito diverso da 2xx diventa un'eccezione.
const request = async (
  method: 'GET' | 'POST',
  host: string,
  path: string,
  query: string,
  data: unknown,
  timeoutMs: number,
  connectTimeoutMs = timeoutMs,
  credentials?: Credentials,
): Promise<HttpResponse> => {
  let response: HttpResponse
  try {
    response = await CapacitorHttp.request({
      method,
      url: `${useDevProxy ? '/__esp32/' : 'http://'}${host}${path}${query ? `?${query}` : ''}`,
      headers: { Accept: 'application/json', ...(credentials && { Authorization: basicAuth(credentials) }), ...(useDevProxy && {
        'X-Esp32-Proxy': '1',
        // sul web CapacitorHttp ignora i timeout: li applica il proxy
        'X-Esp32-Timeout': `${timeoutMs}`,
        'X-Esp32-Connect-Timeout': `${connectTimeoutMs}`,
      }), ...(method === 'POST' && { 'Content-Type': 'application/json' }) },
      ...(method === 'POST' && { data }),
      connectTimeout: connectTimeoutMs,
      readTimeout: timeoutMs,
    })
  } catch (error) {
    throw new NoConnectException(error instanceof Error ? error.message : undefined)
  }
  if (useDevProxy && response.status === 599) throw new NoConnectException()
  if (response.status >= 200 && response.status < 300) return response
  if (response.status === 401 || response.status === 403) throw new UnauthorizedErrorException()
  throw new GenericErrorException(describe(response) ?? `HTTP ${response.status}`)
}

const HttpUtils = {
  // API protette: le credenziali viaggiano in ogni richiesta
  getAuthorized: (host: string, path: string, credentials: Credentials) =>
    request('GET', host, path, '', undefined, ConstantApiList.timeoutMs, undefined, credentials),
  postAuthorized: (host: string, path: string, data: unknown, credentials: Credentials) =>
    request('POST', host, path, '', data, ConstantApiList.timeoutMs, undefined, credentials),
  getCustom: (host: string, path: string, query = '', timeoutMs = ConstantApiList.timeoutMs, connectTimeoutMs = timeoutMs) =>
    request('GET', host, path, query, undefined, timeoutMs, connectTimeoutMs),
  postCustom: (host: string, path: string, query: string, data: unknown, timeoutMs = ConstantApiList.timeoutMs) =>
    request('POST', host, path, query, data, timeoutMs),
}

export default HttpUtils
