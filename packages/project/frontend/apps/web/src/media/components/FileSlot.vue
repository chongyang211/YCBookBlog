<script setup lang="ts">
// media/components/FileSlot —— 统一文件槽（DEV-19）
// 拖入/选择 + 文件 chips（批量状态徽标）+ 清空 + 示例素材插槽；工具组件不再自带选择器
import { onBeforeUnmount, onMounted, ref } from 'vue'
import { Button, StatusBadge, useToast } from 'box-ui'
import type { MediaContext } from '../core/context'
import { extractClipboardImages } from '../core/clipboard'
import { fmtBytes } from '../core/format'

const props = defineProps<{
  accept: string
  multiple?: boolean
  /** 批量类工具的处理进度文案 */
  progress?: string
  context: MediaContext
  /** 监听粘贴：剪贴板里的图片进文件槽（DEV-20） */
  paste?: boolean
}>()

const ctx = props.context
/** 屏幕阅读器播报（DEV-29 a11y 建议项落地）：添加/拒结果经 aria-live 播报 */
const announce = ref('')
const toast = useToast()

function onPick(e: Event): void {
  const input = e.target as HTMLInputElement
  if (input.files?.length) add(input.files)
  input.value = ''
}

/** 键盘触发文件选择（label 包 hidden input 时原生键盘路径不可达，DEV-27 a11y 审计修复） */
function pick(e: Event): void {
  const input = (e.currentTarget as HTMLElement).querySelector<HTMLInputElement>('input[type="file"]')
  input?.click()
}

function onDrop(e: DragEvent): void {
  e.preventDefault()
  if (e.dataTransfer?.files.length) add(e.dataTransfer.files)
}

function add(list: FileList | File[]): void {
  const n = ctx.addFiles(list)
  if (!n) {
    toast.push(ctx.rejectMessage, 'danger')
    announce.value = ctx.rejectMessage
    return
  }
  if (n < Array.from(list).length) toast.push(`已忽略 ${Array.from(list).length - n} 个不支持的文件`, 'neutral')
  announce.value = `已添加 ${n} 个文件`
}

/* ---- 粘贴导入：工作台挂载期间监听，卸载即移除 ---- */
function onPaste(e: ClipboardEvent): void {
  const items = e.clipboardData?.items
  if (!items?.length) return
  const images = extractClipboardImages(items)
  if (!images.length) return
  e.preventDefault()
  add(images)
}

onMounted(() => {
  if (props.paste) window.addEventListener('paste', onPaste)
})
onBeforeUnmount(() => window.removeEventListener('paste', onPaste))

const STATUS_LABEL: Record<string, string> = { pending: '待处理', running: '处理中', done: '完成', failed: '失败', cancelled: '已取消' }

function toneOf(status: string): 'success' | 'danger' | 'info' | 'neutral' {
  return status === 'done' ? 'success' : status === 'failed' ? 'danger' : status === 'running' ? 'info' : 'neutral'
}
</script>

<template>
  <div class="slot" @dragover.prevent @drop="onDrop">
    <span class="sr-only" aria-live="polite" role="status">{{ announce }}</span>
    <label
      class="drop"
      tabindex="0"
      role="button"
      @keydown.enter.prevent="pick"
      @keydown.space.prevent="pick"
    >
      <input type="file" :accept="props.accept" :multiple="props.multiple ?? true" hidden @change="onPick" />
      拖入文件，或点击选择<template v-if="props.paste">，也可直接粘贴截图</template>
    </label>
    <ul v-if="ctx.files.value.length" class="chips">
      <li
        v-for="(f, i) in ctx.files.value"
        :key="f.file.name + i"
        class="chip"
        :class="{ active: ctx.current.value === f.file }"
        :title="`${f.file.name} · ${fmtBytes(f.file.size)}`"
        role="button"
        tabindex="0"
        @click="ctx.current.value = f.file"
        @keydown.enter="ctx.current.value = f.file"
      >
        <span class="name">{{ f.file.name }}</span>
        <StatusBadge :tone="toneOf(f.status)">{{ STATUS_LABEL[f.status] }}</StatusBadge>
        <button class="x" type="button" title="移除" :aria-label="`移除文件 ${f.file.name}`" @click.stop="ctx.removeFile(i)">×</button>
        <span v-if="f.message" class="msg">{{ f.message }}</span>
      </li>
    </ul>
    <div v-if="ctx.files.value.length" class="ops">
      <Button variant="ghost" @click="ctx.clearFiles">清空文件</Button>
      <slot name="examples" />
    </div>
    <div v-else class="ops">
      <slot name="examples" />
    </div>
    <p v-if="props.progress" class="muted">{{ props.progress }}</p>
  </div>
</template>

<style scoped>
.slot { display: flex; flex-direction: column; gap: var(--space-2); }
.drop {
  border: 1.5px dashed var(--border);
  border-radius: var(--radius-sm, 8px);
  padding: var(--space-2) var(--space-3);
  text-align: center;
  cursor: pointer;
  font-size: 13px;
  color: var(--text-muted);
}
.drop:hover { border-color: var(--accent); color: var(--text); }
.chips { list-style: none; margin: 0; padding: 0; display: flex; flex-wrap: wrap; gap: var(--space-1); max-height: 96px; overflow: auto; }
.chip {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  font-size: 12px;
  border: 1px solid var(--border);
  border-radius: 999px;
  padding: 2px 6px 2px 10px;
  cursor: pointer;
  max-width: 320px;
  background: var(--surface-2);
}
.chip.active { border-color: var(--accent); }
.name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.x { border: none; background: transparent; color: var(--text-muted); cursor: pointer; font-size: 13px; line-height: 1; }
.msg { color: var(--danger-text); font-size: 11px; }
.ops { display: flex; flex-wrap: wrap; gap: var(--space-2); }
.muted { color: var(--text-muted); font-size: 12px; margin: 0; }
.sr-only { position: absolute; width: 1px; height: 1px; padding: 0; margin: -1px; overflow: hidden; clip: rect(0 0 0 0); white-space: nowrap; border: 0; }
</style>
