// 渲染层对媒体元素的命令入口：PlayerBar / 快捷键 / mediaSession 都通过这里下命令，
// 真正的 <audio>/<video> 由 components/PlayerEngine 持有并在挂载时填入实现。

import { usePlayer } from './usePlayer';

export interface EngineImpl {
  play(): void;
  pause(): void;
  seek(ms: number): void;
}

let impl: EngineImpl | null = null;

export const engine = {
  bind(i: EngineImpl | null) { impl = i; },
  play()  { impl?.play(); },
  pause() { impl?.pause(); },
  seek(ms: number) { impl?.seek(ms); },
  toggle() {
    if (usePlayer.getState().state === 'playing') impl?.pause();
    else impl?.play();
  },
};
