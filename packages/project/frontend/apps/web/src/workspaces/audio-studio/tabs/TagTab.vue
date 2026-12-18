<script setup lang="ts">
// 音频工坊 P1 · 标签查看 tab（DEV-17）：MP3 ID3v2 标题/艺术家/专辑/年份/封面（仅查看，编辑 P2）
import { onBeforeUnmount, ref, shallowRef } from 'vue'
import { ErrorPanel, StatusBadge } from 'box-ui'
import { parseId3, type Id3Info } from '../engine/id3'

const err = ref('')
const busy = ref(false)
const file = shallowRef<File | null>(null)
const info = shallowRef<Id3Info | null>(null)
const noTag = ref(false)
const coverUrl = ref('')
const fileSize = ref(0)
const urls: string[] = []
onBeforeUnmount(() => {
  urls.forEach((u) => URL.revokeObjectURL(u))
  coverUrl.value = ''
})

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  const f = input.files?.[0]
  input.value = ''
  if (!f) return
  err.value = ''
  file.value = f
  info.value = null
  noTag.value = false
  coverUrl.value = ''
  void read(f)
}

async function read(f: File): Promise<void> {
  busy.value = true
  try {
    const buf = new Uint8Array(await f.arrayBuffer())
    fileSize.value = buf.length
    const parsed = parseId3(buf)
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
    err.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="tg">
    <ErrorPanel v-if="err" tone="danger" title="读取失败" :detail="err" />
    <label class="drop">
      <input type="file" accept="audio/mpeg,audio/mp3,.mp3" hidden @change="onPick" />
      {{ file ? file.name : '选择 MP3 文件（ID3v2.3 / v2.4）' }}
    </label>
    <p v-if="busy" class="muted">读取中…</p>
    <template v-if="info">
      <div class="card">
        <img v-if="coverUrl" :src="coverUrl" alt="专辑封面" class="cover" />
        <div v-else class="cover none">
          <span class="muted">无封面</span>
        </div>
        <table class="meta">
          <tbody>
            <tr><th>标题</th><td>{{ info.title || '—' }}</td></tr>
            <tr><th>艺术家</th><td>{{ info.artist || '—' }}</td></tr>
            <tr><th>专辑</th><td>{{ info.album || '—' }}</td></tr>
            <tr><th>年份</th><td>{{ info.year || '—' }}</td></tr>
            <tr><th>ID3 版本</th><td>v{{ info.version }}</td></tr>
            <tr><th>文件大小</th><td>{{ fileSize }} B</td></tr>
          </tbody>
        </table>
      </div>
      <p class="muted">仅查看口径（Q3）：编辑写回为 P2；未知帧已宽松跳过。</p>
    </template>
    <p v-else-if="noTag" class="muted">
      <StatusBadge tone="neutral">无标签</StatusBadge>
      该文件没有可读的 ID3v2 标签（可能是 ID3v1 或未写标签）。
    </p>
  </div>
</template>

<style scoped>
.tg { display: flex; flex-direction: column; gap: var(--space-3); max-width: 640px; }
.drop { border: 1.5px dashed var(--border); border-radius: 8px; padding: var(--space-3); cursor: pointer; font-size: 13px; color: var(--text-muted); display: block; box-sizing: border-box; }
.drop:hover { border-color: var(--accent); color: var(--text); }
.card { display: flex; gap: var(--space-3); align-items: flex-start; }
.cover { width: 160px; height: 160px; object-fit: cover; border-radius: 8px; border: 1px solid var(--border); }
.cover.none { display: flex; align-items: center; justify-content: center; background: var(--surface-2); }
.meta { width: 100%; font-size: 13px; border-collapse: collapse; }
.meta th { text-align: left; color: var(--text-muted); font-weight: 500; padding: 4px 12px 4px 0; white-space: nowrap; }
.meta td { padding: 4px 0; word-break: break-all; }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
</style>
