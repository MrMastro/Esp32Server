import http from 'node:http'
import os from 'node:os'
import { defineConfig, type Plugin } from 'vite'
import vue from '@vitejs/plugin-vue'

// Solo sviluppo da PC: gli ESP32 non inviano header CORS, quindi il browser chiama
// /__esp32/<ip>/<percorso> e Vite inoltra la richiesta. Accetta solo IP privati.
const PRIVATE_IP = /^(10|127|192\.168|172\.(1[6-9]|2\d|3[01]))(\.\d{1,3}){2,3}$/

// Schede virtuali (WSL, macchine virtuali): non portano agli ESP32.
const VIRTUAL_NIC = /vethernet|wsl|hyper-v|virtualbox|vmware|docker/i
// Su Windows il nome può essere generico: VirtualBox, VMware e Hyper-V si riconoscono dal MAC.
const VIRTUAL_MAC = /^(0a:00:27|08:00:27|00:50:56|00:0c:29|00:15:5d)/i

const localNetworks = () =>
  Object.entries(os.networkInterfaces())
    .filter(([name]) => !VIRTUAL_NIC.test(name))
    .flatMap(([, list]) => list ?? [])
    .filter((a) => a.family === 'IPv4' && !a.internal && !VIRTUAL_MAC.test(a.mac) && PRIVATE_IP.test(a.address))
    .map((a) => ({ ip: a.address, prefix: Number(a.cidr?.split('/')[1] ?? 24) }))

const ms = (header: string | string[] | undefined) => Math.min(Number(header) || 15000, 60000)

const esp32Proxy = (): Plugin => ({
  name: 'esp32-dev-proxy',
  configureServer(server) {
    server.middlewares.use('/__esp32', (req, res) => {
      const [, target = '', path = '/'] = /^\/([^/?]+)(.*)$/.exec(req.url ?? '') ?? []
      const [ip, port] = target.split(':')
      // l'header, non inviabile da altri siti senza CORS, evita richieste cross-site
      if (req.headers['x-esp32-proxy'] === '1' && target === 'networks') {
        res.writeHead(200, { 'content-type': 'application/json' }).end(JSON.stringify({ networks: localNetworks() }))
        return
      }
      if (req.headers['x-esp32-proxy'] !== '1' || ip.split('.').length !== 4 || !PRIVATE_IP.test(ip)) {
        res.writeHead(400).end()
        return
      }
      const { accept, authorization, 'content-type': type, 'content-length': length } = req.headers
      const headers = Object.fromEntries(
        Object.entries({ accept, authorization, 'content-type': type, 'content-length': length }).filter(([, v]) => v),
      )
      const upstream = http.request(
        { host: ip, port: port || 80, path: path || '/', method: req.method, headers },
        (reply) => {
          res.writeHead(reply.statusCode ?? 502, { 'content-type': reply.headers['content-type'] ?? 'text/plain' })
          reply.pipe(res)
        },
      )
      const abort = () => upstream.destroy(new Error('timeout'))
      const total = setTimeout(abort, ms(req.headers['x-esp32-timeout']))
      const connect = setTimeout(abort, ms(req.headers['x-esp32-connect-timeout']))
      upstream.on('socket', (socket) => {
        if (!socket.connecting) clearTimeout(connect)
        else socket.once('connect', () => clearTimeout(connect))
      })
      upstream.on('close', () => [total, connect].forEach((timer) => clearTimeout(timer)))
      // 599: dispositivo irraggiungibile, HttpUtils lo traduce in NoConnectException
      upstream.on('error', () => (res.headersSent ? res.destroy() : res.writeHead(599).end()))
      res.on('close', () => upstream.destroy())
      req.pipe(upstream)
    })
  },
})

export default defineConfig({
  base: './',
  // Il minificatore arrotonda i passi delle animazioni (50.000001% -> 50%) e rompe l'omino che cammina.
  build: { cssMinify: false },
  plugins: [vue(), esp32Proxy()],
  // Solo questo PC: il telefono ci arriva via USB con "adb reverse".
  server: { host: '127.0.0.1', port: 5173, strictPort: true },
})
