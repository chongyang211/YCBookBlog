// src/shared/types.ts —— 五端共享的核心类型（对应 01.架构设计 §1.3）
//
// 这里的字段与 Qt 篇的 struct MediaItem、Web 篇的 interface MediaItem
// 一一对应。保持命名一致是跨端对照的前提。

export type MediaType = 'audio' | 'video';

export interface MediaItem {
  id: string;            // 稳定主键：SHA1(path+size+mtime)，用 string 规避 JS Number 精度
  type: MediaType;
  path: string;
  title: string;
  artist?: string;
  album?: string;
  durationMs: number;
  bitrateKbps?: number;
  coverPath?: string;
  rating: number;        // 0-5
  addedAt: number;
  lastPlayedAt?: number;
}

export type PlayState = 'idle' | 'preparing' | 'playing' | 'paused' | 'error';
export type PlayMode  = 'sequence' | 'repeat_one' | 'shuffle';
export type Aspect    = 'original' | '16:9' | '4:3' | 'fill' | 'fit';

export interface PlayerState {
  state: PlayState;
  currentMedia: MediaItem | null;
  positionMs: number;
  durationMs: number;
  speed: number;
  volume: number;
  muted: boolean;
  playMode: PlayMode;
  loopAB: { aMs: number; bMs: number } | null;
  isFullscreen: boolean;
  isPictureInPicture: boolean;
  aspectRatio: Aspect;
  rotationDeg: 0 | 90 | 180 | 270;
}

// IPC 通道契约（main ↔ renderer）
export interface Api {
  getVersion(): Promise<{ app: string; electron: string; node: string; native: string }>;
  /** format 为库给出的格式短名（如 'mp3'），不认识为 'unknown' */
  probeFile(path: string): Promise<{ format: string }>;
  readMetadata(path: string): Promise<{
    ok: boolean;
    reason?: string;
    title?: string;
    artist?: string;
    album?: string;
    durationMs?: number;
    bitrateKbps?: number;
  }>;
  parseLrc(text: string): Promise<Array<{ timeMs: number; text: string }>>;
  pickFile(): Promise<string | null>;
}

declare global {
  interface Window {
    api: Api;
  }
}
