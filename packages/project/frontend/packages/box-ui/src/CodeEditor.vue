<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, ref, watch } from 'vue'
import { Compartment, EditorState, StateEffect, StateField, type Extension } from '@codemirror/state'
import {
  Decoration,
  EditorView,
  drawSelection,
  highlightActiveLine,
  keymap,
  lineNumbers,
  type DecorationSet,
} from '@codemirror/view'
import { defaultKeymap, history, historyKeymap, indentWithTab } from '@codemirror/commands'
import { bracketMatching, foldGutter, indentOnInput, foldKeymap } from '@codemirror/language'
import { highlightSelectionMatches, search, searchKeymap } from '@codemirror/search'
import { loadLanguage } from './languages'

const props = withDefaults(
  defineProps<{
    modelValue: string
    language?: string
    readonly?: boolean
    placeholder?: string
    rows?: number
    /** 1 起的错误行号；0/undefined 不标 */
    errorLine?: number
    errorMessage?: string
    indentSize?: number
    ariaLabel?: string
  }>(),
  { language: 'text', readonly: false, rows: 12, indentSize: 2 },
)
const emit = defineEmits<{
  'update:modelValue': [string]
  run: []
  focus: []
  blur: []
}>()

const host = ref<HTMLElement | null>(null)
let view: EditorView | null = null
const langCompartment = new Compartment()
const readOnlyCompartment = new Compartment()

// ---- 错误行装饰 ----
const setErrorLine = StateEffect.define<number | null>()
const errorLineField = StateField.define<DecorationSet>({
  create: () => Decoration.none,
  update(deco, tr) {
    for (const e of tr.effects) {
      if (e.is(setErrorLine)) {
        const n = e.value
        deco =
          n && n >= 1 && n <= tr.state.doc.lines
            ? Decoration.set([
                Decoration.line({ class: 'cm-error-line' }).range(tr.state.doc.line(n).from),
              ])
            : Decoration.none
      }
    }
    return deco
  },
  provide: (f) => EditorView.decorations.from(f),
})

const minHeight = computed(() => `${props.rows * 1.6 + 16}px`)

function makeExtensions(): Extension[] {
  return [
    lineNumbers(),
    history(),
    drawSelection(),
    highlightActiveLine(),
    bracketMatching(),
    foldGutter(),
    indentOnInput(),
    highlightSelectionMatches(),
    search({ top: true }),
    EditorView.lineWrapping,
    errorLineField,
    keymap.of([
      {
        key: 'Mod-Enter',
        run: () => {
          emit('run')
          return true
        },
      },
      ...defaultKeymap,
      ...historyKeymap,
      ...foldKeymap,
      ...searchKeymap,
      indentWithTab,
    ]),
    EditorView.updateListener.of((u) => {
      if (u.docChanged) emit('update:modelValue', u.state.doc.toString())
      if (u.focusChanged) {
        if (u.view.hasFocus) emit('focus')
        else emit('blur')
      }
    }),
    langCompartment.of([]),
    readOnlyCompartment.of([
      EditorState.readOnly.of(props.readonly),
      EditorView.editable.of(!props.readonly),
    ]),
  ]
}

const theme = EditorView.theme({
  '&': { fontSize: '13px', background: 'var(--surface)', color: 'var(--text)' },
  '.cm-content': {
    fontFamily: 'var(--font-mono)',
    padding: '8px 0',
  },
  '.cm-scroller': { fontFamily: 'var(--font-mono)', lineHeight: '1.6' },
  '.cm-gutters': { background: 'var(--surface-2)', color: 'var(--text-muted)', border: 'none' },
  '.cm-activeLine': { background: 'var(--accent-soft)' },
  '.cm-activeLineGutter': { background: 'var(--accent-soft)', color: 'var(--accent)' },
  '.cm-selectionBackground': { background: 'var(--accent-soft) !important' },
  '.cm-error-line': { background: 'color-mix(in srgb, var(--danger) 14%, transparent)' },
  '.cm-panels': { background: 'var(--surface-2)', color: 'var(--text)' },
  '&.cm-editor.cm-focused': { outline: 'none' },
})

onMounted(() => {
  if (!host.value) return
  view = new EditorView({
    state: EditorState.create({ doc: props.modelValue, extensions: [theme, ...makeExtensions()] }),
    parent: host.value,
  })
  if (props.ariaLabel) view.contentDOM.setAttribute('aria-label', props.ariaLabel)
  if (props.placeholder) view.contentDOM.setAttribute('data-placeholder', props.placeholder)
  applyLanguage(props.language)
  applyErrorLine()
})

onBeforeUnmount(() => view?.destroy())

let lastLang = ''
async function applyLanguage(id: string): Promise<void> {
  if (!view) return
  lastLang = id
  const ext = (await loadLanguage(id)) ?? []
  if (!view || id !== lastLang) return
  view.dispatch({ effects: langCompartment.reconfigure(ext) })
}

watch(
  () => props.language,
  (id) => applyLanguage(id),
)

// 外部值变化时同步（内容相同不重派发，避免光标跳动）
watch(
  () => props.modelValue,
  (v) => {
    if (!view) return
    const current = view.state.doc.toString()
    if (v !== current) view.dispatch({ changes: { from: 0, to: current.length, insert: v } })
  },
)

watch(
  () => props.readonly,
  (ro) =>
    view?.dispatch({
      effects: readOnlyCompartment.reconfigure([
        EditorState.readOnly.of(ro),
        EditorView.editable.of(!ro),
      ]),
    }),
)

watch(
  () => props.errorLine,
  () => applyErrorLine(),
)

function applyErrorLine(): void {
  view?.dispatch({ effects: setErrorLine.of(props.errorLine ?? null) })
}

// ---- expose ----
function focus(): void {
  view?.focus()
}
function goToLine(line: number, col = 1): void {
  if (!view) return
  const l = view.state.doc.line(Math.max(1, Math.min(line, view.state.doc.lines)))
  const pos = Math.min(l.from + Math.max(0, col - 1), l.to)
  view.dispatch({ selection: { anchor: pos }, scrollIntoView: true })
  view.focus()
}
function getSelectionText(): string {
  if (!view) return ''
  return view.state.sliceDoc(view.state.selection.main.from, view.state.selection.main.to)
}

defineExpose({ focus, goToLine, getSelectionText })
</script>

<template>
  <div class="wrap">
    <div ref="host" class="editor" :class="{ 'has-error': !!props.errorLine }" />
    <p v-if="props.errorMessage" class="error-msg" role="alert">{{ props.errorMessage }}</p>
  </div>
</template>

<style scoped>
.wrap {
  min-width: 0;
}
.editor :deep(.cm-content) {
  min-height: v-bind(minHeight);
}
.editor {
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  overflow: hidden;
  transition: border-color var(--dur-fast) var(--ease);
  text-align: left;
}
.editor:focus-within {
  border-color: var(--accent);
}
.editor.has-error {
  border-color: var(--danger);
}
.error-msg {
  margin: var(--space-1) 0 0;
  font-size: 12px;
  color: var(--danger-text);
}
</style>
