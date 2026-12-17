<script setup lang="ts">
import type { BoxModule, BoxResultSpec } from 'box-bridge'
import { JsonTree } from 'box-ui'

defineProps<{ module: BoxModule; result: unknown; spec?: BoxResultSpec }>()
</script>

<template>
  <JsonTree :value="result" />
</template>
