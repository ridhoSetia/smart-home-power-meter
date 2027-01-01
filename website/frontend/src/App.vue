<script setup lang="ts">
import { onMounted, onUnmounted, computed } from 'vue'
import { useRoute } from 'vue-router'
import { LayoutDashboard, History, MessageSquare } from 'lucide-vue-next'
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
      return 'bg-emerald-400'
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
  return 'bg-[#3B82F6]'
})

onMounted(() => {
  meter.connect()
})

onUnmounted(() => {
  meter.disconnect()
})
</script>

<template>
  <div class="min-h-screen bg-[#121212] text-[#E0E0E0] flex selection:bg-[#3B82F6]/30 selection:text-white">
    <!-- Desktop Sidebar -->
    <aside
      class="hidden md:flex fixed inset-y-0 left-0 w-64 bg-[#181818] border-r border-[#2E2E2E] flex-col justify-between p-4 md:py-5 z-40"
    >
      <div>
        <div class="pb-4 border-b border-[#2E2E2E] md:border-b-0 md:pb-0">
          <div class="font-extrabold text-sm tracking-wider text-[#E0E0E0]">JAIRU</div>
          <span class="text-[11px] text-[#9E9E9E] block truncate">Smart Power Meter</span>
        </div>

        <nav class="mt-6 flex flex-col gap-1.5 text-sm font-medium">
          <RouterLink
            v-for="item in navItems"
            :key="item.to"
            :to="item.to"
            class="flex items-center gap-2.5 px-3.5 py-2.5 rounded-full border transition"
            :class="
              route.path === item.to
                ? 'bg-[#3B82F6]/15 text-[#E0E0E0] border-[#3B82F6]/30 font-semibold'
                : 'text-[#9E9E9E] hover:text-[#E0E0E0] hover:bg-[#262626] border-transparent'
            "
          >
            <component
              :is="item.icon"
              class="w-4 h-4 flex-shrink-0"
              :class="
                route.path === item.to
                  ? 'text-[#3B82F6]'
                  : item.name === 'notifications'
                    ? 'text-emerald-400'
                    : ''
              "
            />
            <span>{{ item.fullLabel }}</span>
          </RouterLink>
        </nav>
      </div>

      <div class="pt-3 border-t border-[#2E2E2E] w-full">
        <div
          class="flex items-center gap-2.5 bg-[#1E1E1E] px-3.5 py-2 rounded-full border border-[#2E2E2E] text-xs"
        >
          <span class="w-2.5 h-2.5 rounded-full flex-shrink-0" :class="statusDotClass" />
          <div class="min-w-0 leading-tight">
            <span class="text-[#E0E0E0] font-medium block truncate text-[11px]">
              {{ meter.connectionLabel }}
            </span>
          </div>
        </div>
      </div>
    </aside>

    <!-- Main Shell -->
    <div class="flex-1 min-w-0 md:pl-64 flex flex-col min-h-screen pb-16 md:pb-0">
      <!-- Top Breadcrumb / Load Bar -->
      <header
        class="sticky top-0 z-30 bg-[#181818]/95 backdrop-blur border-b border-[#2E2E2E] px-4 sm:px-6 py-2.5 flex items-center justify-between gap-4 text-xs text-[#9E9E9E]"
      >
        <div class="flex items-center gap-2 min-w-0">
          <span class="font-extrabold text-sm tracking-wider text-[#E0E0E0] md:hidden">JAIRU</span>
          <div class="hidden sm:flex items-center gap-1.5 truncate">
            <RouterLink to="/" class="hover:text-[#E0E0E0] transition">Home</RouterLink>
            <span>/</span>
            <span class="text-[#E0E0E0] font-medium">{{ route.meta.title }}</span>
          </div>
        </div>

        <div
          class="flex items-center gap-3 bg-[#121212] px-3.5 py-1.5 rounded-full border border-[#2E2E2E] flex-shrink-0"
        >
          <span class="text-[#9E9E9E] text-xs whitespace-nowrap">
            Beban:
            <span class="text-[#E0E0E0] font-semibold tabular-nums">
              {{ meter.loadPercent }}% dari {{ meter.kontrakDayaVa }} VA
            </span>
          </span>
          <div class="w-20 sm:w-28 bg-[#1E1E1E] h-2 rounded-full overflow-hidden border border-[#2E2E2E]">
            <div
              class="h-full rounded-full transition-all duration-300"
              :class="loadBarClass"
              :style="{ width: `${meter.loadPercent}%` }"
            />
          </div>
        </div>
      </header>

      <main class="flex-1 min-w-0 max-w-7xl w-full mx-auto px-3 sm:px-6 py-4 sm:py-5 overflow-x-hidden">
        <RouterView />
      </main>

      <footer
        class="mt-8 border-t border-[#2E2E2E] bg-[#181818] py-3.5 px-4 text-center text-xs text-[#9E9E9E]"
      >
        <span>JAIRU Smart Power Meter</span>
      </footer>
    </div>

    <!-- Mobile Bottom Navigation -->
    <nav
      class="md:hidden fixed bottom-0 inset-x-0 z-40 bg-[#181818]/95 backdrop-blur border-t border-[#2E2E2E] px-2 pb-[env(safe-area-inset-bottom)]"
      aria-label="Navigasi Mobile"
    >
      <div class="grid grid-cols-3 h-14">
        <RouterLink
          v-for="item in navItems"
          :key="item.to"
          :to="item.to"
          class="flex flex-col items-center justify-center gap-1 text-[11px] font-medium transition"
          :class="route.path === item.to ? 'text-[#3B82F6]' : 'text-[#9E9E9E]'"
        >
          <component :is="item.icon" class="w-4 h-4" />
          <span>{{ item.label }}</span>
        </RouterLink>
      </div>
    </nav>
  </div>
</template>
