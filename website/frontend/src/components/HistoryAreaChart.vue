<script setup lang="ts">
import { computed } from 'vue'
import VChart from 'vue-echarts'
import { use } from 'echarts/core'
import { CanvasRenderer } from 'echarts/renderers'
import { LineChart } from 'echarts/charts'
import {
  GridComponent,
  TooltipComponent,
  LegendComponent,
  MarkLineComponent,
} from 'echarts/components'

use([CanvasRenderer, LineChart, GridComponent, TooltipComponent, LegendComponent, MarkLineComponent])

export interface ChartSeries {
  name: string
  data: number[]
  color: string
  dashed?: boolean
  axis?: 'left' | 'right'
}

const props = defineProps<{
  labels: string[]
  series: ChartSeries[]
  leftTitle?: string
  rightTitle?: string
  leftMin?: number
  leftMax?: number
  rightMin?: number
  rightMax?: number
  refLine?: { value: number; label: string; color?: string }
  height?: number
}>()

function hexToRgba(hex: string, alpha: number) {
  const clean = hex.replace('#', '')
  if (clean.length !== 6) return hex
  const r = parseInt(clean.slice(0, 2), 16)
  const g = parseInt(clean.slice(2, 4), 16)
  const b = parseInt(clean.slice(4, 6), 16)
  return `rgba(${r}, ${g}, ${b}, ${alpha})`
}

const option = computed(() => {
  const hasRight = props.series.some((s) => s.axis === 'right')
  const leftS = props.series.find((s) => (s.axis ?? 'left') === 'left')
  const rightS = props.series.find((s) => s.axis === 'right')

  const yAxes: Record<string, unknown>[] = [
    {
      type: 'value',
      name: props.leftTitle || '',
      nameTextStyle: {
        color: hasRight ? leftS?.color || '#10B981' : '#9E9E9E',
        fontSize: 10,
      },
      min: props.leftMin,
      max: props.leftMax,
      splitLine: { lineStyle: { color: '#2E2E2E', type: 'dashed' } },
      axisLabel: {
        color: hasRight ? leftS?.color || '#10B981' : '#9E9E9E',
        fontSize: 10,
        fontFamily: 'Inter, sans-serif',
      },
    },
  ]

  if (hasRight) {
    yAxes.push({
      type: 'value',
      name: props.rightTitle || '',
      nameTextStyle: { color: rightS?.color || '#A855F7', fontSize: 10 },
      min: props.rightMin,
      max: props.rightMax,
      splitLine: { show: false },
      axisLabel: {
        color: rightS?.color || '#A855F7',
        fontSize: 10,
        fontFamily: 'Inter, sans-serif',
      },
    })
  }

  return {
    backgroundColor: 'transparent',
    animation: false,
    grid: { top: 38, right: hasRight ? 52 : 16, bottom: 26, left: 50 },
    legend: {
      top: 0,
      textStyle: { color: '#E0E0E0', fontSize: 11, fontFamily: 'Inter, sans-serif' },
      itemWidth: 14,
      itemHeight: 8,
    },
    tooltip: {
      trigger: 'axis',
      backgroundColor: '#18181b',
      borderColor: '#2E2E2E',
      borderWidth: 1,
      textStyle: { color: '#E0E0E0', fontFamily: 'Inter, sans-serif', fontSize: 12 },
      axisPointer: {
        type: 'cross',
        lineStyle: { color: '#71717a', type: 'dashed' },
        crossStyle: { color: '#52525b' },
        label: { backgroundColor: '#262626', color: '#E0E0E0', fontSize: 10 },
      },
    },
    xAxis: {
      type: 'category',
      boundaryGap: false,
      data: props.labels,
      axisLine: { lineStyle: { color: '#2E2E2E' } },
      axisTick: { show: false },
      axisLabel: { color: '#9E9E9E', fontSize: 10, fontFamily: 'Inter, sans-serif' },
    },
    yAxis: yAxes,
    series: props.series.map((s, idx) => ({
      name: s.name,
      type: 'line',
      yAxisIndex: s.axis === 'right' ? 1 : 0,
      smooth: true,
      showSymbol: false,
      symbolSize: 6,
      data: s.data,
      lineStyle: {
        color: s.color,
        width: 2,
        type: s.dashed ? 'dashed' : 'solid',
      },
      itemStyle: { color: s.color },
      areaStyle: {
        color: {
          type: 'linear',
          x: 0,
          y: 0,
          x2: 0,
          y2: 1,
          colorStops: [
            { offset: 0, color: hexToRgba(s.color, 0.34) },
            { offset: 1, color: hexToRgba(s.color, 0.02) },
          ],
        },
      },
      markLine:
        idx === 0 && props.refLine
          ? {
              silent: true,
              symbol: 'none',
              lineStyle: {
                color: props.refLine.color || '#EF4444',
                type: 'dashed',
                width: 1.5,
              },
              label: {
                show: true,
                position: 'insideEndTop',
                formatter: props.refLine.label,
                backgroundColor: '#B91C1C',
                color: '#FFFFFF',
                padding: [2, 6],
                borderRadius: 3,
                fontSize: 10,
              },
              data: [{ yAxis: props.refLine.value }],
            }
          : undefined,
    })),
  }
})
</script>

<template>
  <div class="w-full h-full" :style="{ minHeight: `${height ?? 240}px` }">
    <div
      v-if="!labels.length"
      class="flex items-center justify-center w-full h-full text-xs text-[#9E9E9E] border border-dashed border-[#2E2E2E] rounded-md"
      :style="{ height: `${height ?? 240}px` }"
    >
      Tidak ada data pada rentang tanggal ini.
    </div>
    <VChart
      v-else
      :option="option"
      autoresize
      class="w-full"
      :style="{ height: `${height ?? 240}px` }"
    />
  </div>
</template>
