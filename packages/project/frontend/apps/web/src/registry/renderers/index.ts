// 内置渲染器自注册：仅 import 即生效（main.ts 引一次）
import { registerRenderer } from '../renderers'
import TextRenderer from './TextRenderer.vue'
import CodeRenderer from './CodeRenderer.vue'
import JsonTreeRenderer from './JsonTreeRenderer.vue'
import DiffRenderer from './DiffRenderer.vue'
import KeyValueRenderer from './KeyValueRenderer.vue'
import TableRenderer from './TableRenderer.vue'
import QrRenderer from './QrRenderer.vue'
import ImageRenderer from './ImageRenderer.vue'
import CertRenderer from './CertRenderer.vue'
import HttpResponseRenderer from './HttpResponseRenderer.vue'

registerRenderer('text', TextRenderer)
registerRenderer('code', CodeRenderer)
registerRenderer('json-tree', JsonTreeRenderer)
registerRenderer('diff', DiffRenderer)
registerRenderer('keyvalue', KeyValueRenderer)
registerRenderer('table', TableRenderer)
registerRenderer('qrcode', QrRenderer)
registerRenderer('image', ImageRenderer)
registerRenderer('cert', CertRenderer)
registerRenderer('http-response', HttpResponseRenderer)
