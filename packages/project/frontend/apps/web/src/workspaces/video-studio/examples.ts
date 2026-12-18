// video-studio/examples —— 示例视频（DEV-16 批二，spec §8.1 Q8）
// Canvas 动画 + MediaRecorder 录制 4s WebM（脚本合成，无版权素材）
// jsdom/不支持的内核无 MediaRecorder → makeSampleVideo 返回 null（UI 隐藏示例按钮）

export function canRecordSampleVideo(): boolean {
  return (
    typeof MediaRecorder !== 'undefined' &&
    typeof HTMLCanvasElement !== 'undefined' &&
    typeof MediaRecorder.isTypeSupported === 'function' &&
    (MediaRecorder.isTypeSupported('video/webm;codecs=vp9') || MediaRecorder.isTypeSupported('video/webm;codecs=vp8') || MediaRecorder.isTypeSupported('video/webm'))
  )
}

/** 录制示例视频：4s 640×360 30fps 移动方块 + 时间刻度（≈300–800KB，视码率） */
export async function makeSampleVideo(): Promise<File | null> {
  if (!canRecordSampleVideo()) return null
  const mime = MediaRecorder.isTypeSupported('video/webm;codecs=vp9')
    ? 'video/webm;codecs=vp9'
    : MediaRecorder.isTypeSupported('video/webm;codecs=vp8')
      ? 'video/webm;codecs=vp8'
      : 'video/webm'
  const canvas = document.createElement('canvas')
  canvas.width = 640
  canvas.height = 360
  const ctx = canvas.getContext('2d')
  if (!ctx) return null
  const stream = canvas.captureStream(30)
  const recorder = new MediaRecorder(stream, { mimeType: mime, videoBitsPerSecond: 1_000_000 })
  const chunks: Blob[] = []
  recorder.ondataavailable = (e) => {
    if (e.data.size) chunks.push(e.data)
  }
  const done = new Promise<void>((resolve) => {
    recorder.onstop = () => resolve()
  })
  recorder.start(200)
  const started = performance.now()
  await new Promise<void>((resolve) => {
    const draw = (): void => {
      const t = (performance.now() - started) / 1000
      // 深底 + 移动方块 + 进度条（时间刻度可核对裁剪/截帧行为）
      ctx.fillStyle = '#101418'
      ctx.fillRect(0, 0, 640, 360)
      const x = 80 + (640 - 160) * (t / 4)
      ctx.fillStyle = '#3d8bfd'
      ctx.fillRect(x, 140, 80, 80)
      ctx.fillStyle = '#e8eaed'
      ctx.fillRect(20, 320, Math.min(600, 600 * (t / 4)), 8)
      ctx.font = '20px sans-serif'
      ctx.fillText(`${t.toFixed(1)}s`, 560, 40)
      if (t >= 4) {
        resolve()
        return
      }
      requestAnimationFrame(draw)
    }
    requestAnimationFrame(draw)
  })
  recorder.stop()
  await done
  stream.getTracks().forEach((tr) => tr.stop())
  const blob = new Blob(chunks, { type: 'video/webm' })
  if (!blob.size) return null
  return new File([blob], '示例-方块动画.webm', { type: 'video/webm', lastModified: Date.now() })
}
