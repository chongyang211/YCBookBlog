<script lang="ts">
export interface KvEntry {
  key: string
  value?: string
  secret?: boolean
  enabled?: boolean
}

export default { name: 'KeyValueEditor' }
</script>

<script setup lang="ts">
const props = withDefaults(
  defineProps<{ entries: KvEntry[]; editable?: boolean }>(),
  { editable: false },
)
const emit = defineEmits<{ 'update:entries': [KvEntry[]] }>()

function update(i: number, patch: Partial<KvEntry>): void {
  const next = props.entries.map((e, idx) => (idx === i ? { ...e, ...patch } : e))
  emit('update:entries', next)
}
function add(): void {
  emit('update:entries', [...props.entries, { key: '', value: '', enabled: true }])
}
function remove(i: number): void {
  emit(
    'update:entries',
    props.entries.filter((_, idx) => idx !== i),
  )
}
</script>

<template>
  <div class="kv">
    <div v-if="!props.entries.length" class="none">（空）</div>
    <div v-for="(e, i) in props.entries" :key="i" class="row" :class="{ off: e.enabled === false }">
      <template v-if="props.editable">
        <input
          class="cell key"
          :value="e.key"
          placeholder="键"
          :aria-label="`第 ${i + 1} 行键名`"
          spellcheck="false"
          @input="update(i, { key: ($event.target as HTMLInputElement).value })"
        />
        <input
          class="cell"
          :value="e.value"
          :type="e.secret ? 'password' : 'text'"
          placeholder="值"
          :aria-label="`第 ${i + 1} 行值`"
          spellcheck="false"
          @input="update(i, { value: ($event.target as HTMLInputElement).value })"
        />
        <label class="enable" :title="e.enabled === false ? '已禁用' : '已启用'">
          <input
            type="checkbox"
            :checked="e.enabled !== false"
            :aria-label="`启用第 ${i + 1} 行`"
            @change="update(i, { enabled: ($event.target as HTMLInputElement).checked })"
          />
        </label>
        <button class="del" type="button" :aria-label="`删除第 ${i + 1} 行`" @click="remove(i)">×</button>
      </template>
      <template v-else>
        <code class="cell key">{{ e.key }}</code>
        <span class="cell">{{ e.secret ? '••••••' : (e.value ?? '') }}</span>
      </template>
    </div>
    <button v-if="props.editable" class="add" type="button" @click="add">+ 添加一行</button>
  </div>
</template>

<style scoped>
.kv {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
  font-size: 13px;
}
.row {
  display: grid;
  grid-template-columns: minmax(120px, 1fr) minmax(160px, 2fr) auto auto;
  gap: var(--space-2);
  align-items: center;
}
.row:not(.editable) {
  grid-template-columns: minmax(120px, 1fr) minmax(160px, 2fr);
}
.row.off {
  opacity: 0.5;
}
.cell {
  font-family: var(--font-mono);
  font-size: 12.5px;
  padding: 4px 8px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--surface);
  color: var(--text);
  min-width: 0;
  word-break: break-all;
}
input.cell {
  width: 100%;
}
.cell.key {
  font-weight: 500;
}
.enable {
  display: inline-flex;
}
.enable input {
  accent-color: var(--accent);
}
.del {
  border: none;
  background: none;
  color: var(--danger-text);
  font-size: 16px;
  cursor: pointer;
  padding: 0 4px;
}
.add {
  align-self: flex-start;
  border: 1px dashed var(--border);
  background: none;
  color: var(--text-muted);
  border-radius: var(--radius-sm);
  padding: 4px 12px;
  cursor: pointer;
  font-size: 12px;
}
.add:hover {
  color: var(--accent);
  border-color: var(--accent);
}
.none {
  color: var(--text-muted);
  padding: var(--space-2);
}
</style>
