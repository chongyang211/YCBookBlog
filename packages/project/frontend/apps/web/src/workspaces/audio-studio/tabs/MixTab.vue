<script setup lang="ts">
// 音频工坊 P1 · 混音 tab（DEV-17）：2–4 轨叠加（音量/平衡/起始偏移），软限幅输出
import { onBeforeUnmount, reactive, ref } from 'vue'
import { Button, ErrorPanel, Input, Select, Slider, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { decodeAudioBlob, hasWebAudio } from '../engine/decode'
import { checkMixTracks, mixDown, MIX_MAX_TRACKS, type MixTrack } from '../engine/mix'
import { encodeAudio } from '../engine/operations'
import { fmtDuration, type AudioFormat, type Mp3Bitrate, type DecodedAudio } from '../engine/types'
import { peakOf } from '../engine/pcm'
import { formatMediaError } from '../../../media/core/errors'

const toast = useToast()
const media = useMediaContext()
const err = ref('')
const busy = ref(false)
const webAudioOk = hasWebAudio()

interface TrackUi {
  file: File | null
  gain: number
  balance: number
  offsetStr: string
  decoded: DecodedAudio | null
}

const tracks = reactive<TrackUi[]>(
  Array.from({ length: 2 }, () => ({ file: null, gain: 1, balance: 0, offsetStr: '0', decoded: null })),
)
const format = ref<AudioFormat>('mp3')
const bitrateStr = ref('192')

const resultUrl = ref('')
const resultName = ref('')
const resultInfo = ref('')
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  resultUrl.value = ''
})

function addTrack(): void {
  if (tracks.length < MIX_MAX_TRACKS) tracks.push({ file: null, gain: 1, balance: 0, offsetStr: '0', decoded: null })
}

function removeTrack(i: number): void {
  if (tracks.length > 2) tracks.splice(i, 1)
}

async function onTrackPick(i: number, e: Event): Promise<void> {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  err.value = ''
  tracks[i].file = f
  tracks[i].decoded = null
  try {
    tracks[i].decoded = await decodeAudioBlob(f)
  } catch (e2: unknown) {
    err.value = `${f.name}：${formatMediaError(e2)}`
  }
}

async function run(): Promise<void> {
  err.value = ''
  const loaded = tracks.filter((t) => t.decoded)
  const missing = tracks.map((t, i) => (t.decoded ? null : i)).filter((x) => x !== null)
  if (missing.length) {
    err.value = `第 ${missing.map((i) => i + 1).join('、')} 轨尚未解码就绪`
    return
  }
  const mixTracks: MixTrack[] = loaded.map((t) => ({
    audio: t.decoded!,
    gain: t.gain,
    balance: t.balance,
    offsetSec: Number(t.offsetStr) || 0,
  }))
  const invalid = checkMixTracks(mixTracks)
  if (invalid) {
    err.value = invalid
    return
  }
  busy.value = true
  try {
    const mixed = mixDown(mixTracks)
    const blob = await encodeAudio(format.value, mixed.data, mixed.sampleRate, (Number(bitrateStr.value) || 192) as Mp3Bitrate)
    resultUrl.value = URL.createObjectURL(blob)
    urls.push(resultUrl.value)
    resultName.value = `mix-${Date.now()}.${format.value}`
    const peak = peakOf(mixed.data)
    const peakDb = peak > 0 ? (20 * Math.log10(peak)).toFixed(1) : '-∞'
    resultInfo.value = `${fmtDuration(mixed.duration)} ｜ ${mixed.sampleRate}Hz × ${mixed.channels}ch ｜ 峰值 ${peakDb} dBFS（软限幅后 ≤0）`
    media.emitResults([{ name: resultName.value, blob, note: resultInfo.value, toolId: 'media.audio.mix' }], true)
    toast.push('混音完成，结果在下方结果区', 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="mx">
    <ErrorPanel v-if="err" tone="danger" title="混音失败" :detail="err" />
    <p v-if="!webAudioOk" class="muted">当前环境不支持 Web Audio 解码。</p>
    <div v-for="(t, i) in tracks" :key="i" class="track">
      <div class="track-head">
        <span class="label">音轨 {{ i + 1 }}</span>
        <Button v-if="tracks.length > 2" variant="ghost" @click="removeTrack(i)">移除</Button>
      </div>
      <label class="drop small">
        <input type="file" accept="audio/*" hidden :disabled="!webAudioOk" @change="onTrackPick(i, $event)" />
        {{ t.file ? `${t.file.name}${t.decoded ? `（${fmtDuration(t.decoded.duration)}）` : '（解码中…）'}` : '选择音频文件' }}
      </label>
      <div class="row3">
        <Slider v-model="t.gain" :min="0" :max="2" :step="0.05" label="音量" />
        <Slider v-model="t.balance" :min="-1" :max="1" :step="0.05" label="平衡（左 ← → 右）" />
        <Input v-model="t.offsetStr" type="number" label="起始偏移（秒）" />
      </div>
    </div>
    <div class="ops">
      <Button variant="ghost" :disabled="tracks.length >= MIX_MAX_TRACKS" @click="addTrack">+ 添加音轨（≤4）</Button>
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
      <Button variant="primary" :loading="busy" :disabled="!webAudioOk || tracks.some((t) => !t.decoded)" @click="run">开始混音</Button>
    </div>
    <p v-if="resultInfo" class="muted">结果：{{ resultName }} ｜ {{ resultInfo }}</p>
    <audio v-if="resultUrl" controls :src="resultUrl" />
    <p class="muted">叠加采用软限幅（|x|≤0.8 线性直通，超限 tanh 压缩），输出峰值 ≤ 0 dBFS。</p>
  </div>
</template>

<style scoped>
.mx { display: flex; flex-direction: column; gap: var(--space-3); max-width: 860px; }
.track { border: 1px solid var(--border); border-radius: 8px; padding: var(--space-2); display: flex; flex-direction: column; gap: var(--space-2); }
.track-head { display: flex; align-items: center; justify-content: space-between; }
.label { font-weight: 600; font-size: 13px; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-2); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.row3 { display: grid; grid-template-columns: 1fr 1fr 140px; gap: var(--space-2); align-items: end; }
@media (max-width: 760px) { .row3 { grid-template-columns: 1fr; } }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; align-items: end; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
audio { width: 100%; max-width: 480px; }
</style>
