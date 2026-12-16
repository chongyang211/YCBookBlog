import { createRouter, createWebHashHistory } from 'vue-router'
import HomeView from './views/HomeView.vue'
import CategoryView from './views/CategoryView.vue'
import ToolView from './views/ToolView.vue'

// 路由骨架见 docs/00.百宝箱技术设计方案.md §6.3（M1 只做前三条）
export const router = createRouter({
  history: createWebHashHistory(),
  routes: [
    { path: '/', name: 'home', component: HomeView },
    { path: '/c/:categoryId', name: 'category', component: CategoryView },
    { path: '/t/:moduleId', name: 'tool', component: ToolView },
    { path: '/:pathMatch(.*)*', redirect: '/' },
  ],
})
