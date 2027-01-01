import { defineStore } from 'pinia'
import { ref, computed } from 'vue'

export interface TelemetryPacket {
  voltage: number
  current: number
  power: number
  apparent_power: number
  pf: number
  saldo_kwh: number
  runway_hours: number
  q1: number
  q2: number
  q3: number
  q4: number
  timestamp: string
  forecast_timestamp?: string
  kontrak_daya_va: number
  tarif_per_kwh: number
  device_ready: boolean
  relay_on: boolean
  age_s: number
}

export interface LivePoint {
  time: string
  power: number
  apparent: number
}

export type ConnectionState = 'connecting' | 'waiting' | 'stale' | 'live' | 'disconnected'

const MAX_LIVE_POINTS = 60

export const useMeterStore = defineStore('meter', () => {
  const voltage = ref(0)
  const current = ref(0)
  const power = ref(0)
  const apparentPower = ref(0)
  const pf = ref(0)
  const saldoKwh = ref(0)
  const runwayHours = ref(0)
  const q1 = ref(0)
  const q2 = ref(0)
  const q3 = ref(0)
  const q4 = ref(0)
  const timestamp = ref('')
  const lastForecastTimestamp = ref('')
  const kontrakDayaVa = ref(1300)
  const tarifPerKwh = ref(1444.7)
  const deviceReady = ref(false)
  const relayOn = ref(false)

  const wsOpen = ref(false)
  const lastPacketMs = ref(0)
  const livePoints = ref<LivePoint[]>([])
  const nowMs = ref(Date.now())

  let ws: WebSocket | null = null
  let reconnectTimer: number | null = null
  let tickerTimer: number | null = null

  const connectionState = computed<ConnectionState>(() => {
    if (!wsOpen.value) return 'disconnected'
    if (lastPacketMs.value === 0) return 'waiting'
    if (nowMs.value - lastPacketMs.value > 10_000) return 'stale'
    return 'live'
  })

  const connectionLabel = computed(() => {
    switch (connectionState.value) {
      case 'live':
        return 'ESP32 Terhubung'
      case 'waiting':
        return 'Menunggu Data ESP32'
      case 'stale':
        return 'ESP32 Tidak Mengirim'
      case 'connecting':
        return 'Menghubungkan...'
      default:
        return 'Terputus'
    }
  })

  const loadPercent = computed(() => {
    if (!kontrakDayaVa.value) return 0
    return Math.min(100, Math.round((apparentPower.value / kontrakDayaVa.value) * 100))
  })

  const forecastTotalKwh = computed(() => q1.value + q2.value + q3.value + q4.value)
  const forecastEstCostRp = computed(() => Math.round(forecastTotalKwh.value * tarifPerKwh.value))

  function applyPacket(data: Partial<TelemetryPacket>) {
    voltage.value = Number(data.voltage ?? 0)
    current.value = Number(data.current ?? 0)
    power.value = Number(data.power ?? 0)
    apparentPower.value = Number(data.apparent_power ?? 0)
    pf.value = Number(data.pf ?? 0)
    saldoKwh.value = Number(data.saldo_kwh ?? 0)
    runwayHours.value = Number(data.runway_hours ?? 0)
    const nextQ1 = Number(data.q1 ?? 0)
    const nextQ2 = Number(data.q2 ?? 0)
    const nextQ3 = Number(data.q3 ?? 0)
    const nextQ4 = Number(data.q4 ?? 0)
    const hasForecast = nextQ1 > 0 || nextQ2 > 0 || nextQ3 > 0 || nextQ4 > 0
    const forecastChanged =
      nextQ1 !== q1.value ||
      nextQ2 !== q2.value ||
      nextQ3 !== q3.value ||
      nextQ4 !== q4.value
    if (data.forecast_timestamp) {
      lastForecastTimestamp.value = data.forecast_timestamp
    } else if (hasForecast && (forecastChanged || !lastForecastTimestamp.value)) {
      lastForecastTimestamp.value = data.timestamp || timestamp.value
    }

    q1.value = nextQ1
    q2.value = nextQ2
    q3.value = nextQ3
    q4.value = nextQ4
    if (data.timestamp) timestamp.value = data.timestamp
    if (data.kontrak_daya_va) kontrakDayaVa.value = Number(data.kontrak_daya_va)
    if (data.tarif_per_kwh) tarifPerKwh.value = Number(data.tarif_per_kwh)
    if (typeof data.relay_on === 'boolean') relayOn.value = data.relay_on

    if (data.device_ready) {
      deviceReady.value = true
      lastPacketMs.value = Date.now() - (Number(data.age_s) || 0) * 1000
    }

    const timeLabel =
      (data.timestamp || '').split(' ')[1] ||
      new Date().toLocaleTimeString('id-ID', { hour12: false })

    livePoints.value.push({
      time: timeLabel,
      power: power.value,
      apparent: apparentPower.value,
    })
    if (livePoints.value.length > MAX_LIVE_POINTS) {
      livePoints.value.shift()
    }
  }

  function connect() {
    if (ws && (ws.readyState === WebSocket.OPEN || ws.readyState === WebSocket.CONNECTING)) {
      return
    }
    if (!tickerTimer) {
      tickerTimer = window.setInterval(() => {
        nowMs.value = Date.now()
      }, 1000)
    }

    const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:'
    ws = new WebSocket(`${protocol}//${window.location.host}/ws`)

    ws.onopen = () => {
      wsOpen.value = true
      lastPacketMs.value = 0
    }

    ws.onmessage = (event) => {
      try {
        const packet = JSON.parse(event.data) as Partial<TelemetryPacket>
        applyPacket(packet)
      } catch {
        // ignore invalid payload
      }
    }

    ws.onclose = () => {
      wsOpen.value = false
      ws = null
      if (reconnectTimer) clearTimeout(reconnectTimer)
      reconnectTimer = window.setTimeout(connect, 3000)
    }
  }

  function disconnect() {
    if (reconnectTimer) {
      clearTimeout(reconnectTimer)
      reconnectTimer = null
    }
    if (tickerTimer) {
      clearInterval(tickerTimer)
      tickerTimer = null
    }
    ws?.close()
    ws = null
  }

  async function setRelay(target: 'on' | 'off') {
    const prev = relayOn.value
    relayOn.value = target === 'on'
    try {
      const res = await fetch(`/api/relay/${target}`, { method: 'POST' })
      const json = await res.json()
      if (res.ok && json.status === 'success') {
        relayOn.value = Boolean(json.relay_on)
        return { ok: true, message: `Perintah ${json.published} terkirim` }
      }
      relayOn.value = prev
      return { ok: false, message: json.detail || 'Gagal mengirim perintah relay' }
    } catch {
      relayOn.value = prev
      return { ok: false, message: 'Koneksi ke server gagal' }
    }
  }

  async function topupSaldo(amount: number) {
    const res = await fetch('/api/saldo/topup', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ amount }),
    })
    const json = await res.json()
    if (res.ok && json.status === 'success') {
      return { ok: true, message: `Perintah ${json.published || `TOPUP:${amount.toFixed(2)}`} terkirim` }
    }
    return { ok: false, message: json.detail || 'Gagal mengirim perintah tambah saldo' }
  }

  async function deductSaldo(amount: number) {
    const res = await fetch('/api/saldo/deduct', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ amount }),
    })
    const json = await res.json()
    if (res.ok && json.status === 'success') {
      return { ok: true, message: `Perintah ${json.published || `DEDUCT:${amount.toFixed(2)}`} terkirim` }
    }
    return { ok: false, message: json.detail || 'Gagal mengirim perintah kurangi saldo' }
  }

  async function resetSaldo() {
    const res = await fetch('/api/saldo/reset', { method: 'POST' })
    const json = await res.json()
    if (res.ok && json.status === 'success') {
      return { ok: true, message: 'Perintah RESET_SALDO terkirim ke perangkat' }
    }
    return { ok: false, message: json.detail || 'Gagal mengirim perintah reset saldo' }
  }

  return {
    voltage,
    current,
    power,
    apparentPower,
    pf,
    saldoKwh,
    runwayHours,
    q1,
    q2,
    q3,
    q4,
    timestamp,
    lastForecastTimestamp,
    kontrakDayaVa,
    tarifPerKwh,
    deviceReady,
    relayOn,
    livePoints,
    connectionState,
    connectionLabel,
    loadPercent,
    forecastTotalKwh,
    forecastEstCostRp,
    connect,
    disconnect,
    setRelay,
    topupSaldo,
    deductSaldo,
    resetSaldo,
  }
})
