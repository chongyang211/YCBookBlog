// src/main/native/bindings.ts —— yc_common 的加载与主进程需要的接口
//
// C ABI 的 koffi 声明统一维护在 packages/common_abi/bindings/typescript/yc_common.ts，
// 这里只负责：按平台找到共享库 → 加载 → 暴露主进程需要的几个方法。

import koffi from 'koffi';
import { loadYcCommon, type LrcLine, type MediaInfo, type YcKv } from '../../../../../common_abi/bindings/typescript/yc_common';
import { ensureNativeLibExists } from './loader';

export type { LrcLine, MediaInfo, YcKv };

export type LogLevel = 'trace' | 'debug' | 'info' | 'warn' | 'error';

export interface NativeApi {
  /** 库版本，如 'yc_common 1.0.0 (abi 1.0)' */
  version(): string;
  /** 最近一次失败的原因（线程局部，刚返回 null 后读取才有意义） */
  lastError(): string;
  /** 按文件头嗅探格式，返回短名如 'mp3'；打不开返回 null */
  probe(path: string): string | null;
  /** 读取标签、时长与音频参数；失败返回 null（原因见 lastError） */
  readMetadata(path: string, withCover: boolean): MediaInfo | null;
  parseLrc(text: string): LrcLine[];
  kvOpen(dir: string): YcKv;
  logInit(cfg: { level: LogLevel; filePath: string | null; maxFileBytes?: number; maxFiles?: number }): boolean;
  logWrite(level: LogLevel, tag: string, message: string): void;
  logFlush(timeoutMs?: number): void;
  logShutdown(): void;
}

// 懒加载：仅在首次调用 getNative() 时真正 load dylib，避免模块导入期崩溃
let cached: NativeApi | null = null;

export function getNative(): NativeApi {
  if (cached) return cached;

  const libPath = ensureNativeLibExists();
  const yc = loadYcCommon(koffi, koffi.load(libPath));

  cached = {
    version:      () => yc.version(),
    lastError:    () => yc.lastError(),
    probe:        (path) => yc.media.probeFile(path),
    readMetadata: (path, withCover) => yc.media.readInfo(path, withCover),
    parseLrc:     (text) => yc.media.parseLrc(text),
    kvOpen:       (dir) => yc.kvOpen(dir),
    logInit:      (cfg) => yc.logInit(cfg),
    logWrite:     (level, tag, message) => yc.logWrite(level, tag, message),
    logFlush:     (timeoutMs) => yc.logFlush(timeoutMs),
    logShutdown:  () => yc.logShutdown(),
  };
  return cached;
}
