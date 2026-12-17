// WebCrypto 封装 + JWT 宿主验签（node:crypto 注入真实实现；jsdom 无 WebCrypto）
import { webcrypto as nodeCrypto } from 'node:crypto'
import { describe, expect, it } from 'vitest'
import {
  fingerprintDer,
  generateKeyPair,
  pemDecode,
  pemEncode,
  toHex,
  type CryptoHost,
} from '../../src/workspaces/security-lab/subtle'
import {
  b64urlToBytes,
  decodeJwtParts,
  verifyJwt,
} from '../../src/workspaces/security-lab/jwt.host'

const host: CryptoHost = { subtle: nodeCrypto.subtle as unknown as CryptoHost['subtle'] }

describe('pem 编解码', () => {
  it('往返一致', () => {
    const der = new Uint8Array([0x30, 0x03, 0x02, 0x01, 0x05])
    const pem = pemEncode('PUBLIC KEY', der)
    expect(pem.startsWith('-----BEGIN PUBLIC KEY-----')).toBe(true)
    expect(pem.endsWith('-----END PUBLIC KEY-----')).toBe(true)
    expect([...pemDecode(pem)]).toEqual([...der])
  })
})

describe('generateKeyPair', () => {
  it('RSA 2048：SPKI/PKCS#8 PEM + 指纹', async () => {
    const k = await generateKeyPair(host, { alg: 'RSASSA-PKCS1-v1_5', bits: 2048 })
    expect(k.publicKeyPem).toContain('-----BEGIN PUBLIC KEY-----')
    expect(k.privateKeyPem).toContain('-----BEGIN PRIVATE KEY-----')
    expect(k.fingerprint).toMatch(/^[0-9a-f]{64}$/)
  }, 30000)

  it('ECDSA P-256', async () => {
    const k = await generateKeyPair(host, { alg: 'ECDSA', curve: 'P-256' })
    expect(k.algorithm).toBe('ECDSA P-256')
    expect(k.fingerprint).toMatch(/^[0-9a-f]{64}$/)
  })
})

describe('fingerprintDer', () => {
  it('与 node:crypto createHash 一致', async () => {
    const { createHash } = await import('node:crypto')
    const der = new Uint8Array([1, 2, 3, 4, 5])
    const expected = createHash('sha256').update(der).digest('hex')
    expect(await fingerprintDer(host, der)).toBe(expected)
    expect(toHex(der)).toBe('0102030405')
  })
})

describe('b64urlToBytes / decodeJwtParts', () => {
  it('base64url 解码', () => {
    // 'YWJj' = 'abc'；URL-safe '-_' 与 '+/' 等价
    expect(new TextDecoder().decode(b64urlToBytes('YWJj'))).toBe('abc')
    expect(b64urlToBytes('YQ')).toEqual(new Uint8Array([0x61]))
  })

  it('非法长度抛错', () => {
    expect(() => b64urlToBytes('Y')).toThrow('长度非法')
    expect(() => b64urlToBytes('a$b')).toThrow('非法')
  })

  it('非三段 token 抛错', () => {
    expect(() => decodeJwtParts('a.b')).toThrow('3 段')
  })
})

describe('verifyJwt（RS256 真实验签）', () => {
  it('合法签名通过，篡改后失败', async () => {
    const { subtle } = nodeCrypto
    const pair = (await subtle.generateKey(
      { name: 'RSASSA-PKCS1-v1_5', modulusLength: 2048, publicExponent: new Uint8Array([1, 0, 1]), hash: 'SHA-256' },
      true,
      ['sign', 'verify'],
    )) as CryptoKeyPair
    const b64url = (bytes: Uint8Array): string => {
      let s = ''
      for (const b of bytes) s += String.fromCharCode(b)
      return btoa(s).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '')
    }
    const enc = new TextEncoder()
    const header = b64url(enc.encode(JSON.stringify({ alg: 'RS256', typ: 'JWT' })))
    const payload = b64url(enc.encode(JSON.stringify({ sub: 'box', exp: 9999999999 })))
    const sig = new Uint8Array(
      await subtle.sign('RSASSA-PKCS1-v1_5', pair.privateKey, enc.encode(`${header}.${payload}`)),
    )
    const token = `${header}.${payload}.${b64url(sig)}`

    const spki = (await subtle.exportKey('spki', pair.publicKey)) as ArrayBuffer
    const publicKeyPem = pemEncode('PUBLIC KEY', new Uint8Array(spki))

    const ok = await verifyJwt(host, token, publicKeyPem)
    expect(ok.valid).toBe(true)
    expect(ok.alg).toBe('RS256')
    expect(ok.payload).toMatchObject({ sub: 'box' })

    // 篡改 payload（保留原签名）
    const evilPayload = b64url(enc.encode(JSON.stringify({ sub: 'hacker', exp: 9999999999 })))
    const evil = `${header}.${evilPayload}.${b64url(sig)}`
    const bad = await verifyJwt(host, evil, publicKeyPem)
    expect(bad.valid).toBe(false)
  }, 30000)

  it('不支持的算法明确报错', async () => {
    const b64url = (s: string): string => btoa(s).replace(/=+$/, '')
    const token = `${b64url('{"alg":"HS256"}')}.${b64url('{"b":2}')}.zzz`
    const r = await verifyJwt(host, token, '')
    expect(r.valid).toBe(false)
    expect(r.error).toContain('HS256')
  })
})
