import { createApp } from 'vue'
import App from './App.vue'
import { router } from './router'
import 'box-ui/tokens.css'
import 'box-ui/base.css'
import './style.css'
import './registry/renderers/index' // 内置渲染器自注册（注意：./registry/renderers 会优先解析到同名 .ts 文件）
import './registry/workspaces-register' // 工作台自注册（json-lab）
import { initTheme } from './theme'

initTheme()

createApp(App).use(router).mount('#app')
