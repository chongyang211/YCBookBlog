// src/main/log.ts —— 主进程日志：转发到 yc_log（分级 + 按大小滚动 + 异步落盘）
//
// 库加载失败时退回 console，保证日志调用在任何时候都安全。

import path from 'node:path';
import { app } from 'electron';
import { getNative, type LogLevel } from './native/bindings';

let ready = false;

export function initLog(): void {
  try {
    const dir = path.join(app.getPath('userData'), 'logs');
    ready = getNative().logInit({
      level: 'info',
      filePath: path.join(dir, 'main.log'),
      maxFileBytes: 2 * 1024 * 1024,
      maxFiles: 5,
    });
  } catch (e) {
    console.error('[log] yc_log init failed, fallback to console', e);
    ready = false;
  }
}

function write(level: LogLevel, tag: string, message: string): void {
  if (ready) {
    try {
      getNative().logWrite(level, tag, message);
      return;
    } catch {
      /* 库异常时退回 console */
    }
  }
  (console[level === 'trace' ? 'debug' : level] ?? console.log)(`[${tag}] ${message}`);
}

export const log = {
  debug: (tag: string, msg: string) => write('debug', tag, msg),
  info:  (tag: string, msg: string) => write('info', tag, msg),
  warn:  (tag: string, msg: string) => write('warn', tag, msg),
  error: (tag: string, msg: string) => write('error', tag, msg),
};

export function flushLog(): void {
  if (!ready) return;
  try {
    getNative().logFlush(1000);
  } catch {
    /* 退出路径，忽略 */
  }
}
