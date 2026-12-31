import { createRouter, createWebHashHistory, type RouteRecordRaw } from 'vue-router'
import HomeView from './views/HomeView.vue'
import CategoryView from './views/CategoryView.vue'
import ToolView from './views/ToolView.vue'
import SettingsView from './views/SettingsView.vue'

// 路由骨架见 docs/00.百宝箱技术设计方案.md §6.3（M1 只做前三条；/settings 为 DEV-12 增设）
const routes: RouteRecordRaw[] = [
  { path: '/', name: 'home', component: HomeView },
  { path: '/c/:categoryId', name: 'category', component: CategoryView },
  { path: '/t/:moduleId', name: 'tool', component: ToolView },
  { path: '/settings', name: 'settings', component: SettingsView },
  { path: '/:pathMatch(.*)*', redirect: '/' },
]

// DEV-only 基准页（DEV-22）：懒加载，不进入口静态依赖，生产构建不注册
if (import.meta.env.DEV) {
  routes.splice(4, 0, { path: '/dev/bench', name: 'dev-bench', component: () => import('./dev/MediaBench.vue') })
  // 组件演示页（spec-0-project-ux-polish FR-1）：box-ui 组件活文档
  routes.splice(4, 0, { path: '/dev/ui', name: 'dev-ui', component: () => import('./dev/UiGallery.vue') })
}

export const router = createRouter({
  history: createWebHashHistory(),
  routes,
})
