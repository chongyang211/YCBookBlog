<script setup lang="ts">
import { ICONS } from '../icons'

const props = defineProps<{ name: string; size?: number }>()
</script>

<template>
  <svg
    :width="props.size ?? 16"
    :height="props.size ?? 16"
    viewBox="0 0 24 24"
    fill="none"
    stroke="currentColor"
    stroke-width="2"
    stroke-linecap="round"
    stroke-linejoin="round"
    aria-hidden="true"
  >
    <path :d="ICONS[props.name] ?? ''" />
  </svg>
</template>
