// src/main/native/bindings.ts —— yc_common 的加载与媒体接口
//
// C ABI 的 koffi 声明统一维护在 packages/common_abi/bindings/typescript/yc_common.ts，
// 这里只负责：按平台找到共享库 → 加载 → 暴露主进程需要的几个方法。
// 字符串与内存的释放都在绑定层内部闭合，调用方拿到的全是普通 JS 值。

import koffi from 'koffi';
import { loadYcCommon, type LrcLine, type MediaInfo } from '../../../../../common_abi/bindings/typescript/yc_common';
import { ensureNativeLibExists } from './loader';

export type { LrcLine, MediaInfo };

export interface NativeApi {
  /** 库版本，如 'yc_common 1.0.0 (abi 1.0)' */
  version(): string;
  /** 最近一次失败的原因（线程局部，刚返回 null 后读取才有意义） */
  lastError(): string;
  /** 按文件头嗅探格式，返回短名如 'mp3'；打不开返回 null */
  probe(path: string): string | null;
  /** 读取标签、时长与音频参数；失败返回 null（原因见 lastError） */
  readMetadata(path: string): MediaInfo | null;
  parseLrc(text: string): LrcLine[];
}

// 懒加载：仅在首次调用 getNative() 时真正 load dylib，避免模块导入期崩溃
let cached: NativeApi | null = null;

export function getNative(): NativeApi {
  if (cached) return cached;

  const libPath = ensureNativeLibExists();
  const yc = loadYcCommon(koffi, koffi.load(libPath));

  cached = {
    version:    () => yc.version(),
    lastError:  () => yc.lastError(),
    probe:      (path) => yc.media.probeFile(path),
    // 封面暂不展示，withCover = 0 可明显加快扫描
    readMetadata: (path) => yc.media.readInfo(path, false),
    parseLrc:   (text) => yc.media.parseLrc(text),
  };
  return cached;
}
