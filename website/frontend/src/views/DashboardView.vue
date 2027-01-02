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
  temuan_utama?: string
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

function formatAiDate(raw?: string) {
  if (!raw) return '—'
  const parts = raw.split(' ')
  if (parts.length === 2) {
    const [y, m, d] = parts[0].split('-')
    return `${d}/${m}/${y} ${parts[1]} WIB`
  }
  return raw
}

function toggleRelay() {
  handleRelay(meter.relayOn ? 'off' : 'on')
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
  <div class="space-y-5">
    <!-- BARIS 1: Daya Aktif & Daya Semu -->
    <section class="grid grid-cols-1 md:grid-cols-2 gap-4">
      <div class="bg-[#1E1E1E] p-5 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between">
        <span class="text-xs font-medium text-[#9E9E9E] tracking-wide">
          Daya Aktif (Beban Kerja)
        </span>
        <div class="py-4 flex items-center justify-center gap-4">
          <div
            class="w-12 h-12 rounded-xl bg-[#3B82F6]/15 border border-[#3B82F6]/30 text-[#3B82F6] flex items-center justify-center flex-shrink-0"
          >
            <Zap class="w-6 h-6" />
          </div>
          <div class="flex items-baseline gap-2">
            <span class="text-4xl sm:text-5xl font-extrabold tabular-nums text-[#E0E0E0] tracking-tight">
              {{ meter.deviceReady ? meter.power.toFixed(1) : '—' }}
            </span>
            <span class="text-sm font-semibold text-[#9E9E9E]">Watt</span>
          </div>
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-5 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between">
        <span class="text-xs font-medium text-[#9E9E9E] tracking-wide">
          Daya Semu (Volt x Ampere)
        </span>
        <div class="py-4 flex items-center justify-center gap-4">
          <div
            class="w-12 h-12 rounded-xl bg-amber-500/15 border border-amber-500/30 text-amber-400 flex items-center justify-center flex-shrink-0"
          >
            <Gauge class="w-6 h-6" />
          </div>
          <div class="flex items-baseline gap-2">
            <span class="text-4xl sm:text-5xl font-extrabold tabular-nums text-amber-400 tracking-tight">
              {{ meter.deviceReady ? meter.apparentPower.toFixed(1) : '—' }}
            </span>
            <span class="text-sm font-semibold text-[#9E9E9E]">VA</span>
          </div>
        </div>
      </div>
    </section>

    <!-- BARIS 2: Sisa Kuota Listrik (dengan tombol Kelola Saldo) & Estimasi Waktu -->
    <section class="grid grid-cols-1 md:grid-cols-2 gap-4">
      <div
        class="rounded-[18px] border border-[#2E2E2E] overflow-hidden flex flex-col justify-between relative bg-gradient-to-b from-[#1E1E1E] via-[#2d3a0f] to-[#465a11] p-5 shadow-sm"
      >
        <div class="flex items-center justify-between gap-2">
          <span class="text-xs font-medium text-[#E0E0E0]/90 tracking-wide uppercase">
            Sisa Kuota Listrik
          </span>
          <button
            type="button"
            class="inline-flex items-center gap-1.5 px-3 py-1 rounded-full bg-black/35 hover:bg-black/55 border border-white/15 hover:border-white/30 text-[11px] font-semibold text-[#E0E0E0] transition active:scale-[0.98] cursor-pointer"
            @click="saldoModalOpen = true"
          >
            <Wallet class="w-3.5 h-3.5 text-emerald-300" />
            <span>Kelola Saldo</span>
          </button>
        </div>

        <div class="my-3 text-center">
          <div class="flex items-center justify-center gap-2.5">
            <Wallet class="w-8 h-8 text-[#E0E0E0]/90" />
            <div class="flex items-baseline gap-1.5">
              <span class="text-4xl sm:text-5xl font-extrabold tabular-nums text-[#E0E0E0] tracking-tight">
                {{ meter.deviceReady ? meter.saldoKwh.toFixed(2) : '—' }}
              </span>
              <span class="text-sm font-bold text-[#E0E0E0]/80">/kWh</span>
            </div>
          </div>
          <div class="mt-3 flex justify-center">
            <div
              class="inline-flex items-center gap-1.5 px-3 py-1 rounded-full bg-[#E0E0E0] text-neutral-900 text-xs font-bold shadow-md"
            >
              <span>Disinkronkan MicroSD</span>
            </div>
          </div>
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-5 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between">
        <span class="text-xs font-medium text-[#9E9E9E] tracking-wide">
          Perkiraan Sisa Waktu Pemakaian
        </span>
        <div class="my-3 text-center">
          <div class="flex items-center justify-center gap-2.5">
            <Timer class="w-8 h-8 text-amber-400" />
            <div class="flex items-baseline gap-1.5">
              <span class="text-4xl sm:text-5xl font-extrabold tabular-nums text-[#E0E0E0] tracking-tight">
                {{ meter.deviceReady ? meter.runwayHours.toFixed(1) : '—' }}
              </span>
              <span class="text-sm font-semibold text-[#9E9E9E]">Jam Tersisa</span>
            </div>
          </div>
          <div class="mt-3 flex justify-center">
            <span
              class="inline-flex items-center gap-1 px-3 py-0.5 rounded-full bg-emerald-500/20 text-emerald-400 border border-emerald-500/30 text-[11px] font-semibold"
            >
              Proyeksi Pola Konsumsi 6 Jam
            </span>
          </div>
        </div>
      </div>
    </section>

    <!-- BARIS 3: Parameter True-RMS -->
    <section class="grid grid-cols-1 sm:grid-cols-3 gap-4">
      <div class="bg-[#1E1E1E] p-4 sm:p-5 rounded-[18px] border border-[#2E2E2E]">
        <span class="text-xs font-medium text-[#9E9E9E] tracking-wide">Tegangan Listrik (RMS)</span>
        <div class="mt-3 flex items-center gap-2.5">
          <Activity class="w-6 h-6 text-emerald-400" />
          <div class="flex items-baseline gap-1.5">
            <span class="text-3xl sm:text-4xl font-extrabold tabular-nums text-emerald-400 tracking-tight">
              {{ meter.deviceReady ? meter.voltage.toFixed(1) : '—' }}
            </span>
            <span class="text-sm font-semibold text-[#9E9E9E]">Volt</span>
          </div>
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-4 sm:p-5 rounded-[18px] border border-[#2E2E2E]">
        <span class="text-xs font-medium text-[#9E9E9E] tracking-wide">Kuat Arus Beban (RMS)</span>
        <div class="mt-3 flex items-center gap-2.5">
          <Waves class="w-6 h-6 text-purple-400" />
          <div class="flex items-baseline gap-1.5">
            <span class="text-3xl sm:text-4xl font-extrabold tabular-nums text-purple-400 tracking-tight">
              {{ meter.deviceReady ? meter.current.toFixed(3) : '—' }}
            </span>
            <span class="text-sm font-semibold text-[#9E9E9E]">Ampere</span>
          </div>
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-4 sm:p-5 rounded-[18px] border border-[#2E2E2E]">
        <span class="text-xs font-medium text-[#9E9E9E] tracking-wide">Faktor Daya (Cos φ)</span>
        <div class="mt-3 flex items-center gap-2.5">
          <Compass class="w-6 h-6 text-sky-400" />
          <div class="flex items-baseline gap-1.5">
            <span class="text-3xl sm:text-4xl font-extrabold tabular-nums text-sky-400 tracking-tight">
              {{ meter.deviceReady ? meter.pf.toFixed(1) : '—' }}
            </span>
            <span class="text-sm font-semibold text-[#9E9E9E]">%</span>
          </div>
        </div>
      </div>
    </section>

    <!-- BARIS 4: Saran AI (LLM) -->
    <section class="bg-[#1E1E1E] rounded-[18px] border border-[#2E2E2E] overflow-hidden">
      <div class="px-5 py-3 border-b border-[#2E2E2E] flex flex-wrap items-center justify-between gap-2">
        <div class="flex items-center gap-2">
          <Bot class="w-4 h-4 text-[#3B82F6]" />
          <h2 class="text-sm font-bold text-[#E0E0E0] tracking-wide">Saran AI (LLM)</h2>
          <span
            v-if="aiAdvice"
            class="text-[10px] px-1.5 py-0.5 rounded border border-[#2E2E2E] text-[#9E9E9E]"
          >
            {{ aiAdvice.source === 'llm' ? aiModel || 'LLM' : 'berbasis aturan' }}
          </span>
        </div>
        <div class="flex items-center gap-3">
          <span class="text-xs text-[#9E9E9E] hidden sm:inline tabular-nums">
            Dibuat: <span class="text-[#E0E0E0]">{{ formatAiDate(aiAdvice?.generated_at) }}</span>
          </span>
          <button
            type="button"
            :disabled="aiLoading"
            class="px-4 py-1.5 rounded-full bg-[#3B82F6] hover:bg-blue-600 text-white text-xs font-semibold flex items-center gap-1.5 transition active:scale-[0.98] disabled:opacity-60"
            @click="requestAI"
          >
            <Loader2 v-if="aiLoading" class="w-3.5 h-3.5 animate-spin" />
            <Sparkles v-else class="w-3.5 h-3.5" />
            <span>{{ aiLoading ? 'Menganalisis...' : 'Minta Saran AI' }}</span>
          </button>
        </div>
      </div>

      <div class="p-4 sm:p-5 text-xs sm:text-sm space-y-3">
        <template v-if="aiAdvice">
          <div class="flex flex-wrap items-center gap-2">
            <span
              class="px-2 py-0.5 rounded text-[10px] font-bold border"
              :class="urgencyClass(aiAdvice.urgensi)"
            >
              {{ aiAdvice.urgensi }}
            </span>
            <strong class="text-[#E0E0E0]">{{ aiAdvice.dss_title }}</strong>
          </div>
          <p
            v-if="aiAdvice.temuan_utama"
            class="text-xs text-sky-300 bg-sky-500/10 border border-sky-500/20 rounded-md px-3 py-2"
          >
            <strong class="font-semibold">Temuan Utama:</strong> {{ aiAdvice.temuan_utama }}
          </p>
          <p class="text-[#D4D4D4] leading-relaxed">{{ aiAdvice.ringkasan_kondisi }}</p>
          <div
            v-if="aiAdvice.tindakan_rekomendasi?.length"
            class="border-l-2 border-[#3B82F6]/50 pl-3.5 py-1 space-y-1.5"
          >
            <span class="font-semibold text-[#E0E0E0] block text-xs">Rekomendasi Tindakan</span>
            <ul class="list-disc list-inside space-y-1 text-[#D4D4D4]">
              <li v-for="(item, idx) in aiAdvice.tindakan_rekomendasi" :key="idx">
                {{ item }}
              </li>
            </ul>
          </div>
          <div class="flex flex-wrap items-center justify-between gap-2 text-xs">
            <span class="text-emerald-400">{{ aiAdvice.dampak_tindakan }}</span>
            <span class="text-amber-400 font-medium">{{ aiAdvice.saran_token }}</span>
          </div>
          <p v-if="aiAdvice.source !== 'llm'" class="text-[11px] text-amber-400">
            LLM tidak tersedia ({{ aiAdvice.error || 'tidak aktif' }}); menampilkan saran berbasis aturan.
          </p>
        </template>
        <p v-else-if="!aiEnabled" class="text-amber-400">
          LLM belum aktif: atur environment variable <span class="font-mono">LLM_API_KEY</span> di server.
        </p>
        <p v-else class="text-[#9E9E9E]">
          Saran berbasis pola konsumsi database dibuat otomatis pukul 08:00, 14:00, dan 20:00 (02:00 dilewati) atau saat status darurat. Tekan tombol untuk meminta saran terbaru.
        </p>
      </div>
      <div class="px-5 py-2 border-t border-[#2E2E2E] text-[11px] text-[#9E9E9E]">
        Saran AI bersifat penasihat. Proteksi beban MCB tetap berasal dari aturan deterministik di atas.
      </div>
    </section>

    <!-- BARIS 5: Kontrol Relay -->
    <section class="bg-[#1E1E1E] rounded-[18px] border border-[#2E2E2E] overflow-hidden">
      <div class="px-4 sm:px-5 py-3 border-b border-[#2E2E2E] flex flex-col sm:flex-row sm:items-center sm:justify-between gap-1 sm:gap-2">
        <div class="flex items-center gap-2">
          <Power class="w-4 h-4 text-amber-400 flex-shrink-0" />
          <h2 class="text-sm font-bold text-[#E0E0E0] tracking-wide">Kontrol Relay</h2>
          <span class="text-[10px] px-1.5 py-0.5 rounded border border-[#2E2E2E] text-[#9E9E9E] flex-shrink-0">MQTT Publisher</span>
        </div>
        <div class="text-[10px] text-[#9E9E9E] truncate">
          <span class="text-[#5E5E5E]">topic:</span> jairu/powermeter/relay/control
        </div>
      </div>
      <div class="p-4 sm:p-5">
        <div class="grid grid-cols-1 min-[400px]:grid-cols-2 gap-4 items-center">
          <div class="flex items-center gap-3">
            <span
              class="w-3.5 h-3.5 rounded-full border flex-shrink-0 transition-all duration-300"
              :class="
                meter.relayOn
                  ? 'bg-emerald-400 border-emerald-500 shadow-[0_0_6px_rgba(52,211,153,0.7)]'
                  : 'bg-rose-500 border-rose-600'
              "
            />
            <div class="min-w-0">
              <div class="text-xs text-[#9E9E9E]">Status Relay</div>
              <div class="text-sm font-bold truncate" :class="meter.relayOn ? 'text-emerald-400' : 'text-rose-400'">
                {{ meter.relayOn ? 'MENYALA (ON)' : 'MATI (OFF)' }}
              </div>
            </div>
          </div>

          <div class="flex items-center gap-3 min-[400px]:justify-end">
            <button
              type="button"
              class="relative inline-flex items-center h-8 w-16 rounded-full border-2 transition-all duration-300 cursor-pointer flex-shrink-0"
              :class="meter.relayOn ? 'border-emerald-500/60 bg-emerald-500/20' : 'border-[#2E2E2E] bg-[#121212]'"
              :aria-pressed="meter.relayOn"
              aria-label="Toggle Relay"
              @click="toggleRelay"
            >
              <span
                class="inline-block w-6 h-6 rounded-full shadow transform transition-transform duration-300"
                :class="meter.relayOn ? 'bg-emerald-400 translate-x-9' : 'bg-[#3E3E3E] translate-x-0.5'"
              />
            </button>

            <div class="flex gap-1.5">
              <button
                type="button"
                :disabled="relayBusy"
                class="px-4 py-1.5 rounded-full bg-emerald-600 hover:bg-emerald-500 text-white text-xs font-semibold flex items-center gap-1 transition active:scale-[0.98] disabled:opacity-50"
                @click="handleRelay('on')"
              >
                <Power class="w-3.5 h-3.5" /><span>ON</span>
              </button>
              <button
                type="button"
                :disabled="relayBusy"
                class="px-4 py-1.5 rounded-full bg-rose-700 hover:bg-rose-600 text-white text-xs font-semibold flex items-center gap-1 transition active:scale-[0.98] disabled:opacity-50"
                @click="handleRelay('off')"
              >
                <Power class="w-3.5 h-3.5" /><span>OFF</span>
              </button>
            </div>
          </div>
        </div>
        <div class="mt-2 h-4">
          <span
            v-if="relayFeedback"
            class="text-xs italic"
            :class="relayFeedback.isError ? 'text-rose-400' : 'text-emerald-400'"
          >
            {{ relayFeedback.text }}
          </span>
        </div>
      </div>
    </section>

    <!-- BARIS 6: Live Chart & Proyeksi 24 Jam -->
    <section class="grid grid-cols-1 lg:grid-cols-3 gap-4">
      <div class="lg:col-span-2 bg-[#1E1E1E] p-5 rounded-[18px] border border-[#2E2E2E] flex flex-col">
        <div class="flex flex-wrap items-center justify-between gap-2 mb-2">
          <div>
            <h3 class="text-sm font-bold text-[#E0E0E0] flex items-center gap-2">
              <LineChart class="w-4 h-4 text-[#3B82F6]" />
              <span>Aliran Beban Real-time</span>
            </h3>
            <p class="text-xs text-[#9E9E9E] mt-0.5">Area chart zoom otomatis</p>
          </div>
          <div class="flex items-center gap-3 text-xs text-[#D4D4D4]">
            <span class="inline-flex items-center gap-1.5">
              <span class="w-3 h-1 bg-[#3B82F6] rounded-sm inline-block" /> Daya Aktif (W)
            </span>
            <span class="inline-flex items-center gap-1.5">
              <span class="w-3 h-1 bg-amber-400 rounded-sm inline-block" /> Daya Semu (VA)
            </span>
          </div>
        </div>
        <LivePowerChart :points="meter.livePoints" :contract-va="meter.kontrakDayaVa" />
      </div>

      <div class="bg-[#1E1E1E] p-5 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between">
        <div>
          <h3 class="text-sm font-bold text-[#E0E0E0] flex items-center gap-2">
            <BarChart3 class="w-4 h-4 text-[#3B82F6]" />
            <span>Proyeksi 24 Jam</span>
          </h3>
          <p class="text-xs text-[#9E9E9E] mt-0.5">Bar chart multi-horizon per 6 jam</p>
        </div>

        <ForecastBarChart
          :q1="meter.q1"
          :q2="meter.q2"
          :q3="meter.q3"
          :q4="meter.q4"
          :timestamp="meter.lastForecastTimestamp"
        />

        <div class="mt-4 pt-3 border-t border-[#2E2E2E] text-xs text-[#9E9E9E] text-center tabular-nums">
          <template v-if="meter.forecastTotalKwh > 0">
            Total proyeksi 24 jam:
            <strong class="text-white font-bold">{{ meter.forecastTotalKwh.toFixed(2) }} kWh</strong>
            (est. <strong class="text-amber-400 font-bold">Rp {{ meter.forecastEstCostRp.toLocaleString('id-ID') }}</strong>)
          </template>
          <span v-else class="text-amber-400">Mengumpulkan buffer awal TinyML...</span>
        </div>
      </div>
    </section>

    <SaldoModal :open="saldoModalOpen" @close="saldoModalOpen = false" />
  </div>
</template>
