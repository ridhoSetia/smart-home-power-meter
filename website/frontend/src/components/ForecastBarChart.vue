<script setup lang="ts">
import { computed } from 'vue'
import VChart from 'vue-echarts'
import { use } from 'echarts/core'
import { CanvasRenderer } from 'echarts/renderers'
import { BarChart } from 'echarts/charts'
import { GridComponent, TooltipComponent } from 'echarts/components'

use([CanvasRenderer, BarChart, GridComponent, TooltipComponent])

const props = defineProps<{
  q1: number
  q2: number
  q3: number
  q4: number
  timestamp?: string
}>()

const barColors = ['#3B82F6', '#60A5FA', '#93C5FD', '#10B981']

const option = computed(() => {
  const pad = (n: number) => String(n).padStart(2, '0')
  const fmt = (d: Date) => `${pad(d.getHours())}:${pad(d.getMinutes())}`
  const base = props.timestamp
    ? new Date(props.timestamp.replace(' ', 'T'))
    : new Date()
  const t0 = Number.isNaN(base.getTime()) ? new Date() : base

  const labels = [0, 1, 2, 3].map((i) => {
    const start = new Date(t0.getTime() + i * 6 * 3600 * 1000)
    const end = new Date(start.getTime() + 6 * 3600 * 1000)
    return `Q${i + 1}\n${fmt(start)}-${fmt(end)}`
  })

  const values = [props.q1, props.q2, props.q3, props.q4]
  const maxVal = Math.max(...values)

  return {
    backgroundColor: 'transparent',
    animation: true,
    animationDuration: 300,
    grid: { top: 20, right: 12, bottom: 44, left: 44 },
    tooltip: {
      trigger: 'axis',
      axisPointer: { type: 'shadow' },
      backgroundColor: '#18181b',
      borderColor: '#2E2E2E',
      borderWidth: 1,
      textStyle: { color: '#E0E0E0', fontFamily: 'Inter, sans-serif', fontSize: 12 },
      valueFormatter: (val: number) => `${Number(val || 0).toFixed(3)} kWh`,
    },
    xAxis: {
      type: 'category',
      data: labels,
      axisLine: { lineStyle: { color: '#2E2E2E' } },
      axisTick: { show: false },
      axisLabel: {
        color: '#9E9E9E',
        fontSize: 10,
        lineHeight: 14,
        fontFamily: 'Inter, sans-serif',
      },
    },
    yAxis: {
      type: 'value',
      name: 'kWh',
      nameTextStyle: { color: '#9E9E9E', fontSize: 10 },
      min: 0,
      max: maxVal > 0 ? Number((maxVal * 1.25).toFixed(2)) : 0.2,
      splitLine: { lineStyle: { color: '#2E2E2E', type: 'dashed' } },
      axisLabel: {
        color: '#9E9E9E',
        fontSize: 10,
        formatter: (v: number) => v.toFixed(2),
      },
    },
    series: [
      {
        name: 'Proyeksi Energi',
        type: 'bar',
        barWidth: '50%',
        data: values.map((v, i) => ({
          value: v,
          itemStyle: {
            color: {
              type: 'linear',
              x: 0,
              y: 0,
              x2: 0,
              y2: 1,
              colorStops: [
                { offset: 0, color: barColors[i] },
                { offset: 1, color: `${barColors[i]}55` },
              ],
            },
            borderRadius: [5, 5, 0, 0],
          },
        })),
      },
    ],
  }
})
</script>

<template>
  <div class="relative flex-1 min-h-[14rem] sm:min-h-[16rem] w-full mt-2">
    <VChart :option="option" autoresize class="w-full h-full" />
  </div>
</template>
