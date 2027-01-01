<script setup lang="ts">
import { computed } from 'vue'

const props = defineProps<{
  q1: number
  q2: number
  q3: number
  q4: number
  timestamp?: string
}>()

const bars = computed(() => {
  const values = [props.q1, props.q2, props.q3, props.q4]
  const maxVal = Math.max(...values, 0.01)
  const pad = (n: number) => String(n).padStart(2, '0')
  const fmt = (d: Date) => `${pad(d.getHours())}:${pad(d.getMinutes())}`

  const base = props.timestamp
    ? new Date(props.timestamp.replace(' ', 'T'))
    : new Date()
  const safeBase = Number.isNaN(base.getTime()) ? new Date() : base

  const colors = ['bg-blue-500', 'bg-sky-400', 'bg-indigo-400', 'bg-emerald-400']

  return values.map((val, i) => {
    const t0 = new Date(safeBase.getTime() + i * 6 * 3600 * 1000)
    const t1 = new Date(t0.getTime() + 6 * 3600 * 1000)
    return {
      key: `Q${i + 1}`,
      range: `${fmt(t0)}–${fmt(t1)}`,
      value: val,
      pct: Math.max(4, Math.round((val / maxVal) * 100)),
      color: colors[i],
    }
  })
})
</script>

<template>
  <div class="grid grid-cols-4 gap-3 h-48 items-end pt-4">
    <div
      v-for="bar in bars"
      :key="bar.key"
      class="flex flex-col items-center gap-2 h-full justify-end"
    >
      <span class="font-mono text-[11px] font-semibold text-zinc-200 tabular-nums">
        {{ bar.value.toFixed(2) }}
      </span>
      <div class="w-full max-w-12 h-full flex items-end bg-zinc-900/70 rounded-lg overflow-hidden p-1">
        <div
          class="w-full rounded-md transition-all duration-500"
          :class="bar.color"
          :style="{ height: `${bar.pct}%` }"
        />
      </div>
      <div class="text-center leading-tight">
        <div class="text-[11px] font-mono font-semibold text-zinc-300">{{ bar.key }}</div>
        <div class="text-[9px] font-mono text-zinc-500 whitespace-nowrap">{{ bar.range }}</div>
      </div>
    </div>
  </div>
</template>
