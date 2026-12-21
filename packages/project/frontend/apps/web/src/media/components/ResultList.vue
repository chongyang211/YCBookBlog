<script setup lang="ts">
// media/components/ResultList —— 统一结果区（DEV-19）
// 下载 / 全部下载 / 打包 zip / 继续处理（结果 → 文件槽当前文件）/ 清空
import { ref } from 'vue'
import { Button, useToast } from 'box-ui'
import type { MediaContext } from '../core/context'
import { downloadBlob } from '../core/download'
import { fmtBytes } from '../core/format'
import { downloadZip, zipFiles } from '../core/zip'
import { formatMediaError } from '../core/errors'

const props = defineProps<{ zipName?: string; context: MediaContext }>()
const ctx = props.context
const toast = useToast()
const zipping = ref(false)

function download(item: { name: string; blob: Blob }): void {
  downloadBlob(item.blob, item.name)
}

function downloadAll(): void {
  // 浏览器可能拦截连续多下载：逐个触发，间隔 200ms
  ctx.results.value.forEach((r, i) => setTimeout(() => downloadBlob(r.blob, r.name), i * 200))
}

async function zipAll(): Promise<void> {
  zipping.value = true
  try {
    const data = await zipFiles(ctx.results.value.map((r) => ({ outName: r.name, blob: r.blob })))
    downloadZip(data, props.zipName ?? 'media-results.zip')
    toast.push(`已打包 ${ctx.results.value.length} 个文件`, 'success')
  } catch (e: unknown) {
    toast.push(`打包失败：${formatMediaError(e)}`, 'danger')
  } finally {
    zipping.value = false
  }
}

function continueWith(item: (typeof ctx.results.value)[number]): void {
  if (ctx.useAsInput(item)) {
    toast.push(`「${item.name}」已加入文件槽，可在左侧选择下一步处理`, 'success')
  } else {
    toast.push('该结果类型不能作为当前工坊的输入文件', 'danger')
  }
}
</script>

<template>
  <section v-if="ctx.results.value.length" class="results" aria-label="处理结果">
    <header class="head">
      <span class="title">结果（{{ ctx.results.value.length }}）</span>
      <div class="ops">
        <Button variant="secondary" @click="downloadAll">全部下载</Button>
        <Button variant="secondary" :loading="zipping" :disabled="zipping || ctx.results.value.length < 2" @click="zipAll">打包 zip</Button>
        <Button variant="ghost" @click="ctx.clearResults">清空结果</Button>
      </div>
    </header>
    <ul class="list">
      <li v-for="(r, i) in ctx.results.value" :key="r.name + i" class="item">
        <span class="name" :title="r.name">{{ r.name }}</span>
        <span class="muted">{{ fmtBytes(r.blob.size) }}<template v-if="r.note"> ｜ {{ r.note }}</template></span>
        <span class="acts">
          <Button variant="ghost" @click="download(r)">下载</Button>
          <Button variant="ghost" :disabled="r.blob.type === 'application/zip'" @click="continueWith(r)">继续处理</Button>
        </span>
      </li>
    </ul>
  </section>
</template>

<style scoped>
.results { display: flex; flex-direction: column; gap: var(--space-2); border-top: 1px solid var(--border); padding-top: var(--space-2); }
.head { display: flex; align-items: center; justify-content: space-between; flex-wrap: wrap; gap: var(--space-2); }
.title { font-weight: 600; font-size: 13px; }
.ops { display: flex; flex-wrap: wrap; gap: var(--space-2); }
.list { list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: var(--space-1); max-height: 260px; overflow: auto; }
.item { display: flex; align-items: center; gap: var(--space-2); font-size: 12px; border-bottom: 1px dashed var(--border); padding-bottom: 4px; flex-wrap: wrap; }
.name { font-weight: 500; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 320px; }
.muted { color: var(--text-muted); flex: 1; }
.acts { display: flex; gap: var(--space-1); }
</style>
