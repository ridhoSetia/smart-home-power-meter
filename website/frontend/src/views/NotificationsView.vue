<script setup lang="ts">
import { ref, onMounted } from 'vue'
import { MessageSquare, Save, Send } from 'lucide-vue-next'

const phone = ref('')
const saving = ref(false)
const testing = ref(false)
const feedback = ref<{ text: string; isError: boolean } | null>(null)

async function loadConfig() {
  try {
    const res = await fetch('/api/notifications/config')
    const json = await res.json()
    if (json.data?.recipient_phone) {
      phone.value = json.data.recipient_phone
    }
  } catch {
    // ignore
  }
}

async function saveConfig() {
  saving.value = true
  feedback.value = null
  try {
    const res = await fetch('/api/notifications/config', {
      method: 'PUT',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ recipient_phone: phone.value }),
    })
    const json = await res.json()
    feedback.value = {
      text: res.ok ? 'Nomor WhatsApp berhasil disimpan.' : json.detail || 'Gagal menyimpan.',
      isError: !res.ok,
    }
  } catch {
    feedback.value = { text: 'Koneksi ke server gagal.', isError: true }
  } finally {
    saving.value = false
  }
}

async function sendTest() {
  testing.value = true
  feedback.value = null
  try {
    const res = await fetch('/api/notifications/test', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ recipient_phone: phone.value }),
    })
    const json = await res.json()
    feedback.value = {
      text: res.ok ? json.message || 'Pesan uji coba terkirim!' : json.detail || 'Gagal mengirim.',
      isError: !res.ok,
    }
  } catch {
    feedback.value = { text: 'Koneksi ke server gagal.', isError: true }
  } finally {
    testing.value = false
  }
}

onMounted(loadConfig)
</script>

<template>
  <div class="max-w-xl space-y-4">
    <div>
      <h2 class="text-lg font-semibold text-zinc-100">Notifikasi WhatsApp</h2>
      <p class="text-xs text-zinc-500">Atur nomor penerima alert otomatis dan laporan harian</p>
    </div>

    <div class="bg-[#111114] border border-[#232329] rounded-2xl p-5 space-y-4">
      <div class="flex items-center gap-2.5">
        <div class="w-9 h-9 rounded-lg bg-emerald-500/10 border border-emerald-500/25 text-emerald-400 flex items-center justify-center">
          <MessageSquare class="w-4 h-4" />
        </div>
        <div>
          <div class="text-sm font-semibold text-zinc-100">Nomor Penerima</div>
          <div class="text-[11px] text-zinc-500">Format internasional tanpa + (misal: 6281234567890)</div>
        </div>
      </div>

      <input
        v-model="phone"
        type="tel"
        placeholder="6281234567890"
        class="w-full px-3.5 py-2.5 rounded-xl bg-[#09090b] border border-[#232329] font-mono text-sm text-zinc-100 placeholder:text-zinc-600 focus:outline-none focus:border-amber-400/60 transition"
      />

      <div class="flex flex-wrap items-center gap-2.5">
        <button
          type="button"
          :disabled="saving"
          class="px-4 py-2 rounded-xl bg-amber-500 hover:bg-amber-400 text-zinc-950 text-xs font-semibold inline-flex items-center gap-1.5 transition disabled:opacity-50"
          @click="saveConfig"
        >
          <Save class="w-3.5 h-3.5" />
          <span>Simpan</span>
        </button>
        <button
          type="button"
          :disabled="testing"
          class="px-4 py-2 rounded-xl bg-emerald-600/20 hover:bg-emerald-600/30 border border-emerald-500/30 text-emerald-400 text-xs font-semibold inline-flex items-center gap-1.5 transition disabled:opacity-50"
          @click="sendTest"
        >
          <Send class="w-3.5 h-3.5" />
          <span>Kirim Tes</span>
        </button>
      </div>

      <p
        v-if="feedback"
        class="text-xs font-mono"
        :class="feedback.isError ? 'text-rose-400' : 'text-emerald-400'"
      >
        {{ feedback.text }}
      </p>
    </div>
  </div>
</template>
