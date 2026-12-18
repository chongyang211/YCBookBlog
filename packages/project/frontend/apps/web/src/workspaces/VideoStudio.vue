<script setup lang="ts">
// 视频工坊（DEV-16 P0 批二）：转换 / 裁剪 / 合并 / 压缩 / 截帧 / 去音轨
// DEV-18 P1：画面 / GIF / 变速 / 水印 / 更多（雪碧图·分段切割）——独立子组件懒加载
// 本地处理不上传；转封装优先（秒级），重编码走 Worker（media-client 分派）
import { computed, defineAsyncComponent, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, StatusBadge, Switch, useToast } from 'box-ui'
import { downloadBlob } from './qr-studio/export'
import { downloadZip, zipFiles } from './image-studio/export-zip'
import { runVideoOp } from '../workers/media-client'
import { probeVideoFile } from './video-studio/engine/probe'
import { audioPeaksFromVideo } from './video-studio/engine/apeaks'
import { validateVideoParams, shouldRunInWorker } from './video-studio/engine/operations'
import { fmtDuration, type VideoOp, type VideoResultItem, type VideoFileMeta } from './video-studio/engine/types'
import { pushHistory } from './video-studio/store'
import { canRecordSampleVideo, makeSampleVideo } from './video-studio/examples'
import type { PeakBucket } from './audio-studio/engine/waveform'
import Filmstrip from './video-studio/Filmstrip.vue'
import WaveformCanvas from './audio-studio/WaveformCanvas.vue'

const PictureTab = defineAsyncComponent(() => import('./video-studio/tabs/PictureTab.vue'))
const GifTab = defineAsyncComponent(() => import('./video-studio/tabs/GifTab.vue'))
const SpeedTab = defineAsyncComponent(() => import('./video-studio/tabs/SpeedTab.vue'))
const WatermarkTab = defineAsyncComponent(() => import('./video-studio/tabs/WatermarkTab.vue'))
const MoreTab = defineAsyncComponent(() => import('./video-studio/tabs/MoreTab.vue'))

const toast = useToast()

function toastOk(text: string): void {
  toast.push(text, 'success')
}
function toastErr(text: string): void {
  toast.push(text, 'danger')
}

type Tab = 'convert' | 'trim' | 'merge' | 'compress' | 'frame' | 'mute' | 'picture' | 'gif' | 'speed' | 'watermark' | 'more'
const TABS: Array<{ value: Tab; label: string }> = [
  { value: 'convert', label: '转换' },
  { value: 'trim', label: '裁剪' },
  { value: 'picture', label: '画面' },
  { value: 'gif', label: 'GIF' },
  { value: 'speed', label: '变速' },
  { value: 'watermark', label: '水印' },
  { value: 'more', label: '更多' },
  { value: 'merge', label: '合并' },
  { value: 'compress', label: '压缩' },
  { value: 'frame', label: '截帧' },
  { value: 'mute', label: '去音轨' },
]

/** DEV-18 P1 tab：整块交给独立子组件（单文件交互模型，与批量队列不同） */
const isP1Tab = computed(() => tab.value === 'picture' || tab.value === 'gif' || tab.value === 'speed' || tab.value === 'watermark' || tab.value === 'more')

interface QueueItem {
  file: File
  status: 'pending' | 'running' | 'done' | 'failed' | 'cancelled'
  message?: string
  meta?: VideoFileMeta
  result?: VideoResultItem
}

const files = shallowRef<QueueItem[]>([])
const tab = ref<Tab>('convert')
const busy = ref(false)
const progress = ref('')
const err = ref('')

// 能力（重编码可用性驱动 UI 禁用；无 VideoEncoder → 仅转封装/去音轨/截帧）
const reEncodeOk = ref(true)
void (async () => {
  try {
    const { probeVideoCaps, canReEncode } = await import('./video-studio/engine/capabilities')
    const caps = await probeVideoCaps()
    reEncodeOk.value = canReEncode(caps)
  } catch {
    reEncodeOk.value = false
  }
})()

/* ---- 参数（数值输入走字符串态，运行时转换） ---- */
const convertFormat = ref('mp4')
const convertCodec = ref('keep')
const convertAudio = ref('keep')
const trimStartStr = ref('0')
const trimEndStr = ref('0')
const trimMode = ref('fast')
const trimFormat = ref('keep')
const unify = ref(false)
const mergeFormat = ref('mp4')
const mergeCodec = ref('avc')
const mergeAudio = ref('aac')
const compressResolution = ref('720')
const compressFps = ref('0')
const compressCodec = ref('avc')
const targetMode = ref('quality')
const compressQuality = ref(70)
const compressBitrateStr = ref('3000')
const compressSizeStr = ref('50')
const compressAudio = ref('keep')
const frameTimeStr = ref('0')
const frameFormat = ref('png')
const frameQuality = ref(90)
const frameScale = ref('keep')
const muteFormat = ref('keep')

/* ---- 预览：video 元素 + 胶片条 + 波形 ---- */
const previewUrl = ref('')
const previewFile = shallowRef<File | Blob | null>(null)
const previewMeta = shallowRef<VideoFileMeta | null>(null)
const previewBusy = ref(false)
const peaks = shallowRef<PeakBucket[] | null>(null)
const waveBusy = ref(false)
const playhead = ref(0)
const selection = ref<{ start: number; end: number } | null>(null)
const videoEl = ref<HTMLVideoElement | null>(null)
const urlsToRevoke: string[] = []
let previewKey = ''

function makeUrl(blob: Blob): string {
  const u = URL.createObjectURL(blob)
  urlsToRevoke.push(u)
  return u
}

onBeforeUnmount(() => urlsToRevoke.forEach((u) => URL.revokeObjectURL(u)))

async function refreshPreview(file: File): Promise<void> {
  const key = `${file.name}:${file.size}:${file.lastModified}`
  if (key === previewKey) return
  previewKey = key
  previewMeta.value = null
  peaks.value = null
  selection.value = null
  playhead.value = 0
  previewBusy.value = true
  try {
    const meta = await probeVideoFile(file, file.name)
    previewMeta.value = meta
    previewFile.value = file
    previewUrl.value = makeUrl(file)
    if (meta.durationSec) {
      trimEndStr.value = meta.durationSec.toFixed(2)
      frameTimeStr.value = Math.min(1, meta.durationSec / 2).toFixed(2)
      // 音轨波形（无声视频 → 空占位）
      if (meta.hasAudio) {
        waveBusy.value = true
        try {
          peaks.value = await audioPeaksFromVideo(file, Math.min(4000, Math.max(200, Math.round(meta.durationSec * 40))))
        } catch {
          peaks.value = null
        } finally {
          waveBusy.value = false
        }
      }
    }
  } catch (e: unknown) {
    previewKey = ''
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    previewBusy.value = false
  }
}

function addFiles(list: FileList | File[]): void {
  const media = Array.from(list).filter((f) => f.type.startsWith('video/') || /\.(mp4|mov|webm|mkv|m4v)$/i.test(f.name))
  if (!media.length) {
    toastErr('请选择视频文件（MP4 / MOV / WebM / MKV）')
    return
  }
  files.value = [...files.value, ...media.map((file) => ({ file, status: 'pending' as const }))]
  void refreshPreview(media[0])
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
  previewMeta.value = null
  previewFile.value = null
  previewUrl.value = ''
  peaks.value = null
  selection.value = null
  err.value = ''
}

function selectItem(i: number): void {
  const f = files.value[i]
  if (f) void refreshPreview(f.file)
}

const exampleOk = canRecordSampleVideo()
async function addExample(): Promise<void> {
  const f = await makeSampleVideo()
  if (f) {
    addFiles([f])
    toastOk('示例视频已加入队列')
  } else {
    toastErr('当前环境不支持脚本合成示例视频')
  }
}

/* ---- 选区与参数同步（trim） ---- */
watch(selection, () => {
  const sel = selection.value
  if (sel) {
    trimStartStr.value = sel.start.toFixed(2)
    trimEndStr.value = sel.end.toFixed(2)
  }
})

/* ---- 参数构造 ---- */

function buildParams(): Record<string, unknown> {
  switch (tab.value) {
    case 'convert':
      return { format: convertFormat.value, videoCodec: convertCodec.value, audio: convertAudio.value }
    case 'trim':
      return {
        start: Number(trimStartStr.value) || 0,
        end: Number(trimEndStr.value) || 0,
        mode: trimMode.value,
        format: trimFormat.value,
        videoCodec: trimMode.value === 'precise' ? convertCodec.value : 'keep',
        audio: convertAudio.value,
      }
    case 'merge':
      return {
        unify: unify.value,
        ...(unify.value
          ? { format: mergeFormat.value, videoCodec: mergeCodec.value, audio: mergeAudio.value, targetHeight: 0, targetFps: 0 }
          : {}),
      }
    case 'compress':
      return {
        resolution: compressResolution.value === 'keep' ? 'keep' : Number(compressResolution.value),
        fps: Number(compressFps.value),
        videoCodec: compressCodec.value,
        targetMode: targetMode.value,
        quality: compressQuality.value,
        targetBitrate: Number(compressBitrateStr.value) || 0,
        targetSizeMB: Number(compressSizeStr.value) || 0,
        audio: compressAudio.value,
      }
    case 'frame':
      return {
        time: Number(frameTimeStr.value) || 0,
        format: frameFormat.value,
        jpegQuality: frameQuality.value,
        scale: frameScale.value === 'keep' ? 'keep' : Number(frameScale.value),
      }
    case 'mute':
      return { format: muteFormat.value }
    default:
      // P1 tab（画面/GIF/变速/水印/更多）由独立子组件自持参数，不经过本函数
      return {}
  }
}

function currentParamsValid(): string | null {
  if (isP1Tab.value) return null // P1 tab 参数由子组件自校验
  try {
    return validateVideoParams(tab.value as VideoOp, buildParams() as never, files.value.length)
  } catch {
    return '参数无效'
  }
}

/* ---- 运行 ---- */

let aborter: AbortController | null = null
const results = shallowRef<VideoResultItem[]>([])
const resultUrl = ref('')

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
  const op = tab.value as VideoOp
  const params = buildParams()
  try {
    const groups: QueueItem[][] = op === 'merge' ? [list] : list.map((f) => [f])
    let doneCount = 0
    for (const group of groups) {
      if (aborter.signal.aborted) break
      const first = group[0]
      progress.value = `处理中 ${++doneCount}/${groups.length}：${first.file.name}${shouldRunInWorker(op, params as never) ? '（后台）' : ''}`
      if (group.length === 1) first.status = 'running'
      files.value = [...list]
      try {
        const result = await runVideoOp(op, group.map((q) => q.file), params as never, {
          signal: aborter.signal,
          onProgress: (frac, text) => {
            if (group.length === 1) progress.value = `${doneCount}/${groups.length} ${text} ${Math.round(frac * 100)}%`
          },
        })
        if (group.length === 1) list[files.value.indexOf(first)] = { ...first, status: 'done', result }
        pushHistory(result.name, op, result.inputBytes, result.outputBytes, result.mode)
        resultUrl.value = makeUrl(result.blob)
        results.value = [result, ...results.value].slice(0, 20)
        if (result.actualStart !== undefined) {
          toastOk(`极速裁剪完成：入点已对齐关键帧 ${result.actualStart.toFixed(2)}s`)
        }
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
    downloadZip(data, 'video-studio.zip')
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

function fmtMeta(m: VideoFileMeta | null): string {
  if (!m) return ''
  const dims = m.width && m.height ? ` · ${m.width}×${m.height}` : ''
  const dur = m.durationSec != null ? ` · ${fmtDuration(m.durationSec)}` : ''
  const codec = m.videoCodec ? ` · ${m.videoCodec}` : ''
  const audio = m.hasAudio ? ` · 有音轨(${m.audioCodec ?? '?'})` : ' · 无音轨'
  return `${m.container}${dims}${dur}${codec}${audio}`
}

/* ---- 降级提示 ---- */
const degradeHint = computed(() => {
  if (reEncodeOk.value) return null
  return '当前环境不支持重编码：转换/裁剪（精确）/压缩不可用，转封装、去音轨、截帧、无损提取音频仍可用。建议换用 Chrome/Edge。'
})

watch(tab, () => {
  selection.value = null
})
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
          @click="tab = t.value"
        >
          {{ t.label }}
        </button>
      </div>
      <span class="caps muted">本地处理 · 不上传 ｜ 转封装秒级 · 重编码走 Worker</span>
    </header>

    <ErrorPanel v-if="degradeHint" tone="warning" title="能力降级" :detail="degradeHint" />

    <!-- DEV-18 P1 tab：独立子组件整块渲染 -->
    <template v-if="isP1Tab">
      <PictureTab v-if="tab === 'picture'" />
      <GifTab v-else-if="tab === 'gif'" />
      <SpeedTab v-else-if="tab === 'speed'" />
      <WatermarkTab v-else-if="tab === 'watermark'" />
      <MoreTab v-else />
    </template>

    <div v-else class="body">
      <!-- 左：文件队列 -->
      <aside class="queue">
        <label class="drop">
          <input type="file" accept="video/*" multiple hidden @change="onPick" />
          拖入视频（MP4 / MOV / WebM / MKV），或点击选择
        </label>
        <div class="examples">
          <Button v-if="exampleOk" variant="ghost" @click="addExample">示例视频 4s</Button>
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
            <span v-else-if="f.meta" class="msg muted">{{ fmtMeta(f.meta) }} · {{ fmtSize(f.file.size) }}</span>
          </li>
        </ul>
        <p v-if="progress" class="muted">{{ progress }}</p>
        <div class="queue-ops">
          <Button variant="primary" :loading="busy" :disabled="!files.length" @click="run">
            {{ tab === 'merge' ? `合并 ${files.length} 段` : tab === 'frame' ? '导出截帧' : '开始处理' }}
          </Button>
          <Button v-if="busy" variant="danger" @click="cancel">取消</Button>
          <Button variant="secondary" :disabled="!results.length" @click="downloadAll">下载结果</Button>
          <Button variant="secondary" :loading="zipping" :disabled="zipping || !results.length" @click="zipAll">打包 zip</Button>
          <Button variant="ghost" :disabled="!files.length" @click="clearAll">清空</Button>
        </div>
        <p v-if="tab === 'merge'" class="muted">按队列顺序合并；参数不一致时将列出差异并引导统一重编码。</p>
        <p v-if="tab === 'trim'" class="muted">极速=关键帧对齐重封装（秒级，提示实际起点）；精确=重编码帧级准确。</p>
      </aside>

      <!-- 中：预览 -->
      <section class="preview">
        <template v-if="previewUrl">
          <video
            ref="videoEl"
            :src="previewUrl"
            class="player"
            controls
            preload="metadata"
            @timeupdate="playhead = videoEl?.currentTime ?? 0"
          />
          <Filmstrip v-if="previewMeta?.durationSec && previewFile" :file="previewFile" :duration="previewMeta.durationSec" />
          <WaveformCanvas
            v-if="peaks && previewMeta?.durationSec"
            v-model:selection="selection"
            :peaks="peaks"
            :duration="previewMeta.durationSec"
            :playhead="playhead"
          />
          <p v-if="!peaks && !waveBusy" class="muted">该视频无音轨（波形占位为空）。</p>
          <p v-if="previewMeta" class="muted">{{ fmtMeta(previewMeta) }} · {{ fmtSize(previewMeta.sizeBytes) }}</p>
        </template>
        <div v-else-if="previewBusy" class="placeholder"><p class="muted">读取视频信息…</p></div>
        <EmptyState v-else title="尚未选择视频" hint="拖入视频文件或点击左侧选择；转封装与去音轨为秒级。" />
      </section>

      <!-- 右：参数 -->
      <aside class="params">
        <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />

        <div v-if="tab === 'convert'" class="panel">
          <Select
            v-model="convertFormat"
            label="目标容器"
            :options="[
              { value: 'mp4', label: 'MP4' },
              { value: 'mov', label: 'MOV' },
              { value: 'webm', label: 'WebM' },
              { value: 'mkv', label: 'MKV' },
            ]"
          />
          <Select
            v-model="convertCodec"
            label="视频编码"
            :options="[
              { value: 'keep', label: '保持源编码（转封装优先）' },
              { value: 'avc', label: 'H.264 (AVC)' },
              { value: 'vp9', label: 'VP9' },
              { value: 'vp8', label: 'VP8' },
              { value: 'av1', label: 'AV1（内核支持时）' },
            ]"
          />
          <Select
            v-model="convertAudio"
            label="音频"
            :options="[
              { value: 'keep', label: '保持' },
              { value: 'none', label: '去除音轨' },
              { value: 'aac', label: '转 AAC' },
              { value: 'opus', label: '转 Opus' },
            ]"
          />
          <p class="muted">编码/音频保持且容器支持源编码时走转封装（秒级）；否则重编码。</p>
        </div>

        <div v-else-if="tab === 'trim'" class="panel">
          <Select
            v-model="trimMode"
            label="模式"
            :options="[
              { value: 'fast', label: '极速（关键帧对齐重封装）' },
              { value: 'precise', label: '精确（重编码，帧级准确）' },
            ]"
          />
          <div class="row">
            <Input v-model="trimStartStr" type="number" label="起点（秒）" />
            <Input v-model="trimEndStr" type="number" label="终点（秒）" />
          </div>
          <Select
            v-model="trimFormat"
            label="输出容器"
            :options="[
              { value: 'keep', label: '保持源容器' },
              { value: 'mp4', label: 'MP4' },
              { value: 'mov', label: 'MOV' },
              { value: 'webm', label: 'WebM' },
              { value: 'mkv', label: 'MKV' },
            ]"
          />
          <p class="muted">在波形上拖拽建立选区（双击清除）；选区自动填入裁剪参数。</p>
        </div>

        <div v-else-if="tab === 'merge'" class="panel">
          <label class="inline"><Switch v-model="unify" /> 统一重编码合并</label>
          <template v-if="unify">
            <Select
              v-model="mergeFormat"
              label="目标容器"
              :options="[
                { value: 'mp4', label: 'MP4' },
                { value: 'webm', label: 'WebM' },
                { value: 'mkv', label: 'MKV' },
                { value: 'mov', label: 'MOV' },
              ]"
            />
            <Select
              v-model="mergeCodec"
              label="视频编码"
              :options="[
                { value: 'avc', label: 'H.264 (AVC)' },
                { value: 'vp9', label: 'VP9' },
                { value: 'vp8', label: 'VP8' },
              ]"
            />
            <Select
              v-model="mergeAudio"
              label="音频"
              :options="[
                { value: 'aac', label: 'AAC' },
                { value: 'opus', label: 'Opus' },
                { value: 'none', label: '去除音轨' },
              ]"
            />
          </template>
        </div>

        <div v-else-if="tab === 'compress'" class="panel">
          <Select
            v-model="compressResolution"
            label="分辨率"
            :options="[
              { value: 'keep', label: '保持' },
              { value: '1080', label: '1080p' },
              { value: '720', label: '720p' },
              { value: '480', label: '480p' },
            ]"
          />
          <Select
            v-model="compressFps"
            label="帧率"
            :options="[
              { value: '0', label: '保持' },
              { value: '60', label: '60' },
              { value: '30', label: '30' },
              { value: '24', label: '24' },
            ]"
          />
          <Select
            v-model="compressCodec"
            label="视频编码"
            :options="[
              { value: 'avc', label: 'H.264 (AVC)' },
              { value: 'vp9', label: 'VP9' },
              { value: 'vp8', label: 'VP8' },
            ]"
          />
          <Select
            v-model="targetMode"
            label="目标模式"
            :options="[
              { value: 'quality', label: '质量档' },
              { value: 'bitrate', label: '目标码率' },
              { value: 'size', label: '目标文件大小（估算）' },
            ]"
          />
          <Slider v-if="targetMode === 'quality'" v-model="compressQuality" :min="1" :max="100" :step="1" label="质量" />
          <Input v-if="targetMode === 'bitrate'" v-model="compressBitrateStr" type="number" label="目标码率（kbps）" />
          <Input v-if="targetMode === 'size'" v-model="compressSizeStr" type="number" label="目标大小（MB）" />
          <p v-if="targetMode === 'size'" class="muted">码率 = 大小×8×1024×1024/时长 − 128（音频预算）；单遍编码有估算误差。</p>
          <Select
            v-model="compressAudio"
            label="音频"
            :options="[
              { value: 'keep', label: '保持' },
              { value: 'none', label: '去除音轨' },
              { value: 'aac', label: '转 AAC' },
              { value: 'opus', label: '转 Opus' },
            ]"
          />
        </div>

        <div v-else-if="tab === 'frame'" class="panel">
          <Input v-model="frameTimeStr" type="number" label="截帧时间（秒）" />
          <Slider v-model="frameQuality" :min="1" :max="100" :step="1" label="JPEG/WebP 质量" />
          <Select
            v-model="frameFormat"
            label="格式"
            :options="[
              { value: 'png', label: 'PNG（无损）' },
              { value: 'jpeg', label: 'JPEG' },
              { value: 'webp', label: 'WebP' },
            ]"
          />
          <Select
            v-model="frameScale"
            label="尺寸"
            :options="[
              { value: 'keep', label: '原尺寸' },
              { value: '720', label: '宽/高 ≤720（横屏限宽竖屏限高）' },
            ]"
          />
          <p class="muted">拖动播放器进度或点波形定位；导出按输入时间精确抓帧。</p>
        </div>

        <div v-else class="panel">
          <Select
            v-model="muteFormat"
            label="输出容器"
            :options="[
              { value: 'keep', label: '保持源容器' },
              { value: 'mp4', label: 'MP4' },
              { value: 'mov', label: 'MOV' },
              { value: 'webm', label: 'WebM' },
              { value: 'mkv', label: 'MKV' },
            ]"
          />
          <p class="muted">重封装去音轨（不重编码，秒级）。</p>
        </div>

        <!-- 结果卡片 -->
        <div v-if="results.length" class="panel results">
          <p class="panel-title">结果（{{ results.length }}）</p>
          <ul class="res-list">
            <li v-for="r in results" :key="r.outName + r.elapsedMs" class="res">
              <span class="name" :title="r.outName">{{ r.outName }}</span>
              <span class="muted">
                {{ fmtSize(r.inputBytes) }} → {{ fmtSize(r.outputBytes) }} ｜
                {{ r.mode === 'remux' ? '转封装' : r.mode === 'frame' ? '截帧' : '重编码' }}
                <template v-if="r.durationSec">｜ {{ fmtDuration(r.durationSec) }}</template>
                ｜ {{ r.elapsedMs }}ms
              </span>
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
  flex-wrap: wrap;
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
.player {
  width: 100%;
  max-height: 320px;
  background: #000;
  border-radius: 6px;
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
