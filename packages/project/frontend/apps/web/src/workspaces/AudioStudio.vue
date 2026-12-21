<script setup lang="ts">
// 音频工坊：StudioShell（左侧分组导航 + 文件槽 + 结果区）+ 内联批量工具面板
// 内联工具（转换/提取/裁剪/拼接/音量）沿用 DEV-14 批量口径；独立工具（变速/混音/静音切分/标签/铃声）在 tools.ts 注册并懒加载（DEV-19）
// 本地处理不上传；P0 口径：主线程 WebAudio 解码 + WAV/MP3 输出（spec §8.1）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import type { BoxModule } from 'box-bridge'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, Switch, useToast } from 'box-ui'
import StudioShell from '../media/components/StudioShell.vue'
import { createMediaContext, type MediaFileItem } from '../media/core/context'
import { fmtBytes } from '../media/core/format'
import { resolveTool } from '../media/core/registry'
import { registerMediaContext, trackObjectUrl } from '../media/core/resources'
import { usePresetBridge } from '../media/core/preset-bridge'
import MediaWorkbench from '../media/components/workbench/MediaWorkbench.vue'
import { applyWorkbenchQuery, useWorkbenchFlag } from '../media/core/workbench-flag'
import { decodeAudioBlob, hasWebAudio } from './audio-studio/engine/decode'
import { computePeaks, type PeakBucket } from './audio-studio/engine/waveform'
import { runAudioOp, validateAudioParams } from './audio-studio/engine/operations'
import { fmtDuration, MAX_GAP_MS, SAMPLE_RATES, type AudioOp } from './audio-studio/engine/types'
import { pushHistory } from './audio-studio/store'
import { makeExampleAudio } from './audio-studio/examples'
import { AUDIO_DEFAULT_TOOL, AUDIO_SLOT_LABELS, AUDIO_STUDIO_ID, audioTools } from './audio-studio/tools'
import WaveformCanvas from './audio-studio/WaveformCanvas.vue'
import TransportBar from './audio-studio/TransportBar.vue'
import { formatMediaError } from '../media/core/errors'
import { readAudioMeta, type AudioFileMeta } from './audio-studio/engine/meta'

const props = defineProps<{ module: BoxModule }>()
const router = useRouter()
const route = useRoute()
const toast = useToast()

/* ---- 新旧壳切换（DEV-23） ---- */
applyWorkbenchQuery(route.query as Record<string, unknown>)
const wb = useWorkbenchFlag()
const shell = computed(() => (wb.value ? MediaWorkbench : StudioShell))

function toastOk(text: string): void {
  toast.push(text, 'success')
}

/* ---- 统一文件上下文（文件槽 + 结果区） ---- */
function isAudioInput(f: File): boolean {
  return f.type.startsWith('audio/') || f.type.startsWith('video/') || /\.(mp3|wav|m4a|ogg|flac|aac|mp4|mov|webm)$/i.test(f.name)
}
const ctx = createMediaContext({
  accept: isAudioInput,
  rejectMessage: '请选择音频文件（MP3 / WAV / M4A / OGG / FLAC，或视频文件用于提取）',
})
const files = ctx.files

/* ---- 当前工具（深链 /t/<id>；入口卡回落默认工具） ---- */
const tool = computed(() => resolveTool(audioTools, props.module.id, AUDIO_DEFAULT_TOOL))
const isInline = computed(() => !tool.value.load)
/** 内联工具短名：convert / extract / trim / merge / volume / info */
const k = computed(() => tool.value.id.replace('media.audio.', ''))

function navigate(id: string): void {
  void router.replace(`/t/${id === AUDIO_STUDIO_ID ? AUDIO_DEFAULT_TOOL : id}`)
}

const busy = ref(false)
const progress = ref('')
const err = ref('')
const webAudioOk = hasWebAudio()

// 参数（数值输入走字符串态，运行时转换）
const convertFormat = ref('mp3')
const mp3BitrateStr = ref('192')
const convertRateStr = ref('0')
const convertChannels = ref('0')
const trimStartStr = ref('0')
const trimEndStr = ref('0')
const trimFadeInStr = ref('0')
const trimFadeOutStr = ref('0')
const gapMsStr = ref('0')
const mergeRateStr = ref('0')
const mergeChannels = ref('0')
const volumeGain = ref(0)
const normalize = ref(false)
const targetPeakDb = ref(-1)
const extractFormat = ref('mp3')
const extractStartStr = ref('0')
const extractEndStr = ref('0')

/* ---- 信息工具（只读，不产生结果文件；同 image.info 口径） ---- */
const audioMeta = ref<AudioFileMeta | null>(null)
const metaBusy = ref(false)

async function readInfo(): Promise<void> {
  const first = ctx.current.value ?? files.value[0]?.file
  if (!first) return
  err.value = ''
  metaBusy.value = true
  audioMeta.value = null
  try {
    audioMeta.value = await readAudioMeta(first)
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    metaBusy.value = false
  }
}

function audioMetaRows(m: AudioFileMeta): Array<[string, string]> {
  const rows: Array<[string, string]> = [
    ['文件', `${m.name}（${fmtBytes(m.sizeBytes)}）`],
    ['容器（按文件头判定）', m.container],
  ]
  if (m.codec) rows.push(['音频编解码', m.codec])
  if (m.durationSec != null) rows.push(['时长', fmtDuration(m.durationSec)])
  if (m.sampleRate != null) rows.push(['采样率', `${m.sampleRate} Hz`])
  if (m.channels != null) rows.push(['声道', m.channels === 1 ? '单声道' : m.channels === 2 ? '双声道' : `${m.channels} 声道`])
  if (m.bitrateKbps != null) rows.push(['码率（估算）', `约 ${m.bitrateKbps} kbps`])
  if (m.id3) {
    rows.push(['ID3 版本', `v2.${m.id3.version.replace(/^2\./, '')}`])
    if (m.id3.title) rows.push(['标题', m.id3.title])
    if (m.id3.artist) rows.push(['艺术家', m.id3.artist])
    if (m.id3.album) rows.push(['专辑', m.id3.album])
    rows.push(['封面', m.id3.hasCover ? '有' : '无'])
  }
  return rows
}

function bitrateOf(): 128 | 192 | 256 | 320 {
  return (Number(mp3BitrateStr.value) || 192) as 128 | 192 | 256 | 320
}

// 波形（首文件解码一次，缓存峰值）
const peaks = shallowRef<PeakBucket[] | null>(null)
const waveDuration = ref(0)
const waveBusy = ref(false)
const waveSrc = ref('')
const playhead = ref(0)
const selection = ref<{ start: number; end: number } | null>(null)
const urlsToRevoke: string[] = []
let waveCacheKeyStr = ''

function makeUrl(blob: Blob): string {
  return trackObjectUrl(URL.createObjectURL(blob))
}

const unregisterCtx = registerMediaContext(ctx)
onBeforeUnmount(() => {
  urlsToRevoke.forEach((u) => URL.revokeObjectURL(u))
  unregisterCtx()
})

/* ---- 预设：内联工具的参数读写器（DEV-20；字段 = 表单态键） ---- */
usePresetBridge(
  ctx,
  computed(() => tool.value.id),
  () => (k.value === 'convert' ? { format: convertFormat.value, bitrate: mp3BitrateStr.value, sampleRate: convertRateStr.value, channels: convertChannels.value } : {}),
  (p) => {
    if (k.value !== 'convert') return
    if (p.format) convertFormat.value = String(p.format)
    if (p.bitrate !== undefined) mp3BitrateStr.value = String(p.bitrate)
    if (p.sampleRate !== undefined) convertRateStr.value = String(p.sampleRate)
    if (p.channels !== undefined) convertChannels.value = String(p.channels)
  },
)

async function refreshWave(file: File): Promise<void> {
  const key = `${file.name}:${file.size}:${file.lastModified}`
  if (key === waveCacheKeyStr) return
  waveCacheKeyStr = key
  peaks.value = null
  selection.value = null
  playhead.value = 0
  waveBusy.value = true
  try {
    const decoded = await decodeAudioBlob(file)
    waveDuration.value = decoded.duration
    peaks.value = computePeaks(decoded.data, Math.min(4000, Math.max(200, Math.round(decoded.duration * 40))))
    waveSrc.value = makeUrl(file)
    if (k.value === 'trim') {
      trimEndStr.value = decoded.duration.toFixed(2)
    }
    if (k.value === 'extract') {
      extractEndStr.value = decoded.duration.toFixed(2)
    }
  } catch (e: unknown) {
    waveCacheKeyStr = ''
    err.value = formatMediaError(e)
  } finally {
    waveBusy.value = false
  }
}

function clearAll(): void {
  ctx.clearFiles()
  peaks.value = null
  waveDuration.value = 0
  waveSrc.value = ''
  selection.value = null
  err.value = ''
}

function addExample(kind: 'short' | 'long'): void {
  if (ctx.addFiles([makeExampleAudio(kind)])) toastOk('示例音频已加入队列')
}

/* ---- 当前文件变化：重算波形并同步选区参数 ---- */
watch(
  ctx.current,
  (file) => {
    if (file) void refreshWave(file)
    if (k.value === 'trim' || k.value === 'extract') syncSelectionToParams()
  },
  { immediate: true },
)

/* ---- 选区与参数同步（trim / extract） ---- */

function syncSelectionToParams(): void {
  const sel = selection.value
  if (sel) {
    trimStartStr.value = sel.start.toFixed(2)
    trimEndStr.value = sel.end.toFixed(2)
    extractStartStr.value = sel.start.toFixed(2)
    extractEndStr.value = sel.end.toFixed(2)
  }
}

watch(selection, () => syncSelectionToParams())

/* ---- 当前 tab 参数构造 ---- */

function buildParams(): Record<string, unknown> {
  const bitrate = bitrateOf()
  switch (k.value) {
    case 'convert':
      return { format: convertFormat.value, bitrate, sampleRate: Number(convertRateStr.value) || 0, channels: (Number(convertChannels.value) || 0) as 0 | 1 | 2 }
    case 'trim':
      return {
        start: Number(trimStartStr.value) || 0,
        end: Number(trimEndStr.value) || 0,
        fadeIn: Number(trimFadeInStr.value) || 0,
        fadeOut: Number(trimFadeOutStr.value) || 0,
        format: convertFormat.value === 'wav' ? 'wav' : 'mp3',
        bitrate,
      }
    case 'merge':
      return {
        segments: files.value.map(() => ({})),
        targetSampleRate: Number(mergeRateStr.value) || 0,
        targetChannels: (Number(mergeChannels.value) || 0) as 0 | 1 | 2,
        gapMs: Number(gapMsStr.value) || 0,
        format: convertFormat.value === 'wav' ? 'wav' : 'mp3',
        bitrate,
      }
    case 'volume':
      return {
        gainDb: volumeGain.value,
        normalize: normalize.value,
        targetPeakDb: targetPeakDb.value,
        format: convertFormat.value === 'wav' ? 'wav' : 'mp3',
        bitrate,
      }
    case 'extract':
      return {
        format: extractFormat.value,
        bitrate,
        start: extractFormat.value === 'mp3' ? Number(extractStartStr.value) || 0 : undefined,
        end: extractFormat.value === 'mp3' && Number(extractEndStr.value) > 0 ? Number(extractEndStr.value) : undefined,
      }
    default:
      return {}
  }
}

function currentParamsValid(): string | null {
  try {
    return validateAudioParams(k.value as AudioOp, buildParams() as unknown as Parameters<typeof validateAudioParams>[1], files.value.length)
  } catch {
    return '参数无效'
  }
}

/* ---- 运行 ---- */

let aborter: AbortController | null = null

async function run(): Promise<void> {
  if (busy.value || !files.value.length || !isInline.value) return
  if (k.value === 'info') {
    await readInfo()
    return
  }
  const invalid = currentParamsValid()
  if (invalid) {
    err.value = invalid
    return
  }
  err.value = ''
  busy.value = true
  aborter = new AbortController()
  const list: MediaFileItem[] = files.value.map((f) => ({ ...f, status: 'pending' as const, result: undefined }))
  files.value = list
  const op = k.value as AudioOp
  const params = buildParams()
  try {
    // 批量：非 merge 逐文件处理；merge 一次传全部
    const groups: MediaFileItem[][] = op === 'merge' ? [list] : list.map((f) => [f])
    let doneCount = 0
    for (const group of groups) {
      if (aborter.signal.aborted) break
      const first = group[0]
      progress.value = `处理中 ${++doneCount}/${groups.length}：${first.file.name}`
      if (group.length === 1) first.status = 'running'
      files.value = [...list]
      try {
        const result = await runAudioOp(op, group.map((q) => q.file), params as never, {
          signal: aborter.signal,
          onProgress: (frac, text) => {
            if (group.length === 1) progress.value = `${doneCount}/${groups.length} ${text} ${Math.round(frac * 100)}%`
          },
        })
        if (group.length === 1) {
          list[files.value.indexOf(first)] = { ...first, status: 'done', result }
        }
        pushHistory(result.name, op, result.inputBytes, result.outputBytes, String((params as { format: string }).format))
        ctx.emitResults([
          {
            name: result.outName,
            blob: result.blob,
            note: `${fmtBytes(result.inputBytes)} → ${fmtBytes(result.outputBytes)} ｜ ${fmtDuration(result.durationSec)} ｜ ${result.sampleRate}Hz × ${result.channels}ch ｜ ${result.elapsedMs}ms`,
            toolId: tool.value.id,
          },
        ])
      } catch (e: unknown) {
        if (e instanceof DOMException && e.name === 'AbortError') break
        const message = formatMediaError(e)
        if (group.length === 1) {
          list[files.value.indexOf(first)] = { ...first, status: 'failed', message }
        } else {
          err.value = message
        }
      }
      files.value = [...list]
    }
    const failed = list.filter((f) => f.status === 'failed').length
    progress.value = list.some((f) => f.status === 'pending' || f.status === 'running')
      ? '已取消'
      : `完成：成功 ${list.length - failed}${failed ? `，失败 ${failed}` : ''}`
  } finally {
    busy.value = false
    aborter = null
  }
}

function cancel(): void {
  aborter?.abort()
  files.value = files.value.map((f) => (f.status === 'pending' || f.status === 'running' ? { ...f, status: 'cancelled' } : f))
}

const needsSelection = computed(() => k.value === 'trim' || k.value === 'extract')
const runLabel = computed(() => (k.value === 'merge' ? `拼接 ${files.value.length} 段` : k.value === 'info' ? '读取' : '开始处理'))
</script>

<template>
  <component :is="shell"
    :tools="audioTools"
    :slot-labels="AUDIO_SLOT_LABELS"
    :context="ctx"
    :module-id="module.id"
    :default-tool-id="AUDIO_DEFAULT_TOOL"
    accept="audio/*,video/*"
    :reject-message="ctx.rejectMessage"
    :progress="progress"
    zip-name="audio-studio.zip"
    :notice="webAudioOk ? undefined : '当前环境不支持 Web Audio 解码，处理类工具不可用。'"
    caption="本地处理 · 不上传 ｜ 解码：浏览器内核（MP3/WAV/M4A/OGG 视内核）"
    @navigate="navigate"
    @cancel="cancel"
  >
    <template #examples>
      <Button variant="ghost" :disabled="!webAudioOk" @click="addExample('short')">示例短音 3s</Button>
      <Button variant="ghost" :disabled="!webAudioOk" @click="addExample('long')">示例长音 10s</Button>
    </template>

    <template #stage>
        <!-- 波形与播放 -->
        <section class="preview">
          <template v-if="peaks">
            <WaveformCanvas
              v-model:selection="selection"
              :peaks="peaks"
              :duration="waveDuration"
              :playhead="playhead"
            />
            <TransportBar v-if="waveSrc" :src="waveSrc" :selection="selection" :duration="waveDuration" @time="playhead = $event" />
            <p v-if="needsSelection" class="muted">
              在波形上拖拽建立选区（双击清除）；选区自动填入{{ k === 'trim' ? '裁剪' : '提取' }}参数。
            </p>
            <p v-else class="muted">波形预览为文件槽当前文件（点击文件 chips 切换）。</p>
          </template>
          <div v-else-if="waveBusy" class="placeholder"><p class="muted">解码中，正在计算波形…</p></div>
          <EmptyState v-else title="尚未选择音频" hint="拖入音频文件或点击上方选择；也可一键加载示例音频。" />
        </section>
    </template>

    <template #params>
    <!-- 右：参数 -->
    <aside class="params">
      <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
      <div class="run">
        <Button variant="primary" :loading="busy" :disabled="!files.length || (!webAudioOk && k !== 'info')" @click="run">{{ runLabel }}</Button>
        <Button v-if="busy" variant="danger" @click="cancel">取消</Button>
        <Button variant="ghost" :disabled="!files.length" @click="clearAll">清空</Button>
      </div>

      <div v-if="k === 'convert'" class="panel">
        <Select
          v-model="convertFormat"
          label="输出格式"
          :options="[
            { value: 'mp3', label: 'MP3（lamejs 本机编码）' },
            { value: 'wav', label: 'WAV（无损 PCM 16-bit）' },
          ]"
        />
        <Select
          v-if="convertFormat === 'mp3'"
          v-model="mp3BitrateStr"
          label="码率"
          :options="[
            { value: '128', label: '128 kbps' },
            { value: '192', label: '192 kbps' },
            { value: '256', label: '256 kbps' },
            { value: '320', label: '320 kbps' },
          ]"
        />
        <Select
          v-model="convertRateStr"
          label="采样率"
          :options="[
            { value: '0', label: '保持原采样率' },
            ...SAMPLE_RATES.map((r) => ({ value: String(r), label: `${r} Hz` })),
          ]"
        />
        <Select
          v-model="convertChannels"
          label="声道"
          :options="[
            { value: '0', label: '保持原声道' },
            { value: '1', label: '单声道' },
            { value: '2', label: '双声道' },
          ]"
        />
        <p class="muted">降采样为线性插值（可能有混叠），升采样安全。</p>
      </div>

      <div v-else-if="k === 'trim'" class="panel">
        <div class="row">
          <Input v-model="trimStartStr" type="number" label="起点（秒）" />
          <Input v-model="trimEndStr" type="number" label="终点（秒）" />
        </div>
        <div class="row">
          <Input v-model="trimFadeInStr" type="number" label="淡入（秒）" />
          <Input v-model="trimFadeOutStr" type="number" label="淡出（秒）" />
        </div>
        <Select
          v-model="convertFormat"
          label="输出格式"
          :options="[
            { value: 'mp3', label: 'MP3' },
            { value: 'wav', label: 'WAV（无损）' },
          ]"
        />
        <Select
          v-if="convertFormat === 'mp3'"
          v-model="mp3BitrateStr"
          label="码率"
          :options="[
            { value: '128', label: '128 kbps' },
            { value: '192', label: '192 kbps' },
            { value: '256', label: '256 kbps' },
            { value: '320', label: '320 kbps' },
          ]"
        />
      </div>

      <div v-else-if="k === 'merge'" class="panel">
        <Input v-model="gapMsStr" type="number" :label="`段间静音（毫秒，0–${MAX_GAP_MS}）`" />
        <Select
          v-model="mergeRateStr"
          label="目标采样率"
          :options="[
            { value: '0', label: '自动（取输入最大值）' },
            ...SAMPLE_RATES.map((r) => ({ value: String(r), label: `${r} Hz` })),
          ]"
        />
        <Select
          v-model="mergeChannels"
          label="目标声道"
          :options="[
            { value: '0', label: '自动（有双声道则双）' },
            { value: '1', label: '单声道' },
            { value: '2', label: '双声道' },
          ]"
        />
        <Select
          v-model="convertFormat"
          label="输出格式"
          :options="[
            { value: 'mp3', label: 'MP3' },
            { value: 'wav', label: 'WAV（无损）' },
          ]"
        />
        <Select
          v-if="convertFormat === 'mp3'"
          v-model="mp3BitrateStr"
          label="码率"
          :options="[
            { value: '128', label: '128 kbps' },
            { value: '192', label: '192 kbps' },
            { value: '256', label: '256 kbps' },
            { value: '320', label: '320 kbps' },
          ]"
        />
      </div>

      <div v-else-if="k === 'volume'" class="panel">
        <label class="inline"><Switch v-model="normalize" /> 峰值标准化（两遍法）</label>
        <Slider v-if="!normalize" v-model="volumeGain" :min="-24" :max="24" :step="1" label="增益 dB" />
        <Slider v-else v-model="targetPeakDb" :min="-6" :max="0" :step="0.5" label="目标峰值 dBFS" />
        <p v-if="!normalize" class="muted">增益后峰值将超过 0 dBFS 时会拒绝执行，请改用标准化。</p>
      </div>

      <div v-else-if="k === 'extract'" class="panel">
        <p class="muted">从视频文件提取音轨（不解码视频画面）；音频文件也可直接转出。</p>
        <Select
          v-model="extractFormat"
          label="输出格式"
          :options="[
            { value: 'mp3', label: 'MP3' },
            { value: 'wav', label: 'WAV（无损）' },
          ]"
        />
        <Select
          v-if="extractFormat === 'mp3'"
          v-model="mp3BitrateStr"
          label="码率"
          :options="[
            { value: '128', label: '128 kbps' },
            { value: '192', label: '192 kbps' },
            { value: '256', label: '256 kbps' },
            { value: '320', label: '320 kbps' },
          ]"
        />
        <template v-if="extractFormat === 'mp3'">
          <div class="row">
            <Input v-model="extractStartStr" type="number" label="片段起点（秒，可选）" />
            <Input v-model="extractEndStr" type="number" label="片段终点（秒，可选）" />
          </div>
          <p class="muted">0 表示不裁剪片段；M4A 无损直通将随 mediabunny 引入后提供。</p>
        </template>
      </div>

      <!-- 信息（只读） -->
      <div v-else-if="k === 'info'" class="panel">
        <template v-if="metaBusy">读取中…</template>
        <template v-else-if="audioMeta">
          <table class="meta">
            <tbody>
              <tr v-for="[key, v] in audioMetaRows(audioMeta)" :key="key">
                <th>{{ key }}</th>
                <td>{{ v }}</td>
              </tr>
            </tbody>
          </table>
          <p class="muted">{{ audioMeta.note }}</p>
        </template>
        <p v-else class="muted">选择音频后点「读取」查看信息。只读展示，不产生结果文件。</p>
      </div>

    </aside>
    </template>
  </component>
</template>

<style scoped>
.preview {
  display: flex;
  flex-direction: column;
  align-items: stretch;
  gap: var(--space-2);
  min-height: 220px;
  background: var(--surface-2);
  border-radius: var(--radius-sm, 8px);
  padding: var(--space-3);
}
.placeholder {
  display: flex;
  align-items: center;
  justify-content: center;
  min-height: 160px;
}
.params {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.run,
.panel {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.row {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: var(--space-2);
}
.inline {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 13px;
}
.muted {
  color: var(--text-muted);
  font-size: 12px;
  margin: 0;
}
.meta {
  width: 100%;
  border-collapse: collapse;
  font-size: 13px;
}
.meta th {
  text-align: left;
  font-weight: 500;
  color: var(--text-muted);
  padding: var(--space-1) var(--space-2) var(--space-1) 0;
  white-space: nowrap;
  vertical-align: top;
}
.meta td {
  padding: var(--space-1) 0;
  word-break: break-all;
}
</style>
