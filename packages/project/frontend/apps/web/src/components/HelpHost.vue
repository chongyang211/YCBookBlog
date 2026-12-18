<script setup lang="ts">
// 快捷键帮助面板（DEV-12 FR-10）：`?`（非输入态）打开
import { ref } from 'vue'
import { Modal } from 'box-ui'
import { useHotkeys } from '../composables/useHotkeys'

const open = ref(false)

const { question } = useHotkeys()
question((e) => {
  e.preventDefault()
  open.value = true
})

const SHORTCUTS: Array<{ keys: string; desc: string }> = [
  { keys: '⌘/Ctrl + K', desc: '打开命令面板（再按一次关闭）' },
  { keys: '/', desc: '打开命令面板并搜索' },
  { keys: '?', desc: '显示本帮助' },
  { keys: 'Esc', desc: '关闭弹层（命令面板 / 弹窗 / 抽屉）' },
  { keys: '⌘/Ctrl + Enter', desc: '编辑器内运行 / 发送' },
  { keys: '↑ / ↓', desc: '命令面板结果切换' },
  { keys: '方向键', desc: '分栏视图调整分隔比例' },
  { keys: 'Tab', desc: '在表单与控件间移动焦点' },
]
</script>

<template>
  <Modal v-model="open" title="快捷键">
    <table class="tbl">
      <tbody>
        <tr v-for="s in SHORTCUTS" :key="s.keys">
          <td><kbd>{{ s.keys }}</kbd></td>
          <td>{{ s.desc }}</td>
        </tr>
      </tbody>
    </table>
    <p class="hint">输入框内输入时全局快捷键不触发（⌘/Ctrl + K 除外）。</p>
  </Modal>
</template>

<style scoped>
.tbl {
  width: 100%;
  border-collapse: collapse;
  font-size: 13px;
}
.tbl td {
  padding: var(--space-2) var(--space-3);
  border-bottom: 1px solid var(--border);
  text-align: left;
}
.tbl tr:last-child td {
  border-bottom: none;
}
kbd {
  font-family: var(--font-mono);
  font-size: 12px;
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 1px 6px;
  background: var(--surface-2);
  white-space: nowrap;
}
.hint {
  margin: var(--space-3) 0 0;
  font-size: 12px;
  color: var(--text-muted);
}
</style>
