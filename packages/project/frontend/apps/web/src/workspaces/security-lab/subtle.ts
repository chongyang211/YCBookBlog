// WebCrypto 封装（DEV-8 F3/G4/G5）：非对称密钥生成与导入导出。
// subtle 依赖注入（jsdom 无 WebCrypto，测试用 node:crypto 注入真实实现）。
// 私钥只存内存不落盘（界面注明）。

export interface SubtleLike {
  generateKey(
    algorithm: AlgorithmIdentifier | RsaHashedKeyGenParams | EcKeyGenParams,
    extractable: boolean,
    keyUsages: KeyUsage[],
  ): Promise<CryptoKey | CryptoKeyPair>
  exportKey(
    format: 'jwk' | 'spki' | 'pkcs8' | 'raw',
    key: CryptoKey,
  ): Promise<ArrayBuffer | JsonWebKey>
  importKey(
    format: 'jwk' | 'spki' | 'pkcs8' | 'raw',
    keyData: ArrayBuffer | JsonWebKey,
    algorithm: AlgorithmIdentifier | RsaHashedImportParams | EcKeyImportParams,
    extractable: boolean,
    keyUsages: KeyUsage[],
  ): Promise<CryptoKey>
  digest(
    algorithm: AlgorithmIdentifier,
    data: ArrayBuffer,
  ): Promise<ArrayBuffer>
  sign(
    algorithm: AlgorithmIdentifier | RsaPssParams | EcdsaParams,
    key: CryptoKey,
    data: ArrayBuffer,
  ): Promise<ArrayBuffer>
  verify(
    algorithm: AlgorithmIdentifier | RsaPssParams | EcdsaParams,
    key: CryptoKey,
    signature: ArrayBuffer,
    data: ArrayBuffer,
  ): Promise<boolean>
}

export interface CryptoHost {
  subtle: SubtleLike
}

/* ---- 编码小工具 ---- */

export function pemEncode(label: string, der: Uint8Array): string {
  let b64 = ''
  for (const byte of der) b64 += String.fromCharCode(byte)
  // btoa 对二进制安全（0-255）
  const encoded = btoa(b64)
  const lines = encoded.replace(/(.{64})/g, '$1\n').trimEnd()
  return `-----BEGIN ${label}-----\n${lines}\n-----END ${label}-----`
}

export function pemDecode(pem: string): Uint8Array {
  const body = pem
    .replace(/-----BEGIN [^-]+-----/, '')
    .replace(/-----END [^-]+-----/, '')
    .replace(/\s+/g, '')
  const bin = atob(body)
  const out = new Uint8Array(bin.length)
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i)
  return out
}

export function toHex(buf: ArrayBuffer | Uint8Array): string {
  const bytes = buf instanceof Uint8Array ? buf : new Uint8Array(buf)
  return [...bytes].map((b) => b.toString(16).padStart(2, '0')).join('')
}

export function bytesFromBuffer(buf: ArrayBuffer): Uint8Array {
  return new Uint8Array(buf)
}

/* ---- 指纹：SHA-256(DER) 小写 hex ---- */

export async function fingerprintDer(host: CryptoHost, der: Uint8Array): Promise<string> {
  const digest = await host.subtle.digest('SHA-256', der as unknown as ArrayBuffer)
  return toHex(digest)
}

/* ---- 密钥生成参数 ---- */

export type KeyAlg = 'RSA-OAEP' | 'RSASSA-PKCS1-v1_5' | 'RSA-PSS' | 'ECDSA' | 'Ed25519'

export interface KeyGenOptions {
  alg: KeyAlg
  bits?: 2048 | 3072 | 4096 // RSA
  curve?: 'P-256' | 'P-384' | 'P-521' // ECDSA
}

export interface GeneratedKey {
  algorithm: string
  publicKeyPem: string
  privateKeyPem: string
  fingerprint: string // 公钥 SPKI DER 的 SHA-256 hex
  jwkPublic?: JsonWebKey
}

export async function generateKeyPair(
  host: CryptoHost,
  opts: KeyGenOptions,
): Promise<GeneratedKey> {
  let genParams: RsaHashedKeyGenParams | EcKeyGenParams
  let usages: KeyUsage[]
  if (opts.alg === 'ECDSA' || opts.alg === 'Ed25519') {
    genParams =
      opts.alg === 'ECDSA'
        ? { name: 'ECDSA', namedCurve: opts.curve ?? 'P-256' }
        : ({ name: 'Ed25519' } as EcKeyGenParams)
    usages = ['sign', 'verify']
  } else if (opts.alg === 'RSA-OAEP') {
    genParams = {
      name: 'RSA-OAEP',
      modulusLength: opts.bits ?? 2048,
      publicExponent: new Uint8Array([1, 0, 1]),
      hash: 'SHA-256',
    }
    usages = ['encrypt', 'decrypt']
  } else {
    genParams = {
      name: opts.alg,
      modulusLength: opts.bits ?? 2048,
      publicExponent: new Uint8Array([1, 0, 1]),
      hash: 'SHA-256',
    }
    usages = ['sign', 'verify']
  }
  const pair = (await host.subtle.generateKey(genParams, true, usages)) as CryptoKeyPair
  const spki = bytesFromBuffer(
    (await host.subtle.exportKey('spki', pair.publicKey)) as ArrayBuffer,
  )
  const pkcs8 = bytesFromBuffer(
    (await host.subtle.exportKey('pkcs8', pair.privateKey)) as ArrayBuffer,
  )
  const fingerprint = await fingerprintDer(host, spki)
  let jwkPublic: JsonWebKey | undefined
  try {
    jwkPublic = (await host.subtle.exportKey('jwk', pair.publicKey)) as JsonWebKey
  } catch {
    jwkPublic = undefined
  }
  return {
    algorithm: opts.alg === 'ECDSA' ? `ECDSA ${opts.curve ?? 'P-256'}` : `${opts.alg} ${opts.bits ?? 2048}`,
    publicKeyPem: pemEncode('PUBLIC KEY', spki),
    privateKeyPem: pemEncode('PRIVATE KEY', pkcs8),
    fingerprint,
    jwkPublic,
  }
}

/** 导入 SPKI PEM 公钥（用于指纹展示 / JWT 验签） */
export async function importSpkiPem(
  host: CryptoHost,
  pem: string,
  alg: KeyAlg | 'RSA-OAEP-IMPORT',
  hash: 'SHA-256' | 'SHA-384' | 'SHA-512' = 'SHA-256',
): Promise<CryptoKey> {
  const der = pemDecode(pem)
  if (alg === 'ECDSA') {
    return host.subtle.importKey(
      'spki',
      der as unknown as ArrayBuffer,
      { name: 'ECDSA', namedCurve: 'P-256' },
      false,
      ['verify'],
    )
  }
  if (alg === 'Ed25519') {
    return host.subtle.importKey(
      'spki',
      der as unknown as ArrayBuffer,
      { name: 'Ed25519' } as AlgorithmIdentifier,
      false,
      ['verify'],
    )
  }
  return host.subtle.importKey(
    'spki',
    der as unknown as ArrayBuffer,
    { name: alg === 'RSA-OAEP-IMPORT' ? 'RSA-OAEP' : alg, hash },
    false,
    ['verify'],
  )
}
