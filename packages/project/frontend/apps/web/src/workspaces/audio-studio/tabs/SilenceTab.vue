<script setup lang="ts">
// 音频工坊 P1 · 静音切分 tab（DEV-17）：检测 / 删除静音 / 按静音分段批量导出
import { onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, useToast } from 'box-ui'
import { downloadBlob } from '../../qr-studio/export'
import { downloadZip, zipFiles } from '../../image-studio/export-zip'
import { decodeAudioBlob, hasWebAudio } from '../engine/decode'
import { detectSilence, removeSilence, splitSegments, type SilenceInterval } from '../engine/silence'
import { encodeAudio } from '../engine/operations'
import { sliceChannels } from '../engine/pcm'
import { fmtDuration, type AudioFormat, type DecodedAudio, type Mp3Bitrate } from '../engine/types'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const file = shallowRef<File | null>(null)
const decoded = shallowRef<DecodedAudio | null>(null)
const webAudioOk = hasWebAudio()

const thresholdDb = ref(-40)
const minSilenceStr = ref('0.5')
const format = ref<AudioFormat>('mp3')
const bitrateStr = ref('192')
const minSegmentStr = ref('0.5')

const intervals = ref<SilenceInterval[]>([])
const segments = ref<SilenceInterval[]>([])
const resultUrl = ref('')
const resultName = ref('')
const resultInfo = ref('')
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  resultUrl.value = ''
})

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  err.value = ''
  file.value = f
  intervals.value = []
  segments.value = []
  resultUrl.value = ''
  void decodeAudioBlob(f)
    .then((d) => (decoded.value = d))
    .catch((e2: unknown) => {
      err.value = e2 instanceof Error ? e2.message : String(e2)
    })
}

async function analyze(): Promise<void> {
  if (!decoded.value) return
  err.value = ''
  busy.value = true
  try {
    const opts = { thresholdDb: thresholdDb.value, minSilenceSec: Number(minSilenceStr.value) || 0.5, windowSec: 0.02 }
    intervals.value = detectSilence(decoded.value.data, decoded.value.sampleRate, opts)
    segments.value = splitSegments(decoded.value.duration, intervals.value, Number(minSegmentStr.value) || 0.5)
    toast.push(`检测到 ${intervals.value.length} 处静音，切出 ${segments.value.length} 段`, 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

async function exportRemoved(): Promise<void> {
  if (!decoded.value) return
  err.value = ''
  busy.value = true
  try {
    const { audio } = removeSilence(decoded.value, {
      thresholdDb: thresholdDb.value,
      minSilenceSec: Number(minSilenceStr.value) || 0.5,
      windowSec: 0.02,
    })
    const blob = await encodeAudio(format.value, audio.data, audio.sampleRate, (Number(bitrateStr.value) || 192) as Mp3Bitrate)
    resultUrl.value = URL.createObjectURL(blob)
    urls.push(resultUrl.value)
    resultName.value = `no-silence.${format.value}`
    resultInfo.value = `${fmtDuration(decoded.value.duration)} → ${fmtDuration(audio.duration)}`
    downloadBlob(blob, resultName.value)
    toast.push('已删除静音并下载', 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

async function exportSplit(): Promise<void> {
  if (!decoded.value || !segments.value.length) return
  err.value = ''
  busy.value = true
  try {
    const bitrate = (Number(bitrateStr.value) || 192) as Mp3Bitrate
    const items: Array<{ outName: string; blob: Blob }> = []
    for (const [i, seg] of segments.value.entries()) {
      const chans = sliceChannels(decoded.value.data, seg.startSec * decoded.value.sampleRate, seg.endSec * decoded.value.sampleRate)
      const blob = await encodeAudio(format.value, chans, decoded.value.sampleRate, bitrate)
      items.push({ outName: `part_${String(i + 1).padStart(2, '0')}.${format.value}`, blob })
    }
    if (items.length === 1) {
      downloadBlob(items[0].blob, items[0].outName)
    } else {
      const data = await zipFiles(items)
      downloadZip(data, 'split-by-silence.zip')
    }
    toast.push(`已导出 ${items.length} 段`, 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="si">
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
    <p v-if="!webAudioOk" class="muted">当前环境不支持 Web Audio 解码。</p>
    <label class="drop">
      <input type="file" accept="audio/*" hidden :disabled="!webAudioOk" @change="onPick" />
      {{ file ? `${file.name}（${decoded ? fmtDuration(decoded.duration) : '解码中…'}）` : '选择音频文件' }}
    </label>
    <div class="opts">
      <Slider v-model="thresholdDb" :min="-60" :max="-10" :step="1" label="静音阈值 dBFS" />
      <Input v-model="minSilenceStr" type="number" label="最小静音时长（秒）" />
      <Input v-model="minSegmentStr" type="number" label="切分最短有声段（秒）" />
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
      <div class="ops">
        <Button variant="secondary" :loading="busy" :disabled="!decoded" @click="analyze">分析静音</Button>
        <Button variant="primary" :loading="busy" :disabled="!decoded" @click="exportRemoved">删除静音并下载</Button>
        <Button variant="primary" :loading="busy" :disabled="!segments.length" @click="exportSplit">按静音切分导出</Button>
      </div>
    </div>
    <div v-if="intervals.length" class="report">
      <p class="muted">静音区间（{{ intervals.length }}）：{{ intervals.map((iv) => `${iv.startSec.toFixed(2)}–${iv.endSec.toFixed(2)}s`).join('、') }}</p>
      <p class="muted">有声段（{{ segments.length }}）：{{ segments.map((s) => `${s.startSec.toFixed(2)}–${s.endSec.toFixed(2)}s`).join('、') }}</p>
    </div>
    <p v-if="resultInfo" class="muted">删除静音结果：{{ resultName }} ｜ {{ resultInfo }}</p>
    <audio v-if="resultUrl" controls :src="resultUrl" />
    <EmptyState v-if="!file" title="尚未选择音频" hint="先分析静音，再选择删除或按静音切分导出。" />
  </div>
</template>

<style scoped>
.si { display: flex; flex-direction: column; gap: var(--space-3); max-width: 760px; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.opts { display: flex; flex-direction: column; gap: var(--space-2); max-width: 420px; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.report { border-top: 1px solid var(--border); padding-top: var(--space-2); }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; word-break: break-all; }
audio { width: 100%; max-width: 480px; }
</style>
