<script setup lang="ts">
import { computed } from 'vue'
import VChart from 'vue-echarts'
import { use } from 'echarts/core'
import { CanvasRenderer } from 'echarts/renderers'
import { LineChart } from 'echarts/charts'
import {
  GridComponent,
  TooltipComponent,
  MarkLineComponent,
} from 'echarts/components'
import type { LivePoint } from '../stores/meter'

use([CanvasRenderer, LineChart, GridComponent, TooltipComponent, MarkLineComponent])

const props = defineProps<{
  points: LivePoint[]
  contractVa: number
}>()

const option = computed(() => {
  const labels = props.points.map((p) => p.time)
  const watts = props.points.map((p) => p.power)
  const apparents = props.points.map((p) => p.apparent)
  const all = [...watts, ...apparents]
  const lo = all.length ? Math.min(...all) : 0
  const hi = all.length ? Math.max(...all) : 100
  const span = Math.max(hi - lo, 4)
  const pad = span * 0.3
  const minY = Math.max(0, Math.floor(lo - pad))
  const maxY = Math.ceil(hi + pad)

  return {
    backgroundColor: 'transparent',
    animation: false,
    grid: { top: 24, right: 18, bottom: 28, left: 52 },
    tooltip: {
      trigger: 'axis',
      backgroundColor: '#18181b',
      borderColor: '#2E2E2E',
      borderWidth: 1,
      textStyle: { color: '#E0E0E0', fontFamily: 'Inter, sans-serif', fontSize: 12 },
      axisPointer: {
        type: 'cross',
        lineStyle: { color: '#3B82F6', type: 'dashed', opacity: 0.6 },
        crossStyle: { color: '#52525b' },
        label: { backgroundColor: '#262626', color: '#E0E0E0', fontSize: 10 },
      },
      valueFormatter: (val: number) => (Number.isFinite(val) ? val.toFixed(1) : '0.0'),
    },
    xAxis: {
      type: 'category',
      boundaryGap: false,
      data: labels,
      axisLine: { lineStyle: { color: '#2E2E2E' } },
      axisTick: { show: false },
      axisLabel: { color: '#9E9E9E', fontSize: 10, fontFamily: 'Inter, sans-serif' },
    },
    yAxis: {
      type: 'value',
      name: 'Beban (W / VA)',
      nameTextStyle: { color: '#9E9E9E', fontSize: 10, padding: [0, 0, 0, 12] },
      min: minY,
      max: maxY,
      splitLine: { lineStyle: { color: '#2E2E2E', type: 'dashed' } },
      axisLabel: { color: '#9E9E9E', fontSize: 10, fontFamily: 'Inter, sans-serif' },
    },
    series: [
      {
        name: 'Daya Semu (VA)',
        type: 'line',
        smooth: true,
        showSymbol: false,
        symbolSize: 6,
        data: apparents,
        lineStyle: { color: '#F59E0B', width: 2, type: 'dashed' },
        itemStyle: { color: '#F59E0B' },
        areaStyle: {
          color: {
            type: 'linear',
            x: 0,
            y: 0,
            x2: 0,
            y2: 1,
            colorStops: [
              { offset: 0, color: 'rgba(245, 158, 11, 0.30)' },
              { offset: 1, color: 'rgba(245, 158, 11, 0.02)' },
            ],
          },
        },
        markLine: {
          silent: true,
          symbol: 'none',
          lineStyle: { color: '#EF4444', type: 'dashed', width: 1.5 },
          label: {
            show: true,
            position: 'insideEndTop',
            formatter: `Batas ${props.contractVa} VA`,
            backgroundColor: '#B91C1C',
            color: '#FFFFFF',
            padding: [2, 6],
            borderRadius: 3,
            fontSize: 10,
          },
          data: [{ yAxis: props.contractVa }],
        },
      },
      {
        name: 'Daya Aktif (W)',
        type: 'line',
        smooth: true,
        showSymbol: false,
        symbolSize: 6,
        data: watts,
        lineStyle: { color: '#3B82F6', width: 2.5 },
        itemStyle: { color: '#3B82F6' },
        areaStyle: {
          color: {
            type: 'linear',
            x: 0,
            y: 0,
            x2: 0,
            y2: 1,
            colorStops: [
              { offset: 0, color: 'rgba(59, 130, 246, 0.38)' },
              { offset: 1, color: 'rgba(59, 130, 246, 0.02)' },
            ],
          },
        },
      },
    ],
  }
})
</script>

<template>
  <div class="relative h-[22rem] sm:h-[26rem] md:h-[28rem] w-full mt-2">
    <div
      v-if="!points.length"
      class="w-full h-full flex items-center justify-center text-xs text-[#9E9E9E] border border-dashed border-[#2E2E2E] rounded-md"
    >
      Menunggu aliran telemetri real-time...
    </div>
    <VChart v-else :option="option" autoresize class="w-full h-full" />
  </div>
</template>
