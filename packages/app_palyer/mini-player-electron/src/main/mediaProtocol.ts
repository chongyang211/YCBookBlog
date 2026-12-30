// src/main/mediaProtocol.ts —— media:// 协议：以流式 Range 响应把本地文件交给 <audio>/<video>
//
// 为什么不用 file://：Chromium 对 file:// 媒体不支持 Range 请求，进度拖动、seek、
// 中文/空格路径都要绕弯；自定义协议由主进程读文件并按 Range 分段回包，Chromium 当作普通 HTTP 媒体处理。

import { protocol } from 'electron';
import fs from 'node:fs';
import { Readable } from 'node:stream';
import path from 'node:path';
import { MEDIA_SCHEME, fromMediaUrl, parseRange } from '@shared/mediaUrl';
import { log } from './log';

const MIME: Record<string, string> = {
  '.mp3': 'audio/mpeg', '.flac': 'audio/flac', '.m4a': 'audio/mp4', '.aac': 'audio/aac',
  '.ogg': 'audio/ogg', '.opus': 'audio/ogg', '.wav': 'audio/wav',
  '.mp4': 'video/mp4', '.m4v': 'video/mp4', '.mkv': 'video/x-matroska', '.webm': 'video/webm',
  '.mov': 'video/quicktime', '.avi': 'video/x-msvideo',
  '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg', '.png': 'image/png',
};

function mimeOf(filePath: string): string {
  return MIME[path.extname(filePath).toLowerCase()] ?? 'application/octet-stream';
}

/** 必须在 app ready 之前调用：声明为标准、安全、支持流式响应的 scheme */
export function registerMediaScheme(): void {
  protocol.registerSchemesAsPrivileged([{
    scheme: MEDIA_SCHEME,
    privileges: { standard: true, secure: true, supportFetchAPI: true, stream: true, bypassCSP: false, corsEnabled: true },
  }]);
}

export function registerMediaProtocol(): void {
  protocol.handle(MEDIA_SCHEME, async (request) => {
    const baseHeaders = {
      'Access-Control-Allow-Origin': '*',
      'Accept-Ranges': 'bytes',
    };
    const filePath = fromMediaUrl(request.url);
    if (!filePath) {
      return new Response('bad media url', { status: 400, headers: baseHeaders });
    }
    let stat: fs.Stats;
    try {
      stat = await fs.promises.stat(filePath);
      if (!stat.isFile()) throw new Error('not a file');
    } catch {
      log.warn('media', `not found: ${filePath}`);
      return new Response('not found', { status: 404, headers: baseHeaders });
    }

    const headers = new Headers(baseHeaders);
    headers.set('Content-Type', mimeOf(filePath));
    if (request.method === 'HEAD') {
      headers.set('Content-Length', String(stat.size));
      return new Response(null, { status: 200, headers });
    }

    const range = parseRange(request.headers.get('range'), stat.size);
    if (range) {
      const [start, end] = range;
      headers.set('Content-Range', `bytes ${start}-${end}/${stat.size}`);
      headers.set('Content-Length', String(end - start + 1));
      const stream = Readable.toWeb(fs.createReadStream(filePath, { start, end })) as ReadableStream;
      return new Response(stream, { status: 206, headers });
    }

    headers.set('Content-Length', String(stat.size));
    const stream = Readable.toWeb(fs.createReadStream(filePath)) as ReadableStream;
    return new Response(stream, { status: 200, headers });
  });
}
