// 工作台自注册入口（与 registry/renderers/index.ts 同款约定）
// main.ts 必须以整个路径 import 本文件，确保副作用执行
import { registerWorkspace } from './workspaces'
import JsonLab from '../workspaces/JsonLab.vue'

registerWorkspace('json-lab', JsonLab)
