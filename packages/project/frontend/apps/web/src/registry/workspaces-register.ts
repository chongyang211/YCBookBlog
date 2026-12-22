// 工作台自注册入口（与 registry/renderers/index.ts 同款约定）
// main.ts 必须以整个路径 import 本文件，确保副作用执行
// 媒体工作台组件较重（画布/引擎），走 defineAsyncComponent 懒加载（plan/04 §6.8）
// 安全工作台随 DEV-30 增加算法后体量上升，同样懒加载，为入口 300KB 门禁留出余量
import { defineAsyncComponent } from 'vue'
import { registerWorkspace } from './workspaces'
import JsonLab from '../workspaces/JsonLab.vue'
import CodecLab from '../workspaces/CodecLab.vue'
import QrStudio from '../workspaces/QrStudio.vue'
import DnsLab from '../workspaces/DnsLab.vue'
import DomainLab from '../workspaces/DomainLab.vue'
import ApiClient from '../workspaces/ApiClient.vue'

registerWorkspace('json-lab', JsonLab)
registerWorkspace('codec-lab', CodecLab)
registerWorkspace('security-lab', defineAsyncComponent(() => import('../workspaces/SecurityLab.vue')))
registerWorkspace('qr-studio', QrStudio)
registerWorkspace('network-dns', DnsLab)
registerWorkspace('network-domain', DomainLab)
registerWorkspace('api-client', ApiClient)
registerWorkspace('image-studio', defineAsyncComponent(() => import('../workspaces/ImageStudio.vue')))
registerWorkspace('audio-studio', defineAsyncComponent(() => import('../workspaces/AudioStudio.vue')))
registerWorkspace('video-studio', defineAsyncComponent(() => import('../workspaces/VideoStudio.vue')))
