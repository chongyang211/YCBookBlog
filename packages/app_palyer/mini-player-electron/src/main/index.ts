// src/main/index.ts —— Electron 主进程入口
//
// 职责：
//   1. 注册 media:// 协议（流式 Range）、单实例锁与文件关联（"用本应用打开"）
//   2. 初始化日志（yc_log）与曲库（yc_kv）
//   3. 创建安全配置的 BrowserWindow，注册 IPC（见 ipc.ts）

import { app, BrowserWindow, dialog, shell } from 'electron';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { registerIpc, pushOpenFiles } from './ipc';
import { Library } from './library';
import { initLog, flushLog, log } from './log';
import { registerMediaProtocol, registerMediaScheme } from './mediaProtocol';
import { isMediaFile } from '@shared/lyrics';
import { toMediaUrl } from '@shared/mediaUrl';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const isDev = !!process.env['ELECTRON_RENDERER_URL'];
// 冒烟模式：MINI_PLAYER_SMOKE=1 时用临时 userData，页面加载后经 IPC / media:// 自检并自动退出（见 runSmoke）
const smoke = !!process.env['MINI_PLAYER_SMOKE'];
const smokeUserData = smoke ? fs.mkdtempSync(path.join(os.tmpdir(), 'mini-player-smoke-')) : '';
if (smoke) app.setPath('userData', smokeUserData);

// 自定义协议必须在 app ready 之前声明为特权 scheme
registerMediaScheme();

// ---------- 单实例锁：第二个实例把自己的文件参数交给第一个实例后退出 ----------
let mainWindow: BrowserWindow | undefined;
const pendingFiles: string[] = [];

const gotLock = app.requestSingleInstanceLock();
if (!gotLock) {
  app.quit();
} else {
  app.on('second-instance', (_event, argv) => {
    const files = argv.slice(1).filter((a) => isMediaFile(path.basename(a)) && path.isAbsolute(a));
    if (files.length) pendingFiles.push(...files);
    if (mainWindow && !mainWindow.isDestroyed()) {
      if (mainWindow.isMinimized()) mainWindow.restore();
      mainWindow.focus();
    }
    flushPendingFiles();
  });
}

function flushPendingFiles(): void {
  if (!mainWindow || mainWindow.isDestroyed() || !pendingFiles.length) return;
  const files = pendingFiles.splice(0);
  pushOpenFiles(mainWindow, files);
}

// macOS：Dock / Finder "打开方式" 会走 open-file，可能在 ready 之前触发
app.on('open-file', (event, file) => {
  event.preventDefault();
  if (isMediaFile(path.basename(file))) pendingFiles.push(file);
  flushPendingFiles();
});

function createWindow(): BrowserWindow {
  const win = new BrowserWindow({
    width: 1200,
    height: 800,
    minWidth: 900,
    minHeight: 600,
    show: false,
    autoHideMenuBar: true,
    backgroundColor: '#0f172a',
    titleBarStyle: process.platform === 'darwin' ? 'hiddenInset' : 'default',
    webPreferences: {
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      preload: path.join(__dirname, '../preload/index.cjs'),
    },
  });

  win.on('ready-to-show', () => {
    win.show();
    // 首次启动时命令行 / open-file 带进来的文件
    flushPendingFiles();
  });

  win.webContents.setWindowOpenHandler(({ url }) => {
    if (/^https?:/i.test(url)) void shell.openExternal(url);
    return { action: 'deny' };
  });

  if (isDev && process.env['ELECTRON_RENDERER_URL']) {
    void win.loadURL(process.env['ELECTRON_RENDERER_URL']!);
    win.webContents.openDevTools({ mode: 'detach' });
  } else {
    void win.loadFile(path.join(__dirname, '../renderer/index.html'));
  }
  if (smoke) win.webContents.once('did-finish-load', () => { void runSmoke(win); });
  return win;
}

/**
 * 冒烟自检（MINI_PLAYER_SMOKE=1）：在渲染进程里走一遍 preload → IPC → 主进程 → yc_kv / media:// 的完整通路。
 * 结果打印到 stdout：SMOKE OK {…} 退出码 0；SMOKE FAILED … 退出码 1；20 秒未完成退出码 2。
 */
async function runSmoke(win: BrowserWindow): Promise<void> {
  const watchdog = setTimeout(() => { console.error('SMOKE FAILED timeout'); app.exit(2); }, 20_000);
  // 中文 + 空格文件名，顺带验证 media:// 的 URL 编解码
  const sample = path.join(smokeUserData, '冒烟 测试.bin');
  const bytes = Buffer.from('0123456789abcdef');
  fs.writeFileSync(sample, bytes);
  try {
    const result = await win.webContents.executeJavaScript(`(async () => {
      const out = {};
      out.version = await window.api.getVersion();
      await window.api.setSetting('volume', 0.33);
      out.volume = await window.api.getSetting('volume');
      out.media = (await window.api.listMedia()).length;
      out.session = await window.api.loadSession();
      const url = ${JSON.stringify(toMediaUrl(sample))};
      const full = await fetch(url);
      out.full = { status: full.status, length: (await full.arrayBuffer()).byteLength };
      const part = await fetch(url, { headers: { Range: 'bytes=4-7' } });
      out.range = { status: part.status, contentRange: part.headers.get('content-range'), body: new TextDecoder().decode(await part.arrayBuffer()) };
      const missing = await fetch(url + '.missing');
      out.missing = missing.status;
      return out;
    })()`);
    const ok = result.volume === 0.33 && result.full.status === 200 && result.full.length === bytes.length
      && result.range.status === 206 && result.range.body === '4567' && result.missing === 404;
    console.log(ok ? 'SMOKE OK' : 'SMOKE FAILED', JSON.stringify(result));
    log.info('smoke', `${ok ? 'ok' : 'failed'} ${JSON.stringify(result)}`);
    clearTimeout(watchdog);
    app.exit(ok ? 0 : 1);
  } catch (e) {
    console.error('SMOKE FAILED', (e as Error).message);
    log.error('smoke', `failed: ${(e as Error).message}`);
    clearTimeout(watchdog);
    app.exit(1);
  }
}

app.whenReady().then(async () => {
  initLog();
  log.info('main', `start dev=${isDev} electron=${process.versions.electron}`);

  let lib: Library;
  try {
    lib = new Library(path.join(app.getPath('userData'), 'library'));
  } catch (e) {
    log.error('main', `library init failed: ${(e as Error).message}`);
    dialog.showErrorBox('曲库初始化失败', String((e as Error).message));
    return;
  }

  registerMediaProtocol();
  registerIpc(lib);

  // 启动参数里直接带了媒体文件（系统"打开方式"）
  for (const a of process.argv.slice(1)) {
    if (path.isAbsolute(a) && isMediaFile(path.basename(a))) pendingFiles.push(a);
  }

  mainWindow = createWindow();

  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) mainWindow = createWindow();
  });

  app.on('will-quit', () => {
    try { lib.close(); } catch { /* 退出路径 */ }
    flushLog();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});

// 未捕获异常：记日志并提示，而不是静默退出
process.on('uncaughtException', (err) => {
  log.error('main', `uncaught: ${err.stack ?? err.message}`);
});

