// 性能阈值常量（DEV-12 FR-9）：从组件抽出以便测试与复用（script setup 不能含 export）
/** JsonViewer 正则高亮降级阈值（字节）：超过则纯文本渲染 */
export const HIGHLIGHT_LIMIT = 512 * 1024
/** JsonTree 预构建总节点数上限：超过则停止展开并标记 truncated */
export const TREE_NODE_LIMIT = 20000
