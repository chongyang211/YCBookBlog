// 工作台自注册入口（与 registry/renderers/index.ts 同款约定）
// main.ts 必须以整个路径 import 本文件，确保副作用执行
import { registerWorkspace } from './workspaces'
import JsonLab from '../workspaces/JsonLab.vue'
import CodecLab from '../workspaces/CodecLab.vue'
import SecurityLab from '../workspaces/SecurityLab.vue'
import QrStudio from '../workspaces/QrStudio.vue'
import DnsLab from '../workspaces/DnsLab.vue'
import DomainLab from '../workspaces/DomainLab.vue'
import ApiClient from '../workspaces/ApiClient.vue'
import ImageStudio from '../workspaces/ImageStudio.vue'

registerWorkspace('json-lab', JsonLab)
registerWorkspace('codec-lab', CodecLab)
registerWorkspace('security-lab', SecurityLab)
registerWorkspace('qr-studio', QrStudio)
registerWorkspace('network-dns', DnsLab)
registerWorkspace('network-domain', DomainLab)
registerWorkspace('api-client', ApiClient)
registerWorkspace('image-studio', ImageStudio)
