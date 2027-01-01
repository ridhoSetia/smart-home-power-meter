<script setup lang="ts">
import { computed } from 'vue'
import type { LivePoint } from '../stores/meter'

const props = defineProps<{
  points: LivePoint[]
  contractVa: number
}>()

const W = 680
const H = 240
const PAD = { top: 20, right: 16, bottom: 28, left: 46 }
const innerW = W - PAD.left - PAD.right
const innerH = H - PAD.top - PAD.bottom

const bounds = computed(() => {
  if (!props.points.length) {
    return { min: 0, max: 100 }
  }
  const vals = props.points.flatMap((p) => [p.power, p.apparent])
  const lo = Math.min(...vals)
  const hi = Math.max(...vals)
  const span = Math.max(hi - lo, 6)
  const pad = span * 0.25
  return {
    min: Math.max(0, Math.floor(lo - pad)),
    max: Math.ceil(hi + pad),
  }
})

function xAt(idx: number) {
  if (props.points.length <= 1) return PAD.left + innerW
  return PAD.left + (idx / (props.points.length - 1)) * innerW
}

function yAt(val: number) {
  const { min, max } = bounds.value
  const ratio = (val - min) / Math.max(1, max - min)
  return PAD.top + innerH - ratio * innerH
}

const powerLine = computed(() =>
  props.points.map((p, i) => `${i === 0 ? 'M' : 'L'}${xAt(i).toFixed(1)},${yAt(p.power).toFixed(1)}`).join(' ')
)

const powerArea = computed(() => {
  if (!props.points.length) return ''
  const firstX = xAt(0).toFixed(1)
  const lastX = xAt(props.points.length - 1).toFixed(1)
  const baseY = (PAD.top + innerH).toFixed(1)
  return `${powerLine.value} L${lastX},${baseY} L${firstX},${baseY} Z`
})

const apparentLine = computed(() =>
  props.points.map((p, i) => `${i === 0 ? 'M' : 'L'}${xAt(i).toFixed(1)},${yAt(p.apparent).toFixed(1)}`).join(' ')
)

const yTicks = computed(() => {
  const { min, max } = bounds.value
  return [0, 0.25, 0.5, 0.75, 1].map((t) => {
    const val = min + (max - min) * t
    return { val: Math.round(val), y: yAt(val) }
  })
})

const xTicks = computed(() => {
  const pts = props.points
  if (pts.length < 2) return []
  const indices = [0, Math.floor(pts.length / 2), pts.length - 1]
  return [...new Set(indices)].map((i) => ({ label: pts[i].time, x: xAt(i) }))
})
</script>

<template>
  <div class="w-full">
    <div v-if="!points.length" class="h-60 flex items-center justify-center text-xs font-mono text-zinc-500">
      Menunggu aliran telemetri real-time...
    </div>
    <svg
      v-else
      :viewBox="`0 0 ${W} ${H}`"
      class="w-full h-60 overflow-visible"
      preserveAspectRatio="none"
    >
      <defs>
        <linearGradient id="powerGrad" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stop-color="#3b82f6" stop-opacity="0.32" />
          <stop offset="100%" stop-color="#3b82f6" stop-opacity="0.0" />
        </linearGradient>
      </defs>

      <!-- Grid lines -->
      <g v-for="t in yTicks" :key="t.val">
        <line
          :x1="PAD.left"
          :x2="W - PAD.right"
          :y1="t.y"
          :y2="t.y"
          stroke="#1f1f24"
          stroke-dasharray="3 3"
        />
        <text
          :x="PAD.left - 8"
          :y="t.y + 4"
          text-anchor="end"
          fill="#71717a"
          font-size="10"
          font-family="JetBrains Mono, monospace"
        >
          {{ t.val }}
        </text>
      </g>

      <!-- X Labels -->
      <text
        v-for="t in xTicks"
        :key="t.label + t.x"
        :x="t.x"
        :y="H - 6"
        text-anchor="middle"
        fill="#71717a"
        font-size="10"
        font-family="JetBrains Mono, monospace"
      >
        {{ t.label }}
      </text>

      <!-- Area & Lines -->
      <path :d="powerArea" fill="url(#powerGrad)" />
      <path
        :d="apparentLine"
        fill="none"
        stroke="#f59e0b"
        stroke-width="1.75"
        stroke-dasharray="5 4"
        stroke-linejoin="round"
      />
      <path
        :d="powerLine"
        fill="none"
        stroke="#3b82f6"
        stroke-width="2.25"
        stroke-linejoin="round"
      />
    </svg>
  </div>
</template>
