// 歌词 / 字幕相关纯逻辑：时间戳解析、SRT/VTT 解析、同名文件匹配、二进制解码

import type { LrcLine, SubtitleCue } from './types';

export const AUDIO_EXTS = ['.mp3', '.flac', '.m4a', '.aac', '.ogg', '.wav', '.opus'];
export const VIDEO_EXTS = ['.mp4', '.mkv', '.mov', '.webm', '.m4v', '.avi'];
export const SIDECAR_EXTS = ['.lrc', '.srt', '.vtt'];

export function isMediaFile(name: string): boolean {
  const lower = name.toLowerCase();
  return AUDIO_EXTS.some((e) => lower.endsWith(e)) || VIDEO_EXTS.some((e) => lower.endsWith(e));
}

export function mediaTypeOf(name: string): 'audio' | 'video' {
  const lower = name.toLowerCase();
  return VIDEO_EXTS.some((e) => lower.endsWith(e)) ? 'video' : 'audio';
}

/** "mm:ss.xx" / "hh:mm:ss,xxx" → 毫秒；非法返回 NaN */
export function parseTimeStamp(s: string): number {
  const m = /^\s*(?:(\d{1,2}):)?(\d{1,2}):(\d{1,2})(?:[.,](\d{1,3}))?\s*$/.exec(s);
  if (!m) return NaN;
  const h = Number(m[1] ?? 0);
  const min = Number(m[2]);
  const sec = Number(m[3]);
  const frac = m[4] ? Number(m[4].padEnd(3, '0')) : 0;
  return ((h * 60 + min) * 60 + sec) * 1000 + frac;
}

/** 把一段字幕文本按时间轴解析为 cue；SRT 与 WebVTT 共用（VTT 头部与样式行会被跳过） */
export function parseSubtitle(text: string): SubtitleCue[] {
  const cues: SubtitleCue[] = [];
  const blocks = text.replace(/\r\n?/g, '\n').split(/\n{2,}/);
  for (const block of blocks) {
    const lines = block.split('\n').map((l) => l.trim()).filter(Boolean);
    if (!lines.length) continue;
    // 跳过序号行、WEBVTT 头、NOTE/STYLE 块
    let i = 0;
    if (/^\d+$/.test(lines[0])) i = 1;
    if (/^(WEBVTT|NOTE|STYLE|REGION)\b/i.test(lines[i] ?? '')) {
      if (/^WEBVTT/i.test(lines[i])) i = 1; else continue;
    }
    const timing = lines[i] ?? '';
    const m = /^(\S+)\s+-->\s+(\S+)/.exec(timing);
    if (!m) continue;
    const startMs = parseTimeStamp(m[1]);
    const endMs = parseTimeStamp(m[2]);
    if (!Number.isFinite(startMs) || !Number.isFinite(endMs) || endMs < startMs) continue;
    const body = lines.slice(i + 1).join('\n').replace(/<[^>]+>/g, '').trim();
    cues.push({ startMs, endMs, text: body });
  }
  return cues.sort((a, b) => a.startMs - b.startMs);
}

/** 当前位置对应的 cue 下标，没有返回 -1 */
export function findCueIndex(cues: readonly SubtitleCue[], positionMs: number): number {
  let lo = 0, hi = cues.length;
  while (lo < hi) {
    const mid = (lo + hi) >>> 1;
    if (cues[mid].startMs <= positionMs) lo = mid + 1; else hi = mid;
  }
  const idx = lo - 1;
  return idx >= 0 && positionMs < cues[idx].endMs ? idx : -1;
}

/** 最后一行 timeMs <= positionMs 的下标，没有返回 -1 */
export function findLineIndex(lines: readonly LrcLine[], positionMs: number): number {
  let lo = 0, hi = lines.length;
  while (lo < hi) {
    const mid = (lo + hi) >>> 1;
    if (lines[mid].timeMs <= positionMs) lo = mid + 1; else hi = mid;
  }
  return lo - 1;
}

/** 媒体文件去掉扩展名的 basename（小写），用于匹配同名 .lrc/.srt/.vtt */
export function sidecarBaseName(mediaPath: string): string {
  const file = mediaPath.split(/[\\/]/).pop() ?? '';
  const dot = file.lastIndexOf('.');
  return (dot > 0 ? file.slice(0, dot) : file).toLowerCase();
}

/**
 * 在同一目录的文件名列表中为媒体文件找同名附件。
 * 优先级按 extensions 顺序给出；同名但大小写不同也算命中。
 */
export function findSidecar(dirEntries: readonly string[], mediaPath: string, extensions: readonly string[]): string | null {
  const base = sidecarBaseName(mediaPath);
  for (const ext of extensions) {
    const hit = dirEntries.find((name) => name.toLowerCase() === base + ext);
    if (hit) return hit;
  }
  return null;
}

/** 歌词/字幕文件常见 GBK 编码：UTF-8 解码失败时退回 GBK，再不行用系统默认 */
export function decodeSidecar(bytes: Uint8Array): string {
  const utf8 = new TextDecoder('utf-8', { fatal: true });
  try {
    return utf8.decode(bytes).replace(/^\uFEFF/, '');
  } catch {
    /* 非 UTF-8，继续尝试其他编码 */
  }
  try {
    return new TextDecoder('gbk').decode(bytes);
  } catch {
    return new TextDecoder().decode(bytes);
  }
}
