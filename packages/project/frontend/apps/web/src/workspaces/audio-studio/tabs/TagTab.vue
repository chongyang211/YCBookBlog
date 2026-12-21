<script setup lang="ts">
// 音频工坊 P1 · 标签 tab（DEV-17）：MP3 ID3v2 标题/艺术家/专辑/年份/封面查看
// DEV-20 增编辑写回：四个文本帧可改并导出新文件，封面等其他帧原样保留
import { computed, onBeforeUnmount, ref, shallowRef, watch } from 'vue'
import { Button, ErrorPanel, Input, StatusBadge, useToast } from 'box-ui'
import { useMediaContext } from '../../../media/components/context-key'
import { derivedName } from '../../../media/core/download'
import { formatMediaError } from '../../../media/core/errors'
import { isMp3File, parseId3, writeId3Tag, type Id3Info } from '../engine/id3'

const toast = useToast()
const err = ref('')
const busy = ref(false)
const media = useMediaContext()
const file = media.current
const info = shallowRef<Id3Info | null>(null)
const noTag = ref(false)
const coverUrl = ref('')
const fileSize = ref(0)
const bytes = shallowRef<Uint8Array | null>(null)
const title = ref('')
const artist = ref('')
const album = ref('')
const year = ref('')
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  coverUrl.value = ''
})

const isMp3 = computed(() => (file.value ? isMp3File(file.value) : false))

async function read(f: File): Promise<void> {
  busy.value = true
  try {
    const buf = new Uint8Array(await f.arrayBuffer())
    fileSize.value = buf.length
    bytes.value = buf
    const parsed = parseId3(buf)
    startEditing(parsed)
    if (!parsed) {
      noTag.value = true
      return
    }
    info.value = parsed
    if (parsed.cover) {
      const blob = new Blob([parsed.cover.data as BlobPart], { type: parsed.cover.mime || 'image/jpeg' })
      const url = URL.createObjectURL(blob)
      urls.push(url)
      coverUrl.value = url
    }
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  } finally {
    busy.value = false
  }
}

/** 用当前标签（或空）填入编辑表单 */
function startEditing(parsed: Id3Info | null): void {
  title.value = parsed?.title ?? ''
  artist.value = parsed?.artist ?? ''
  album.value = parsed?.album ?? ''
  year.value = parsed?.year ?? ''
}

function write(): void {
  const f = file.value
  const src = bytes.value
  if (!f || !src) return
  err.value = ''
  try {
    const out = writeId3Tag(src, { title: title.value, artist: artist.value, album: album.value, year: year.value })
    const blob = new Blob([out as unknown as BlobPart], { type: 'audio/mpeg' })
    media.emitResults([{ name: derivedName(f.name, 'tagged', 'mp3'), blob, note: `标题「${title.value.trim() || '（空）'}」· 其他帧原样保留`, toolId: 'media.audio.tag' }], true)
    toast.push('已写回标签并生成新文件，结果在下方结果区（原文件未被修改）', 'success')
  } catch (e: unknown) {
    err.value = formatMediaError(e)
  }
}

/* ---- 统一文件槽：当前文件变化时读取标签 ---- */
watch(
  file,
  (f) => {
    err.value = ''
    info.value = null
    noTag.value = false
    coverUrl.value = ''
    bytes.value = null
    if (f) void read(f)
  },
  { immediate: true },
)
</script>

<template>
  <div class="tg">
    <ErrorPanel v-if="err" tone="danger" title="处理失败" :detail="err" />
    <p v-if="busy" class="muted">读取中…</p>
    <ErrorPanel v-if="file && !isMp3" tone="warning" title="仅支持 MP3" detail="标签写回只支持带 ID3v2 标签的 MP3 文件，其他格式暂不支持。" />
    <template v-if="file">
      <div class="card">
        <img v-if="coverUrl" :src="coverUrl" alt="专辑封面" class="cover" />
        <div v-else class="cover none">
          <span class="muted">无封面</span>
        </div>
        <table class="meta">
          <tbody>
            <tr><th>ID3 版本</th><td>{{ info ? 'v' + info.version : '—' }}</td></tr>
            <tr><th>文件大小</th><td>{{ fileSize }} B</td></tr>
            <tr v-if="noTag"><th>标签</th><td><StatusBadge tone="neutral">无标签</StatusBadge> 该文件没有可读的 ID3v2 标签，保存时会新建。</td></tr>
          </tbody>
        </table>
      </div>

      <div class="edit">
        <p class="title">编辑标签</p>
        <Input v-model="title" label="标题" placeholder="未填写" />
        <Input v-model="artist" label="艺术家" placeholder="未填写" />
        <Input v-model="album" label="专辑" placeholder="未填写" />
        <Input v-model="year" label="年份" placeholder="如 2026" />
        <div class="ops">
          <Button variant="primary" :disabled="!isMp3" @click="write">写回标签并生成文件</Button>
        </div>
        <p class="muted">留空表示删除该字段；封面等其他帧按原样保留。输出为新文件，不会修改原文件。</p>
      </div>
    </template>
    <p v-else class="muted">先在上方文件槽选择一个 MP3 文件。</p>
  </div>
</template>

<style scoped>
.tg { display: flex; flex-direction: column; gap: var(--space-3); max-width: 640px; }
.card { display: flex; gap: var(--space-3); align-items: flex-start; }
.cover { width: 160px; height: 160px; object-fit: cover; border-radius: 8px; border: 1px solid var(--border); }
.cover.none { display: flex; align-items: center; justify-content: center; background: var(--surface-2); }
.meta { width: 100%; font-size: 13px; border-collapse: collapse; }
.meta th { text-align: left; color: var(--text-muted); font-weight: 500; padding: 4px 12px 4px 0; white-space: nowrap; }
.meta td { padding: 4px 0; word-break: break-all; }
.edit { display: flex; flex-direction: column; gap: var(--space-2); }
.title { font-weight: 600; font-size: 13px; margin: 0; }
.ops { display: flex; gap: var(--space-2); flex-wrap: wrap; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>
