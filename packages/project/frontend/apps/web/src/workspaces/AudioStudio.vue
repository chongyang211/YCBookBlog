<script setup lang="ts">
// 音频工坊（DEV-14 P0 批二）：转换 / 裁剪 / 拼接 / 音量 / 提取
// DEV-17 P1：变速 / 混音 / 静音切分 / 更多（标签·铃声）——独立子组件懒加载
// 本地处理不上传；P0 口径：主线程 WebAudio 解码 + WAV/MP3 输出（spec §8.1）
import { computed, defineAsyncComponent, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, StatusBadge, Switch, useToast } from 'box-ui'
import { downloadBlob } from './qr-studio/export'
import { downloadZip, zipFiles } from './image-studio/export-zip'
import { decodeAudioBlob, hasWebAudio } from './audio-studio/engine/decode'
import { computePeaks, type PeakBucket } from './audio-studio/engine/waveform'
import { runAudioOp, validateAudioParams } from './audio-studio/engine/operations'
import { fmtDuration, MAX_GAP_MS, SAMPLE_RATES, type AudioOp, type AudioResultItem } from './audio-studio/engine/types'
import { pushHistory } from './audio-studio/store'
import { makeExampleAudio } from './audio-studio/examples'
import WaveformCanvas from './audio-studio/WaveformCanvas.vue'
import TransportBar from './audio-studio/TransportBar.vue'

const SpeedTab = defineAsyncComponent(() => import('./audio-studio/tabs/SpeedTab.vue'))
const MixTab = defineAsyncComponent(() => import('./audio-studio/tabs/MixTab.vue'))
const SilenceTab = defineAsyncComponent(() => import('./audio-studio/tabs/SilenceTab.vue'))
const MoreTab = defineAsyncComponent(() => import('./audio-studio/tabs/MoreTab.vue'))

const toast = useToast()

function toastOk(text: string): void {
  toast.push(text, 'success')
}
function toastErr(text: string): void {
  toast.push(text, 'danger')
}

type Tab = 'convert' | 'trim' | 'merge' | 'volume' | 'extract' | 'speed' | 'mix' | 'silence' | 'more'
const TABS: Array<{ value: Tab; label: string }> = [
  { value: 'convert', label: '转换' },
  { value: 'trim', label: '裁剪' },
  { value: 'merge', label: '拼接' },
  { value: 'volume', label: '音量' },
  { value: 'extract', label: '提取' },
  { value: 'speed', label: '变速' },
  { value: 'mix', label: '混音' },
  { value: 'silence', label: '静音切分' },
  { value: 'more', label: '更多' },
]

/** DEV-17 P1 tab：整块交给独立子组件（交互模型与批量队列不同；更多 tab 收纳标签+铃声，Q1） */
const isP1Tab = computed(() => tab.value === 'speed' || tab.value === 'mix' || tab.value === 'silence' || tab.value === 'more')

interface QueueItem {
  file: File
  status: 'pending' | 'running' | 'done' | 'failed' | 'cancelled'
  message?: string
  result?: AudioResultItem
}

const files = shallowRef<QueueItem[]>([])
const tab = ref<Tab>('convert')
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
  const u = URL.createObjectURL(blob)
  urlsToRevoke.push(u)
  return u
}

onBeforeUnmount(() => urlsToRevoke.forEach((u) => URL.revokeObjectURL(u)))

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
    if (tab.value === 'trim') {
      trimEndStr.value = decoded.duration.toFixed(2)
    }
    if (tab.value === 'extract') {
      extractEndStr.value = decoded.duration.toFixed(2)
    }
  } catch (e: unknown) {
    waveCacheKeyStr = ''
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    waveBusy.value = false
  }
}

function addFiles(list: FileList | File[]): void {
  const media = Array.from(list).filter((f) => f.type.startsWith('audio/') || f.type.startsWith('video/') || /\.(mp3|wav|m4a|ogg|flac|aac|mp4|mov|webm)$/i.test(f.name))
  if (!media.length) {
    toastErr('请选择音频文件（MP3 / WAV / M4A / OGG / FLAC，或视频文件用于提取）')
    return
  }
  files.value = [...files.value, ...media.map((file) => ({ file, status: 'pending' as const }))]
  void refreshWave(media[0])
  if (tab.value === 'trim' || tab.value === 'extract') syncSelectionToParams()
}

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  if (input.files?.length) addFiles(input.files)
  input.value = ''
}

function onDrop(e: DragEvent): void {
  e.preventDefault()
  if (e.dataTransfer?.files.length) addFiles(e.dataTransfer.files)
}

function removeItem(index: number): void {
  files.value = files.value.filter((_, i) => i !== index)
}

function clearAll(): void {
  files.value = []
  peaks.value = null
  waveDuration.value = 0
  waveSrc.value = ''
  selection.value = null
  err.value = ''
}

function addExample(kind: 'short' | 'long'): void {
  addFiles([makeExampleAudio(kind)])
  toastOk('示例音频已加入队列')
}

function selectItem(i: number): void {
  const f = files.value[i]
  if (f) void refreshWave(f.file)
}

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
  switch (tab.value) {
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
      // DEV-17 P1 tab（speed/mix/silence/more）不经过本函数（独立子组件自管参数）
      return {}
  }
}

function currentParamsValid(): string | null {
  try {
    return validateAudioParams(tab.value as AudioOp, buildParams() as unknown as Parameters<typeof validateAudioParams>[1], files.value.length)
  } catch {
    return '参数无效'
  }
}

/* ---- 运行 ---- */

let aborter: AbortController | null = null

async function run(): Promise<void> {
  if (busy.value || !files.value.length) return
  const invalid = currentParamsValid()
  if (invalid) {
    err.value = invalid
    return
  }
  err.value = ''
  busy.value = true
  aborter = new AbortController()
  const list: QueueItem[] = files.value.map((f) => ({ ...f, status: 'pending' as const }))
  files.value = list
  const op = tab.value as AudioOp
  const params = buildParams()
  try {
    // 批量：非 merge 逐文件处理；merge 一次传全部
    const groups: QueueItem[][] = op === 'merge' ? [list] : list.map((f) => [f])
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
        resultUrl.value = makeUrl(result.blob)
        results.value = [result, ...results.value].slice(0, 20)
      } catch (e: unknown) {
        if (e instanceof DOMException && e.name === 'AbortError') break
        const message = e instanceof Error ? e.message : String(e)
        if (group.length === 1) {
          first.status = 'failed'
          first.message = message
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

const resultUrl = ref('')
const results = shallowRef<AudioResultItem[]>([])

function downloadAll(): void {
  results.value.forEach((r, i) => setTimeout(() => downloadBlob(r.blob, r.outName), i * 200))
}

const zipping = ref(false)

async function zipAll(): Promise<void> {
  if (!results.value.length) return
  err.value = ''
  zipping.value = true
  try {
    const data = await zipFiles(results.value)
    downloadZip(data, 'audio-studio.zip')
    toastOk(`已打包 ${results.value.length} 个文件`)
  } catch (e: unknown) {
    err.value = `打包失败：${e instanceof Error ? e.message : String(e)}`
  } finally {
    zipping.value = false
  }
}

function fmtSize(n: number): string {
  if (n >= 1024 * 1024) return `${(n / 1024 / 1024).toFixed(1)} MB`
  if (n >= 1024) return `${(n / 1024).toFixed(1)} KB`
  return `${n} B`
}

const needsSelection = computed(() => tab.value === 'trim' || tab.value === 'extract')
</script>

<template>
  <div class="studio" @dragover.prevent @drop="onDrop">
    <header class="head">
      <div class="ops">
        <button
          v-for="t in TABS"
          :key="t.value"
          class="op"
          :class="{ active: tab === t.value }"
          type="button"
          @click="tab = t.value; selection = null"
        >
          {{ t.label }}
        </button>
      </div>
      <span v-if="webAudioOk" class="caps muted">本地处理 · 不上传 ｜ 解码：浏览器内核（MP3/WAV/M4A/OGG 视内核）</span>
      <span v-else class="caps warn">当前环境不支持 Web Audio 解码</span>
    </header>

    <!-- DEV-17 P1 tab：独立子组件整块渲染 -->
    <template v-if="isP1Tab">
      <SpeedTab v-if="tab === 'speed'" />
      <MixTab v-else-if="tab === 'mix'" />
      <SilenceTab v-else-if="tab === 'silence'" />
      <MoreTab v-else />
    </template>

    <div v-else class="body">
      <!-- 左：文件队列 -->
      <aside class="queue">
        <label class="drop">
          <input type="file" accept="audio/*,video/*" multiple hidden @change="onPick" />
          拖入音频（或视频用于提取），或点击选择
        </label>
        <div class="examples">
          <Button variant="ghost" @click="addExample('short')">示例短音 3s</Button>
          <Button variant="ghost" @click="addExample('long')">示例长音 10s</Button>
        </div>
        <ul v-if="files.length" class="list">
          <li
            v-for="(f, i) in files"
            :key="f.file.name + i"
            class="item"
            role="button"
            tabindex="0"
            @click="selectItem(i)"
            @keydown.enter="selectItem(i)"
          >
            <span class="name" :title="f.file.name">{{ f.file.name }}</span>
            <StatusBadge
              :tone="f.status === 'done' ? 'success' : f.status === 'failed' ? 'danger' : f.status === 'running' ? 'info' : 'neutral'"
            >
              {{ f.status === 'pending' ? '待处理' : f.status === 'running' ? '处理中' : f.status === 'done' ? '完成' : f.status === 'failed' ? '失败' : '已取消' }}
            </StatusBadge>
            <button class="x" type="button" title="移除" @click.stop="removeItem(i)">×</button>
            <span v-if="f.message" class="msg">{{ f.message }}</span>
          </li>
        </ul>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <div class="queue-ops">
          <Button variant="primary" :loading="busy" :disabled="!files.length || !webAudioOk" @click="run">
            {{ tab === 'merge' ? `拼接 ${files.length} 段` : '开始处理' }}
          </Button>
          <Button v-if="busy" variant="danger" @click="cancel">取消</Button>
          <Button variant="secondary" :disabled="!results.length" @click="downloadAll">下载结果</Button>
          <Button variant="secondary" :loading="zipping" :disabled="zipping || !results.length" @click="zipAll">打包 zip</Button>
          <Button variant="ghost" :disabled="!files.length" @click="clearAll">清空</Button>
        </div>
        <p v-if="tab === 'merge'" class="muted">按队列顺序拼接；点击列表可切换波形预览。</p>
      </aside>

      <!-- 中：波形与播放 -->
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
            在波形上拖拽建立选区（双击清除）；选区自动填入{{ tab === 'trim' ? '裁剪' : '提取' }}参数。
          </p>
          <p v-else class="muted">波形预览为队列首个/点击的文件。</p>
        </template>
        <div v-else-if="waveBusy" class="placeholder"><p class="muted">解码中，正在计算波形…</p></div>
        <EmptyState v-else title="尚未选择音频" hint="拖入音频文件或点击左侧选择；也可一键加载示例音频。" />
        <p v-if="resultUrl" class="muted">最近一次结果已就绪（结果卡片见右侧）。</p>
      </section>

      <!-- 右：参数 -->
      <aside class="params">
        <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

        <div v-if="tab === 'convert'" class="panel">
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

        <div v-else-if="tab === 'trim'" class="panel">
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

        <div v-else-if="tab === 'merge'" class="panel">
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

        <div v-else-if="tab === 'volume'" class="panel">
          <label class="inline"><Switch v-model="normalize" /> 峰值标准化（两遍法）</label>
          <Slider v-if="!normalize" v-model="volumeGain" :min="-24" :max="24" :step="1" label="增益 dB" />
          <Slider v-else v-model="targetPeakDb" :min="-6" :max="0" :step="0.5" label="目标峰值 dBFS" />
          <p v-if="!normalize" class="muted">增益后峰值将超过 0 dBFS 时会拒绝执行，请改用标准化。</p>
        </div>

        <div v-else class="panel">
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

        <!-- 结果卡片 -->
        <div v-if="results.length" class="panel results">
          <p class="panel-title">结果（{{ results.length }}）</p>
          <ul class="res-list">
            <li v-for="r in results" :key="r.outName + r.elapsedMs" class="res">
              <span class="name" :title="r.outName">{{ r.outName }}</span>
              <span class="muted">{{ fmtSize(r.inputBytes) }} → {{ fmtSize(r.outputBytes) }} ｜ {{ fmtDuration(r.durationSec) }} ｜ {{ r.sampleRate }}Hz × {{ r.channels }}ch ｜ {{ r.elapsedMs }}ms</span>
              <Button variant="ghost" @click="downloadBlob(r.blob, r.outName)">下载</Button>
            </li>
          </ul>
        </div>
      </aside>
    </div>
  </div>
</template>

<style scoped>
.studio {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  flex-wrap: wrap;
  gap: var(--space-2);
}
.ops {
  display: flex;
  gap: var(--space-1);
  flex-wrap: wrap;
}
.op {
  border: 1px solid var(--border);
  background: transparent;
  color: var(--text);
  border-radius: var(--radius-sm, 6px);
  padding: 4px 12px;
  cursor: pointer;
  font-size: 13px;
}
.op.active {
  background: var(--accent);
  color: var(--accent-fg);
  border-color: var(--accent);
}
.muted {
  color: var(--text-muted);
  font-size: 12px;
  margin: 0;
}
.warn {
  color: var(--danger-text);
}
.body {
  display: grid;
  grid-template-columns: 260px 1fr 320px;
  gap: var(--space-3);
  align-items: start;
}
@media (max-width: 960px) {
  .body {
    grid-template-columns: 1fr;
  }
}
.queue {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.drop {
  border: 1.5px dashed var(--border);
  border-radius: var(--radius-sm, 8px);
  padding: var(--space-3);
  text-align: center;
  cursor: pointer;
  font-size: 13px;
  color: var(--text-muted);
}
.drop:hover {
  border-color: var(--accent);
  color: var(--text);
}
.examples {
  display: flex;
  gap: var(--space-2);
  flex-wrap: wrap;
}
.list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 4px;
  max-height: 240px;
  overflow: auto;
}
.item {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 12px;
  cursor: pointer;
  border-radius: var(--radius-sm, 6px);
  padding: 2px 4px;
}
.item:hover {
  background: var(--surface-2);
}
.name {
  flex: 1;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.x {
  border: none;
  background: transparent;
  color: var(--text-muted);
  cursor: pointer;
  font-size: 14px;
}
.msg {
  width: 100%;
  color: var(--danger-text);
  font-size: 11px;
}
.queue-ops {
  display: flex;
  flex-wrap: wrap;
  gap: var(--space-2);
}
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
.panel {
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}
.panel-title {
  font-weight: 600;
  font-size: 13px;
  margin: 0;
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
.results {
  border-top: 1px solid var(--border);
  padding-top: var(--space-2);
}
.res-list {
  list-style: none;
  margin: 0;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
  max-height: 260px;
  overflow: auto;
}
.res {
  display: flex;
  flex-direction: column;
  gap: 2px;
  font-size: 12px;
  border-bottom: 1px dashed var(--border);
  padding-bottom: var(--space-1);
}
</style>
