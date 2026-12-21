<script setup lang="ts">
// 视频工坊：StudioShell（左侧分组导航 + 文件槽 + 结果区）+ 内联批量工具面板
// 内联工具（转换/去音轨/压缩/合并/裁剪/截帧）沿用 DEV-16 批量口径；独立工具（裁剪旋转/分辨率/水印/GIF/雪碧图/变速/分段切割）在 tools.ts 注册并懒加载（DEV-19）
// 本地处理不上传；转封装优先（秒级），重编码走 Worker（media-client 分派）
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { useRoute, useRouter } from 'vue-router'
import type { BoxModule } from 'box-bridge'
import { Button, EmptyState, ErrorPanel, Input, Select, Slider, Switch, useToast } from 'box-ui'
import StudioShell from '../media/components/StudioShell.vue'
import MediaWorkbench from '../media/components/workbench/MediaWorkbench.vue'
import { applyWorkbenchQuery, useWorkbenchFlag } from '../media/core/workbench-flag'
import { createMediaContext, type MediaFileItem } from '../media/core/context'
import { formatMediaError } from '../media/core/errors'
import { fmtBytes } from '../media/core/format'
import { resolveTool } from '../media/core/registry'
import { registerMediaContext, trackObjectUrl } from '../media/core/resources'
import { usePresetBridge } from '../media/core/preset-bridge'
import { runVideoOp } from '../workers/media-client'
import { probeVideoFile } from './video-studio/engine/probe'
import { audioPeaksFromVideo } from './video-studio/engine/apeaks'
import { validateVideoParams, shouldRunInWorker } from './video-studio/engine/operations'
import { fmtDuration, type VideoOp, type VideoFileMeta } from './video-studio/engine/types'
import { pushHistory } from './video-studio/store'
import { canRecordSampleVideo, makeSampleVideo } from './video-studio/examples'
import { VIDEO_DEFAULT_TOOL, VIDEO_SLOT_LABELS, VIDEO_STUDIO_ID, videoTools } from './video-studio/tools'
import type { PeakBucket } from './audio-studio/engine/waveform'
import Filmstrip from './video-studio/Filmstrip.vue'
import WaveformCanvas from './audio-studio/WaveformCanvas.vue'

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
function toastErr(text: string): void {
  toast.push(text, 'danger')
}

/* ---- 统一文件上下文（文件槽 + 结果区） ---- */
function isVideoInput(f: File): boolean {
  return f.type.startsWith('video/') || /\.(mp4|mov|webm|mkv|m4v)$/i.test(f.name)
}
const ctx = createMediaContext({
  accept: isVideoInput,
  rejectMessage: '请选择视频文件（MP4 / MOV / WebM / MKV）',
})
const files = ctx.files

/* ---- 当前工具（深链 /t/<id>；入口卡回落默认工具） ---- */
const tool = computed(() => resolveTool(videoTools, props.module.id, VIDEO_DEFAULT_TOOL))
const isInline = computed(() => !tool.value.load)
/** 内联工具短名：convert / mute / compress / merge / frame / trim / info */
const k = computed(() => tool.value.id.replace('media.video.', ''))

function navigate(id: string): void {
  void router.replace(`/t/${id === VIDEO_STUDIO_ID ? VIDEO_DEFAULT_TOOL : id}`)
}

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
  () =>
    k.value === 'compress'
      ? { resolution: compressResolution.value, fps: compressFps.value, codec: compressCodec.value, targetMode: targetMode.value, quality: compressQuality.value }
      : {},
  (p) => {
    if (k.value !== 'compress') return
    if (p.resolution) compressResolution.value = String(p.resolution)
    if (p.fps !== undefined) compressFps.value = String(p.fps)
    if (p.codec) compressCodec.value = String(p.codec)
    if (p.targetMode) targetMode.value = String(p.targetMode)
    if (p.quality !== undefined) compressQuality.value = Number(p.quality) || 70
  },
)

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
    err.value = formatMediaError(e)
  } finally {
    previewBusy.value = false
  }
}

function clearAll(): void {
  ctx.clearFiles()
  previewMeta.value = null
  previewFile.value = null
  previewUrl.value = ''
  peaks.value = null
  selection.value = null
  err.value = ''
}

/* ---- 当前文件变化：刷新预览（video + 胶片条 + 波形） ---- */
watch(
  ctx.current,
  (file) => {
    if (file) void refreshPreview(file)
  },
  { immediate: true },
)
watch(k, () => {
  selection.value = null
})

const exampleOk = canRecordSampleVideo()
async function addExample(): Promise<void> {
  const f = await makeSampleVideo()
  if (f) {
    ctx.addFiles([f])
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
  switch (k.value) {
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
      return {}
  }
}

function currentParamsValid(): string | null {
  try {
    return validateVideoParams(k.value as VideoOp, buildParams() as never, files.value.length)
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
  const op = k.value as VideoOp
  const params = buildParams()
  try {
    const groups: MediaFileItem[][] = op === 'merge' ? [list] : list.map((f) => [f])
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
        ctx.emitResults([
          {
            name: result.outName,
            blob: result.blob,
            note: `${fmtBytes(result.inputBytes)} → ${fmtBytes(result.outputBytes)} ｜ ${result.mode === 'remux' ? '转封装' : result.mode === 'frame' ? '截帧' : '重编码'}${result.durationSec ? `｜ ${fmtDuration(result.durationSec)}` : ''}｜ ${result.elapsedMs}ms`,
            toolId: tool.value.id,
          },
        ])
        if (result.actualStart !== undefined) {
          toastOk(`极速裁剪完成：入点已对齐关键帧 ${result.actualStart.toFixed(2)}s`)
        }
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

/* ---- 信息工具（只读，复用 probeVideoFile 元数据快扫；同 image.info 口径） ---- */
const videoMeta = ref<VideoFileMeta | null>(null)
const metaBusy = ref(false)

async function readInfo(): Promise<void> {
  const first = ctx.current.value ?? files.value[0]?.file
  if (!first) return
  err.value = ''
  metaBusy.value = true
  videoMeta.value = null
  try {
    videoMeta.value = await probeVideoFile(first)
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    metaBusy.value = false
  }
}

function videoMetaRows(m: VideoFileMeta): Array<[string, string]> {
  const rows: Array<[string, string]> = [
    ['文件', `${m.name}（${fmtBytes(m.sizeBytes)}）`],
    ['容器', m.container],
  ]
  if (m.videoCodec) rows.push(['视频编解码', m.videoCodec])
  if (m.width && m.height) rows.push(['分辨率', `${m.width}×${m.height}`])
  if (m.durationSec != null) rows.push(['时长', fmtDuration(m.durationSec)])
  if (m.fps != null) rows.push(['帧率', `约 ${m.fps} fps`])
  rows.push(['音轨', m.hasAudio ? `有（${m.audioCodec ?? '未知'}）` : '无'])
  if (m.durationSec && m.durationSec > 0) {
    rows.push(['码率（估算）', `约 ${Math.round((m.sizeBytes * 8) / m.durationSec / 1000)} kbps`])
  }
  return rows
}

function cancel(): void {
  aborter?.abort()
  files.value = files.value.map((f) => (f.status === 'pending' || f.status === 'running' ? { ...f, status: 'cancelled' } : f))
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

const runLabel = computed(() => (k.value === 'merge' ? `合并 ${files.value.length} 段` : k.value === 'frame' ? '导出截帧' : k.value === 'info' ? '读取' : '开始处理'))
</script>

<template>
  <component :is="shell"
    :tools="videoTools"
    :slot-labels="VIDEO_SLOT_LABELS"
    :context="ctx"
    :module-id="module.id"
    :default-tool-id="VIDEO_DEFAULT_TOOL"
    accept="video/*"
    :reject-message="ctx.rejectMessage"
    :progress="progress"
    zip-name="video-studio.zip"
    :notice="degradeHint ?? undefined"
    caption="本地处理 · 不上传 ｜ 转封装秒级 · 重编码走 Worker"
    @navigate="navigate"
    @cancel="cancel"
  >
    <template #examples>
      <Button v-if="exampleOk" variant="ghost" @click="addExample">示例视频 4s</Button>
    </template>

    <template #stage>
        <!-- 预览：video + 胶片条 + 波形 -->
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
            <p v-if="previewMeta" class="muted">{{ fmtMeta(previewMeta) }} · {{ fmtBytes(previewMeta.sizeBytes) }}</p>
          </template>
          <div v-else-if="previewBusy" class="placeholder"><p class="muted">读取视频信息…</p></div>
          <EmptyState v-else title="尚未选择视频" hint="拖入视频文件或点击上方选择；转封装与去音轨为秒级。" />
        </section>
    </template>

    <template #params>
    <!-- 右：参数 -->
    <aside class="params">
      <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
      <div class="run">
        <Button variant="primary" :loading="busy" :disabled="!files.length" @click="run">{{ runLabel }}</Button>
        <Button v-if="busy" variant="danger" @click="cancel">取消</Button>
        <Button variant="ghost" :disabled="!files.length" @click="clearAll">清空</Button>
      </div>
      <p v-if="k === 'merge'" class="muted">按文件槽顺序合并；参数不一致时将列出差异并引导统一重编码。</p>
      <p v-if="k === 'trim'" class="muted">极速=关键帧对齐重封装（秒级，提示实际起点）；精确=重编码帧级准确。在波形上拖拽建立选区可自动填入起止。</p>

      <div v-if="k === 'convert'" class="panel">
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

      <div v-else-if="k === 'trim'" class="panel">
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

      <div v-else-if="k === 'merge'" class="panel">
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

      <div v-else-if="k === 'compress'" class="panel">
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

      <div v-else-if="k === 'frame'" class="panel">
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

      <div v-else-if="k === 'mute'" class="panel">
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

      <!-- 信息（只读） -->
      <div v-else-if="k === 'info'" class="panel">
        <template v-if="metaBusy">读取中…</template>
        <template v-else-if="videoMeta">
          <table class="meta">
            <tbody>
              <tr v-for="[key, v] in videoMetaRows(videoMeta)" :key="key">
                <th>{{ key }}</th>
                <td>{{ v }}</td>
              </tr>
            </tbody>
          </table>
          <p class="muted">容器/编解码来自容器元数据（元数据级快扫，未解码媒体数据）；码率为文件字节估算。</p>
        </template>
        <p v-else class="muted">选择视频后点「读取」查看信息。只读展示，不产生结果文件。</p>
      </div>

    </aside>
    </template>
  </component>
</template>

<style scoped>
.body {
  display: grid;
  grid-template-columns: 1fr 320px;
  gap: var(--space-3);
  align-items: start;
}
@media (max-width: 960px) {
  .body {
    grid-template-columns: 1fr;
  }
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
