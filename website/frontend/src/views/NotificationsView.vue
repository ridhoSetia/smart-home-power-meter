<script setup lang="ts">
import { ref, computed, onMounted, onUnmounted } from 'vue'
import {
  MessageSquare,
  RefreshCw,
  Play,
  LogOut,
  QrCode,
  CheckCheck,
  WifiOff,
  Loader2,
  SlidersHorizontal,
  Send,
  AlertTriangle,
  Clock,
  AlarmClock,
  Moon,
  Power,
  CheckCircle2,
  Bot,
  Save,
  History,
  Eye,
  X,
  Inbox,
  Download,
  Smartphone,
} from 'lucide-vue-next'

interface BeforeInstallPromptEvent extends Event {
  prompt: () => Promise<void>
  userChoice: Promise<{ outcome: 'accepted' | 'dismissed' }>
}

interface WahaSession {
  status?: string
  me?: { id?: string }
  error?: string
}

interface NotificationLog {
  id?: number
  timestamp: string
  category: string
  recipient: string
  status: string
  message_content: string
  error_message?: string
}

const sessionStatus = ref('UNKNOWN')
const sessionData = ref<WahaSession>({})
const qrUrl = ref('')
const sessionBusy = ref(false)

const phone = ref('')
const thresholdVa = ref(1300)
const toggleOverload = ref(true)
const toggleRunway12h = ref(true)
const toggleRunway6h = ref(true)
const toggleDawnRisk = ref(true)
const toggleCutoff = ref(true)
const toggleTopup = ref(true)
const toggleDailyDigest = ref(true)
const digestTime = ref('20:00')

const saving = ref(false)
const testing = ref(false)
const simulatingCategory = ref('')

const filterCategory = ref('')
const logs = ref<NotificationLog[]>([])
const logsLoading = ref(false)
const selectedLog = ref<NotificationLog | null>(null)

const toast = ref<{ text: string; type: 'success' | 'error' } | null>(null)
let toastTimer: number | null = null
let sessionPollTimer: number | null = null
let qrPollTimer: number | null = null

const deferredInstallPrompt = ref<BeforeInstallPromptEvent | null>(null)
const isPwaInstalled = ref(false)
const installingPwa = ref(false)

function handleBeforeInstallPrompt(e: Event) {
  e.preventDefault()
  deferredInstallPrompt.value = e as BeforeInstallPromptEvent
}

function handleAppInstalled() {
  isPwaInstalled.value = true
  deferredInstallPrompt.value = null
  showToast('Aplikasi JAIRU berhasil dipasang!')
}

async function installPwa() {
  if (!deferredInstallPrompt.value) {
    showToast('Gunakan menu browser → Tambahkan ke Layar Utama / Install App.', 'error')
    return
  }
  installingPwa.value = true
  try {
    await deferredInstallPrompt.value.prompt()
    const { outcome } = await deferredInstallPrompt.value.userChoice
    if (outcome === 'accepted') {
      isPwaInstalled.value = true
      deferredInstallPrompt.value = null
    }
  } finally {
    installingPwa.value = false
  }
}

const confirmState = ref<{
  open: boolean
  title: string
  message: string
  confirmLabel: string
  tone: 'danger' | 'primary'
  resolver: ((ok: boolean) => void) | null
}>({
  open: false,
  title: '',
  message: '',
  confirmLabel: 'Ya',
  tone: 'danger',
  resolver: null,
})

function showToast(text: string, type: 'success' | 'error' = 'success') {
  toast.value = { text, type }
  if (toastTimer) clearTimeout(toastTimer)
  toastTimer = window.setTimeout(() => {
    toast.value = null
  }, 4000)
}

function askConfirm(opts: {
  title: string
  message: string
  confirmLabel: string
  tone?: 'danger' | 'primary'
}): Promise<boolean> {
  return new Promise((resolve) => {
    confirmState.value = {
      open: true,
      title: opts.title,
      message: opts.message,
      confirmLabel: opts.confirmLabel,
      tone: opts.tone || 'danger',
      resolver: resolve,
    }
  })
}

function resolveConfirm(ok: boolean) {
  confirmState.value.open = false
  confirmState.value.resolver?.(ok)
  confirmState.value.resolver = null
}

const connectedPhone = computed(() => {
  if (sessionStatus.value === 'WORKING') {
    const id = sessionData.value.me?.id
    if (id) return '+' + id.split('@')[0].replace('+', '')
    return '+62 Terhubung'
  }
  if (sessionStatus.value === 'SCAN_QR_CODE') return 'Menunggu scan...'
  if (sessionStatus.value === 'STARTING') return 'Memulai...'
  return 'Tidak terhubung'
})

const sessionBadge = computed(() => {
  switch (sessionStatus.value) {
    case 'WORKING':
      return {
        label: 'TERHUBUNG (WORKING)',
        detail: 'Gateway WhatsApp online dan siap digunakan.',
        class: 'bg-emerald-500/10 border-emerald-500/40 text-emerald-400',
      }
    case 'SCAN_QR_CODE':
      return {
        label: 'PINDAI QR CODE',
        detail: 'Silakan pindai kode QR dengan smartphone Anda.',
        class: 'bg-amber-500/10 border-amber-500/40 text-amber-400 animate-pulse',
      }
    case 'STARTING':
      return {
        label: 'MEMULAI SESI',
        detail: 'Proses bootstrap engine browser WAHA...',
        class: 'bg-sky-500/10 border-sky-500/40 text-sky-400',
      }
    default:
      return {
        label: 'OFFLINE / STOPPED',
        detail: 'Sesi berhenti atau container WAHA belum aktif.',
        class: 'bg-rose-500/10 border-rose-500/40 text-rose-400',
      }
  }
})

function reloadQRCode() {
  qrUrl.value = `/api/waha/qr?t=${Date.now()}`
}

async function refreshWahaSession() {
  try {
    const res = await fetch('/api/waha/session')
    const data = await res.json()
    sessionData.value = data.session || {}
    sessionStatus.value = sessionData.value.status || 'UNKNOWN'

    if (sessionStatus.value === 'SCAN_QR_CODE') {
      reloadQRCode()
      if (!qrPollTimer) {
        qrPollTimer = window.setInterval(() => {
          if (sessionStatus.value === 'SCAN_QR_CODE') {
            reloadQRCode()
            refreshWahaSession()
          }
        }, 6000)
      }
    } else if (qrPollTimer) {
      clearInterval(qrPollTimer)
      qrPollTimer = null
    }
  } catch (err) {
    sessionStatus.value = 'OFFLINE'
    sessionData.value = { error: err instanceof Error ? err.message : 'Error' }
  }
}

async function startWahaSession() {
  sessionBusy.value = true
  try {
    const res = await fetch('/api/waha/start', { method: 'POST' })
    const json = await res.json()
    if (json.status === 'success') showToast('Perintah memulai sesi berhasil dikirim.')
    else showToast(`Gagal memulai sesi: ${json.message || 'Error'}`, 'error')
  } catch {
    showToast('Gagal menghubungi server.', 'error')
  } finally {
    sessionBusy.value = false
    window.setTimeout(refreshWahaSession, 1500)
  }
}

async function logoutWahaSession() {
  const ok = await askConfirm({
    title: 'Putuskan pairing WhatsApp?',
    message: 'Perangkat ini akan keluar dari sesi WhatsApp. Anda perlu memindai QR Code lagi untuk menghubungkannya kembali.',
    confirmLabel: 'Putuskan Sesi',
    tone: 'danger',
  })
  if (!ok) return

  sessionBusy.value = true
  try {
    const res = await fetch('/api/waha/logout', { method: 'POST' })
    const json = await res.json()
    if (json.status === 'success') showToast('Sesi berhasil di-logout/unpair.')
    else showToast(`Gagal logout: ${json.message || 'Error'}`, 'error')
  } catch {
    showToast('Gagal menghubungi server.', 'error')
  } finally {
    sessionBusy.value = false
    window.setTimeout(refreshWahaSession, 1500)
  }
}

async function loadAlertConfig() {
  try {
    const res = await fetch('/api/notifications/config')
    const json = await res.json()
    if (json.status === 'success' && json.data) {
      const c = json.data
      phone.value = c.recipient_phone ? '+' + String(c.recipient_phone).replace('+', '') : ''
      thresholdVa.value = Number(c.overload_threshold_va || 1300)
      toggleOverload.value = Boolean(c.alert_overload_enabled)
      toggleRunway12h.value = Boolean(c.alert_runway_12h_enabled)
      toggleRunway6h.value = Boolean(c.alert_runway_6h_enabled)
      toggleDawnRisk.value = Boolean(c.alert_dawn_risk_enabled)
      toggleCutoff.value = Boolean(c.alert_cutoff_enabled)
      toggleTopup.value = Boolean(c.alert_topup_enabled)
      toggleDailyDigest.value = Boolean(c.daily_digest_enabled)
      digestTime.value = c.daily_digest_time || '20:00'
    }
  } catch {
    showToast('Gagal memuat konfigurasi notifikasi.', 'error')
  }
}

async function saveAlertConfig() {
  saving.value = true
  try {
    const res = await fetch('/api/notifications/config', {
      method: 'PUT',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        recipient_phone: phone.value.trim(),
        overload_threshold_va: Number(thresholdVa.value) || 1300,
        alert_overload_enabled: toggleOverload.value,
        alert_runway_12h_enabled: toggleRunway12h.value,
        alert_runway_6h_enabled: toggleRunway6h.value,
        alert_dawn_risk_enabled: toggleDawnRisk.value,
        alert_cutoff_enabled: toggleCutoff.value,
        alert_topup_enabled: toggleTopup.value,
        daily_digest_enabled: toggleDailyDigest.value,
        daily_digest_time: digestTime.value || '20:00',
      }),
    })
    const json = await res.json()
    if (res.ok && json.status === 'success') {
      showToast('Konfigurasi notifikasi berhasil disimpan!')
      loadAlertConfig()
    } else {
      showToast(`Gagal menyimpan: ${json.detail || 'Error'}`, 'error')
    }
  } catch {
    showToast('Koneksi gagal.', 'error')
  } finally {
    saving.value = false
  }
}

async function sendTestMessage() {
  if (!phone.value.trim()) {
    showToast('Silakan isi nomor WhatsApp penerima terlebih dahulu.', 'error')
    return
  }
  testing.value = true
  try {
    const res = await fetch('/api/notifications/test', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ recipient_phone: phone.value.trim() }),
    })
    const json = await res.json()
    if (res.ok && json.status === 'success') {
      showToast(json.message || 'Pesan uji coba terkirim!')
      loadNotificationLogs()
    } else {
      showToast(json.detail || 'Gagal mengirim pesan uji coba', 'error')
    }
  } catch {
    showToast('Koneksi gagal.', 'error')
  } finally {
    testing.value = false
  }
}

async function simulateAlert(category: string) {
  if (!phone.value.trim()) {
    showToast('Silakan isi nomor WhatsApp penerima terlebih dahulu.', 'error')
    return
  }
  simulatingCategory.value = category
  try {
    const res = await fetch(`/api/notifications/simulate/${category}`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ recipient_phone: phone.value.trim() }),
    })
    const json = await res.json()
    if (!res.ok || json.status !== 'success') {
      throw new Error(json.detail || json.message || 'Gagal mengirim simulasi')
    }
    showToast(json.message)
    loadNotificationLogs()
  } catch (err) {
    showToast(err instanceof Error ? err.message : 'Gagal mengirim simulasi', 'error')
  } finally {
    simulatingCategory.value = ''
  }
}

async function triggerManualDigest() {
  const ok = await askConfirm({
    title: 'Kirim laporan harian sekarang?',
    message: 'Sistem akan mengolah data 24 jam terakhir dan mengirim ringkasan energi AI ke nomor WhatsApp penerima.',
    confirmLabel: 'Kirim Laporan',
    tone: 'primary',
  })
  if (!ok) return
  try {
    showToast('Memproses laporan harian via LLM & WAHA...')
    const res = await fetch('/api/notifications/daily-digest', { method: 'POST' })
    const json = await res.json()
    if (json.status === 'success') {
      showToast('Laporan harian berhasil dikirim ke WhatsApp!')
      loadNotificationLogs()
    } else {
      showToast(`Peringatan: ${json.message || 'Gagal'}`, 'error')
    }
  } catch {
    showToast('Gagal memproses laporan.', 'error')
  }
}

async function loadNotificationLogs() {
  logsLoading.value = true
  try {
    let url = '/api/notifications/logs?limit=50'
    if (filterCategory.value) url += `&category=${encodeURIComponent(filterCategory.value)}`
    const res = await fetch(url)
    const json = await res.json()
    logs.value = json.items || []
  } catch {
    showToast('Gagal memuat log riwayat notifikasi.', 'error')
  } finally {
    logsLoading.value = false
  }
}

function categoryBadgeClass(cat: string) {
  switch (cat) {
    case 'OVERLOAD': return 'text-rose-400 bg-rose-500/10 border-rose-500/30'
    case 'RUNWAY_12H': return 'text-amber-400 bg-amber-500/10 border-amber-500/30'
    case 'RUNWAY_6H': return 'text-rose-500 bg-rose-500/15 border-rose-500/40'
    case 'DAWN_RISK': return 'text-indigo-400 bg-indigo-500/10 border-indigo-500/30'
    case 'CUTOFF': return 'text-red-400 bg-red-500/10 border-red-500/30'
    case 'TOPUP': return 'text-emerald-400 bg-emerald-500/10 border-emerald-500/30'
    case 'DAILY_DIGEST': return 'text-purple-400 bg-purple-500/10 border-purple-500/30'
    default: return 'text-sky-400 bg-sky-500/10 border-sky-500/30'
  }
}

function statusBadgeClass(status: string) {
  if (status === 'DELIVERED') return 'text-emerald-400 bg-emerald-500/10 border-emerald-500/30'
  if (status === 'FAILED') return 'text-rose-400 bg-rose-500/10 border-rose-500/30'
  return 'text-amber-400 bg-amber-500/10 border-amber-500/30'
}

onMounted(() => {
  refreshWahaSession()
  loadAlertConfig()
  loadNotificationLogs()
  sessionPollTimer = window.setInterval(refreshWahaSession, 15_000)

  isPwaInstalled.value =
    window.matchMedia('(display-mode: standalone)').matches ||
    Boolean((window.navigator as Navigator & { standalone?: boolean }).standalone)
  window.addEventListener('beforeinstallprompt', handleBeforeInstallPrompt)
  window.addEventListener('appinstalled', handleAppInstalled)
})

onUnmounted(() => {
  if (sessionPollTimer) clearInterval(sessionPollTimer)
  if (qrPollTimer) clearInterval(qrPollTimer)
  if (toastTimer) clearTimeout(toastTimer)
  window.removeEventListener('beforeinstallprompt', handleBeforeInstallPrompt)
  window.removeEventListener('appinstalled', handleAppInstalled)
})
</script>

<template>
  <div class="space-y-5">
    <!-- Toast -->
    <div
      v-if="toast"
      class="fixed top-5 right-5 z-50 p-3 rounded-lg border shadow-xl flex items-center gap-2 text-xs"
      :class="
        toast.type === 'success'
          ? 'bg-emerald-950/90 border-emerald-500/50 text-emerald-300'
          : 'bg-rose-950/90 border-rose-500/50 text-rose-300'
      "
    >
      <CheckCircle2 v-if="toast.type === 'success'" class="w-4 h-4" />
      <AlertTriangle v-else class="w-4 h-4" />
      <span>{{ toast.text }}</span>
    </div>

    <!-- PANEL 0: INSTALL APLIKASI (PWA) -->
    <section
      v-if="!isPwaInstalled"
      class="bg-[#1E1E1E] rounded-[18px] border border-[#2E2E2E] p-4 sm:px-5 flex flex-col sm:flex-row sm:items-center justify-between gap-3"
    >
      <div class="flex items-center gap-3 min-w-0">
        <div
          class="w-9 h-9 rounded-md bg-[#3B82F6]/15 border border-[#3B82F6]/30 text-[#3B82F6] flex items-center justify-center flex-shrink-0"
        >
          <Smartphone class="w-4 h-4" />
        </div>
        <div class="min-w-0">
          <h2 class="text-sm font-bold text-[#E0E0E0] tracking-wide">
            Install Aplikasi (PWA)
          </h2>
          <p class="text-[11px] text-[#9E9E9E] mt-0.5">
            <template v-if="deferredInstallPrompt">
              Pasang JAIRU di layar utama untuk akses cepat seperti aplikasi native.
            </template>
            <template v-else>
              Buka menu browser &rarr; <strong>Tambahkan ke Layar Utama</strong> / <strong>Install App</strong>.
            </template>
          </p>
        </div>
      </div>

      <button
        type="button"
        :disabled="installingPwa"
        class="w-full sm:w-auto justify-center px-4 py-2 rounded-full bg-[#3B82F6] hover:bg-blue-600 text-white text-xs font-semibold inline-flex items-center gap-1.5 transition active:scale-[0.98] disabled:opacity-50 flex-shrink-0"
        @click="installPwa"
      >
        <Download class="w-3.5 h-3.5" />
        <span>{{ installingPwa ? 'Memasang...' : 'Install Aplikasi' }}</span>
      </button>
    </section>

    <!-- PANEL 1: MANAJEMEN SESI GATEWAY WHATSAPP (WAHA) -->
    <section class="bg-[#1E1E1E] rounded-[18px] border border-[#2E2E2E] overflow-hidden">
      <div class="px-5 py-3.5 border-b border-[#2E2E2E] flex flex-wrap items-center justify-between gap-3">
        <div class="flex items-center gap-2.5">
          <div class="w-7 h-7 rounded-md bg-emerald-500/15 border border-emerald-500/30 text-emerald-400 flex items-center justify-center flex-shrink-0">
            <MessageSquare class="w-4 h-4" />
          </div>
          <div>
            <h2 class="text-sm font-bold text-[#E0E0E0] tracking-wide">Gateway WhatsApp (WAHA)</h2>
            <p class="text-[11px] text-[#9E9E9E]">
              WhatsApp HTTP API Container &bull; Sesi: <span class="text-[#E0E0E0]">default</span>
            </p>
          </div>
        </div>

        <div class="flex flex-wrap items-center gap-2 w-full sm:w-auto">
          <button
            type="button"
            class="px-2.5 py-1.5 rounded-md bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-xs text-[#E0E0E0] flex items-center gap-1 transition"
            @click="refreshWahaSession"
          >
            <RefreshCw class="w-3.5 h-3.5" />
            <span class="hidden sm:inline">Segarkan</span>
          </button>
          <button
            type="button"
            :disabled="sessionBusy"
            class="flex-1 sm:flex-none justify-center px-2.5 py-1.5 rounded-md bg-emerald-600 hover:bg-emerald-500 text-xs font-semibold text-white flex items-center gap-1 transition disabled:opacity-50"
            @click="startWahaSession"
          >
            <Play class="w-3.5 h-3.5" />
            <span>Mulai Sesi</span>
          </button>
          <button
            type="button"
            :disabled="sessionBusy"
            class="flex-1 sm:flex-none justify-center px-2.5 py-1.5 rounded-md bg-rose-700/80 hover:bg-rose-600 text-xs font-semibold text-white flex items-center gap-1 transition disabled:opacity-50"
            @click="logoutWahaSession"
          >
            <LogOut class="w-3.5 h-3.5" />
            <span>Putus Sesi</span>
          </button>
        </div>
      </div>

      <div class="p-5 grid grid-cols-1 md:grid-cols-3 gap-6 items-start">
        <div class="md:col-span-2 divide-y divide-[#2E2E2E]">
          <div class="pb-4 flex flex-wrap items-center justify-between gap-3">
            <div>
              <div class="text-xs text-[#9E9E9E]">Status Koneksi Sesi</div>
              <div class="flex flex-wrap items-center gap-2 mt-1.5">
                <span class="px-3 py-1 rounded-full text-xs font-bold uppercase border" :class="sessionBadge.class">
                  {{ sessionBadge.label }}
                </span>
                <span class="text-xs text-[#9E9E9E]">{{ sessionBadge.detail }}</span>
              </div>
            </div>
            <div class="text-left sm:text-right w-full sm:w-auto">
              <div class="text-xs text-[#9E9E9E]">Nomor WhatsApp Terhubung</div>
              <div class="text-sm font-bold text-[#E0E0E0] mt-0.5 tabular-nums">{{ connectedPhone }}</div>
            </div>
          </div>

          <div class="pt-4 text-xs text-[#9E9E9E] space-y-2">
            <div class="font-bold text-[#E0E0E0] flex items-center gap-1.5">
              <QrCode class="w-4 h-4 text-emerald-400" />
              <span>Cara Menghubungkan WhatsApp:</span>
            </div>
            <ol class="list-decimal list-inside space-y-1 leading-relaxed text-[#D4D4D4]">
              <li>Buka aplikasi <strong>WhatsApp</strong> di smartphone Anda.</li>
              <li>Buka menu <strong>Titik Tiga / Pengaturan</strong> &gt; pilih <strong>Perangkat Tertaut</strong>.</li>
              <li>Tekan tombol <strong>Tautkan Perangkat</strong>.</li>
              <li>Arahkan kamera smartphone ke QR Code di sebelah kanan.</li>
            </ol>
            <p class="text-[11px] text-[#9E9E9E]">
              *Setelah berhasil memindai, status otomatis berubah menjadi <span class="text-emerald-400 font-semibold">TERHUBUNG (WORKING)</span>.
            </p>
          </div>
        </div>

        <div class="flex flex-col items-center justify-center p-4 md:border-l md:border-[#2E2E2E] text-center min-h-[220px]">
          <div v-if="sessionStatus === 'STARTING' || sessionStatus === 'UNKNOWN'" class="space-y-2 py-6 text-xs text-[#9E9E9E]">
            <Loader2 class="w-8 h-8 animate-spin text-emerald-400 mx-auto" />
            <p>Memuat status QR Code...</p>
          </div>

          <div v-else-if="sessionStatus === 'SCAN_QR_CODE'" class="flex flex-col items-center space-y-3">
            <div class="bg-white p-2.5 rounded-lg border-2 border-emerald-500/40 shadow-lg">
              <img :src="qrUrl" alt="QR Code WAHA" class="w-48 h-48 object-contain" />
            </div>
            <div class="text-[11px] text-amber-400">QR berganti otomatis tiap beberapa detik</div>
            <button
              type="button"
              class="px-2.5 py-1 rounded bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-[11px] text-[#E0E0E0] inline-flex items-center gap-1 transition"
              @click="reloadQRCode"
            >
              <RefreshCw class="w-3 h-3" /> Segarkan QR
            </button>
          </div>

          <div v-else-if="sessionStatus === 'WORKING'" class="flex flex-col items-center space-y-2 py-6 text-center">
            <div class="w-14 h-14 rounded-full bg-emerald-500/20 text-emerald-400 border border-emerald-500/40 flex items-center justify-center">
              <CheckCheck class="w-7 h-7" />
            </div>
            <div class="font-bold text-sm text-[#E0E0E0]">Perangkat Terhubung!</div>
            <p class="text-xs text-[#9E9E9E] max-w-[200px]">
              Gateway WAHA siap mengirimkan alert dan laporan otomatis.
            </p>
          </div>

          <div v-else class="flex flex-col items-center space-y-2 py-6 text-center">
            <div class="w-14 h-14 rounded-full bg-rose-500/20 text-rose-400 border border-rose-500/40 flex items-center justify-center">
              <WifiOff class="w-7 h-7" />
            </div>
            <div class="font-bold text-sm text-[#E0E0E0]">Gateway Offline</div>
            <p class="text-xs text-[#9E9E9E] max-w-[200px]">
              Tekan 'Mulai Sesi' atau periksa container WAHA di server.
            </p>
          </div>
        </div>
      </div>
    </section>

    <!-- PANEL 2: KONFIGURASI PENERIMA & ATURAN ALERT -->
    <section class="bg-[#1E1E1E] rounded-[18px] border border-[#2E2E2E] overflow-hidden">
      <div class="px-5 py-3.5 border-b border-[#2E2E2E] flex flex-wrap items-center justify-between gap-3">
        <div class="flex items-center gap-2">
          <SlidersHorizontal class="w-4 h-4 text-[#3B82F6]" />
          <h2 class="text-sm font-bold text-[#E0E0E0] tracking-wide">
            Konfigurasi Penerima &amp; Aturan Alert
          </h2>
        </div>
        <div class="text-xs text-[#9E9E9E]">
          Penyimpanan persisten di SQLite &bull; State machine non-blocking
        </div>
      </div>

      <form class="divide-y divide-[#2E2E2E]" @submit.prevent="saveAlertConfig">
        <div class="p-5 flex flex-col sm:flex-row sm:items-end justify-between gap-4">
          <div class="w-full sm:flex-1 sm:min-w-[240px] space-y-1.5">
            <label for="inputPhone" class="block text-xs font-semibold text-[#E0E0E0]">
              Nomor WhatsApp Penerima Alert
            </label>
            <input
              id="inputPhone"
              v-model="phone"
              type="text"
              required
              placeholder="Contoh: +6281234567890 atau 08123456789"
              class="w-full bg-[#121212] border border-[#2E2E2E] rounded-md px-3 py-2 text-sm text-[#E0E0E0] focus:outline-none focus:border-[#3B82F6] transition"
            />
            <p class="text-[11px] text-[#9E9E9E]">
              Nomor akan dinormalisasi otomatis ke format internasional (misal: 6281234567890).
            </p>
          </div>
          <button
            type="button"
            :disabled="testing"
            class="w-full sm:w-auto justify-center px-3.5 py-2 rounded-md bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-xs font-semibold text-[#E0E0E0] flex items-center gap-1.5 transition disabled:opacity-50"
            @click="sendTestMessage"
          >
            <Loader2 v-if="testing" class="w-3.5 h-3.5 animate-spin text-emerald-400" />
            <Send v-else class="w-3.5 h-3.5 text-emerald-400" />
            <span>{{ testing ? 'Mengirim...' : 'Tes Kirim Pesan' }}</span>
          </button>
        </div>

        <div class="grid grid-cols-1 md:grid-cols-2 divide-y md:divide-y-0 divide-[#2E2E2E]">
          <!-- Alert 1: Overload -->
          <div class="p-5 flex flex-col gap-3 md:border-b md:border-r border-[#2E2E2E]">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <AlertTriangle class="w-4 h-4 text-rose-400" />
                <span class="text-xs font-bold text-[#E0E0E0]">Beban Kritis (&ge; 85% Kapasitas)</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleOverload" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-rose-600" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Kirim alert saat daya semu mencapai 85% batas kontrak dengan hysteresis lock (reset di bawah 70%).
            </p>
            <div class="mt-auto flex flex-wrap items-center gap-2 pt-1">
              <span class="text-[11px] text-[#9E9E9E]">Batas Kontrak:</span>
              <input
                v-model.number="thresholdVa"
                type="number"
                step="50"
                min="450"
                max="11000"
                class="w-20 bg-[#121212] border border-[#2E2E2E] rounded px-2 py-1 text-xs text-[#E0E0E0]"
              />
              <span class="text-[11px] text-[#9E9E9E]">VA</span>
              <button
                type="button"
                :disabled="simulatingCategory === 'OVERLOAD'"
                class="ml-auto inline-flex items-center gap-1 rounded border border-rose-500/30 bg-rose-500/10 px-2.5 py-1.5 text-[10px] font-semibold text-rose-400 hover:bg-rose-500/20 disabled:opacity-60"
                @click="simulateAlert('OVERLOAD')"
              >
                <Send class="w-3 h-3" /> Simulasikan
              </button>
            </div>
          </div>

          <!-- Alert 2: Runway 12h -->
          <div class="p-5 flex flex-col gap-3 md:border-b border-[#2E2E2E]">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <Clock class="w-4 h-4 text-amber-400" />
                <span class="text-xs font-bold text-[#E0E0E0]">Peringatan Kuota Runway (&lt; 12 Jam)</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleRunway12h" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-amber-500" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Evaluasi proyeksi TinyML saat sisa waktu ketahanan saldo menyentuh &lt; 12 jam (1x per siklus).
            </p>
            <div class="mt-auto flex items-center justify-between pt-1">
              <span class="text-[10px] text-[#6B7280]">Uji kirim via WhatsApp</span>
              <button
                type="button"
                :disabled="simulatingCategory === 'RUNWAY_12H'"
                class="inline-flex items-center gap-1 rounded border border-amber-500/30 bg-amber-500/10 px-2.5 py-1.5 text-[10px] font-semibold text-amber-400 hover:bg-amber-500/20 disabled:opacity-60"
                @click="simulateAlert('RUNWAY_12H')"
              >
                <Send class="w-3 h-3" /> Simulasikan
              </button>
            </div>
          </div>

          <!-- Alert 3: Runway 6h -->
          <div class="p-5 flex flex-col gap-3 md:border-b md:border-r border-[#2E2E2E]">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <AlarmClock class="w-4 h-4 text-rose-500" />
                <span class="text-xs font-bold text-[#E0E0E0]">Darurat Kuota Runway (&lt; 6 Jam)</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleRunway6h" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-rose-600" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Notifikasi intensif saat estimasi saldo tinggal kurang dari 6 jam untuk mencegah listrik padam.
            </p>
            <div class="mt-auto flex items-center justify-between pt-1">
              <span class="text-[10px] text-[#6B7280]">Uji kirim via WhatsApp</span>
              <button
                type="button"
                :disabled="simulatingCategory === 'RUNWAY_6H'"
                class="inline-flex items-center gap-1 rounded border border-rose-500/30 bg-rose-500/10 px-2.5 py-1.5 text-[10px] font-semibold text-rose-400 hover:bg-rose-500/20 disabled:opacity-60"
                @click="simulateAlert('RUNWAY_6H')"
              >
                <Send class="w-3 h-3" /> Simulasikan
              </button>
            </div>
          </div>

          <!-- Alert 4: Dawn Risk -->
          <div class="p-5 flex flex-col gap-3 md:border-b border-[#2E2E2E]">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <Moon class="w-4 h-4 text-indigo-400" />
                <span class="text-xs font-bold text-[#E0E0E0]">Risiko Padam Sebelum Fajar</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleDawnRisk" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-indigo-600" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Peringatan dini malam hari (21:00–05:00) jika saldo token lebih kecil dari proyeksi TinyML Q1.
            </p>
            <div class="mt-auto flex items-center justify-between pt-1">
              <span class="text-[10px] text-[#6B7280]">Uji kirim via WhatsApp</span>
              <button
                type="button"
                :disabled="simulatingCategory === 'DAWN_RISK'"
                class="inline-flex items-center gap-1 rounded border border-indigo-500/30 bg-indigo-500/10 px-2.5 py-1.5 text-[10px] font-semibold text-indigo-400 hover:bg-indigo-500/20 disabled:opacity-60"
                @click="simulateAlert('DAWN_RISK')"
              >
                <Send class="w-3 h-3" /> Simulasikan
              </button>
            </div>
          </div>

          <!-- Alert 5: Cutoff -->
          <div class="p-5 flex flex-col gap-3 md:border-b md:border-r border-[#2E2E2E]">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <Power class="w-4 h-4 text-rose-400" />
                <span class="text-xs font-bold text-[#E0E0E0]">Saldo Habis &amp; Relay Cut-Off</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleCutoff" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-[#3B82F6]" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Kirim alert instan saat saldo mencapai 0.00 kWh dan relay utama otomatis memutus beban.
            </p>
            <div class="mt-auto flex items-center justify-between pt-1">
              <span class="text-[10px] text-[#6B7280]">Uji kirim via WhatsApp</span>
              <button
                type="button"
                :disabled="simulatingCategory === 'CUTOFF'"
                class="inline-flex items-center gap-1 rounded border border-rose-500/30 bg-rose-500/10 px-2.5 py-1.5 text-[10px] font-semibold text-rose-400 hover:bg-rose-500/20 disabled:opacity-60"
                @click="simulateAlert('CUTOFF')"
              >
                <Send class="w-3 h-3" /> Simulasikan
              </button>
            </div>
          </div>

          <!-- Alert 6: Top-Up -->
          <div class="p-5 flex flex-col gap-3 md:border-b border-[#2E2E2E]">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <CheckCircle2 class="w-4 h-4 text-emerald-400" />
                <span class="text-xs font-bold text-[#E0E0E0]">Konfirmasi Top-Up Token</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleTopup" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-emerald-600" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Deteksi otomatis ketika saldo token bertambah (&ge; 0.5 kWh) dan mereset semua status kunci alert.
            </p>
            <div class="mt-auto flex items-center justify-between pt-1">
              <span class="text-[10px] text-[#6B7280]">Uji kirim via WhatsApp</span>
              <button
                type="button"
                :disabled="simulatingCategory === 'TOPUP'"
                class="inline-flex items-center gap-1 rounded border border-emerald-500/30 bg-emerald-500/10 px-2.5 py-1.5 text-[10px] font-semibold text-emerald-400 hover:bg-emerald-500/20 disabled:opacity-60"
                @click="simulateAlert('TOPUP')"
              >
                <Send class="w-3 h-3" /> Simulasikan
              </button>
            </div>
          </div>

          <!-- Alert 7: Daily Digest -->
          <div class="md:col-span-2 p-5 flex flex-col gap-3">
            <div class="flex items-start justify-between gap-3">
              <div class="flex items-center gap-2">
                <Bot class="w-4 h-4 text-purple-400" />
                <span class="text-xs font-bold text-[#E0E0E0]">Laporan Ringkasan Cerdas AI (Daily Digest)</span>
              </div>
              <label class="relative inline-flex items-center cursor-pointer flex-shrink-0">
                <input v-model="toggleDailyDigest" type="checkbox" class="sr-only peer" />
                <div class="w-11 h-6 bg-[#2E2E2E] rounded-full peer peer-checked:after:translate-x-full peer-checked:after:border-white after:content-[''] after:absolute after:top-[2px] after:left-[2px] after:bg-white after:border-gray-300 after:border after:rounded-full after:h-5 after:w-5 after:transition-all peer-checked:bg-purple-600" />
              </label>
            </div>
            <p class="text-[11px] text-[#9E9E9E] leading-relaxed">
              Scheduler harian otomatis yang mengagregasi 24 jam konsumsi, evaluasi power factor, proyeksi TinyML Q1–Q4, dan narasi rekomendasi LLM.
            </p>
            <div class="flex flex-wrap items-center gap-2 pt-1">
              <span class="text-[11px] text-[#9E9E9E]">Waktu Kirim:</span>
              <input
                v-model="digestTime"
                type="time"
                class="bg-[#121212] border border-[#2E2E2E] rounded px-2 py-1 text-xs text-[#E0E0E0]"
              />
              <button
                type="button"
                class="ml-auto px-3 py-1.5 rounded bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-[11px] text-[#D4D4D4] transition"
                @click="triggerManualDigest"
              >
                Kirim Laporan Sekarang
              </button>
            </div>
          </div>
        </div>

        <div class="p-5 flex justify-end">
          <button
            type="submit"
            :disabled="saving"
            class="px-5 py-2.5 rounded-full bg-[#3B82F6] hover:bg-blue-600 text-white text-xs font-semibold flex items-center gap-2 transition active:scale-[0.98] disabled:opacity-60"
          >
            <Loader2 v-if="saving" class="w-4 h-4 animate-spin" />
            <Save v-else class="w-4 h-4" />
            <span>{{ saving ? 'Menyimpan...' : 'Simpan Konfigurasi Notifikasi' }}</span>
          </button>
        </div>
      </form>
    </section>

    <!-- PANEL 3: LOG RIWAYAT NOTIFIKASI (AUDIT TRAIL) -->
    <section class="bg-[#1E1E1E] rounded-[18px] border border-[#2E2E2E] overflow-hidden">
      <div class="px-5 py-3.5 border-b border-[#2E2E2E] flex flex-wrap items-center justify-between gap-3">
        <div class="flex items-center gap-2">
          <History class="w-4 h-4 text-amber-400" />
          <h2 class="text-sm font-bold text-[#E0E0E0] tracking-wide">
            Log Riwayat Notifikasi (Audit Trail)
          </h2>
        </div>

        <div class="flex items-center gap-2.5">
          <select
            v-model="filterCategory"
            class="bg-[#121212] border border-[#2E2E2E] text-xs text-[#E0E0E0] rounded px-2.5 py-1.5 focus:outline-none"
            @change="loadNotificationLogs"
          >
            <option value="">Semua Kategori</option>
            <option value="OVERLOAD">Beban Kritis (&ge; 85%)</option>
            <option value="RUNWAY_12H">Runway &lt; 12 Jam</option>
            <option value="RUNWAY_6H">Runway &lt; 6 Jam</option>
            <option value="DAWN_RISK">Risiko Padam Fajar</option>
            <option value="CUTOFF">Saldo Habis / Cut-Off</option>
            <option value="TOPUP">Top-Up Token</option>
            <option value="DAILY_DIGEST">Laporan Harian AI</option>
            <option value="TEST">Uji Coba (Test)</option>
          </select>

          <button
            type="button"
            class="px-2.5 py-1.5 rounded bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-xs text-[#E0E0E0] inline-flex items-center gap-1 transition"
            @click="loadNotificationLogs"
          >
            <RefreshCw class="w-3.5 h-3.5" :class="{ 'animate-spin': logsLoading }" /> Segarkan
          </button>
        </div>
      </div>

      <div class="overflow-x-auto">
        <table class="w-full text-left text-xs text-[#D4D4D4]">
          <thead class="bg-[#181818] border-b border-[#2E2E2E] text-[11px] font-bold uppercase text-[#9E9E9E] tracking-wider">
            <tr>
              <th class="py-3 px-4">Waktu</th>
              <th class="py-3 px-4">Kategori</th>
              <th class="py-3 px-4">Penerima</th>
              <th class="py-3 px-4">Status</th>
              <th class="py-3 px-4">Pratinjau Pesan</th>
              <th class="py-3 px-4 text-center">Aksi</th>
            </tr>
          </thead>
          <tbody class="divide-y divide-[#2E2E2E]">
            <tr v-if="logsLoading">
              <td colspan="6" class="py-8 text-center text-[#9E9E9E]">
                <Loader2 class="w-5 h-5 animate-spin text-emerald-400 mx-auto" />
                <p class="mt-1">Memuat riwayat log notifikasi...</p>
              </td>
            </tr>
            <tr v-else-if="!logs.length">
              <td colspan="6" class="py-8 text-center text-[#9E9E9E]">
                <Inbox class="w-7 h-7 mx-auto mb-1 opacity-60" />
                <p>Belum ada riwayat notifikasi yang tercatat.</p>
              </td>
            </tr>
            <tr v-for="log in logs" :key="log.id || log.timestamp + log.category" class="hover:bg-[#262626]/50 transition">
              <td class="py-3 px-4 text-[11px] whitespace-nowrap text-[#9E9E9E] tabular-nums">{{ log.timestamp || '—' }}</td>
              <td class="py-3 px-4 whitespace-nowrap">
                <span class="px-2 py-0.5 rounded text-[10px] font-semibold border" :class="categoryBadgeClass(log.category)">
                  {{ log.category }}
                </span>
              </td>
              <td class="py-3 px-4 text-xs whitespace-nowrap text-[#E0E0E0] tabular-nums">
                +{{ log.recipient ? log.recipient.replace('+', '') : '—' }}
              </td>
              <td class="py-3 px-4 whitespace-nowrap">
                <span class="px-2 py-0.5 rounded text-[10px] font-bold border" :class="statusBadgeClass(log.status)">
                  {{ log.status }}
                </span>
              </td>
              <td class="py-3 px-4 text-xs text-[#9E9E9E] max-w-xs truncate">
                {{ (log.message_content || '').replace(/[*_~`]/g, '').slice(0, 60) }}
              </td>
              <td class="py-3 px-4 text-center whitespace-nowrap">
                <button
                  type="button"
                  class="px-2 py-1 rounded bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-[11px] text-emerald-400 inline-flex items-center gap-1 transition"
                  @click="selectedLog = log"
                >
                  <Eye class="w-3 h-3" /> Detail
                </button>
              </td>
            </tr>
          </tbody>
        </table>
      </div>
    </section>

    <!-- Modal Detail Pesan -->
    <div
      v-if="selectedLog"
      class="fixed inset-0 bg-black/80 backdrop-blur-sm z-50 flex items-center justify-center p-4"
      @click.self="selectedLog = null"
    >
      <div class="bg-[#1E1E1E] border border-[#2E2E2E] rounded-xl max-w-lg w-full p-5 shadow-2xl space-y-4">
        <div class="flex items-center justify-between border-b border-[#2E2E2E] pb-3">
          <div class="flex items-center gap-2">
            <MessageSquare class="w-4 h-4 text-emerald-400" />
            <h3 class="text-sm font-bold text-[#E0E0E0]">Detail Notifikasi</h3>
          </div>
          <button type="button" class="text-[#9E9E9E] hover:text-white p-1 rounded hover:bg-[#262626]" @click="selectedLog = null">
            <X class="w-4 h-4" />
          </button>
        </div>

        <div class="grid grid-cols-2 gap-2 p-3 bg-[#181818] rounded-md border border-[#2E2E2E] text-xs">
          <div><span class="text-[#9E9E9E] block text-[11px]">Waktu:</span><span class="text-[#E0E0E0]">{{ selectedLog.timestamp }}</span></div>
          <div><span class="text-[#9E9E9E] block text-[11px]">Penerima:</span><span class="text-[#E0E0E0]">+{{ (selectedLog.recipient || '').replace('+', '') }}</span></div>
          <div><span class="text-[#9E9E9E] block text-[11px]">Kategori:</span><span class="font-semibold text-[#E0E0E0]">{{ selectedLog.category }}</span></div>
          <div>
            <span class="text-[#9E9E9E] block text-[11px]">Status:</span>
            <span :class="selectedLog.status === 'DELIVERED' ? 'text-emerald-400 font-bold' : 'text-rose-400 font-bold'">{{ selectedLog.status }}</span>
          </div>
        </div>

        <div>
          <span class="text-[#9E9E9E] block mb-1 text-xs">Isi Pesan WhatsApp:</span>
          <div class="p-4 rounded-lg bg-[#121212] border border-[#2E2E2E] text-xs whitespace-pre-wrap leading-relaxed text-[#E0E0E0] max-h-64 overflow-y-auto">
            {{ selectedLog.message_content }}
          </div>
        </div>

        <div v-if="selectedLog.error_message" class="p-2.5 rounded bg-rose-950/30 border border-rose-500/30 text-rose-400 text-[11px]">
          <span class="font-bold">Catatan Kegagalan:</span> {{ selectedLog.error_message }}
        </div>

        <div class="flex justify-end pt-2 border-t border-[#2E2E2E]">
          <button type="button" class="px-4 py-1.5 rounded-md bg-[#262626] hover:bg-[#333333] border border-[#2E2E2E] text-xs text-[#E0E0E0] font-semibold" @click="selectedLog = null">
            Tutup
          </button>
        </div>
      </div>
    </div>

    <!-- Modal Konfirmasi -->
    <div
      v-if="confirmState.open"
      class="fixed inset-0 z-[60] flex items-center justify-center p-4"
      @click.self="resolveConfirm(false)"
    >
      <div class="absolute inset-0 bg-black/75 backdrop-blur-sm" />
      <div class="relative w-full max-w-sm rounded-xl border border-[#3A3A3A] bg-[#1E1E1E] shadow-2xl">
        <div class="flex items-start gap-3 border-b border-[#2E2E2E] px-5 py-4">
          <div class="min-w-0 flex-1">
            <h2 class="text-sm font-bold text-[#E0E0E0]">{{ confirmState.title }}</h2>
            <p class="mt-1 text-xs leading-relaxed text-[#9E9E9E]">{{ confirmState.message }}</p>
          </div>
        </div>
        <div class="flex justify-end gap-2 px-5 py-4">
          <button type="button" class="rounded-md border border-[#2E2E2E] bg-[#262626] px-3.5 py-2 text-xs font-semibold text-[#E0E0E0] hover:bg-[#333333]" @click="resolveConfirm(false)">
            Batal
          </button>
          <button
            type="button"
            class="rounded-md px-3.5 py-2 text-xs font-semibold text-white"
            :class="confirmState.tone === 'primary' ? 'bg-emerald-600 hover:bg-emerald-500' : 'bg-rose-600 hover:bg-rose-500'"
            @click="resolveConfirm(true)"
          >
            {{ confirmState.confirmLabel }}
          </button>
        </div>
      </div>
    </div>
  </div>
</template>
