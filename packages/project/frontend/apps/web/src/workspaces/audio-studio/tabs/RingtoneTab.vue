<script setup lang="ts">
// 音频工坊 P1 · 铃声制作 tab（DEV-17）：片段 + 淡入淡出 + 30s/40s 上限 + MP3/M4A 一站式
import { onBeforeUnmount, ref, shallowRef } from 'vue'
import { Button, ErrorPanel, Input, Select, useToast } from 'box-ui'
import { downloadBlob } from '../../qr-studio/export'
import { decodeAudioBlob, hasWebAudio } from '../engine/decode'
import { applyFades, sliceChannels } from '../engine/pcm'
import { encodeAudio } from '../engine/operations'
import { encodeM4a } from '../engine/m4a-encode'
import { fmtDuration, type DecodedAudio, type Mp3Bitrate } from '../engine/types'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const file = shallowRef<File | null>(null)
const decoded = shallowRef<DecodedAudio | null>(null)
const webAudioOk = hasWebAudio()

const startStr = ref('0')
const endStr = ref('30')
const fadeInStr = ref('1')
const fadeOutStr = ref('2')
const limitSec = ref('30')
const format = ref<'mp3' | 'm4a'>('mp3')
const bitrateStr = ref('192')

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
  resultUrl.value = ''
  void decodeAudioBlob(f)
    .then((d) => {
      decoded.value = d
      // 预填：起点 0，终点 = min(30, 总时长)
      endStr.value = String(Math.min(30, Math.round(d.duration * 100) / 100))
    })
    .catch((e2: unknown) => {
      err.value = e2 instanceof Error ? e2.message : String(e2)
    })
}

async function run(): Promise<void> {
  if (!decoded.value) return
  err.value = ''
  const start = Math.max(0, Number(startStr.value) || 0)
  const end = Number(endStr.value) || 0
  if (end <= start) {
    err.value = '终点必须大于起点'
    return
  }
  busy.value = true
  try {
    const d = decoded.value
    const limit = Number(limitSec.value) || 30
    // 超上限自动截断到上限（UI 明示）
    const rawLen = end - start
    const useEnd = rawLen > limit ? start + limit : end
    const truncated = rawLen > limit
    const chans = sliceChannels(d.data, start * d.sampleRate, useEnd * d.sampleRate)
    applyFades(chans, d.sampleRate, Number(fadeInStr.value) || 0, Number(fadeOutStr.value) || 0)
    let blob: Blob
    let ext: string
    if (format.value === 'm4a') {
      const r = await encodeM4a(chans, d.sampleRate, 128)
      blob = r.blob
      ext = 'm4a'
    } else {
      blob = await encodeAudio('mp3', chans, d.sampleRate, (Number(bitrateStr.value) || 192) as Mp3Bitrate)
      ext = 'mp3'
    }
    resultUrl.value = URL.createObjectURL(blob)
    urls.push(resultUrl.value)
    resultName.value = `ringtone-${Date.now()}.${ext}`
    const dur = chans[0].length / d.sampleRate
    resultInfo.value = `${fmtDuration(dur)}${truncated ? `（已按 ${limit}s 上限截断）` : ''}`
    downloadBlob(blob, resultName.value)
    toast.push('铃声已生成并下载', 'success')
  } catch (e: unknown) {
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="rt">
    <ErrorPanel v-if="err" tone="danger" title="生成失败" :detail="err" />
    <p v-if="!webAudioOk" class="muted">当前环境不支持 Web Audio 解码。</p>
    <label class="drop">
      <input type="file" accept="audio/*" hidden :disabled="!webAudioOk" @change="onPick" />
      {{ file ? `${file.name}（${decoded ? fmtDuration(decoded.duration) : '解码中…'}）` : '选择音频文件' }}
    </label>
    <div class="opts">
      <div class="row">
        <Input v-model="startStr" type="number" label="片段起点（秒）" />
        <Input v-model="endStr" type="number" label="片段终点（秒）" />
      </div>
      <div class="row">
        <Input v-model="fadeInStr" type="number" label="淡入（秒）" />
        <Input v-model="fadeOutStr" type="number" label="淡出（秒）" />
      </div>
      <Select
        v-model="limitSec"
        label="时长上限"
        :options="[
          { value: '30', label: '30 秒' },
          { value: '40', label: '40 秒（iOS 上限）' },
        ]"
      />
      <Select
        v-model="format"
        label="输出格式"
        :options="[
          { value: 'mp3', label: 'MP3' },
          { value: 'm4a', label: 'M4A（AAC，需浏览器支持）' },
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
      <Button variant="primary" :loading="busy" :disabled="!decoded" @click="run">生成铃声并下载</Button>
    </div>
    <p v-if="resultInfo" class="muted">结果：{{ resultName }} ｜ {{ resultInfo }}</p>
    <audio v-if="resultUrl" controls :src="resultUrl" />
  </div>
</template>

<style scoped>
.rt { display: flex; flex-direction: column; gap: var(--space-3); max-width: 640px; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.opts { display: flex; flex-direction: column; gap: var(--space-2); max-width: 420px; }
.row { display: grid; grid-template-columns: 1fr 1fr; gap: var(--space-2); }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
audio { width: 100%; max-width: 480px; }
</style>
