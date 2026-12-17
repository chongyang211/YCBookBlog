// JWT 宿主验签（DEV-8 F3/G6）：RS256/384/512、ES256/384/512（核心 devtools.jwt 不改）。
// 私钥不参与；公钥 SPKI PEM 只存内存。
import type { CryptoHost, SubtleLike } from './subtle'
import { pemDecode } from './subtle'

export const JWT_VERIFY_ALGS = ['RS256', 'RS384', 'RS512', 'ES256', 'ES384', 'ES512'] as const
export type JwtVerifyAlg = (typeof JWT_VERIFY_ALGS)[number]

export interface JwtParts {
  header: Record<string, unknown>
  payload: Record<string, unknown>
  signatureBytes: Uint8Array
  signingInput: Uint8Array
}

/** base64url → 字节（纯 JS，无 atob 依赖） */
export function b64urlToBytes(s: string): Uint8Array {
  const k_tab =
    'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_'
  const std = k_tab.slice(0, 62) + '+/'
  const normalized = s.replace(/-/g, '+').replace(/_/g, '/').replace(/=+$/, '')
  if (normalized.length % 4 === 1) throw new Error('JWT base64url 长度非法')
  const out: number[] = []
  let buf = 0
  let bits = 0
  for (const c of normalized) {
    const v = std.indexOf(c)
    if (v < 0) throw new Error(`JWT 含非法 base64url 字符 '${c}'`)
    buf = (buf << 6) | v
    bits += 6
    if (bits >= 8) {
      bits -= 8
      out.push((buf >> bits) & 0xff)
    }
  }
  return new Uint8Array(out)
}

/** 解码 JWT 三段（不验签）；结构非法抛错 */
export function decodeJwtParts(token: string): JwtParts {
  const parts = token.trim().split('.')
  if (parts.length !== 3) {
    throw new Error(`JWT 应为 3 段（header.payload.signature），实际 ${parts.length} 段`)
  }
  const header = JSON.parse(new TextDecoder().decode(b64urlToBytes(parts[0]))) as Record<
    string,
    unknown
  >
  const payload = JSON.parse(new TextDecoder().decode(b64urlToBytes(parts[1]))) as Record<
    string,
    unknown
  >
  const signatureBytes = b64urlToBytes(parts[2])
  const signingInput = new TextEncoder().encode(`${parts[0]}.${parts[1]}`)
  return { header, payload, signatureBytes, signingInput }
}

const RS_HASH: Record<string, 'SHA-256' | 'SHA-384' | 'SHA-512'> = {
  RS256: 'SHA-256',
  RS384: 'SHA-384',
  RS512: 'SHA-512',
}

export interface JwtVerifyResult {
  valid: boolean
  alg?: string
  error?: string
  header?: Record<string, unknown>
  payload?: Record<string, unknown>
}

/** JWT 验签：token + 公钥 SPKI PEM。验签失败返回 {valid:false, error}。 */
export async function verifyJwt(
  host: CryptoHost,
  token: string,
  publicKeyPem: string,
): Promise<JwtVerifyResult> {
  let parts: JwtParts
  try {
    parts = decodeJwtParts(token)
  } catch (e) {
    return { valid: false, error: e instanceof Error ? e.message : String(e) }
  }
  const alg = parts.header.alg
  if (typeof alg !== 'string' || !(JWT_VERIFY_ALGS as readonly string[]).includes(alg)) {
    return {
      valid: false,
      header: parts.header,
      payload: parts.payload,
      error: `不支持的验签算法 '${String(alg)}'（支持：${JWT_VERIFY_ALGS.join(' / ')}）`,
    }
  }
  const der = pemDecode(publicKeyPem)
  try {
    let key: CryptoKey
    let verifyParams: AlgorithmIdentifier | EcdsaParams
    if (alg.startsWith('RS')) {
      key = await host.subtle.importKey(
        'spki',
        der as unknown as ArrayBuffer,
        { name: 'RSASSA-PKCS1-v1_5', hash: RS_HASH[alg] },
        false,
        ['verify'],
      )
      verifyParams = 'RSASSA-PKCS1-v1_5'
    } else {
      const hash = RS_HASH[alg.replace('ES', 'RS')]
      key = await host.subtle.importKey(
        'spki',
        der as unknown as ArrayBuffer,
        { name: 'ECDSA', namedCurve: alg === 'ES256' ? 'P-256' : alg === 'ES384' ? 'P-384' : 'P-521' },
        false,
        ['verify'],
      )
      verifyParams = { name: 'ECDSA', hash }
    }
    const ok = await host.subtle.verify(
      verifyParams,
      key,
      parts.signatureBytes as unknown as ArrayBuffer,
      parts.signingInput as unknown as ArrayBuffer,
    )
    return { valid: ok, alg, header: parts.header, payload: parts.payload }
  } catch (e) {
    return {
      valid: false,
      header: parts.header,
      payload: parts.payload,
      error: e instanceof Error ? e.message : String(e),
    }
  }
}

export type { SubtleLike }
