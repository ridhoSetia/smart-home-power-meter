<script setup lang="ts">
import { ref, computed, onMounted } from 'vue'
import {
  FileSpreadsheet,
  Filter,
  Calculator,
  TrendingUp,
  Zap,
  PieChart,
  AreaChart,
  Activity,
  Wallet,
  Network,
  ListChecks,
} from 'lucide-vue-next'
import HistoryAreaChart, { type ChartSeries } from '../components/HistoryAreaChart.vue'

interface TelemetryRow {
  timestamp: string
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
}

interface HistorySummary {
  total_records: number
  total_kwh: number
  peak_va: number
  peak_watt: number
  avg_pf: number
  estimated_cost_rp: number
  kontrak_daya_va?: number
}

const startDate = ref('')
const endDate = ref('')
const activePreset = ref<'today' | '7days' | '30days' | 'custom'>('today')
const loading = ref(false)
const errorMsg = ref('')

const summary = ref<HistorySummary>({
  total_records: 0,
  total_kwh: 0,
  peak_va: 0,
  peak_watt: 0,
  avg_pf: 0,
  estimated_cost_rp: 0,
  kontrak_daya_va: 1300,
})
const series = ref<TelemetryRow[]>([])
const tableData = ref<TelemetryRow[]>([])

const contractLimit = computed(() => Math.round(summary.value.kontrak_daya_va || 1300))

const formattedKwh = computed(() => {
  const v = Number(summary.value.total_kwh || 0)
  return v < 1 ? v.toFixed(3) : v.toFixed(2)
})

const labels = computed(() => {
  if (!series.value.length) return []
  const multiDay =
    series.value[0].timestamp.slice(0, 10) !==
    series.value[series.value.length - 1].timestamp.slice(0, 10)
  return series.value.map((d) =>
    multiDay ? d.timestamp.slice(5, 16) : d.timestamp.split(' ')[1] || d.timestamp
  )
})

const powerSeries = computed<ChartSeries[]>(() => [
  { name: 'Daya Semu (VA)', data: series.value.map((d) => Number(d.apparent_power || 0)), color: '#F59E0B', dashed: true },
  { name: 'Daya Aktif (Watt)', data: series.value.map((d) => Number(d.power || 0)), color: '#3B82F6' },
])

const viSeries = computed<ChartSeries[]>(() => [
  { name: 'Tegangan (V)', data: series.value.map((d) => Number(d.voltage || 0)), color: '#10B981', axis: 'left' },
  { name: 'Arus (A)', data: series.value.map((d) => Number(d.current || 0)), color: '#A855F7', axis: 'right' },
])

const saldoSeries = computed<ChartSeries[]>(() => [
  { name: 'Saldo (kWh)', data: series.value.map((d) => Number(d.saldo_kwh || 0)), color: '#10B981', axis: 'left' },
  { name: 'Sisa Waktu (Jam)', data: series.value.map((d) => Number(d.runway_hours || 0)), color: '#F59E0B', axis: 'right' },
])

const forecastSeries = computed<ChartSeries[]>(() => [
  { name: 'Q1 (0-6 jam)', data: series.value.map((d) => Number(d.q1 || 0)), color: '#3B82F6' },
  { name: 'Q2 (6-12 jam)', data: series.value.map((d) => Number(d.q2 || 0)), color: '#60A5FA' },
  { name: 'Q3 (12-18 jam)', data: series.value.map((d) => Number(d.q3 || 0)), color: '#93C5FD' },
  { name: 'Q4 (18-24 jam)', data: series.value.map((d) => Number(d.q4 || 0)), color: '#10B981' },
])

function formatDateInput(d: Date) {
  const pad = (n: number) => String(n).padStart(2, '0')
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())}`
}

function setPreset(preset: 'today' | '7days' | '30days') {
  activePreset.value = preset
  const today = new Date()
  endDate.value = formatDateInput(today)
  if (preset === 'today') {
    startDate.value = formatDateInput(today)
  } else if (preset === '7days') {
    const past = new Date()
    past.setDate(today.getDate() - 7)
    startDate.value = formatDateInput(past)
  } else {
    const past = new Date()
    past.setDate(today.getDate() - 30)
    startDate.value = formatDateInput(past)
  }
  loadHistoryData()
}

async function loadHistoryData() {
  loading.value = true
  errorMsg.value = ''
  try {
    const res = await fetch(
      `/api/history?start_date=${encodeURIComponent(startDate.value)}&end_date=${encodeURIComponent(endDate.value)}&limit=150`
    )
    const json = await res.json()
    if (!res.ok || json.status !== 'success') {
      throw new Error(json.detail || 'Gagal memuat data riwayat')
    }
    summary.value = json.summary
    series.value = json.series || []
    tableData.value = json.table_data || []
  } catch (err) {
    errorMsg.value = err instanceof Error ? err.message : 'Gagal memuat data'
  } finally {
    loading.value = false
  }
}

async function downloadCSV() {
  errorMsg.value = ''
  const url = `/api/history/export?start_date=${encodeURIComponent(startDate.value)}&end_date=${encodeURIComponent(endDate.value)}`
  try {
    const res = await fetch(url)
    if (!res.ok) {
      throw new Error('Gagal mengunduh file CSV')
    }
    const blob = await res.blob()
    const disposition = res.headers.get('Content-Disposition') || ''
    const match = disposition.match(/filename="?([^";]+)"?/i)
    const filename = match ? match[1] : `power_meter_${startDate.value}_${endDate.value}.csv`

    const objectUrl = URL.createObjectURL(blob)
    const link = document.createElement('a')
    link.href = objectUrl
    link.download = filename
    document.body.appendChild(link)
    link.click()
    link.remove()
    URL.revokeObjectURL(objectUrl)
  } catch (err) {
    errorMsg.value = err instanceof Error ? err.message : 'Gagal mengunduh file CSV'
  }
}

function forecastSum(row: TelemetryRow) {
  return (
    Number(row.q1 || 0) +
    Number(row.q2 || 0) +
    Number(row.q3 || 0) +
    Number(row.q4 || 0)
  )
}

onMounted(() => {
  setPreset('today')
})
</script>

<template>
  <div class="space-y-5">
    <!-- Header & Filter Tanggal -->
    <section class="bg-[#1E1E1E] border border-[#2E2E2E] rounded-[18px] p-4 sm:p-5 space-y-4">
      <div class="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 class="text-base sm:text-lg font-bold text-[#E0E0E0]">
            Riwayat &amp; Audit Pemakaian Listrik
          </h1>
          <p class="text-xs text-[#9E9E9E] mt-0.5">
            Analisis tren parameter True-RMS dan konsumsi kuota energi prabayar
          </p>
        </div>

        <div class="flex flex-wrap items-center gap-2 w-full sm:w-auto">
          <div class="inline-flex flex-1 sm:flex-none rounded-full border border-[#2E2E2E] p-0.5 bg-[#121212]">
            <button
              type="button"
              class="flex-1 sm:flex-none px-2.5 sm:px-3 py-1.5 sm:py-1 text-xs rounded-full font-medium transition whitespace-nowrap"
              :class="activePreset === 'today' ? 'bg-[#262626] text-[#E0E0E0]' : 'text-[#9E9E9E] hover:text-[#E0E0E0]'"
              @click="setPreset('today')"
            >
              Hari Ini
            </button>
            <button
              type="button"
              class="flex-1 sm:flex-none px-2.5 sm:px-3 py-1.5 sm:py-1 text-xs rounded-full font-medium transition whitespace-nowrap"
              :class="activePreset === '7days' ? 'bg-[#262626] text-[#E0E0E0]' : 'text-[#9E9E9E] hover:text-[#E0E0E0]'"
              @click="setPreset('7days')"
            >
              7 Hari
            </button>
            <button
              type="button"
              class="flex-1 sm:flex-none px-2.5 sm:px-3 py-1.5 sm:py-1 text-xs rounded-full font-medium transition whitespace-nowrap"
              :class="activePreset === '30days' ? 'bg-[#262626] text-[#E0E0E0]' : 'text-[#9E9E9E] hover:text-[#E0E0E0]'"
              @click="setPreset('30days')"
            >
              30 Hari
            </button>
          </div>
          <button
            type="button"
            class="w-full sm:w-auto px-4 py-1.5 text-xs bg-emerald-600 hover:bg-emerald-500 text-white rounded-full transition active:scale-[0.98] font-medium inline-flex items-center justify-center gap-1.5"
            @click="downloadCSV"
          >
            <FileSpreadsheet class="w-3.5 h-3.5" />
            <span>Unduh CSV</span>
          </button>
        </div>
      </div>

      <form
        class="grid grid-cols-1 sm:grid-cols-12 gap-3 items-end"
        @submit.prevent="activePreset = 'custom'; loadHistoryData()"
      >
        <div class="sm:col-span-5">
          <label for="startDate" class="block text-xs font-medium text-[#9E9E9E] mb-1">
            Mulai Tanggal
          </label>
          <input
            id="startDate"
            v-model="startDate"
            type="date"
            class="w-full bg-[#121212] border border-[#2E2E2E] rounded-md px-3 py-1.5 text-xs md:text-sm text-[#E0E0E0] focus:outline-none focus:border-[#3B82F6] min-h-[38px]"
          />
        </div>
        <div class="sm:col-span-5">
          <label for="endDate" class="block text-xs font-medium text-[#9E9E9E] mb-1">
            Sampai Tanggal
          </label>
          <input
            id="endDate"
            v-model="endDate"
            type="date"
            class="w-full bg-[#121212] border border-[#2E2E2E] rounded-md px-3 py-1.5 text-xs md:text-sm text-[#E0E0E0] focus:outline-none focus:border-[#3B82F6] min-h-[38px]"
          />
        </div>
        <div class="sm:col-span-2">
          <button
            type="submit"
            :disabled="loading"
            class="w-full bg-[#3B82F6] hover:bg-blue-600 text-white font-medium py-1.5 px-4 rounded-full text-xs md:text-sm transition active:scale-[0.98] flex items-center justify-center gap-1.5 min-h-[38px] disabled:opacity-60"
          >
            <Filter class="w-3.5 h-3.5" />
            <span>Terapkan</span>
          </button>
        </div>
      </form>
    </section>

    <!-- KPI Cards -->
    <section class="grid grid-cols-2 lg:grid-cols-4 gap-2.5 sm:gap-3 md:gap-4">
      <div class="bg-[#1E1E1E] p-3 sm:p-4 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between min-w-0">
        <div>
          <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-medium flex items-center justify-between gap-1">
            <span class="truncate">Total Konsumsi</span>
            <Calculator class="w-3.5 h-3.5 sm:w-4 sm:h-4 text-[#9E9E9E] flex-shrink-0" />
          </span>
          <div class="text-xl sm:text-3xl font-extrabold tabular-nums text-[#E0E0E0] mt-1 flex items-baseline gap-1">
            <span class="truncate">{{ formattedKwh }}</span>
            <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-normal">kWh</span>
          </div>
        </div>
        <div class="mt-2.5 sm:mt-3 pt-2 border-t border-[#2E2E2E] text-[10px] sm:text-[11px] text-[#9E9E9E] truncate">
          Est. Biaya:
          <span class="font-semibold text-amber-400 tabular-nums">
            Rp {{ (summary.estimated_cost_rp || 0).toLocaleString('id-ID') }}
          </span>
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-3 sm:p-4 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between min-w-0">
        <div>
          <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-medium flex items-center justify-between gap-1">
            <span class="truncate">Beban Puncak</span>
            <TrendingUp class="w-3.5 h-3.5 sm:w-4 sm:h-4 text-amber-400 flex-shrink-0" />
          </span>
          <div class="text-xl sm:text-3xl font-extrabold tabular-nums text-amber-400 mt-1 flex items-baseline gap-1">
            <span class="truncate">{{ summary.peak_va }}</span>
            <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-normal">VA</span>
          </div>
        </div>
        <div class="mt-2.5 sm:mt-3 pt-2 border-t border-[#2E2E2E] text-[10px] sm:text-[11px] text-[#9E9E9E] truncate">
          Daya <span class="font-semibold text-[#E0E0E0] tabular-nums">{{ contractLimit }} VA</span>
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-3 sm:p-4 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between min-w-0">
        <div>
          <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-medium flex items-center justify-between gap-1">
            <span class="truncate">Daya Aktif Puncak</span>
            <Zap class="w-3.5 h-3.5 sm:w-4 sm:h-4 text-[#3B82F6] flex-shrink-0" />
          </span>
          <div class="text-xl sm:text-3xl font-extrabold tabular-nums text-[#3B82F6] mt-1 flex items-baseline gap-1">
            <span class="truncate">{{ summary.peak_watt }}</span>
            <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-normal">W</span>
          </div>
        </div>
        <div class="mt-2.5 sm:mt-3 pt-2 border-t border-[#2E2E2E] text-[10px] sm:text-[11px] text-[#9E9E9E] truncate">
          Peak Real Load
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-3 sm:p-4 rounded-[18px] border border-[#2E2E2E] flex flex-col justify-between min-w-0">
        <div>
          <span class="text-[11px] sm:text-xs text-[#9E9E9E] font-medium flex items-center justify-between gap-1">
            <span class="truncate">Rata-rata PF</span>
            <PieChart class="w-3.5 h-3.5 sm:w-4 sm:h-4 text-emerald-400 flex-shrink-0" />
          </span>
          <div class="text-xl sm:text-3xl font-extrabold tabular-nums text-emerald-400 mt-1 truncate">
            {{ Number(summary.avg_pf || 0).toFixed(1) }} %
          </div>
        </div>
        <div class="mt-2.5 sm:mt-3 pt-2 border-t border-[#2E2E2E] text-[10px] sm:text-[11px] text-[#9E9E9E] truncate">
          Efisiensi Pemakaian
        </div>
      </div>
    </section>

    <!-- Charts -->
    <section class="space-y-4 md:space-y-5">
      <div class="bg-[#1E1E1E] p-3.5 sm:p-5 rounded-[18px] border border-[#2E2E2E] overflow-hidden min-w-0">
        <div class="flex flex-wrap items-center justify-between gap-2 mb-3">
          <div>
            <h2 class="text-sm font-bold text-[#E0E0E0] flex items-center gap-2">
              <AreaChart class="w-4 h-4 text-[#3B82F6]" />
              <span>Profil Beban: Watt (Riil) vs Volt-Ampere (Semu)</span>
            </h2>
            <p class="text-xs text-[#9E9E9E] mt-0.5">
              Analisis histori tarikan arus terhadap kapasitas MCB
            </p>
          </div>
          <div class="text-xs text-[#9E9E9E] bg-[#121212] px-2.5 py-1 rounded border border-[#2E2E2E] tabular-nums">
            Kapasitas MCB: <span class="font-bold text-[#E0E0E0]">{{ contractLimit }}</span> VA
          </div>
        </div>
        <div class="h-64 sm:h-72 w-full">
          <HistoryAreaChart
            :labels="labels"
            :series="powerSeries"
            left-title="Beban (W / VA)"
            :ref-line="{ value: contractLimit, label: `Batas Kontrak ${contractLimit} VA`, color: '#EF4444' }"
            :height="268"
          />
        </div>
      </div>

      <div class="bg-[#1E1E1E] p-4 sm:p-5 rounded-[18px] border border-[#2E2E2E] overflow-hidden min-w-0">
        <div class="mb-3">
          <h2 class="text-sm font-bold text-[#E0E0E0] flex items-center gap-2">
            <Activity class="w-4 h-4 text-emerald-400" />
            <span>Kualitas Kelistrikan: Tegangan (V) &amp; Kuat Arus (A)</span>
          </h2>
          <p class="text-xs text-[#9E9E9E] mt-0.5">
            Dual-axis skala terpisah untuk kestabilan voltase dan arus RMS
          </p>
        </div>
        <div class="h-60 sm:h-64 w-full">
          <HistoryAreaChart
            :labels="labels"
            :series="viSeries"
            left-title="Volt (V)"
            right-title="Ampere (A)"
            :left-min="180"
            :left-max="250"
            :height="240"
          />
        </div>
      </div>

      <div class="grid grid-cols-1 lg:grid-cols-2 gap-4 md:gap-5">
        <div class="bg-[#1E1E1E] p-4 sm:p-5 rounded-[18px] border border-[#2E2E2E] overflow-hidden min-w-0">
          <div class="mb-3">
            <h2 class="text-sm font-bold text-[#E0E0E0] flex items-center gap-2">
              <Wallet class="w-4 h-4 text-emerald-400" />
              <span>Saldo Token (kWh) &amp; Sisa Waktu Pemakaian (Jam)</span>
            </h2>
            <p class="text-xs text-[#9E9E9E] mt-0.5">
              Tren penurunan saldo kuota terhadap sisa jam pakai
            </p>
          </div>
          <div class="h-60 w-full">
            <HistoryAreaChart
              :labels="labels"
              :series="saldoSeries"
              left-title="kWh"
              right-title="Jam"
              :left-min="0"
              :right-min="0"
              :right-max="100"
              :height="230"
            />
          </div>
        </div>

        <div class="bg-[#1E1E1E] p-4 sm:p-5 rounded-[18px] border border-[#2E2E2E] overflow-hidden min-w-0">
          <div class="mb-3">
            <h2 class="text-sm font-bold text-[#E0E0E0] flex items-center gap-2">
              <Network class="w-4 h-4 text-[#3B82F6]" />
              <span>Riwayat Prediksi TinyML per Horizon 6 Jam (kWh)</span>
            </h2>
            <p class="text-xs text-[#9E9E9E] mt-0.5">
              Estimasi energi 24 jam ke depan (Q1 sampai Q4)
            </p>
          </div>
          <div class="h-60 w-full">
            <HistoryAreaChart
              :labels="labels"
              :series="forecastSeries"
              left-title="kWh / 6 jam"
              :left-min="0"
              :height="230"
            />
          </div>
        </div>
      </div>
    </section>

    <!-- Tabel Log Telemetri -->
    <section class="bg-[#1E1E1E] border border-[#2E2E2E] rounded-[18px] overflow-hidden">
      <div class="p-3.5 sm:p-4 border-b border-[#2E2E2E] bg-[#181818] flex flex-wrap items-center justify-between gap-2">
        <div class="flex items-center gap-2">
          <ListChecks class="w-4 h-4 text-[#3B82F6]" />
          <h2 class="text-sm font-bold text-[#E0E0E0]">Log Telemetri</h2>
          <span class="w-2 h-2 rounded-full bg-emerald-400" />
        </div>
        <span class="text-xs text-[#E0E0E0] bg-[#121212] px-2.5 py-0.5 rounded-full border border-[#2E2E2E] tabular-nums">
          {{ loading ? 'Mengambil data...' : errorMsg || `Total ${summary.total_records} sampel ditemukan` }}
        </span>
      </div>

      <div class="overflow-x-auto max-h-[32rem]">
        <table class="w-full text-left text-xs text-[#E0E0E0]">
          <thead class="bg-[#181818] text-[#9E9E9E] border-b border-[#2E2E2E] sticky top-0 z-10 font-semibold">
            <tr>
              <th class="py-2.5 px-3">Waktu</th>
              <th class="py-2.5 px-3 text-right">Tegangan (V)</th>
              <th class="py-2.5 px-3 text-right">Arus (A)</th>
              <th class="py-2.5 px-3 text-right">Daya Riil (W)</th>
              <th class="py-2.5 px-3 text-right">Daya Semu (VA)</th>
              <th class="py-2.5 px-3 text-right">PF (%)</th>
              <th class="py-2.5 px-3 text-right">Sisa Saldo</th>
              <th class="py-2.5 px-3 text-right">Sisa Waktu</th>
              <th class="py-2.5 px-3 text-right">Prediksi 24 Jam</th>
            </tr>
          </thead>
          <tbody class="divide-y divide-[#2E2E2E] tabular-nums">
            <tr v-if="!tableData.length">
              <td colspan="9" class="text-center py-8 text-[#9E9E9E]">
                Tidak ada data riwayat pada rentang tanggal ini.
              </td>
            </tr>
            <tr
              v-for="(row, idx) in tableData"
              :key="row.timestamp + idx"
              :class="idx % 2 === 0 ? 'bg-[#1E1E1E] hover:bg-[#262626]' : 'bg-[#181818]/70 hover:bg-[#262626]'"
              class="transition-colors"
            >
              <td class="py-2.5 px-3 text-[#E0E0E0] whitespace-nowrap">{{ row.timestamp }}</td>
              <td class="py-2.5 px-3 text-right text-emerald-400">{{ Number(row.voltage || 0).toFixed(1) }}</td>
              <td class="py-2.5 px-3 text-right text-purple-400">{{ Number(row.current || 0).toFixed(3) }}</td>
              <td class="py-2.5 px-3 text-right font-semibold text-[#3B82F6]">{{ Number(row.power || 0).toFixed(1) }}</td>
              <td class="py-2.5 px-3 text-right font-semibold text-amber-400">{{ Number(row.apparent_power || 0).toFixed(1) }}</td>
              <td class="py-2.5 px-3 text-right text-[#E0E0E0]">{{ Number(row.pf || 0).toFixed(1) }}</td>
              <td class="py-2.5 px-3 text-right text-emerald-400 font-medium">{{ Number(row.saldo_kwh || 0).toFixed(2) }}</td>
              <td class="py-2.5 px-3 text-right text-amber-300">{{ Number(row.runway_hours || 0).toFixed(1) }} jam</td>
              <td class="py-2.5 px-3 text-right text-[#3B82F6]">{{ forecastSum(row).toFixed(2) }}</td>
            </tr>
          </tbody>
        </table>
      </div>
    </section>
  </div>
</template>
