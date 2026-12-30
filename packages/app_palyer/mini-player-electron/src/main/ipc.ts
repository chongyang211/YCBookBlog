// src/main/ipc.ts —— IPC 通道：renderer 的每个 Api 方法对应一个 handler
//
// 纪律：参数一律按 string / string[] 校验后再使用；路径只接受绝对路径，不拼接用户输入。

import { app, BrowserWindow, dialog, ipcMain, shell } from 'electron';
import path from 'node:path';
import type { Library } from './library';
import { getNative } from './native/bindings';
import { log } from './log';
import { isMediaFile } from '@shared/lyrics';
import type { ScanProgress, Session } from '@shared/types';

const PROGRESS_CHANNEL = 'library:scan-progress';
const OPEN_FILES_CHANNEL = 'app:open-files';

function assertString(v: unknown, name: string): string {
  if (typeof v !== 'string' || !v) throw new Error(`${name} must be a non-empty string`);
  return v;
}

function assertAbsPath(v: unknown, name: string): string {
  const p = assertString(v, name);
  if (!path.isAbsolute(p)) throw new Error(`${name} must be absolute`);
  return p;
}

export function registerIpc(lib: Library): void {
  ipcMain.handle('app:getVersion', () => ({
    app: app.getVersion(),
    electron: process.versions.electron ?? '',
    native: safeNative(() => getNative().version()),
  }));

  ipcMain.handle('dialog:pickDirectory', async () => {
    const r = await dialog.showOpenDialog({ properties: ['openDirectory'] });
    return r.canceled ? null : (r.filePaths[0] ?? null);
  });

  ipcMain.handle('dialog:pickFiles', async () => {
    const r = await dialog.showOpenDialog({
      properties: ['openFile', 'multiSelections'],
      filters: [
        { name: '媒体文件', extensions: ['mp3', 'flac', 'm4a', 'aac', 'ogg', 'wav', 'opus', 'mp4', 'mkv', 'mov', 'webm', 'm4v', 'avi'] },
      ],
    });
    return r.canceled ? [] : r.filePaths;
  });

  ipcMain.handle('library:import', async (e, paths: unknown) => {
    if (!Array.isArray(paths)) return { total: 0 };
    const abs = paths.filter((p): p is string => typeof p === 'string' && path.isAbsolute(p));
    const win = BrowserWindow.fromWebContents(e.sender);
    const onProgress = (p: ScanProgress) => {
      if (win && !win.isDestroyed()) win.webContents.send(PROGRESS_CHANNEL, p);
    };
    try {
      const total = await lib.importPaths(abs, onProgress);
      return { total };
    } catch (err) {
      log.error('library', `import failed: ${(err as Error).message}`);
      return { total: 0 };
    }
  });

  ipcMain.handle('library:list', () => lib.listMedia());
  ipcMain.handle('library:get', (e, id: unknown) => lib.getMedia(assertString(id, 'id')));
  ipcMain.handle('library:toggleFavorite', (e, id: unknown) => lib.toggleFavorite(assertString(id, 'id')));
  ipcMain.handle('library:recordPlay', (e, id: unknown, pos: unknown) => {
    lib.recordPlay(assertString(id, 'id'), Number(pos) || 0);
  });
  ipcMain.handle('library:removeMissing', () => lib.removeMissing());
  ipcMain.handle('library:clear', () => lib.clearLibrary());

  ipcMain.handle('settings:get', (e, key: unknown) => lib.getSetting(assertString(key, 'key') as never));
  ipcMain.handle('settings:set', (e, key: unknown, value: unknown) => {
    lib.setSetting(assertString(key, 'key') as never, value as never);
  });

  ipcMain.handle('session:save', (e, s: unknown) => {
    const v = s as Session;
    if (!v || !Array.isArray(v.ids) || typeof v.index !== 'number' || typeof v.positionMs !== 'number') return;
    lib.saveSession({ ids: v.ids.filter((x): x is string => typeof x === 'string'), index: v.index, positionMs: v.positionMs });
  });
  ipcMain.handle('session:load', () => lib.restoreSession());

  ipcMain.handle('lyrics:get', (e, mediaPath: unknown) => lib.getLyrics(assertAbsPath(mediaPath, 'path')));
  ipcMain.handle('lyrics:parse', (e, text: unknown) => lib.parseLrc(typeof text === 'string' ? text : ''));
  ipcMain.handle('subtitles:get', (e, mediaPath: unknown) => lib.getSubtitles(assertAbsPath(mediaPath, 'path')));

  ipcMain.handle('shell:showItemInFolder', (e, p: unknown) => {
    const abs = assertAbsPath(p, 'path');
    shell.showItemInFolder(abs);
  });
}

function safeNative(fn: () => string): string {
  try {
    return fn();
  } catch (e) {
    return `error: ${(e as Error).message}`;
  }
}

/** 把"用本应用打开"或第二个实例传来的参数里的媒体文件推给渲染层 */
export function pushOpenFiles(win: BrowserWindow | undefined, files: string[]): void {
  const media = files.filter((f) => isMediaFile(path.basename(f)));
  if (!media.length) return;
  if (win && !win.isDestroyed()) win.webContents.send(OPEN_FILES_CHANNEL, media);
}

export { PROGRESS_CHANNEL, OPEN_FILES_CHANNEL };
