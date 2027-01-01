<script setup lang="ts">
import { ref, onMounted } from 'vue'
import { Download, RefreshCw } from 'lucide-vue-next'

interface HistoryRow {
  timestamp: string
  voltage: number
  current: number
  power: number
  apparent_power: number
  pf: number
  saldo_kwh: number
}

interface HistorySummary {
  total_records: number
  total_kwh: number
  peak_va: number
  peak_watt: number
  avg_pf: number
  estimated_cost_rp: number
}

const loading = ref(false)
const summary = ref<HistorySummary | null>(null)
const rows = ref<HistoryRow[]>([])

async function loadHistory() {
  loading.value = true
  try {
    const res = await fetch('/api/history?limit=100')
    const json = await res.json()
    if (json.status === 'success') {
      summary.value = json.summary
      rows.value = json.table_data || []
    }
  } finally {
    loading.value = false
  }
}

onMounted(loadHistory)
</script>

<template>
  <div class="space-y-4">
    <div class="flex flex-wrap items-center justify-between gap-3">
      <div>
        <h2 class="text-lg font-semibold text-zinc-100">Riwayat &amp; Analitik</h2>
        <p class="text-xs text-zinc-500">Ringkasan konsumsi energi 24 jam terakhir</p>
      </div>
      <div class="flex items-center gap-2">
        <button
          type="button"
          class="px-3 py-2 rounded-xl bg-[#111114] hover:bg-zinc-900 border border-[#232329] text-xs font-medium text-zinc-300 inline-flex items-center gap-1.5 transition"
          @click="loadHistory"
        >
          <RefreshCw class="w-3.5 h-3.5" :class="{ 'animate-spin': loading }" />
          <span>Muat Ulang</span>
        </button>
        <a
          href="/api/history/export"
          class="px-3 py-2 rounded-xl bg-amber-500 hover:bg-amber-400 text-zinc-950 text-xs font-semibold inline-flex items-center gap-1.5 transition"
        >
          <Download class="w-3.5 h-3.5" />
          <span>Export CSV</span>
        </a>
      </div>
    </div>

    <div v-if="summary" class="grid grid-cols-2 lg:grid-cols-4 gap-3">
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="text-[11px] text-zinc-400">Total Energi</div>
        <div class="mt-2 font-mono text-2xl font-bold text-zinc-100 tabular-nums">
          {{ summary.total_kwh }} <span class="text-xs text-zinc-500">kWh</span>
        </div>
      </div>
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="text-[11px] text-zinc-400">Estimasi Biaya</div>
        <div class="mt-2 font-mono text-2xl font-bold text-amber-400 tabular-nums">
          Rp {{ summary.estimated_cost_rp.toLocaleString('id-ID') }}
        </div>
      </div>
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="text-[11px] text-zinc-400">Puncak Beban</div>
        <div class="mt-2 font-mono text-2xl font-bold text-blue-400 tabular-nums">
          {{ summary.peak_watt }} <span class="text-xs text-zinc-500">W</span>
        </div>
      </div>
      <div class="bg-[#111114] border border-[#232329] rounded-2xl p-4">
        <div class="text-[11px] text-zinc-400">Rata-rata PF</div>
        <div class="mt-2 font-mono text-2xl font-bold text-emerald-400 tabular-nums">
          {{ summary.avg_pf }} <span class="text-xs text-zinc-500">%</span>
        </div>
      </div>
    </div>

    <div class="bg-[#111114] border border-[#232329] rounded-2xl overflow-hidden">
      <div class="overflow-x-auto">
        <table class="w-full text-left text-xs font-mono">
          <thead class="bg-[#0d0d10] text-zinc-400 border-b border-[#1f1f24]">
            <tr>
              <th class="px-4 py-3 font-medium">Waktu</th>
              <th class="px-4 py-3 font-medium">V</th>
              <th class="px-4 py-3 font-medium">A</th>
              <th class="px-4 py-3 font-medium">W</th>
              <th class="px-4 py-3 font-medium">VA</th>
              <th class="px-4 py-3 font-medium">PF%</th>
              <th class="px-4 py-3 font-medium">Saldo</th>
            </tr>
          </thead>
          <tbody class="divide-y divide-[#1f1f24] text-zinc-300 tabular-nums">
            <tr v-if="!rows.length">
              <td colspan="7" class="px-4 py-8 text-center text-zinc-500">
                Belum ada data riwayat.
              </td>
            </tr>
            <tr v-for="r in rows" :key="r.timestamp" class="hover:bg-zinc-900/40 transition">
              <td class="px-4 py-2.5 whitespace-nowrap text-zinc-400">{{ r.timestamp }}</td>
              <td class="px-4 py-2.5">{{ r.voltage?.toFixed(1) }}</td>
              <td class="px-4 py-2.5">{{ r.current?.toFixed(3) }}</td>
              <td class="px-4 py-2.5 text-blue-400">{{ r.power?.toFixed(1) }}</td>
              <td class="px-4 py-2.5 text-amber-400">{{ r.apparent_power?.toFixed(1) }}</td>
              <td class="px-4 py-2.5">{{ r.pf?.toFixed(1) }}</td>
              <td class="px-4 py-2.5 text-emerald-400">{{ r.saldo_kwh?.toFixed(2) }}</td>
            </tr>
          </tbody>
        </table>
      </div>
    </div>
  </div>
</template>
