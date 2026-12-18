// image-studio/engine/similar —— 相似图片检测（DEV-20）
// 感知哈希 dHash：缩到 9×8 灰度，相邻像素亮度比较得 64 位；两两汉明距离 ≤ 阈值归为一组
// 只做一次性比对，不建持久化图片库

export const DHASH_WIDTH = 9
export const DHASH_HEIGHT = 8
export const SIMILAR_LIMIT = 500
export const DEFAULT_THRESHOLD = 10

/** 从 9×8 灰度网格算 dHash（每行 8 个比较位，共 64 位） */
export function dhashFromGray(gray: ArrayLike<number>): bigint {
  let hash = 0n
  let bit = 0
  for (let y = 0; y < DHASH_HEIGHT; y++) {
    for (let x = 0; x < DHASH_WIDTH - 1; x++) {
      const left = gray[y * DHASH_WIDTH + x]
      const right = gray[y * DHASH_WIDTH + x + 1]
      if (left > right) hash |= 1n << BigInt(bit)
      bit++
    }
  }
  return hash
}

/** 从 RGBA 像素算 dHash（按 Rec.601 取亮度，忽略 alpha） */
export function dhashFromRgba(rgba: ArrayLike<number>): bigint {
  const gray: number[] = []
  for (let i = 0; i < DHASH_WIDTH * DHASH_HEIGHT; i++) {
    gray.push(0.299 * rgba[i * 4] + 0.587 * rgba[i * 4 + 1] + 0.114 * rgba[i * 4 + 2])
  }
  return dhashFromGray(gray)
}

export function hamming(a: bigint, b: bigint): number {
  let x = a ^ b
  let n = 0
  while (x) {
    x &= x - 1n
    n++
  }
  return n
}

/**
 * 分组（并查集，具备传递性：A≈B、B≈C 则三者同组）
 * 返回每组的下标（升序），只保留 2 张及以上的组，组按首元素下标排序
 */
export function groupSimilar(hashes: ArrayLike<bigint>, threshold = DEFAULT_THRESHOLD): number[][] {
  const n = hashes.length
  const parent = Array.from({ length: n }, (_, i) => i)
  const find = (i: number): number => {
    while (parent[i] !== i) {
      parent[i] = parent[parent[i]]
      i = parent[i]
    }
    return i
  }
  for (let i = 0; i < n; i++) {
    for (let j = i + 1; j < n; j++) {
      if (hamming(hashes[i], hashes[j]) <= threshold) parent[find(i)] = find(j)
    }
  }
  const buckets = new Map<number, number[]>()
  for (let i = 0; i < n; i++) {
    const root = find(i)
    const list = buckets.get(root)
    if (list) list.push(i)
    else buckets.set(root, [i])
  }
  return [...buckets.values()].filter((g) => g.length >= 2).sort((a, b) => a[0] - b[0])
}

export function checkSimilarCount(count: number): string | null {
  if (count < 2) return '至少需要 2 张图片才能比对'
  if (count > SIMILAR_LIMIT) return `图片数量 ${count} 超过上限 ${SIMILAR_LIMIT}`
  return null
}

export function checkThreshold(threshold: number): string | null {
  if (!Number.isInteger(threshold) || threshold < 0 || threshold > 64) return '阈值需为 0–64 的整数'
  return null
}

/* ---- 需要浏览器画布：把图片缩到 9×8 取灰度后算哈希 ---- */

/** 把一张已解码的画布缩到 9×8 并算 dHash（两步缩放，避免大图直接缩到极小丢细节） */
export function dhashFromCanvas(source: CanvasImageSource): bigint {
  const mid = document.createElement('canvas')
  mid.width = DHASH_WIDTH * 8
  mid.height = DHASH_HEIGHT * 8
  const mctx = mid.getContext('2d', { willReadFrequently: true })
  if (!mctx) throw new Error('无法创建画布上下文')
  mctx.imageSmoothingQuality = 'high'
  mctx.drawImage(source, 0, 0, mid.width, mid.height)
  const small = document.createElement('canvas')
  small.width = DHASH_WIDTH
  small.height = DHASH_HEIGHT
  const sctx = small.getContext('2d', { willReadFrequently: true })
  if (!sctx) throw new Error('无法创建画布上下文')
  sctx.imageSmoothingQuality = 'high'
  sctx.drawImage(mid, 0, 0, DHASH_WIDTH, DHASH_HEIGHT)
  return dhashFromRgba(sctx.getImageData(0, 0, DHASH_WIDTH, DHASH_HEIGHT).data)
}
