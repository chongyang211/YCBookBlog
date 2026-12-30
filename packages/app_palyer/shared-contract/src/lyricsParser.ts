// LRC 歌词解析 + 定位（唯一真源：Web 纯 TS 实现为基底，双语合并规则对齐 native）。
//
// 格式：
//   [mm:ss.xx] text             普通行
//   [00:12.34][00:45.67] text   多时间戳
//   [ti: Song Title]            元信息（ti/ar/al/by/offset）
//   [00:12.345] text            精度到毫秒
//
// 双语（translation）规则对齐 common_core media/lrc.cpp 的 native 实现：
//   稳定排序后，同一时间戳的连续行合并为一行——首行原文，后续行进 translation（只取第一条非空）；
//   原文与译文都为空的行丢弃。
// offset 不烘进 timeMs（保持 Web 端既有语义）：使用方对比位置时自行减去 doc.offset。

import type { LyricLine, LyricsDocument } from './types';

export type { LyricLine, LyricsDocument };

const TAG_RE = /\[(\d{1,2}):(\d{1,2})(?:[.:](\d{1,3}))?\]/g;
const META_RE = /^\[(ti|ar|al|by|offset):\s*(.*?)\]\s*$/i;

export function parseLrc(text: string): LyricsDocument {
  const rows: LyricLine[] = [];
  const meta: Record<string, string> = {};
  let offset = 0;

  for (const rawLine of text.split(/\r?\n/)) {
    const line = rawLine.trim();
    if (!line) continue;

    // 元信息
    const m = line.match(META_RE);
    if (m) {
      const key = m[1].toLowerCase();
      const val = m[2].trim();
      meta[key] = val;
      if (key === 'offset') offset = parseInt(val, 10) || 0;
      continue;
    }

    // 时间戳 + 文字
    const stamps: number[] = [];
    let lastEnd = 0;
    TAG_RE.lastIndex = 0;
    let tagMatch: RegExpExecArray | null;
    while ((tagMatch = TAG_RE.exec(line)) !== null) {
      const min = parseInt(tagMatch[1], 10);
      const sec = parseInt(tagMatch[2], 10);
      const frac = tagMatch[3] ?? '';
      // frac 可能是 1-3 位，归一到毫秒
      let ms = 0;
      if (frac) ms = parseInt(frac.padEnd(3, '0').slice(0, 3), 10);
      stamps.push(min * 60_000 + sec * 1000 + ms);
      lastEnd = tagMatch.index + tagMatch[0].length;
    }
    if (!stamps.length) continue;
    const content = line.slice(lastEnd).trim();
    for (const t of stamps) rows.push({ timeMs: t, text: content });
  }

  // 稳定排序（Array#sort 为稳定排序）后按同时间戳分组合并出译文
  rows.sort((a, b) => a.timeMs - b.timeMs);
  const lines: LyricLine[] = [];
  for (let i = 0; i < rows.length; ) {
    let j = i + 1;
    while (j < rows.length && rows[j].timeMs === rows[i].timeMs) ++j;
    const merged: LyricLine = { timeMs: rows[i].timeMs, text: rows[i].text };
    for (let k = i + 1; k < j; ++k) {
      if (!merged.translation && rows[k].text) merged.translation = rows[k].text;
    }
    if (merged.text || merged.translation) lines.push(merged);
    i = j;
  }

  return { lines, meta, offset };
}

/** 二分查找：最后一行 timeMs <= positionMs 的下标；还没到第一行（含空列表）返回 -1 */
export function findLineIndex(lines: readonly LyricLine[], positionMs: number): number {
  let lo = 0;
  let hi = lines.length;
  while (lo < hi) {
    const mid = (lo + hi) >>> 1;
    if (lines[mid].timeMs <= positionMs) lo = mid + 1;
    else hi = mid;
  }
  return lo - 1;
}
