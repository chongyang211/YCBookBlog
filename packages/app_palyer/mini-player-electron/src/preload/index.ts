// src/preload/index.ts —— 预加载脚本
//
// 通过 contextBridge 把白名单 API 透出到 renderer 的 window.api。
// renderer 永远不直接访问 Node API；事件订阅返回取消函数，避免重复绑定。

import { contextBridge, ipcRenderer, webUtils } from 'electron';
import type { Api, ScanProgress } from '../shared/types';

const api: Api = {
  getVersion:      ()            => ipcRenderer.invoke('app:getVersion'),
  pickDirectory:   ()            => ipcRenderer.invoke('dialog:pickDirectory'),
  pickFiles:       ()            => ipcRenderer.invoke('dialog:pickFiles'),
  pathForFile:     (file)        => webUtils.getPathForFile(file),
  importPaths:     (paths)       => ipcRenderer.invoke('library:import', paths),
  listMedia:       ()            => ipcRenderer.invoke('library:list'),
  getMedia:        (id)          => ipcRenderer.invoke('library:get', id),
  toggleFavorite:  (id)          => ipcRenderer.invoke('library:toggleFavorite', id),
  recordPlay:      (id, pos)     => ipcRenderer.invoke('library:recordPlay', id, pos),
  getSetting:      (key)         => ipcRenderer.invoke('settings:get', key),
  setSetting:      (key, value)  => ipcRenderer.invoke('settings:set', key, value),
  saveSession:     (s)           => ipcRenderer.invoke('session:save', s),
  loadSession:     ()            => ipcRenderer.invoke('session:load'),
  getLyrics:       (p)           => ipcRenderer.invoke('lyrics:get', p),
  parseLrc:        (text)        => ipcRenderer.invoke('lyrics:parse', text),
  getSubtitles:    (p)           => ipcRenderer.invoke('subtitles:get', p),
  removeMissing:   ()            => ipcRenderer.invoke('library:removeMissing'),
  clearLibrary:    ()            => ipcRenderer.invoke('library:clear'),
  showItemInFolder:(p)           => ipcRenderer.invoke('shell:showItemInFolder', p),
  onScanProgress(cb: (p: ScanProgress) => void) {
    const listener = (_e: unknown, p: ScanProgress) => cb(p);
    ipcRenderer.on('library:scan-progress', listener);
    return () => ipcRenderer.removeListener('library:scan-progress', listener);
  },
  onOpenFiles(cb: (paths: string[]) => void) {
    const listener = (_e: unknown, paths: string[]) => cb(paths);
    ipcRenderer.on('app:open-files', listener);
    return () => ipcRenderer.removeListener('app:open-files', listener);
  },
};

try {
  contextBridge.exposeInMainWorld('api', api);
} catch {
  // sandbox 关闭时直接挂到 window（兼容老 Electron）
  (window as unknown as { api: Api }).api = api;
}
