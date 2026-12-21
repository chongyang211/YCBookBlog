<script setup lang="ts">
// 音频工坊 P1 · 变速 tab（DEV-17）：0.25×–4× 变速变调（重采样），时长显示与试听
import { onBeforeUnmount, ref, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Select, Slider, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { decodeAudioBlob, hasWebAudio } from '../engine/decode'
import { applySpeed, SPEED_MAX_RATE, SPEED_MIN_RATE } from '../engine/speed'
import { encodeAudio } from '../engine/operations'
import { fmtDuration, MAX_FILE_BYTES, MAX_DURATION_SEC, type AudioFormat, type Mp3Bitrate } from '../engine/types'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const media = useMediaContext()
const file = media.current
const rate = ref(1.5)
const format = ref<AudioFormat>('mp3')
const bitrateStr = ref('192')
const webAudioOk = hasWebAudio()

const sourceDuration = ref(0)
/** 超出体积/时长上限：禁用运行（文件槽仍保留该文件） */
const overLimit = ref(false)
const resultUrl = ref('')
const resultName = ref('')
const resultDuration = ref(0)
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  resultUrl.value = ''
})


function outDuration(): string {
  return fmtDuration(sourceDuration.value / rate.value)
}

async function run(): Promise<void> {
  if (!file.value) return
  if (overLimit.value) {
    err.value = '文件超出体积或时长上限，无法处理'
    return
  }
  if (rate.value < SPEED_MIN_RATE || rate.value > SPEED_MAX_RATE) {
    err.value = `变速倍率须在 ${SPEED_MIN_RATE}×–${SPEED_MAX_RATE}× 之间`
    return
  }
  err.value = ''
  busy.value = true
  try {
    const decoded = await decodeAudioBlob(file.value)
    const sped = applySpeed(decoded, rate.value)
    const blob = await encodeAudio(format.value, sped.data, sped.sampleRate, (Number(bitrateStr.value) || 192) as Mp3Bitrate)
    resultDuration.value = sped.duration
    resultUrl.value = URL.createObjectURL(blob)
    urls.push(resultUrl.value)
    const base = file.value.name.replace(/\.[^.]+$/, '')
    resultName.value = `${base}-${rate.value}x.${format.value}`
    media.emitResults([{ name: resultName.value, blob, note: `${rate.value}× · ${fmtDuration(sped.duration)}`, toolId: 'media.audio.speed' }], true)
    toast.push('已变速，结果在下方结果区', 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

/* ---- 统一文件槽：当前文件变化时解码取时长 ---- */
watch(
  file,
  (f) => {
    err.value = ''
    resultUrl.value = ''
    sourceDuration.value = 0
    overLimit.value = false
    if (!f) return
    if (f.size > MAX_FILE_BYTES) {
      err.value = '文件超过 300MB 上限'
      overLimit.value = true
      return
    }
    decodeAudioBlob(f)
      .then((d) => {
        if (d.duration > MAX_DURATION_SEC) {
          err.value = '音频超过 2 小时上限'
          overLimit.value = true
          return
        }
        sourceDuration.value = d.duration
      })
      .catch((e2: unknown) => {
        err.value = formatMediaError(e2)
      })
  },
  { immediate: true },
)
</script>

<template>
  <div class="st">
    <ErrorPanel v-if="err" tone="danger" title="变速失败" :detail="err" />
    <p v-if="!webAudioOk" class="muted">当前环境不支持 Web Audio 解码。</p>
    <div class="opts">
      <Slider v-model="rate" :min="SPEED_MIN_RATE" :max="SPEED_MAX_RATE" :step="0.05" label="倍率（0.25×–4×）" />
      <p class="muted">口径：变速<b>变调</b>（重采样实现）——2× 时时长减半、音调升高一个八度；「变速不变调」为 P2。</p>
      <p class="muted">变速后时长：{{ outDuration() }}</p>
      <Select
        v-model="format"
        label="输出格式"
        :options="[
          { value: 'mp3', label: 'MP3' },
          { value: 'wav', label: 'WAV（无损）' },
        ]"
      />
      <Select
        v-if="format === 'mp3'"
        v-model="bitrateStr"
        label="码率"
        :options="[
          { value: '128', label: '128 kbps' },
          { value: '192', label: '192 kbps' },
          { value: '256', label: '256 kbps' },
          { value: '320', label: '320 kbps' },
        ]"
      />
      <Button variant="primary" :loading="busy" :disabled="!file || !webAudioOk || overLimit || rate === 1" @click="run">变速并下载</Button>
    </div>
    <div v-if="resultUrl" class="result">
      <p class="muted">结果：{{ resultName }}（{{ fmtDuration(resultDuration) }}）</p>
      <audio controls :src="resultUrl" />
    </div>
    <EmptyState v-if="!file" title="尚未选择音频" hint="选择文件后调整倍率，试听与下载一键完成。" />
  </div>
</template>

<style scoped>
.st { display: flex; flex-direction: column; gap: var(--space-3); max-width: 720px; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.opts { display: flex; flex-direction: column; gap: var(--space-2); }
.result { display: flex; flex-direction: column; gap: var(--space-2); border-top: 1px solid var(--border); padding-top: var(--space-2); }
audio { width: 100%; max-width: 480px; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>
