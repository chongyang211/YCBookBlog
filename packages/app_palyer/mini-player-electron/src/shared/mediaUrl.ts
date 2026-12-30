// media:// 自定义协议的 URL 编解码（纯函数，便于测试中文 / 空格 / # 等路径）
//
//   media://file/<encodeURIComponent(绝对路径)>
// Electron 的 protocol.handle 在主进程按这个格式还原磁盘路径，以流式 Range 响应给 <audio>/<video>。

export const MEDIA_SCHEME = 'media';
export const MEDIA_HOST = 'file';

export function toMediaUrl(filePath: string): string {
  return `${MEDIA_SCHEME}://${MEDIA_HOST}/${encodeURIComponent(filePath)}`;
}

/** 从 media:// URL 还原磁盘路径；不是本协议返回 null */
export function fromMediaUrl(url: string): string | null {
  if (!url.startsWith(`${MEDIA_SCHEME}://${MEDIA_HOST}/`)) return null;
  return decodeURIComponent(url.slice(`${MEDIA_SCHEME}://${MEDIA_HOST}/`.length));
}

/** 解析 Range 头：返回 [start, end]（含端点）；没有或非法返回 null */
export function parseRange(header: string | null | undefined, fileSize: number): [number, number] | null {
  if (!header) return null;
  const m = /^bytes=(\d*)-(\d*)$/.exec(header.trim());
  if (!m) return null;
  const [, s, e] = m;
  if (s === '' && e === '') return null;
  if (s === '') {
    // 后缀范围：最后 N 字节
    const n = Number(e);
    if (n <= 0) return null;
    return [Math.max(0, fileSize - n), fileSize - 1];
  }
  const start = Number(s);
  if (start >= fileSize) return null;
  const end = e === '' ? fileSize - 1 : Math.min(Number(e), fileSize - 1);
  return [start, end];
}
