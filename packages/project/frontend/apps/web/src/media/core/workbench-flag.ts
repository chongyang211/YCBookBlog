// media/core/workbench-flag —— 工作台新旧壳切换开关（DEV-23）
// localStorage tb.workbench：'1' = 新壳 MediaWorkbench，'0'（默认）= 旧壳 StudioShell
// 模块级 ref 单例：所有订阅者同步响应；支持 URL 查询参数 ?wb=1 / ?wb=0 一次性写入
import { ref } from 'vue'

const KEY = 'tb.workbench'
const flag = ref<boolean>(typeof localStorage !== 'undefined' && localStorage.getItem(KEY) === '1')

export function useWorkbenchFlag() {
  return flag
}

export function setWorkbench(v: boolean): void {
  flag.value = v
  try {
    localStorage.setItem(KEY, v ? '1' : '0')
  } catch {
    /* 存储不可用时仅内存生效 */
  }
}

/** 从 URL 查询参数初始化（?wb=1 / ?wb=0）；在 Studio setup 中调用一次 */
export function applyWorkbenchQuery(query: Record<string, unknown>): void {
  const v = query['wb']
  if (v === '1') setWorkbench(true)
  else if (v === '0') setWorkbench(false)
}
