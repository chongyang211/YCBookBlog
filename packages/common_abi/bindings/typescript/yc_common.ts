// yc_common 的 TypeScript（koffi）绑定
//
// 用法（Electron 主进程或 Node 脚本）：
//   import koffi from 'koffi';
//   import { loadYcCommon } from '<路径>/common_abi/bindings/typescript/yc_common';
//   const yc = loadYcCommon(koffi, '/abs/path/libyc_common.dylib');
//   yc.media.probeFile('/music/a.mp3');   // 'mp3'
//   yc.lrc.parse(text);                   // [{ timeMs, text, translation }]
//
// 设计：
//   - 本文件不依赖 common_abi 目录下有 node_modules：koffi 的类型用最小结构接口描述，
//     由调用方把 koffi 模块与已加载的动态库对象传进来；
//   - 只声明 C 接口，不包装业务逻辑；字符串与内存的生命周期在函数内闭合，
//     调用方拿到的都是普通 JS 值（yc_media_info_free / yc_lrc_free 已在内部调用）；
//   - 字段顺序、类型必须与 include/yc/yc_media.h 完全一致。

/** koffi 中本绑定用到的最小接口（与 koffi 2.x 兼容） */
export interface KoffiStatic {
  struct(name: string, fields: Record<string, string>): unknown;
  opaque(name?: string): unknown;
  /** pointer(type, 1) = 指向 type 的指针；pointer(type, 2) = 指向“指向 type 的指针”的指针 */
  pointer(type: unknown, level?: number): unknown;
  out(type: unknown): unknown;
  decode(ptr: unknown, type: unknown, count: number): unknown;
  inout(type: unknown): unknown;
}

export interface KoffiLib {
  func(name: string, returnType: string, argTypes: unknown[]): (...args: unknown[]) => unknown;
}

export interface MediaInfo {
  format: string;        // yc_media_format_name 的结果，如 'flac'
  formatCode: number;
  durationMs: number;
  bitrateKbps: number;
  sampleRate: number;
  channels: number;
  title: string | null;
  artist: string | null;
  album: string | null;
  albumArtist: string | null;
  genre: string | null;
  year: number;
  track: number;
  disc: number;
  cover: Uint8Array | null;  // 图片原始字节
  coverMime: string | null;
  lyrics: string | null;
}

export interface LrcLine {
  timeMs: number;
  text: string;
  translation: string | null;
}

export interface YcCommon {
  /** 库版本，如 'yc_common 1.0.0 (abi 1.0)' */
  version(): string;
  /** 运行期 ABI 版本：(major << 16) | minor */
  abiVersion(): number;
  /** 媒体格式嗅探、标签与歌词（YC_WITH_MEDIA 关闭时各函数返回 null / 空值） */
  media: {
    probeFile(path: string): string | null;
    probeBytes(head: Uint8Array): string;
    formatName(format: number): string;
    readInfo(path: string, withCover?: boolean): MediaInfo | null;
    parseLrc(text: string): LrcLine[];
    lrcIndexAt(lines: LrcLine[], positionMs: number): number;
  };
  /** 失败原因（线程局部，刚返回错误后读取才有意义） */
  lastError(): string;
}

function str(p: unknown): string | null {
  if (p === null || p === undefined) return null;
  const s = String(p);
  return s.length ? s : null;
}

/**
 * 声明并校验 yc_common。加载后先比对 ABI major：与头文件不一致时抛错，避免按错误的结构体布局调用。
 * @param abiMajor 调用方编译/声明时依据的 ABI major（yc_abi_version() 的高 16 位）
 */
export function loadYcCommon(koffi: KoffiStatic, lib: KoffiLib, abiMajor = 1): YcCommon {
  const YcMediaInfo = koffi.struct('yc_media_info', {
    struct_size: 'uint32',
    format: 'int32',
    duration_ms: 'int64',
    bitrate_kbps: 'int32',
    sample_rate: 'int32',
    channels: 'int32',
    title: 'string',
    artist: 'string',
    album: 'string',
    album_artist: 'string',
    genre: 'string',
    year: 'int32',
    track: 'int32',
    disc: 'int32',
    cover: 'void *',
    cover_size: 'size_t',
    cover_mime: 'string',
    lyrics: 'string',
  });
  const YcLrcLine = koffi.struct('yc_lrc_line', {
    struct_size: 'uint32',
    time_ms: 'int64',
    text: 'string',
    translation: 'string',
  });
  // yc_lrc 是不透明句柄：koffi.out(koffi.pointer(T, 2)) 表示“指向句柄的指针”这一输出参数
  const YcLrc = koffi.opaque('yc_lrc');
  const Ptr = (t: unknown) => koffi.pointer(t);
  const Out = (t: unknown) => koffi.out(koffi.pointer(t));

  const version = lib.func('yc_version_string', 'str', []);
  const abiVersion = lib.func('yc_abi_version', 'uint32', []);
  const lastErrorMessage = lib.func('yc_last_error_message', 'str', []);
  const hasFeature = lib.func('yc_has_feature', 'int', ['str']);
  const formatName = lib.func('yc_media_format_name', 'str', ['int']);
  const probeFile = lib.func('yc_media_probe_file', 'int', ['str', Out('int')]);
  const probeBytes = lib.func('yc_media_probe_bytes', 'int', [Ptr('uint8_t'), 'size_t', Out('int')]);
  const readInfo = lib.func('yc_media_read_info', 'int', ['str', 'int', Out(Ptr(YcMediaInfo))]);
  const infoFree = lib.func('yc_media_info_free', 'void', [Ptr(YcMediaInfo)]);
  const LrcPtr = () => koffi.pointer(YcLrc);
  const lrcParse = lib.func('yc_lrc_parse', 'int', ['str', 'size_t', koffi.out(koffi.pointer(YcLrc, 2))]);
  const lrcCount = lib.func('yc_lrc_count', 'int', [LrcPtr()]);
  // yc_lrc_line 由调用方分配并填写 struct_size：用 inout 先把 struct_size 传进去
  const lrcLineAt = lib.func('yc_lrc_line_at', 'int', [LrcPtr(), 'int', koffi.inout(koffi.pointer(YcLrcLine))]);
  const lrcFree = lib.func('yc_lrc_free', 'void', [LrcPtr()]);

  if (abiMajor > 0) {
    const actual = (abiVersion() as number) >>> 16;
    if (actual !== abiMajor) {
      throw new Error(`yc_common ABI mismatch: library abi ${actual}, bindings expect ${abiMajor}`);
    }
  }

  const mediaEnabled = () => hasFeature('media') === 1;

  return {
    version: () => String(version()),
    abiVersion: () => abiVersion() as number,
    lastError: () => String(lastErrorMessage()),

    media: {
      // koffi 约定：指针 / 基础类型的输出参数用数组接收（结果在 [0]），结构体指针的输出参数用对象接收字段
      probeFile(path: string) {
        const out: unknown[] = [0];
        const rc = probeFile(path, out) as number;
        if (rc !== 0) return null;
        return String(formatName(Number(out[0])));
      },
      probeBytes(head: Uint8Array) {
        const out: unknown[] = [0];
        const rc = probeBytes(head, head.length, out) as number;
        const code = rc === 0 ? Number(out[0]) : 0;
        return String(formatName(code));
      },
      formatName(format: number) {
        return String(formatName(format));
      },
      readInfo(path: string, withCover = true) {
        const out: unknown[] = [null];
        const rc = readInfo(path, withCover ? 1 : 0, out) as number;
        if (rc !== 0 || !out[0]) return null;
        const handle = out[0];
        try {
          const raw = (koffi.decode(handle, YcMediaInfo, 1) as Record<string, unknown>[])[0];
          const info: MediaInfo = {
            format: String(formatName(raw.format as number)),
            formatCode: raw.format as number,
            durationMs: Number(raw.duration_ms),
            bitrateKbps: raw.bitrate_kbps as number,
            sampleRate: raw.sample_rate as number,
            channels: raw.channels as number,
            title: str(raw.title),
            artist: str(raw.artist),
            album: str(raw.album),
            albumArtist: str(raw.album_artist),
            genre: str(raw.genre),
            year: raw.year as number,
            track: raw.track as number,
            disc: raw.disc as number,
            cover: null,
            coverMime: str(raw.cover_mime),
            lyrics: str(raw.lyrics),
          };
          if (raw.cover && Number(raw.cover_size) > 0) {
            info.cover = koffi.decode(raw.cover, 'uint8', Number(raw.cover_size)) as Uint8Array;
          }
          return info;
        } finally {
          infoFree(handle);
        }
      },
      parseLrc(text: string) {
        if (!mediaEnabled()) return [];
        const out: unknown[] = [null];
        const rc = lrcParse(text, Buffer.byteLength(text, 'utf8'), out) as number;
        if (rc !== 0 || !out[0]) return [];
        const handle = out[0];
        try {
          const n = lrcCount(handle) as number;
          const lines: LrcLine[] = [];
          for (let i = 0; i < n; ++i) {
            // sizeof(yc_lrc_line) = uint32 + 对齐 + int64 + 指针 + 指针
            const line: Record<string, unknown> = { struct_size: 32 };
            if (lrcLineAt(handle, i, line) !== 0) break;
            lines.push({
              timeMs: Number(line.time_ms),
              text: str(line.text) ?? '',
              translation: str(line.translation),
            });
          }
          return lines;
        } finally {
          lrcFree(handle);
        }
      },
      lrcIndexAt(lines: LrcLine[], positionMs: number) {
        // 与库的 yc_lrc_index_at 一致：最后一个 timeMs <= positionMs 的行，没有返回 -1
        let lo = 0, hi = lines.length;
        while (lo < hi) {
          const mid = (lo + hi) >>> 1;
          if (lines[mid].timeMs <= positionMs) lo = mid + 1; else hi = mid;
        }
        return lo === 0 ? -1 : lo - 1;
      },
    },
  };
}
