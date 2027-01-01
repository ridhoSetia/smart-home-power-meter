<script setup lang="ts">
import { onMounted, onUnmounted, computed } from 'vue'
import { useRoute } from 'vue-router'
import { LayoutDashboard, History, MessageSquare, Zap } from 'lucide-vue-next'
import { useMeterStore } from './stores/meter'

const route = useRoute()
const meter = useMeterStore()

const navItems = [
  { to: '/', name: 'dashboard', label: 'Dasbor', fullLabel: 'Dasbor Real-time', icon: LayoutDashboard },
  { to: '/history', name: 'history', label: 'Riwayat', fullLabel: 'Riwayat & Analitik', icon: History },
  { to: '/notifications', name: 'notifications', label: 'WhatsApp', fullLabel: 'Notifikasi WhatsApp', icon: MessageSquare },
]

const statusDotClass = computed(() => {
  switch (meter.connectionState) {
    case 'live':
      return 'bg-emerald-400 shadow-[0_0_8px_rgba(52,211,153,0.75)]'
    case 'waiting':
    case 'stale':
      return 'bg-amber-400 animate-pulse'
    default:
      return 'bg-rose-500 animate-pulse'
  }
})

const loadBarClass = computed(() => {
  if (meter.loadPercent >= 85) return 'bg-rose-500'
  if (meter.loadPercent >= 70) return 'bg-amber-400'
  return 'bg-blue-500'
})

onMounted(() => {
  meter.connect()
})

onUnmounted(() => {
  meter.disconnect()
})
</script>

<template>
  <div class="min-h-screen bg-[#09090b] text-zinc-100 flex">
    <!-- Desktop Sidebar -->
    <aside
      class="hidden md:flex fixed inset-y-0 left-0 w-60 bg-[#0d0d10] border-r border-[#1f1f24] flex-col justify-between z-40"
    >
      <div>
        <!-- Brand -->
        <div class="h-16 px-5 flex items-center gap-3 border-b border-[#1f1f24]">
          <div
            class="w-8 h-8 rounded-lg bg-amber-500/10 border border-amber-500/30 flex items-center justify-center text-amber-400"
          >
            <Zap class="w-4 h-4 fill-amber-400/20" />
          </div>
          <div class="min-w-0">
            <div class="font-mono font-bold text-sm tracking-widest text-zinc-100">JAIRU</div>
            <div class="text-[11px] text-zinc-500 leading-none mt-0.5">Smart Power Meter</div>
          </div>
        </div>

        <!-- Nav -->
        <nav class="p-3 space-y-1">
          <RouterLink
            v-for="item in navItems"
            :key="item.to"
            :to="item.to"
            class="flex items-center gap-3 px-3 py-2.5 rounded-lg text-sm font-medium transition border"
            :class="
              route.path === item.to
                ? 'bg-zinc-900 text-zinc-100 border-zinc-700/80 shadow-sm'
                : 'text-zinc-400 hover:text-zinc-100 hover:bg-zinc-900/50 border-transparent'
            "
          >
            <component
              :is="item.icon"
              class="w-4 h-4 flex-shrink-0"
              :class="route.path === item.to ? 'text-amber-400' : 'text-zinc-500'"
            />
            <span>{{ item.fullLabel }}</span>
          </RouterLink>
        </nav>
      </div>

      <!-- Connection Footer -->
      <div class="p-3 border-t border-[#1f1f24]">
        <div
          class="flex items-center gap-2.5 px-3 py-2.5 rounded-lg bg-[#111114] border border-[#232329]"
        >
          <span class="w-2 h-2 rounded-full flex-shrink-0" :class="statusDotClass" />
          <div class="min-w-0">
            <div class="text-[11px] font-medium text-zinc-200 truncate">
              {{ meter.connectionLabel }}
            </div>
            <div class="text-[10px] font-mono text-zinc-500 truncate tabular-nums">
              {{ meter.timestamp ? meter.timestamp.split(' ')[1] : '--:--:--' }}
            </div>
          </div>
        </div>
      </div>
    </aside>

    <!-- Main Shell -->
    <div class="flex-1 md:pl-60 flex flex-col min-h-screen pb-20 md:pb-0">
      <!-- Top Bar -->
      <header
        class="sticky top-0 z-30 h-14 bg-[#09090b]/85 backdrop-blur-md border-b border-[#1f1f24] px-4 sm:px-6 flex items-center justify-between gap-4"
      >
        <div class="flex items-center gap-2.5 min-w-0">
          <!-- Mobile Brand -->
          <div class="flex md:hidden items-center gap-2">
            <Zap class="w-4 h-4 text-amber-400 fill-amber-400/20 flex-shrink-0" />
            <span class="font-mono font-bold text-sm tracking-widest">JAIRU</span>
          </div>
          <!-- Desktop Title -->
          <h1 class="hidden md:block text-sm font-semibold text-zinc-200 truncate">
            {{ route.meta.title }}
          </h1>
          <span class="md:hidden w-2 h-2 rounded-full flex-shrink-0" :class="statusDotClass" />
        </div>

        <!-- MCB Load Gauge -->
        <div
          class="flex items-center gap-3 px-3 py-1.5 rounded-lg bg-[#111114] border border-[#232329] flex-shrink-0"
        >
          <span class="text-[11px] text-zinc-400 hidden sm:inline">Beban MCB</span>
          <span class="font-mono text-xs font-semibold text-zinc-100 tabular-nums">
            {{ meter.loadPercent }}%
            <span class="text-zinc-500 font-normal hidden sm:inline">
              / {{ meter.kontrakDayaVa }} VA
            </span>
          </span>
          <div class="w-16 sm:w-24 h-1.5 bg-zinc-800 rounded-full overflow-hidden">
            <div
              class="h-full rounded-full transition-all duration-300"
              :class="loadBarClass"
              :style="{ width: `${meter.loadPercent}%` }"
            />
          </div>
        </div>
      </header>

      <!-- Route Content -->
      <main class="flex-1 max-w-7xl w-full mx-auto px-4 sm:px-6 py-5">
        <RouterView />
      </main>
    </div>

    <!-- Mobile Bottom Navigation -->
    <nav
      class="md:hidden fixed bottom-0 inset-x-0 z-40 bg-[#0d0d10]/95 backdrop-blur-md border-t border-[#1f1f24] px-2 pb-[env(safe-area-inset-bottom)]"
      aria-label="Navigasi Mobile"
    >
      <div class="grid grid-cols-3 h-16">
        <RouterLink
          v-for="item in navItems"
          :key="item.to"
          :to="item.to"
          class="flex flex-col items-center justify-center gap-1 text-[11px] font-medium transition"
          :class="route.path === item.to ? 'text-amber-400' : 'text-zinc-500'"
        >
          <component :is="item.icon" class="w-5 h-5" />
          <span>{{ item.label }}</span>
        </RouterLink>
      </div>
    </nav>
  </div>
</template>
