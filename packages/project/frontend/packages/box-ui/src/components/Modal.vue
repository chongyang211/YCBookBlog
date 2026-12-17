<script setup lang="ts">
import { nextTick, ref, watch } from 'vue'
import IconButton from './IconButton.vue'
import Icon from './Icon.vue'

const props = defineProps<{ modelValue: boolean; title?: string }>()
const emit = defineEmits<{ 'update:modelValue': [boolean] }>()

const dialog = ref<HTMLElement | null>(null)
let lastFocus: HTMLElement | null = null

watch(
  () => props.modelValue,
  async (open) => {
    if (open) {
      lastFocus = document.activeElement as HTMLElement | null
      await nextTick()
      dialog.value?.focus()
    } else {
      lastFocus?.focus()
      lastFocus = null
    }
  },
)

function onKeydown(e: KeyboardEvent): void {
  if (e.key === 'Escape') {
    e.stopPropagation()
    emit('update:modelValue', false)
    return
  }
  if (e.key !== 'Tab' || !dialog.value) return
  // 简易焦点陷阱：Tab 循环限制在弹层内
  const focusables = dialog.value.querySelectorAll<HTMLElement>(
    'a[href], button:not([disabled]), input, select, textarea, [tabindex]:not([tabindex="-1"])',
  )
  if (!focusables.length) return
  const first = focusables[0]
  const last = focusables[focusables.length - 1]
  if (e.shiftKey && document.activeElement === first) {
    e.preventDefault()
    last.focus()
  } else if (!e.shiftKey && document.activeElement === last) {
    e.preventDefault()
    first.focus()
  }
}
</script>

<template>
  <Teleport to="body">
    <div
      v-if="props.modelValue"
      class="overlay"
      @click.self="emit('update:modelValue', false)"
      @keydown="onKeydown"
    >
      <div ref="dialog" class="modal" role="dialog" aria-modal="true" :aria-label="props.title" tabindex="-1">
        <header v-if="props.title" class="head">
          <strong>{{ props.title }}</strong>
          <IconButton label="关闭" @click="emit('update:modelValue', false)">
            <Icon name="x" />
          </IconButton>
        </header>
        <div class="body"><slot /></div>
      </div>
    </div>
  </Teleport>
</template>

<style scoped>
.overlay {
  position: fixed;
  inset: 0;
  background: rgb(0 0 0 / 0.4);
  display: flex;
  align-items: flex-start;
  justify-content: center;
  padding: 10vh var(--space-4) var(--space-4);
  z-index: 900;
}
.modal {
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: var(--radius-lg);
  min-width: 280px;
  max-width: min(560px, 92vw);
  max-height: 80vh;
  overflow: auto;
  outline: none;
}
.head {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: var(--space-3) var(--space-4);
  border-bottom: 1px solid var(--border);
}
.body {
  padding: var(--space-4);
}
</style>
