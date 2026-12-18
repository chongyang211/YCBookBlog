<script setup lang="ts">
// TransportBar —— 播放控制（DEV-14 批二）：播放/暂停、循环选区试听、播放头时间上抛
import { computed, onBeforeUnmount, ref, watch } from 'vue'
import { Switch } from 'box-ui'
import { fmtDuration } from './engine/types'

const props = withDefaults(
  defineProps<{
    src: string
    selection?: { start: number; end: number } | null
    duration?: number
  }>(),
  { selection: null, duration: 0 },
)

const emit = defineEmits<{ time: [sec: number] }>()

const audioRef = ref<HTMLAudioElement>()
const playing = ref(false)
const current = ref(0)
const loop = ref(false)

const dur = computed(() => props.duration || audioRef.value?.duration || 0)

function toggle(): void {
  const a = audioRef.value
  if (!a) return
  if (playing.value) a.pause()
  else void a.play().catch(() => {})
}

function onTime(): void {
  const a = audioRef.value
  if (!a) return
  // 循环选区：出点回跳入点
  if (loop.value && props.selection && a.currentTime >= props.selection.end) {
    a.currentTime = props.selection.start
  }
  current.value = a.currentTime
  emit('time', a.currentTime)
}

function onEnded(): void {
  playing.value = false
  current.value = 0
  emit('time', 0)
}

function seekToSelection(): void {
  const a = audioRef.value
  if (!a || !props.selection) return
  a.currentTime = props.selection.start
}

watch(playing, () => emit('time', current.value))
// 选区变化且循环中：立刻回跳入点
watch(() => props.selection, () => {
  if (loop.value && playing.value) seekToSelection()
})

let raf = 0
function tick(): void {
  onTime()
  raf = requestAnimationFrame(tick)
}
function startRaf(): void {
  cancelAnimationFrame(raf)
  raf = requestAnimationFrame(tick)
}
function stopRaf(): void {
  cancelAnimationFrame(raf)
}

onBeforeUnmount(() => {
  stopRaf()
  audioRef.value?.pause()
})
</script>

<template>
  <div class="transport">
    <button class="pp" type="button" :aria-label="playing ? '暂停' : '播放'" @click="toggle">
      {{ playing ? '⏸' : '▶' }}
    </button>
    <button class="pp" type="button" :disabled="!selection" aria-label="试听选区" @click="seekToSelection">
      ⤓
    </button>
    <span class="muted time">{{ fmtDuration(current) }} / {{ fmtDuration(dur) }}</span>
    <label class="loop">
      <Switch v-model="loop" /> 循环选区
    </label>
    <audio
      v-show="false"
      ref="audioRef"
      :src="src"
      @play="playing = true; startRaf()"
      @pause="playing = false; stopRaf()"
      @ended="onEnded"
    />
  </div>
</template>

<style scoped>
.transport {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  flex-wrap: wrap;
}
.pp {
  width: 32px;
  height: 32px;
  border-radius: 50%;
  border: 1px solid var(--border);
  background: var(--surface);
  color: var(--text);
  cursor: pointer;
  font-size: 14px;
}
.pp:disabled {
  opacity: 0.4;
  cursor: not-allowed;
}
.time {
  font-size: 12px;
  font-variant-numeric: tabular-nums;
}
.loop {
  display: flex;
  align-items: center;
  gap: var(--space-1);
  font-size: 12px;
}
.muted {
  color: var(--text-muted);
}
</style>
