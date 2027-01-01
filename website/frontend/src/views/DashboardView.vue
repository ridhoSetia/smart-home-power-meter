<script setup lang="ts">
import { ref, onMounted, onUnmounted } from 'vue'
import {
  Zap,
  Gauge,
  Wallet,
  Timer,
  Activity,
  Waves,
  Compass,
  Power,
  Sparkles,
  Loader2,
  Bot,
  BarChart3,
  LineChart,
} from 'lucide-vue-next'
import { useMeterStore } from '../stores/meter'
import SaldoModal from '../components/SaldoModal.vue'
import LivePowerChart from '../components/LivePowerChart.vue'
import ForecastBarChart from '../components/ForecastBarChart.vue'

interface AIAdvice {
  urgensi: string
  dss_title: string
  ringkasan_kondisi: string
  tindakan_rekomendasi: string[]
  dampak_tindakan: string
  saran_token: string
  generated_at: string
  source: string
  error?: string
}

const meter = useMeterStore()
const saldoModalOpen = ref(false)
const relayBusy = ref(false)
const relayFeedback = ref<{ text: string; isError: boolean } | null>(null)
let relayTimer: number | null = null

const aiLoading = ref(false)
const aiAdvice = ref<AIAdvice | null>(null)
const aiModel = ref('')
const aiEnabled = ref(true)
let aiPollTimer: number | null = null

async function handleRelay(target: 'on' | 'off') {
  if (relayBusy.value) return
  relayBusy.value = true
  const res = await meter.setRelay(target)
  relayFeedback.value = { text: res.message, isError: !res.ok }
  if (relayTimer) clearTimeout(relayTimer)
  relayTimer = window.setTimeout(() => {
    relayFeedback.value = null
  }, 2500)
  relayBusy.value = false
}

async function fetchAIStatus() {
  try {
    const res = await fetch('/api/ai-advisory')
    const json = await res.json()
    if (json.status === 'success' && json.data) {
      aiEnabled.value = Boolean(json.data.enabled)
      aiModel.value = json.data.model || ''
      if (json.data.advice) aiAdvice.value = json.data.advice
    }
  } catch {
    // ignore background polling error
  }
}

async function requestAI() {
  if (aiLoading.value) return
  aiLoading.value = true
  try {
    const res = await fetch('/api/ai-advisory', { method: 'POST' })
    const json = await res.json()
    if (json.status === 'success' && json.data?.advice) {
      aiModel.value = json.data.model || ''
      aiAdvice.value = json.data.advice
    }
  } finally {
    aiLoading.value = false
  }
}

function urgencyClass(u: string) {
  if (u === 'BAHAYA') return 'text-rose-400 bg-rose-500/10 border-rose-500/30'
  if (u === 'WASPADA') return 'text-amber-400 bg-amber-500/10 border-amber-500/30'
  return 'text-emerald-400 bg-emerald-500/10 border-emerald-500/30'
}

onMounted(() => {
  fetchAIStatus()
  aiPollTimer = window.setInterval(fetchAIStatus, 10_000)
})

onUnmounted(() => {
  if (aiPollTimer) clearInterval(aiPollTimer)
})
</script>

<template>
  <div class="space-y-4">
    <!-- ROW 1: Primary Power Readout -->
    <section class="grid grid-cols-1 md:grid-cols-2 gap-4">
      <!-- Daya Aktif -->
      <div
        class="bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col justify-between relative overflow-hidden"
      >
        <div class="flex items-center justify-between">
          <span class="text-[11px] font-medium uppercase tracking-wider text-zinc-400">
            Daya Aktif
          </span>
          <div class="w-8 h-8 rounded-lg bg-blue-500/10 border border-blue-500/20 text-blue-400 flex items-center justify-center">
            <Zap class="w-4 h-4" />
          </div>
        </div>
        <div class="mt-4 flex items-baseline gap-2">
          <span class="font-mono text-4xl sm:text-5xl font-bold tracking-tight text-zinc-100 tabular-nums">
            {{ meter.deviceReady ? meter.power.toFixed(1) : '—' }}
          </span>
          <span class="font-mono text-sm font-medium text-zinc-500">W</span>
        </div>
      </div>

      <!-- Daya Semu -->
      <div
        class="bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col justify-between relative overflow-hidden"
      >
        <div class="flex items-center justify-between">
          <span class="text-[11px] font-medium uppercase tracking-wider text-zinc-400">
            Daya Semu
          </span>
          <div class="w-8 h-8 rounded-lg bg-amber-500/10 border border-amber-500/20 text-amber-400 flex items-center justify-center">
            <Gauge class="w-4 h-4" />
          </div>
        </div>
        <div class="mt-4 flex items-baseline gap-2">
          <span class="font-mono text-4xl sm:text-5xl font-bold tracking-tight text-amber-400 tabular-nums">
            {{ meter.deviceReady ? meter.apparentPower.toFixed(1) : '—' }}
          </span>
          <span class="font-mono text-sm font-medium text-zinc-500">VA</span>
        </div>
      </div>
    </section>

    <!-- ROW 2: Quota (with Kelola Saldo button) & Runway -->
    <section class="grid grid-cols-1 md:grid-cols-2 gap-4">
      <!-- Sisa Kuota Listrik -->
      <div
        class="rounded-2xl border border-emerald-500/25 bg-gradient-to-br from-[#111114] via-[#101c16] to-[#0d261a] p-5 flex flex-col justify-between"
      >
        <div class="flex items-center justify-between gap-2">
          <span class="text-[11px] font-medium uppercase tracking-wider text-emerald-200/80">
            Sisa Kuota Listrik
          </span>
          <button
            type="button"
            class="inline-flex items-center gap-1.5 px-2.5 py-1 rounded-lg bg-black/40 hover:bg-black/60 border border-emerald-400/25 hover:border-emerald-400/50 text-[11px] font-semibold text-emerald-300 transition cursor-pointer"
            @click="saldoModalOpen = true"
          >
            <Wallet class="w-3.5 h-3.5" />
            <span>Kelola Saldo</span>
          </button>
        </div>

        <div class="mt-4 flex items-baseline gap-2">
          <span class="font-mono text-4xl sm:text-5xl font-bold tracking-tight text-white tabular-nums">
            {{ meter.deviceReady ? meter.saldoKwh.toFixed(2) : '—' }}
          </span>
          <span class="font-mono text-sm font-medium text-emerald-300/70">kWh</span>
        </div>
      </div>

      <!-- Perkiraan Sisa Waktu -->
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col justify-between">
        <div class="flex items-center justify-between gap-2">
          <span class="text-[11px] font-medium uppercase tracking-wider text-zinc-400">
            Estimasi Sisa Waktu
          </span>
          <div class="w-8 h-8 rounded-lg bg-zinc-900 border border-[#232329] text-amber-400 flex items-center justify-center">
            <Timer class="w-4 h-4" />
          </div>
        </div>
        <div class="mt-4 flex items-baseline gap-2">
          <span class="font-mono text-4xl sm:text-5xl font-bold tracking-tight text-zinc-100 tabular-nums">
            {{ meter.deviceReady ? meter.runwayHours.toFixed(1) : '—' }}
          </span>
          <span class="font-mono text-sm font-medium text-zinc-500">Jam</span>
        </div>
      </div>
    </section>

    <!-- ROW 3: True-RMS Metrics -->
    <section class="grid grid-cols-3 gap-3 sm:gap-4">
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="flex items-center gap-1.5 text-[11px] text-zinc-400">
          <Activity class="w-3.5 h-3.5 text-emerald-400" />
          <span class="truncate">Tegangan</span>
        </div>
        <div class="mt-2.5 flex items-baseline gap-1">
          <span class="font-mono text-xl sm:text-2xl font-bold text-emerald-400 tabular-nums">
            {{ meter.deviceReady ? meter.voltage.toFixed(1) : '—' }}
          </span>
          <span class="font-mono text-[11px] text-zinc-500">V</span>
        </div>
      </div>

      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="flex items-center gap-1.5 text-[11px] text-zinc-400">
          <Waves class="w-3.5 h-3.5 text-purple-400" />
          <span class="truncate">Arus</span>
        </div>
        <div class="mt-2.5 flex items-baseline gap-1">
          <span class="font-mono text-xl sm:text-2xl font-bold text-purple-400 tabular-nums">
            {{ meter.deviceReady ? meter.current.toFixed(3) : '—' }}
          </span>
          <span class="font-mono text-[11px] text-zinc-500">A</span>
        </div>
      </div>

      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="flex items-center gap-1.5 text-[11px] text-zinc-400">
          <Compass class="w-3.5 h-3.5 text-sky-400" />
          <span class="truncate">Cos φ</span>
        </div>
        <div class="mt-2.5 flex items-baseline gap-1">
          <span class="font-mono text-xl sm:text-2xl font-bold text-sky-400 tabular-nums">
            {{ meter.deviceReady ? meter.pf.toFixed(1) : '—' }}
          </span>
          <span class="font-mono text-[11px] text-zinc-500">%</span>
        </div>
      </div>
    </section>

    <!-- ROW 4: Live Chart & TinyML 24h Forecast -->
    <section class="grid grid-cols-1 lg:grid-cols-3 gap-4">
      <div class="lg:col-span-2 bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col">
        <div class="flex flex-wrap items-center justify-between gap-2 mb-3">
          <div class="flex items-center gap-2">
            <LineChart class="w-4 h-4 text-blue-400" />
            <h2 class="text-sm font-semibold text-zinc-100">Aliran Beban Real-time</h2>
          </div>
          <div class="flex items-center gap-4 text-[11px] text-zinc-400 font-mono">
            <span class="inline-flex items-center gap-1.5">
              <span class="w-3 h-0.5 bg-blue-500 rounded-full" />
              Aktif (W)
            </span>
            <span class="inline-flex items-center gap-1.5">
              <span class="w-3 h-0.5 bg-amber-400 rounded-full" />
              Semu (VA)
            </span>
          </div>
        </div>
        <LivePowerChart :points="meter.livePoints" :contract-va="meter.kontrakDayaVa" />
      </div>

      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col justify-between">
        <div>
          <div class="flex items-center gap-2 mb-1">
            <BarChart3 class="w-4 h-4 text-blue-400" />
            <h2 class="text-sm font-semibold text-zinc-100">Proyeksi 24 Jam</h2>
          </div>
          <p class="text-[11px] text-zinc-500">Horizon TinyML per 6 jam (kWh)</p>
        </div>

        <ForecastBarChart
          :q1="meter.q1"
          :q2="meter.q2"
          :q3="meter.q3"
          :q4="meter.q4"
          :timestamp="meter.timestamp"
        />

        <div class="pt-3 mt-3 border-t border-[#1f1f24] text-center text-xs font-mono text-zinc-400 tabular-nums">
          <template v-if="meter.forecastTotalKwh > 0">
            Total: <span class="text-zinc-100 font-semibold">{{ meter.forecastTotalKwh.toFixed(2) }} kWh</span>
            <span class="text-zinc-600 mx-1.5">·</span>
            <span class="text-amber-400">Rp {{ meter.forecastEstCostRp.toLocaleString('id-ID') }}</span>
          </template>
          <span v-else class="text-zinc-500">Mengumpulkan buffer TinyML...</span>
        </div>
      </div>
    </section>

    <!-- ROW 5: Relay Control & AI Advisor -->
    <section class="grid grid-cols-1 lg:grid-cols-3 gap-4">
      <!-- Relay Control -->
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col justify-between gap-4">
        <div class="flex items-center justify-between">
          <div class="flex items-center gap-2">
            <Power class="w-4 h-4 text-amber-400" />
            <h2 class="text-sm font-semibold text-zinc-100">Kontrol Relay</h2>
          </div>
          <span
            class="px-2 py-0.5 rounded-full text-[10px] font-mono font-semibold border"
            :class="
              meter.relayOn
                ? 'text-emerald-400 bg-emerald-500/10 border-emerald-500/30'
                : 'text-rose-400 bg-rose-500/10 border-rose-500/30'
            "
          >
            {{ meter.relayOn ? 'ON' : 'OFF' }}
          </span>
        </div>

        <div class="grid grid-cols-2 gap-2.5">
          <button
            type="button"
            :disabled="relayBusy"
            class="py-2.5 rounded-xl bg-emerald-600 hover:bg-emerald-500 text-white text-xs font-semibold flex items-center justify-center gap-1.5 transition disabled:opacity-50"
            @click="handleRelay('on')"
          >
            <Power class="w-3.5 h-3.5" />
            <span>Nyalakan</span>
          </button>
          <button
            type="button"
            :disabled="relayBusy"
            class="py-2.5 rounded-xl bg-rose-600/20 hover:bg-rose-600/30 border border-rose-500/30 text-rose-400 text-xs font-semibold flex items-center justify-center gap-1.5 transition disabled:opacity-50"
            @click="handleRelay('off')"
          >
            <Power class="w-3.5 h-3.5" />
            <span>Matikan</span>
          </button>
        </div>

        <p
          v-if="relayFeedback"
          class="text-[11px] font-mono"
          :class="relayFeedback.isError ? 'text-rose-400' : 'text-emerald-400'"
        >
          {{ relayFeedback.text }}
        </p>
        <p v-else class="text-[10px] font-mono text-zinc-600 truncate">
          topic: jairu/powermeter/relay/control
        </p>
      </div>

      <!-- Saran AI (LLM) -->
      <div class="lg:col-span-2 bg-[#111114] border border-[#232329] rounded-2xl p-5 flex flex-col gap-3">
        <div class="flex flex-wrap items-center justify-between gap-2">
          <div class="flex items-center gap-2">
            <Bot class="w-4 h-4 text-blue-400" />
            <h2 class="text-sm font-semibold text-zinc-100">Saran AI (LLM)</h2>
            <span
              v-if="aiAdvice"
              class="text-[10px] font-mono px-1.5 py-0.5 rounded bg-zinc-900 border border-[#232329] text-zinc-400"
            >
              {{ aiAdvice.source === 'llm' ? aiModel || 'LLM' : 'rule-based' }}
            </span>
          </div>
          <button
            type="button"
            :disabled="aiLoading"
            class="px-3 py-1.5 rounded-lg bg-blue-600 hover:bg-blue-500 text-white text-xs font-semibold inline-flex items-center gap-1.5 transition disabled:opacity-50"
            @click="requestAI"
          >
            <Loader2 v-if="aiLoading" class="w-3.5 h-3.5 animate-spin" />
            <Sparkles v-else class="w-3.5 h-3.5" />
            <span>{{ aiLoading ? 'Menganalisis...' : 'Minta Saran AI' }}</span>
          </button>
        </div>

        <div v-if="aiAdvice" class="space-y-2.5 text-xs">
          <div class="flex flex-wrap items-center gap-2">
            <span
              class="px-2 py-0.5 rounded text-[10px] font-mono font-bold border"
              :class="urgencyClass(aiAdvice.urgensi)"
            >
              {{ aiAdvice.urgensi }}
            </span>
            <span class="font-semibold text-zinc-200">{{ aiAdvice.dss_title }}</span>
          </div>
          <p class="text-zinc-400 leading-relaxed">{{ aiAdvice.ringkasan_kondisi }}</p>
          <ul
            v-if="aiAdvice.tindakan_rekomendasi?.length"
            class="list-disc list-inside space-y-1 text-zinc-300 bg-[#09090b] border border-[#1f1f24] rounded-xl p-3"
          >
            <li v-for="(item, idx) in aiAdvice.tindakan_rekomendasi" :key="idx">
              {{ item }}
            </li>
          </ul>
        </div>
        <p v-else-if="!aiEnabled" class="text-xs text-amber-400">
          LLM belum aktif — atur <span class="font-mono">LLM_API_KEY</span> di server.
        </p>
        <p v-else class="text-xs text-zinc-500">
          Saran akan muncul otomatis saat status berubah. Tekan <span class="text-zinc-300">Minta Saran AI</span> untuk analisis terbaru.
        </p>
      </div>
    </section>

    <!-- Saldo Modal -->
    <SaldoModal :open="saldoModalOpen" @close="saldoModalOpen = false" />
  </div>
</template>
