<script setup lang="ts">
import { ref, watch, nextTick } from 'vue'
import { X, Wallet, PlusCircle, MinusCircle, Trash2 } from 'lucide-vue-next'
import { useMeterStore } from '../stores/meter'

const props = defineProps<{
  open: boolean
}>()

const emit = defineEmits<{
  (e: 'close'): void
}>()

const meter = useMeterStore()
const amountInput = ref('')
const inputRef = ref<HTMLInputElement | null>(null)
const busy = ref(false)
const feedback = ref<{ text: string; isError: boolean } | null>(null)
let feedbackTimer: number | null = null

const presets = [5, 10, 20, 50]

function showFeedback(text: string, isError: boolean) {
  feedback.value = { text, isError }
  if (feedbackTimer) clearTimeout(feedbackTimer)
  feedbackTimer = window.setTimeout(() => {
    feedback.value = null
  }, 3500)
}

function setPreset(val: number) {
  amountInput.value = val.toFixed(2)
  inputRef.value?.focus()
}

async function handleTopup() {
  if (busy.value) return
  const amount = parseFloat(amountInput.value)
  if (!Number.isFinite(amount) || amount <= 0) {
    showFeedback('Masukkan jumlah kWh yang valid (lebih dari 0).', true)
    inputRef.value?.focus()
    return
  }

  busy.value = true
  try {
    const res = await meter.topupSaldo(amount)
    showFeedback(res.message, !res.ok)
    if (res.ok) amountInput.value = ''
  } catch {
    showFeedback('Koneksi ke server gagal.', true)
  } finally {
    busy.value = false
  }
}

async function handleDeduct() {
  if (busy.value) return
  const amount = parseFloat(amountInput.value)
  if (!Number.isFinite(amount) || amount <= 0) {
    showFeedback('Masukkan jumlah kWh yang valid (lebih dari 0).', true)
    inputRef.value?.focus()
    return
  }

  busy.value = true
  try {
    const res = await meter.deductSaldo(amount)
    showFeedback(res.message, !res.ok)
    if (res.ok) amountInput.value = ''
  } catch {
    showFeedback('Koneksi ke server gagal.', true)
  } finally {
    busy.value = false
  }
}

async function handleReset() {
  if (busy.value) return
  const ok = window.confirm(
    'Yakin ingin mereset saldo token di perangkat menjadi 0 kWh? Relay akan otomatis dimatikan.'
  )
  if (!ok) return

  busy.value = true
  try {
    const res = await meter.resetSaldo()
    showFeedback(res.message, !res.ok)
  } catch {
    showFeedback('Koneksi ke server gagal.', true)
  } finally {
    busy.value = false
  }
}

watch(
  () => props.open,
  async (val) => {
    if (val) {
      await nextTick()
      inputRef.value?.focus()
    }
  }
)
</script>

<template>
  <Teleport to="body">
    <Transition
      enter-active-class="transition duration-200 ease-out"
      enter-from-class="opacity-0"
      enter-to-class="opacity-100"
      leave-active-class="transition duration-150 ease-in"
      leave-from-class="opacity-100"
      leave-to-class="opacity-0"
    >
      <div
        v-if="open"
        class="fixed inset-0 z-50 flex items-end sm:items-center justify-center p-0 sm:p-4"
        role="dialog"
        aria-modal="true"
        aria-labelledby="saldo-modal-title"
        @keydown.esc="emit('close')"
      >
        <!-- Backdrop -->
        <div
          class="fixed inset-0 bg-black/75 backdrop-blur-sm"
          @click="emit('close')"
        />

        <!-- Sheet / Dialog -->
        <div
          class="relative z-10 w-full sm:max-w-md bg-[#1E1E1E] border border-[#2E2E2E] rounded-t-[18px] sm:rounded-[18px] shadow-2xl overflow-hidden"
        >
          <!-- Header -->
          <div class="px-5 py-4 border-b border-[#1f1f24] flex items-center justify-between gap-3">
            <div class="flex items-center gap-2.5 min-w-0">
              <div
                class="w-9 h-9 rounded-lg bg-emerald-500/10 border border-emerald-500/25 text-emerald-400 flex items-center justify-center flex-shrink-0"
              >
                <Wallet class="w-4 h-4" />
              </div>
              <div class="min-w-0">
                <h3 id="saldo-modal-title" class="text-sm font-semibold text-zinc-100">
                  Manajemen Saldo Token
                </h3>
                <p class="text-[11px] font-mono text-zinc-500 truncate">
                  topic: jairu/powermeter/control
                </p>
              </div>
            </div>
            <button
              type="button"
              class="p-1.5 rounded-lg text-zinc-400 hover:text-zinc-100 hover:bg-zinc-800/80 transition"
              aria-label="Tutup modal"
              @click="emit('close')"
            >
              <X class="w-4 h-4" />
            </button>
          </div>

          <!-- Body -->
          <div class="p-5 space-y-5">
            <!-- Current Quota Preview -->
            <div
              class="flex items-center justify-between px-4 py-3 rounded-xl bg-[#09090b] border border-[#232329]"
            >
              <span class="text-xs text-zinc-400">Sisa Saldo Saat Ini</span>
              <span class="font-mono text-lg font-bold text-emerald-400 tabular-nums">
                {{ meter.saldoKwh.toFixed(2) }}
                <span class="text-xs font-normal text-zinc-500">kWh</span>
              </span>
            </div>

            <!-- Topup Form -->
            <form class="space-y-3" @submit.prevent="handleTopup">
              <label for="saldo-input" class="block text-xs font-medium text-zinc-300">
                Jumlah Saldo Token (kWh)
              </label>
              <div class="relative">
                <input
                  id="saldo-input"
                  ref="inputRef"
                  v-model="amountInput"
                  type="number"
                  step="0.01"
                  min="0.01"
                  placeholder="Contoh: 10.00"
                  class="w-full px-3.5 py-2.5 pr-12 rounded-xl bg-[#09090b] border border-[#232329] text-zinc-100 font-mono text-sm placeholder:text-zinc-600 focus:outline-none focus:border-amber-400/60 transition"
                />
                <span
                  class="absolute right-3.5 top-1/2 -translate-y-1/2 text-xs font-mono text-zinc-500 pointer-events-none"
                >
                  kWh
                </span>
              </div>

              <!-- Quick Presets -->
              <div class="flex flex-wrap items-center gap-1.5">
                <span class="text-[11px] text-zinc-500 mr-1">Cepat:</span>
                <button
                  v-for="p in presets"
                  :key="p"
                  type="button"
                  class="px-3 py-1 rounded-full bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-[11px] font-mono text-[#D4D4D4] transition"
                  @click="setPreset(p)"
                >
                  {{ p }} kWh
                </button>
              </div>

              <div class="grid grid-cols-2 gap-2.5">
                <button
                  type="submit"
                  :disabled="busy"
                  class="w-full py-2.5 rounded-full bg-emerald-600 hover:bg-emerald-500 text-white text-xs font-semibold flex items-center justify-center gap-1.5 transition active:scale-[0.98] disabled:opacity-50"
                >
                  <PlusCircle class="w-4 h-4" />
                  <span>Tambah Saldo</span>
                </button>
                <button
                  type="button"
                  :disabled="busy"
                  class="w-full py-2.5 rounded-full bg-amber-600 hover:bg-amber-500 text-white text-xs font-semibold flex items-center justify-center gap-1.5 transition active:scale-[0.98] disabled:opacity-50"
                  @click="handleDeduct"
                >
                  <MinusCircle class="w-4 h-4" />
                  <span>Kurangi Saldo</span>
                </button>
              </div>
            </form>

            <!-- Reset Section -->
            <div
              class="pt-4 border-t border-[#1f1f24] flex items-center justify-between gap-3"
            >
              <span class="text-[11px] text-zinc-500 leading-snug">
                Hapus sisa kuota di alat menjadi <span class="font-mono text-zinc-300">0 kWh</span>
              </span>
              <button
                type="button"
                :disabled="busy"
                class="px-4 py-2 rounded-full bg-rose-600/15 hover:bg-rose-600/25 border border-rose-500/30 text-rose-400 text-xs font-semibold flex items-center gap-1.5 transition active:scale-[0.98] disabled:opacity-50 flex-shrink-0"
                @click="handleReset"
              >
                <Trash2 class="w-3.5 h-3.5" />
                <span>Reset</span>
              </button>
            </div>

            <p
              v-if="feedback"
              class="text-xs font-mono text-center"
              :class="feedback.isError ? 'text-rose-400' : 'text-emerald-400'"
            >
              {{ feedback.text }}
            </p>
          </div>
        </div>
      </div>
    </Transition>
  </Teleport>
</template>
