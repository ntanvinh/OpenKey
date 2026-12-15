#!/usr/bin/env node
/**
 * Zero-dependency Model Context Protocol (MCP) stdio server for LSSoft / V-series desktop apps.
 * Reads its sibling `mcp.json` manifest and connects cleanly to:
 *  - The app's own `0600` Unix-socket MCP bridge (`~/.mcp-bridges/<appId>.json`),
 *  - VAir Browser's Smart CDP Bridge (`http://127.0.0.1:9224`) when `bridgeKind === 'vair-browser'`,
 *  - VApp Manager's loopback Electron CDP registry (`electron-cdp/*.json`) as fallback for running internal apps,
 *  - Native macOS app controls (`open`, `pgrep`, `defaults`, `osascript`) when `bridgeKind === 'macos-native'`.
 */

import { execFile } from 'node:child_process'
import { randomBytes } from 'node:crypto'
import { existsSync, readdirSync, readFileSync } from 'node:fs'
import { request as httpRequest } from 'node:http'
import { createConnection } from 'node:net'
import { homedir } from 'node:os'
import { dirname, join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { promisify } from 'node:util'

const execFileAsync = promisify(execFile)
const __dirname = dirname(fileURLToPath(import.meta.url))
const PROTOCOL_VERSIONS = new Set(['2025-03-26', '2024-11-05'])

function loadManifest() {
  const candidates = [join(__dirname, 'mcp.json'), join(__dirname, 'mcp-server.json')]
  for (const file of candidates) {
    if (!existsSync(file)) continue
    try {
      return JSON.parse(readFileSync(file, 'utf8'))
    } catch {
      /* try next */
    }
  }
  return {
    id: 'desktop-app',
    name: 'Desktop App',
    mentionHandle: 'desktop-app',
    version: '1.0.0',
    bridgeKind: 'electron'
  }
}

const MANIFEST = loadManifest()
const APP_ID = String(MANIFEST.id || MANIFEST.serverKey || MANIFEST.mentionHandle || 'desktop-app')
const APP_NAME = String(MANIFEST.name || APP_ID)
const BUNDLE_ID = typeof MANIFEST.bundleId === 'string' ? MANIFEST.bundleId : null
const BRIDGE_KIND = String(MANIFEST.bridgeKind || 'electron')
const CDP_APP_IDS = Array.isArray(MANIFEST.cdpAppIds)
  ? MANIFEST.cdpAppIds.map((v) => String(v).toLowerCase())
  : [APP_ID.toLowerCase()]
const VAIR_PORT = Number(process.env.VAIR_BRIDGE_PORT || MANIFEST.vairBridgePort || 9224)
const PREF_DOMAIN = typeof MANIFEST.preferencesDomain === 'string' ? MANIFEST.preferencesDomain : BUNDLE_ID
const WRITABLE_PREFS = new Set(Array.isArray(MANIFEST.writablePreferences) ? MANIFEST.writablePreferences : [])
const PROCESS_NAMES = Array.isArray(MANIFEST.processNames) ? MANIFEST.processNames : [APP_NAME]

function isPidAlive(pid) {
  if (!Number.isInteger(pid) || pid <= 0) return false
  try {
    process.kill(pid, 0)
    return true
  } catch {
    return false
  }
}

function defaultBridgeDir() {
  return process.env.VAPP_MCP_BRIDGE_DIR?.trim() || join(homedir(), '.mcp-bridges')
}

function defaultElectronCdpDir() {
  if (process.env.VAPP_ELECTRON_CDP_DIR?.trim()) return process.env.VAPP_ELECTRON_CDP_DIR.trim()
  if (process.platform === 'darwin') {
    return join(homedir(), 'Library', 'Application Support', 'VAppManager', 'electron-cdp')
  }
  return join(homedir(), '.vapp-manager', 'electron-cdp')
}

function findInstalledAppPath() {
  if (process.platform !== 'darwin') return null
  const dirs = ['/Applications', join(homedir(), 'Applications')]
  const explicit = typeof MANIFEST.appPath === 'string' ? MANIFEST.appPath : null
  if (explicit && existsSync(explicit)) return explicit
  const expectedNames = new Set([
    `${APP_NAME}.app`.toLowerCase(),
    ...(Array.isArray(MANIFEST.appBundleNames) ? MANIFEST.appBundleNames.map((n) => String(n).toLowerCase()) : [])
  ])
  for (const dir of dirs) {
    if (!existsSync(dir)) continue
    try {
      for (const entry of readdirSync(dir)) {
        if (expectedNames.has(entry.toLowerCase())) return join(dir, entry)
      }
    } catch {
      /* ignore */
    }
  }
  return null
}

function findLiveUnixBridge() {
  const dir = defaultBridgeDir()
  if (!existsSync(dir)) return null
  const candidates = []
  try {
    for (const entry of readdirSync(dir)) {
      if (!entry.endsWith('.json')) continue
      if (entry !== `${APP_ID}.json` && !entry.startsWith(`${APP_ID}-`)) continue
      try {
        const meta = JSON.parse(readFileSync(join(dir, entry), 'utf8'))
        if (meta && meta.appId === APP_ID && isPidAlive(meta.pid) && typeof meta.socketPath === 'string' && typeof meta.token === 'string') {
          if (process.platform === 'win32' || existsSync(meta.socketPath)) {
            candidates.push(meta)
          }
        }
      } catch {
        /* ignore malformed meta */
      }
    }
  } catch {
    return null
  }
  candidates.sort((a, b) => (b.startedAt || 0) - (a.startedAt || 0))
  return candidates[0] || null
}

function callUnixBridge(meta, method, params = {}, timeoutMs = 15_000) {
  return new Promise((resolve, reject) => {
    const reqId = randomBytes(4).toString('hex')
    const socket = createConnection(meta.socketPath)
    let buf = ''
    let settled = false
    const timer = setTimeout(() => {
      if (!settled) {
        settled = true
        socket.destroy()
        reject(new Error(`Bridge call '${method}' timed out after ${timeoutMs}ms`))
      }
    }, timeoutMs)

    const finish = (err, val) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      socket.end()
      if (err) reject(err)
      else resolve(val)
    }

    socket.setEncoding('utf8')
    socket.on('connect', () => {
      socket.write(`${JSON.stringify({ id: reqId, token: meta.token, method, params })}\n`)
    })
    socket.on('data', (chunk) => {
      buf += chunk
      const nl = buf.indexOf('\n')
      if (nl !== -1) {
        const line = buf.slice(0, nl).trim()
        try {
          const parsed = JSON.parse(line)
          if (parsed.error) finish(new Error(parsed.error.message || 'Bridge error'))
          else finish(null, parsed.result)
        } catch (err) {
          finish(err)
        }
      }
    })
    socket.on('error', (err) => finish(err))
    socket.on('close', () => {
      if (!settled) finish(new Error('Bridge connection closed unexpectedly'))
    })
  })
}

function loopbackHttp(port, method, path, body = null, timeoutMs = 4000) {
  return new Promise((resolve, reject) => {
    const payload = body !== null ? JSON.stringify(body) : null
    const req = httpRequest(
      {
        host: '127.0.0.1',
        port,
        path,
        method,
        timeout: timeoutMs,
        headers: payload
          ? { 'Content-Type': 'application/json', 'Content-Length': Buffer.byteLength(payload) }
          : undefined
      },
      (res) => {
        let data = ''
        res.setEncoding('utf8')
        res.on('data', (c) => (data += c))
        res.on('end', () => resolve({ status: res.statusCode || 0, body: data }))
      }
    )
    req.on('error', reject)
    req.on('timeout', () => {
      req.destroy()
      reject(new Error(`Loopback HTTP ${method} ${path} timed out`))
    })
    if (payload) req.write(payload)
    req.end()
  })
}

function findLiveCdpRegistration() {
  const dir = defaultElectronCdpDir()
  if (!existsSync(dir)) return null
  const matches = []
  try {
    for (const entry of readdirSync(dir)) {
      if (!entry.endsWith('.json')) continue
      try {
        const reg = JSON.parse(readFileSync(join(dir, entry), 'utf8'))
        if (!reg || !isPidAlive(reg.pid) || !reg.port) continue
        const regId = String(reg.appId || '').toLowerCase()
        const regName = String(reg.appName || '').toLowerCase()
        if (
          CDP_APP_IDS.includes(regId) ||
          CDP_APP_IDS.some((id) => regId.endsWith(`-${id}`)) ||
          regName === APP_NAME.toLowerCase()
        ) {
          matches.push(reg)
        }
      } catch {
        /* ignore */
      }
    }
  } catch {
    return null
  }
  matches.sort((a, b) => (b.startedAt || 0) - (a.startedAt || 0))
  return matches[0] || null
}

/** Minimal zero-dep RFC 6455 loopback WebSocket RPC for single CDP command execution. */
function sendLoopbackCdpCommand(port, wsPath, method, params = {}, timeoutMs = 12_000) {
  return new Promise((resolve, reject) => {
    const socket = createConnection({ host: '127.0.0.1', port })
    const wsKey = randomBytes(16).toString('base64')
    let upgraded = false
    let rawBuf = Buffer.alloc(0)
    let settled = false
    let fragChunks = []

    const timer = setTimeout(() => {
      if (!settled) {
        settled = true
        socket.destroy()
        reject(new Error(`CDP '${method}' timed out`))
      }
    }, timeoutMs)

    const finish = (err, val) => {
      if (settled) return
      settled = true
      clearTimeout(timer)
      socket.destroy()
      if (err) reject(err)
      else resolve(val)
    }

    const sendFrame = (text) => {
      const payload = Buffer.from(text, 'utf8')
      const mask = randomBytes(4)
      let header
      if (payload.length < 126) {
        header = Buffer.alloc(6)
        header[0] = 0x81
        header[1] = 0x80 | payload.length
        mask.copy(header, 2)
      } else if (payload.length < 65536) {
        header = Buffer.alloc(8)
        header[0] = 0x81
        header[1] = 0x80 | 126
        header.writeUInt16BE(payload.length, 2)
        mask.copy(header, 4)
      } else {
        header = Buffer.alloc(14)
        header[0] = 0x81
        header[1] = 0x80 | 127
        header.writeBigUInt64BE(BigInt(payload.length), 2)
        mask.copy(header, 10)
      }
      const masked = Buffer.allocUnsafe(payload.length)
      for (let i = 0; i < payload.length; i++) masked[i] = payload[i] ^ mask[i & 3]
      socket.write(Buffer.concat([header, masked]))
    }

    const processFrames = () => {
      while (rawBuf.length >= 2) {
        const fin = (rawBuf[0] & 0x80) !== 0
        const opcode = rawBuf[0] & 0x0f
        const masked = (rawBuf[1] & 0x80) !== 0
        let len = rawBuf[1] & 0x7f
        let offset = 2
        if (len === 126) {
          if (rawBuf.length < 4) return
          len = rawBuf.readUInt16BE(2)
          offset = 4
        } else if (len === 127) {
          if (rawBuf.length < 10) return
          len = Number(rawBuf.readBigUInt64BE(2))
          offset = 10
        }
        const maskLen = masked ? 4 : 0
        if (rawBuf.length < offset + maskLen + len) return
        const payload = Buffer.from(rawBuf.subarray(offset + maskLen, offset + maskLen + len))
        if (masked) {
          const m = rawBuf.subarray(offset, offset + 4)
          for (let i = 0; i < payload.length; i++) payload[i] ^= m[i & 3]
        }
        rawBuf = rawBuf.subarray(offset + maskLen + len)

        if (opcode === 0x8) {
          finish(new Error('CDP socket closed'))
          return
        }
        if (opcode === 0x9) {
          // Pong
          const pong = Buffer.alloc(2 + 4 + payload.length)
          pong[0] = 0x8a
          pong[1] = 0x80 | Math.min(125, payload.length)
          const mk = randomBytes(4)
          mk.copy(pong, 2)
          for (let i = 0; i < Math.min(125, payload.length); i++) pong[6 + i] = payload[i] ^ mk[i & 3]
          socket.write(pong.subarray(0, 6 + Math.min(125, payload.length)))
          continue
        }
        if (opcode === 0x1 || opcode === 0x0) {
          fragChunks.push(payload)
          if (fin) {
            const msgStr = Buffer.concat(fragChunks).toString('utf8')
            fragChunks = []
            try {
              const msg = JSON.parse(msgStr)
              if (msg.id === 1) {
                if (msg.error) finish(new Error(msg.error.message || 'CDP error'))
                else finish(null, msg.result)
                return
              }
            } catch {
              /* ignore non-matching frames */
            }
          }
        }
      }
    }

    socket.on('connect', () => {
      socket.write(
        `GET ${wsPath} HTTP/1.1\r\n` +
          `Host: 127.0.0.1:${port}\r\n` +
          `Upgrade: websocket\r\n` +
          `Connection: Upgrade\r\n` +
          `Sec-WebSocket-Key: ${wsKey}\r\n` +
          `Sec-WebSocket-Version: 13\r\n\r\n`
      )
    })

    socket.on('data', (chunk) => {
      rawBuf = Buffer.concat([rawBuf, chunk])
      if (!upgraded) {
        const sep = rawBuf.indexOf('\r\n\r\n')
        if (sep === -1) return
        const head = rawBuf.subarray(0, sep).toString('utf8')
        if (!head.startsWith('HTTP/1.1 101')) {
          finish(new Error(`CDP WebSocket upgrade failed: ${head.split('\r\n')[0]}`))
          return
        }
        upgraded = true
        rawBuf = rawBuf.subarray(sep + 4)
        sendFrame(JSON.stringify({ id: 1, method, params }))
      }
      processFrames()
    })
    socket.on('error', (err) => finish(err))
  })
}

async function listCdpPages(port) {
  const res = await loopbackHttp(port, 'GET', '/json/list')
  if (res.status !== 200) throw new Error(`CDP /json/list returned HTTP ${res.status}`)
  const list = JSON.parse(res.body)
  return Array.isArray(list)
    ? list.filter((t) => t && t.type === 'page' && !String(t.url || '').startsWith('devtools://'))
    : []
}

function extractWsPath(wsUrl) {
  const m = /^ws:\/\/(?:127\.0\.0\.1|localhost|\[::1\]):\d+(\/devtools\/[^\s]+)$/i.exec(String(wsUrl || ''))
  return m ? m[1] : null
}

function buildSnapshotExpression(maxTextLength = 6000) {
  return `(() => {
    const norm = (s) => String(s || '').replace(/\\s+/g, ' ').trim();
    const isVisible = (el) => {
      if (!el || !(el instanceof Element)) return false;
      const st = window.getComputedStyle(el);
      if (st.display === 'none' || st.visibility === 'hidden' || st.opacity === '0') return false;
      const r = el.getBoundingClientRect();
      return r.width > 0 && r.height > 0;
    };
    return {
      title: document.title || '',
      url: location.href || '',
      headings: Array.from(document.querySelectorAll('h1,h2,h3,[role="heading"]')).filter(isVisible).slice(0, 30).map((e) => ({ tag: e.tagName.toLowerCase(), text: norm(e.textContent).slice(0, 140) })).filter((h) => h.text),
      buttons: Array.from(document.querySelectorAll('button,[role="button"],a[href],[role="tab"]')).filter(isVisible).slice(0, 60).map((e) => ({ tag: e.tagName.toLowerCase(), id: e.id || undefined, ariaLabel: e.getAttribute('aria-label') || undefined, text: norm(e.textContent).slice(0, 100) })).filter((b) => b.text || b.ariaLabel || b.id),
      inputs: Array.from(document.querySelectorAll('input,textarea,select,[contenteditable="true"]')).filter(isVisible).slice(0, 40).map((e) => ({ tag: e.tagName.toLowerCase(), type: e.getAttribute('type') || undefined, id: e.id || undefined, placeholder: e.getAttribute('placeholder') || undefined, ariaLabel: e.getAttribute('aria-label') || undefined })),
      text: norm(document.body ? document.body.innerText : '').slice(0, ${Math.max(200, Math.min(20_000, maxTextLength))})
    };
  })()`
}

async function launchDesktopApp(extraUrl = null) {
  if (process.platform === 'darwin') {
    const args = []
    const appPath = findInstalledAppPath()
    if (BUNDLE_ID) args.push('-b', BUNDLE_ID)
    else if (appPath) args.push('-a', appPath)
    else args.push('-a', APP_NAME)
    if (extraUrl) args.push(extraUrl)
    await execFileAsync('open', args, { timeout: 8000 })
    return { launched: true, appName: APP_NAME, bundleId: BUNDLE_ID, appPath }
  }
  throw new Error(`Launching ${APP_NAME} automatically is only configured on macOS`)
}

function decodeXml(s) {
  return s
    .replace(/&amp;/g, '&')
    .replace(/&lt;/g, '<')
    .replace(/&gt;/g, '>')
    .replace(/&quot;/g, '"')
    .replace(/&apos;/g, "'")
}

function parseSimpleXmlPlistDict(xml) {
  // Extracts top-level keys/values cleanly without choking on <date> or <data> binary blobs
  const out = {}
  const dictStart = xml.indexOf('<dict>')
  const dictEnd = xml.lastIndexOf('</dict>')
  if (dictStart === -1 || dictEnd === -1) return out
  const body = xml.slice(dictStart + 6, dictEnd)
  const tokenRe = /<key>([\s\S]*?)<\/key>\s*(<string>[\s\S]*?<\/string>|<integer>[\s\S]*?<\/integer>|<real>[\s\S]*?<\/real>|<date>[\s\S]*?<\/date>|<data>[\s\S]*?<\/data>|<true\s*\/>|<false\s*\/>|<array\s*\/>|<dict\s*\/>|<array>[\s\S]*?<\/array>|<dict>[\s\S]*?<\/dict>)/g
  let m
  while ((m = tokenRe.exec(body)) !== null) {
    const key = decodeXml(m[1].trim())
    const valRaw = m[2]
    if (valRaw.startsWith('<true')) out[key] = true
    else if (valRaw.startsWith('<false')) out[key] = false
    else if (valRaw.startsWith('<integer>')) out[key] = Number(valRaw.slice(9, -10).trim())
    else if (valRaw.startsWith('<real>')) out[key] = Number(valRaw.slice(6, -7).trim())
    else if (valRaw.startsWith('<string>')) out[key] = decodeXml(valRaw.slice(8, -9))
    else if (valRaw.startsWith('<date>')) out[key] = valRaw.slice(6, -7).trim()
    else if (valRaw.startsWith('<data>')) {
      const b64 = valRaw.slice(6, -7).replace(/\s+/g, '')
      out[key] = `<binary ${Math.floor((b64.length * 3) / 4)} bytes>`
    } else if (valRaw.startsWith('<array')) {
      const items = []
      const sRe = /<(?:string|integer|real)>([\s\S]*?)<\/(?:string|integer|real)>/g
      let sm
      while ((sm = sRe.exec(valRaw)) !== null) items.push(decodeXml(sm[1].trim()))
      out[key] = items
    } else {
      out[key] = '<dict>'
    }
  }
  return out
}

function redactSecrets(value) {
  if (Array.isArray(value)) return value.map(redactSecrets)
  if (!value || typeof value !== 'object') return value
  const out = {}
  for (const [k, v] of Object.entries(value)) {
    if (/(?:api[_-]?key|token|secret|password|auth|credential)/i.test(k)) {
      out[k] = v ? '[redacted]' : ''
    } else {
      out[k] = redactSecrets(v)
    }
  }
  return out
}

async function checkNativeRunning() {
  for (const proc of PROCESS_NAMES) {
    try {
      const { stdout } = await execFileAsync('pgrep', ['-x', proc], { timeout: 2000 })
      const pids = stdout
        .trim()
        .split(/\s+/)
        .map((n) => Number(n))
        .filter((n) => Number.isInteger(n) && n > 0)
      if (pids.length > 0) return { running: true, processName: proc, pids }
    } catch {
      /* try next name */
    }
  }
  return { running: false, processName: PROCESS_NAMES[0] || APP_NAME, pids: [] }
}

function getTools() {
  if (BRIDGE_KIND === 'vair-browser') {
    return [
      {
        name: 'get_app_status',
        description: `Check if ${APP_NAME} and its Smart CDP Bridge (port ${VAIR_PORT}) are running, plus version and tab count.`,
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'launch_app',
        description: `Launch or focus ${APP_NAME}, optionally opening a URL.`,
        inputSchema: {
          type: 'object',
          properties: { url: { type: 'string', description: 'Optional URL to open' } }
        }
      },
      {
        name: 'list_profiles',
        description: 'List all browser profiles in VAir Browser.',
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'list_tabs',
        description: 'List all open tabs across VAir Browser profiles (id, title, url, profile, active, sleeping, targetId).',
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'open_tab',
        description: 'Open a new tab in VAir Browser (background by default without stealing focus).',
        inputSchema: {
          type: 'object',
          required: ['url'],
          properties: {
            url: { type: 'string', description: 'URL to open' },
            profile: { type: 'string', description: 'Optional profile name or id' },
            select: { type: 'boolean', description: 'Focus the tab after opening (default false)' }
          }
        }
      },
      {
        name: 'activate_tab',
        description: 'Activate a VAir Browser tab by its tabId.',
        inputSchema: {
          type: 'object',
          required: ['tabId'],
          properties: { tabId: { type: 'string' }, focusWindow: { type: 'boolean' } }
        }
      },
      {
        name: 'wake_tab',
        description: 'Wake a sleeping VAir Browser tab by its tabId.',
        inputSchema: {
          type: 'object',
          required: ['tabId'],
          properties: { tabId: { type: 'string' } }
        }
      },
      {
        name: 'close_tab',
        description: 'Close a VAir Browser tab by its tabId.',
        inputSchema: {
          type: 'object',
          required: ['tabId'],
          properties: { tabId: { type: 'string' } }
        }
      },
      {
        name: 'get_page_text',
        description: 'Extract title, URL, headings, interactive controls, and visible text from a VAir Browser tab.',
        inputSchema: {
          type: 'object',
          properties: {
            targetId: { type: 'string', description: 'Optional CDP targetId (defaults to first active tab)' },
            maxTextLength: { type: 'number' }
          }
        }
      },
      {
        name: 'eval_js',
        description: 'Evaluate JavaScript in a VAir Browser tab via its loopback Smart CDP Bridge.',
        inputSchema: {
          type: 'object',
          required: ['expression'],
          properties: {
            targetId: { type: 'string' },
            expression: { type: 'string' }
          }
        }
      },
      {
        name: 'capture_screenshot',
        description: 'Capture a PNG screenshot of a VAir Browser tab.',
        inputSchema: {
          type: 'object',
          properties: { targetId: { type: 'string' } }
        }
      }
    ]
  }

  if (BRIDGE_KIND === 'macos-native') {
    const tools = [
      {
        name: 'get_app_status',
        description: `Check whether ${APP_NAME} is running, its PID(s), bundle ID, and installed app path.`,
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'launch_app',
        description: `Launch or activate ${APP_NAME}.`,
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'quit_app',
        description: `Cleanly quit ${APP_NAME}.`,
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'get_preferences',
        description: `Read ${APP_NAME} macOS UserDefaults preferences (secrets/keys automatically redacted).`,
        inputSchema: { type: 'object', properties: {} }
      },
      {
        name: 'list_windows',
        description: `List visible macOS windows of ${APP_NAME} (requires Accessibility permission if windows are present).`,
        inputSchema: { type: 'object', properties: {} }
      }
    ]
    if (WRITABLE_PREFS.size > 0) {
      tools.push({
        name: 'set_preference',
        description: `Update a safe preference key for ${APP_NAME}. Allowed keys: ${Array.from(WRITABLE_PREFS).join(', ')}.`,
        inputSchema: {
          type: 'object',
          required: ['key', 'value'],
          properties: {
            key: { type: 'string', enum: Array.from(WRITABLE_PREFS) },
            value: { description: 'Boolean, integer, or string value' }
          }
        }
      })
    }
    return tools
  }

  // Default: Electron desktop app
  return [
    {
      name: 'get_app_status',
      description: `Check if ${APP_NAME} is running, its version, bridge connection (Unix socket or CDP), and open windows.`,
      inputSchema: { type: 'object', properties: {} }
    },
    {
      name: 'launch_app',
      description: `Launch or bring ${APP_NAME} to the foreground.`,
      inputSchema: { type: 'object', properties: {} }
    },
    {
      name: 'list_windows',
      description: `List all open windows/pages inside ${APP_NAME}.`,
      inputSchema: { type: 'object', properties: {} }
    },
    {
      name: 'focus_window',
      description: `Show and focus a window of ${APP_NAME}.`,
      inputSchema: {
        type: 'object',
        properties: { windowId: { type: 'number', description: 'Optional BrowserWindow id' } }
      }
    },
    {
      name: 'get_ui_snapshot',
      description: `Inspect the live UI of ${APP_NAME} (title, URL, headings, visible buttons, inputs, and readable text).`,
      inputSchema: {
        type: 'object',
        properties: {
          windowId: { type: 'number' },
          targetId: { type: 'string' },
          maxTextLength: { type: 'number' }
        }
      }
    },
    {
      name: 'click_element',
      description: `Click a button, tab, or link inside ${APP_NAME} by CSS selector or visible label text.`,
      inputSchema: {
        type: 'object',
        properties: {
          windowId: { type: 'number' },
          targetId: { type: 'string' },
          selector: { type: 'string' },
          text: { type: 'string' }
        }
      }
    },
    {
      name: 'type_text',
      description: `Type text into an input or textarea inside ${APP_NAME} matched by CSS selector.`,
      inputSchema: {
        type: 'object',
        required: ['selector', 'text'],
        properties: {
          windowId: { type: 'number' },
          targetId: { type: 'string' },
          selector: { type: 'string' },
          text: { type: 'string' },
          clear: { type: 'boolean' },
          submit: { type: 'boolean' }
        }
      }
    },
    {
      name: 'eval_js',
      description: `Evaluate a JavaScript expression inside ${APP_NAME}'s renderer window.`,
      inputSchema: {
        type: 'object',
        required: ['expression'],
        properties: {
          windowId: { type: 'number' },
          targetId: { type: 'string' },
          expression: { type: 'string' }
        }
      }
    },
    {
      name: 'capture_screenshot',
      description: `Capture a PNG screenshot of ${APP_NAME}'s active window.`,
      inputSchema: {
        type: 'object',
        properties: { windowId: { type: 'number' }, targetId: { type: 'string' } }
      }
    }
  ]
}

function okText(data) {
  return {
    content: [{ type: 'text', text: typeof data === 'string' ? data : JSON.stringify(data, null, 2) }]
  }
}

function errText(message) {
  return {
    isError: true,
    content: [{ type: 'text', text: String(message) }]
  }
}

async function handleVairTool(name, args) {
  if (name === 'launch_app') {
    return okText(await launchDesktopApp(typeof args.url === 'string' ? args.url : null))
  }
  if (name === 'get_app_status') {
    const appPath = findInstalledAppPath()
    try {
      const st = await loopbackHttp(VAIR_PORT, 'GET', '/vair/status')
      if (st.status === 200) {
        return okText({
          running: true,
          bridge: 'vair-smart-cdp',
          bridgeUrl: `http://127.0.0.1:${VAIR_PORT}`,
          appPath,
          bundleId: BUNDLE_ID,
          ...JSON.parse(st.body)
        })
      }
    } catch {
      /* fall through */
    }
    const unix = findLiveUnixBridge()
    if (unix) {
      return okText({ running: true, bridge: 'unix-socket', ...(await callUnixBridge(unix, 'get_status')) })
    }
    return okText({
      running: false,
      appName: APP_NAME,
      bundleId: BUNDLE_ID,
      appPath,
      hint: `Start ${APP_NAME} or call launch_app, and make sure Smart Agent Bridge is enabled in vair://labs.`
    })
  }
  if (name === 'list_profiles') {
    const res = await loopbackHttp(VAIR_PORT, 'GET', '/vair/profiles')
    return okText(JSON.parse(res.body))
  }
  if (name === 'list_tabs') {
    const res = await loopbackHttp(VAIR_PORT, 'GET', '/vair/tabs')
    return okText(JSON.parse(res.body))
  }
  if (name === 'open_tab') {
    const res = await loopbackHttp(VAIR_PORT, 'POST', '/vair/tabs', {
      url: args.url,
      ...(args.profile ? { profile: args.profile } : {}),
      select: args.select === true
    })
    return okText(JSON.parse(res.body))
  }
  if (name === 'activate_tab') {
    const res = await loopbackHttp(VAIR_PORT, 'POST', `/vair/tabs/${encodeURIComponent(args.tabId)}/activate`, {
      focusWindow: args.focusWindow === true
    })
    return okText(JSON.parse(res.body))
  }
  if (name === 'wake_tab') {
    const res = await loopbackHttp(VAIR_PORT, 'POST', `/vair/tabs/${encodeURIComponent(args.tabId)}/wake`)
    return okText(JSON.parse(res.body))
  }
  if (name === 'close_tab') {
    const res = await loopbackHttp(VAIR_PORT, 'DELETE', `/vair/tabs/${encodeURIComponent(args.tabId)}`)
    return okText(JSON.parse(res.body))
  }

  // CDP-backed page inspection on :9224
  const pages = await listCdpPages(VAIR_PORT)
  const target =
    (typeof args.targetId === 'string' && pages.find((p) => p.id === args.targetId)) || pages[0]
  if (!target) return errText('No open web tab found on VAir Smart Bridge.')
  const wsPath = extractWsPath(target.webSocketDebuggerUrl)
  if (!wsPath) return errText('Target has no loopback WebSocket URL.')

  if (name === 'get_page_text') {
    const res = await sendLoopbackCdpCommand(VAIR_PORT, wsPath, 'Runtime.evaluate', {
      expression: buildSnapshotExpression(typeof args.maxTextLength === 'number' ? args.maxTextLength : 6000),
      returnByValue: true
    })
    return okText({ targetId: target.id, ...(res?.result?.value || {}) })
  }
  if (name === 'eval_js') {
    const res = await sendLoopbackCdpCommand(VAIR_PORT, wsPath, 'Runtime.evaluate', {
      expression: String(args.expression || ''),
      returnByValue: true,
      awaitPromise: true
    })
    return okText({ targetId: target.id, value: res?.result?.value, exception: res?.exceptionDetails || null })
  }
  if (name === 'capture_screenshot') {
    const res = await sendLoopbackCdpCommand(VAIR_PORT, wsPath, 'Page.captureScreenshot', { format: 'png' })
    if (!res?.data) return errText('Screenshot returned empty data')
    return {
      content: [
        { type: 'image', data: res.data, mimeType: 'image/png' },
        { type: 'text', text: JSON.stringify({ targetId: target.id, title: target.title, url: target.url }) }
      ]
    }
  }
  return errText(`Unknown VAir Browser tool: ${name}`)
}

async function handleNativeMacTool(name, args) {
  if (name === 'get_app_status') {
    const proc = await checkNativeRunning()
    const appPath = findInstalledAppPath()
    let version = null
    if (appPath && existsSync(join(appPath, 'Contents', 'Info.plist'))) {
      try {
        const { stdout } = await execFileAsync(
          'plutil',
          ['-extract', 'CFBundleShortVersionString', 'raw', '-o', '-', join(appPath, 'Contents', 'Info.plist')],
          { timeout: 2000 }
        )
        version = stdout.trim() || null
      } catch {
        /* ignore */
      }
    }
    return okText({
      appName: APP_NAME,
      bundleId: BUNDLE_ID,
      version,
      appPath,
      bridge: 'macos-native',
      ...proc
    })
  }
  if (name === 'launch_app') {
    return okText(await launchDesktopApp())
  }
  if (name === 'quit_app') {
    const target = BUNDLE_ID ? `application id "${BUNDLE_ID}"` : `application "${APP_NAME}"`
    await execFileAsync('osascript', ['-e', `tell ${target} to quit`], { timeout: 5000 })
    return okText({ quit: true, appName: APP_NAME })
  }
  if (name === 'get_preferences') {
    if (!PREF_DOMAIN) return errText('No macOS preferences domain configured.')
    try {
      const { stdout: plistXml } = await execFileAsync('defaults', ['export', PREF_DOMAIN, '-'], {
        timeout: 4000,
        maxBuffer: 2 * 1024 * 1024
      })
      let parsed
      try {
        const jsonOut = await new Promise((resolve, reject) => {
          const child = execFile('plutil', ['-convert', 'json', '-o', '-', '--', '-'], { timeout: 4000 }, (err, stdout) => {
            if (err) reject(err)
            else resolve(stdout)
          })
          child.stdin?.end(plistXml)
        })
        parsed = JSON.parse(String(jsonOut))
      } catch {
        parsed = parseSimpleXmlPlistDict(plistXml)
      }
      return okText({ domain: PREF_DOMAIN, preferences: redactSecrets(parsed) })
    } catch (err) {
      return errText(`Could not read preferences for ${PREF_DOMAIN}: ${err instanceof Error ? err.message : String(err)}`)
    }
  }
  if (name === 'set_preference') {
    const key = String(args.key || '')
    if (!WRITABLE_PREFS.has(key)) return errText(`Preference key '${key}' is not writable.`)
    if (!PREF_DOMAIN) return errText('No macOS preferences domain configured.')
    const val = args.value
    let flag = '-string'
    let serialized = String(val)
    if (typeof val === 'boolean') {
      flag = '-bool'
      serialized = val ? 'TRUE' : 'FALSE'
    } else if (typeof val === 'number' && Number.isInteger(val)) {
      flag = '-int'
      serialized = String(val)
    }
    await execFileAsync('defaults', ['write', PREF_DOMAIN, key, flag, serialized], { timeout: 4000 })
    return okText({ updated: true, domain: PREF_DOMAIN, key, value: val })
  }
  if (name === 'list_windows') {
    const procName = PROCESS_NAMES[0] || APP_NAME
    try {
      const { stdout } = await execFileAsync(
        'osascript',
        ['-e', `tell application "System Events" to get name of every window of process "${procName}"`],
        { timeout: 3000 }
      )
      const names = stdout.trim() ? stdout.trim().split(/,\s*/) : []
      return okText({ processName: procName, windows: names })
    } catch (err) {
      return okText({
        processName: procName,
        windows: [],
        note: err instanceof Error ? err.message : String(err)
      })
    }
  }
  return errText(`Unknown native tool: ${name}`)
}

async function handleElectronTool(name, args) {
  if (name === 'launch_app') {
    const launched = await launchDesktopApp()
    const deadline = Date.now() + 4000
    while (Date.now() < deadline) {
      if (findLiveUnixBridge() || findLiveCdpRegistration()) break
      await new Promise((r) => setTimeout(r, 250))
    }
    return okText({
      ...launched,
      bridgeReady: Boolean(findLiveUnixBridge() || findLiveCdpRegistration())
    })
  }

  // 1. Prefer the app's own 0600 Unix-socket MCP bridge
  const unix = findLiveUnixBridge()
  if (unix) {
    if (name === 'get_app_status') {
      const st = await callUnixBridge(unix, 'get_status')
      return okText({ running: true, bridge: 'unix-socket', appPath: findInstalledAppPath(), ...st })
    }
    if (name === 'capture_screenshot') {
      const shot = await callUnixBridge(unix, 'capture_screenshot', args)
      return {
        content: [
          { type: 'image', data: shot.dataBase64, mimeType: shot.mimeType || 'image/png' },
          {
            type: 'text',
            text: JSON.stringify({
              windowId: shot.windowId,
              title: shot.title,
              width: shot.width,
              height: shot.height
            })
          }
        ]
      }
    }
    return okText(await callUnixBridge(unix, name, args))
  }

  // 2. Fallback to loopback Electron CDP registration (for running internal apps prior to restart)
  const cdp = findLiveCdpRegistration()
  if (cdp) {
    const pages = await listCdpPages(cdp.port)
    if (name === 'get_app_status') {
      return okText({
        running: true,
        bridge: 'electron-cdp',
        appId: cdp.appId,
        appName: cdp.appName,
        bundleId: BUNDLE_ID,
        appPath: findInstalledAppPath(),
        pid: cdp.pid,
        mode: cdp.mode,
        cdpPort: cdp.port,
        windowCount: pages.length,
        windows: pages.map((p) => ({ id: p.id, title: p.title, url: p.url }))
      })
    }
    if (name === 'list_windows') {
      return okText({
        bridge: 'electron-cdp',
        windows: pages.map((p) => ({ id: p.id, title: p.title, url: p.url, type: p.type }))
      })
    }
    const target =
      (typeof args.targetId === 'string' && pages.find((p) => p.id === args.targetId)) || pages[0]
    if (!target) return errText(`No renderer page available inside ${APP_NAME}.`)
    const wsPath = extractWsPath(target.webSocketDebuggerUrl)
    if (!wsPath) return errText(`Renderer page inside ${APP_NAME} has no loopback WebSocket URL.`)

    if (name === 'focus_window') {
      await sendLoopbackCdpCommand(cdp.port, wsPath, 'Page.bringToFront', {})
      return okText({ focused: true, targetId: target.id, title: target.title })
    }
    if (name === 'get_ui_snapshot') {
      const res = await sendLoopbackCdpCommand(cdp.port, wsPath, 'Runtime.evaluate', {
        expression: buildSnapshotExpression(typeof args.maxTextLength === 'number' ? args.maxTextLength : 6000),
        returnByValue: true
      })
      return okText({ targetId: target.id, ...(res?.result?.value || {}) })
    }
    if (name === 'click_element') {
      const expr = `(() => {
        const selector = ${JSON.stringify(args.selector || null)};
        const text = ${JSON.stringify(args.text || null)};
        const norm = (s) => String(s || '').replace(/\\s+/g, ' ').trim();
        let el = selector ? document.querySelector(selector) : null;
        if (!el && text) {
          const needle = text.toLowerCase();
          const all = Array.from(document.querySelectorAll('button,[role="button"],a,[role="tab"],[role="menuitem"]'));
          el = all.find((c) => norm(c.getAttribute('aria-label') || c.textContent || '').toLowerCase().includes(needle)) || null;
        }
        if (!el) return { clicked: false, error: 'Element not found' };
        el.click();
        return { clicked: true, tag: el.tagName.toLowerCase(), label: norm(el.getAttribute('aria-label') || el.textContent || '').slice(0, 100) };
      })()`
      const res = await sendLoopbackCdpCommand(cdp.port, wsPath, 'Runtime.evaluate', {
        expression: expr,
        returnByValue: true
      })
      return okText(res?.result?.value || { clicked: false })
    }
    if (name === 'type_text') {
      const expr = `(() => {
        const el = document.querySelector(${JSON.stringify(args.selector || '')});
        if (!el) return { ok: false, error: 'Element not found' };
        el.focus();
        const proto = el instanceof HTMLTextAreaElement ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
        const setter = Object.getOwnPropertyDescriptor(proto, 'value')?.set;
        const nextVal = ${args.clear !== false ? 'true' : 'false'} ? ${JSON.stringify(args.text || '')} : (el.value || '') + ${JSON.stringify(args.text || '')};
        if (setter) setter.call(el, nextVal); else el.value = nextVal;
        el.dispatchEvent(new Event('input', { bubbles: true }));
        el.dispatchEvent(new Event('change', { bubbles: true }));
        return { ok: true };
      })()`
      const res = await sendLoopbackCdpCommand(cdp.port, wsPath, 'Runtime.evaluate', {
        expression: expr,
        returnByValue: true
      })
      return okText(res?.result?.value || { ok: false })
    }
    if (name === 'eval_js') {
      const res = await sendLoopbackCdpCommand(cdp.port, wsPath, 'Runtime.evaluate', {
        expression: String(args.expression || ''),
        returnByValue: true,
        awaitPromise: true
      })
      return okText({ targetId: target.id, value: res?.result?.value, exception: res?.exceptionDetails || null })
    }
    if (name === 'capture_screenshot') {
      const res = await sendLoopbackCdpCommand(cdp.port, wsPath, 'Page.captureScreenshot', { format: 'png' })
      if (!res?.data) return errText('Screenshot returned empty data')
      return {
        content: [
          { type: 'image', data: res.data, mimeType: 'image/png' },
          { type: 'text', text: JSON.stringify({ targetId: target.id, title: target.title }) }
        ]
      }
    }
  }

  // 3. App is not currently running with an active bridge
  if (name === 'get_app_status') {
    const appPath = findInstalledAppPath()
    return okText({
      running: false,
      appId: APP_ID,
      appName: APP_NAME,
      bundleId: BUNDLE_ID,
      appPath,
      bridge: 'none',
      hint: `${APP_NAME} is not currently exposing an active MCP bridge. Launch it with launch_app (or rebuild/restart with the latest build).`
    })
  }
  return errText(`${APP_NAME} is not running with an active MCP bridge. Call launch_app first or restart ${APP_NAME}.`)
}

async function handleRpc(msg) {
  const { id, method, params = {} } = msg
  if (method === 'initialize') {
    const requested = typeof params.protocolVersion === 'string' ? params.protocolVersion : '2024-11-05'
    const protocolVersion = PROTOCOL_VERSIONS.has(requested) ? requested : '2024-11-05'
    return {
      jsonrpc: '2.0',
      id,
      result: {
        protocolVersion,
        capabilities: { tools: {} },
        serverInfo: {
          name: `${APP_ID}-mcp`,
          version: String(MANIFEST.version || '1.0.0')
        }
      }
    }
  }
  if (method === 'notifications/initialized' || method === 'notifications/cancelled' || id === undefined) {
    return null
  }
  if (method === 'ping') {
    return { jsonrpc: '2.0', id, result: {} }
  }
  if (method === 'tools/list') {
    return { jsonrpc: '2.0', id, result: { tools: getTools() } }
  }
  if (method === 'resources/list') {
    return { jsonrpc: '2.0', id, result: { resources: [] } }
  }
  if (method === 'prompts/list') {
    return { jsonrpc: '2.0', id, result: { prompts: [] } }
  }
  if (method === 'tools/call') {
    const toolName = typeof params.name === 'string' ? params.name : ''
    const toolArgs = params.arguments && typeof params.arguments === 'object' ? params.arguments : {}
    try {
      let result
      if (BRIDGE_KIND === 'vair-browser') result = await handleVairTool(toolName, toolArgs)
      else if (BRIDGE_KIND === 'macos-native') result = await handleNativeMacTool(toolName, toolArgs)
      else result = await handleElectronTool(toolName, toolArgs)
      return { jsonrpc: '2.0', id, result }
    } catch (err) {
      return {
        jsonrpc: '2.0',
        id,
        result: errText(err instanceof Error ? err.message : String(err))
      }
    }
  }
  return {
    jsonrpc: '2.0',
    id,
    error: { code: -32601, message: `Method not found: ${method}` }
  }
}

// Stdio transport supporting both newline-delimited JSON (MCP standard) and Content-Length framing
let inputBuf = Buffer.alloc(0)
let useContentLength = false
let inFlightCount = 0
let stdinEnded = false

function maybeExit() {
  if (stdinEnded && inFlightCount === 0) {
    process.exit(0)
  }
}

function sendResponse(obj) {
  const json = JSON.stringify(obj)
  if (useContentLength) {
    process.stdout.write(`Content-Length: ${Buffer.byteLength(json, 'utf8')}\r\n\r\n${json}`)
  } else {
    process.stdout.write(`${json}\n`)
  }
}

async function dispatchRaw(rawJson) {
  inFlightCount++
  try {
    const parsed = JSON.parse(rawJson)
    const response = await handleRpc(parsed)
    if (response) sendResponse(response)
  } catch (err) {
    sendResponse({
      jsonrpc: '2.0',
      id: null,
      error: { code: -32700, message: `Parse error: ${err instanceof Error ? err.message : String(err)}` }
    })
  } finally {
    inFlightCount--
    maybeExit()
  }
}

function drainBuffer() {
  while (inputBuf.length > 0) {
    // Skip leading CR/LF whitespace for newline framing
    let start = 0
    while (start < inputBuf.length && (inputBuf[start] === 0x0a || inputBuf[start] === 0x0d)) start++
    if (start > 0) inputBuf = inputBuf.subarray(start)
    if (inputBuf.length === 0) return

    const headAscii = inputBuf.subarray(0, Math.min(32, inputBuf.length)).toString('ascii')
    if (/^Content-Length:/i.test(headAscii)) {
      useContentLength = true
      const sep = inputBuf.indexOf('\r\n\r\n')
      if (sep === -1) return
      const headerStr = inputBuf.subarray(0, sep).toString('ascii')
      const m = /Content-Length:\s*(\d+)/i.exec(headerStr)
      if (!m) {
        inputBuf = inputBuf.subarray(sep + 4)
        continue
      }
      const len = Number(m[1])
      if (inputBuf.length < sep + 4 + len) return
      const body = inputBuf.subarray(sep + 4, sep + 4 + len).toString('utf8')
      inputBuf = inputBuf.subarray(sep + 4 + len)
      void dispatchRaw(body)
    } else {
      const nl = inputBuf.indexOf(0x0a)
      if (nl === -1) return
      const line = inputBuf.subarray(0, nl).toString('utf8').trim()
      inputBuf = inputBuf.subarray(nl + 1)
      if (line) void dispatchRaw(line)
    }
  }
}

process.stdin.on('data', (chunk) => {
  inputBuf = Buffer.concat([inputBuf, Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk)])
  drainBuffer()
})
process.stdin.on('end', () => {
  stdinEnded = true
  maybeExit()
})
process.stdin.resume()
