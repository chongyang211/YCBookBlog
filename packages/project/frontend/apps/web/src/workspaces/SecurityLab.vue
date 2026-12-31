<script setup lang="ts">
// security-lab —— 安全工作台（DEV-8 F3）：对称 / KDF / 密钥·证书 / 非对称 / JWT 五区
// 对称区算法下拉：AES（security.aes）/ DES、3DES、RC4（security.legacy）/ SM4（security.sm）（DEV-30）
// WebCrypto 区（非对称 / JWT 验签）在宿主执行；私钥只存内存，刷新即清。
import { computed, reactive, ref, shallowRef, watch } from 'vue'
import { Button, EmptyState, ErrorPanel, Input, StatusBadge, Switch, Tabs } from 'box-ui'
import { getBox } from '../box/loader'
import { getCapabilityState } from '../capabilities'
import {
  generateKeyPair,
  fingerprintDer,
  pemDecode,
  type GeneratedKey,
  type KeyAlg,
} from './security-lab/subtle'
import { verifyJwt } from './security-lab/jwt.host'

const props = defineProps<{
  module: import('box-bridge').BoxModule
  platform?: string
  runnable?: boolean
}>()

type Section = 'aes' | 'kdf' | 'keyinfo' | 'asym' | 'jwt'

const SECTIONS: Array<{ id: Section; label: string; moduleId?: string }> = [
  { id: 'aes', label: '对称加解密', moduleId: 'security.aes' },
  { id: 'kdf', label: '口令派生', moduleId: 'security.kdf' },
  { id: 'keyinfo', label: '密钥 / 证书', moduleId: 'security.key.info' },
  { id: 'asym', label: '非对称（WebCrypto）' },
  { id: 'jwt', label: 'JWT 验签', moduleId: 'devtools.jwt' },
]

const section = ref<Section>(
  (SECTIONS.find((s) => s.moduleId === props.module.id)?.id ?? 'aes') as Section,
)
/** box-ui Tabs 的 items 与 v-model 桥（保持 Section 类型约束；spec-0-project-ux-polish FR-2） */
const sectionItems = SECTIONS.map((s) => ({ value: s.id, label: s.label }))
const sectionModel = computed({
  get: () => section.value as string,
  set: (v: string) => { section.value = v as Section },
})
const busy = ref(false)
const err = ref('')
const result = shallowRef<unknown>(null)
const webcryptoOk = computed(
  () =>
    typeof crypto !== 'undefined' &&
    typeof crypto.subtle !== 'undefined' &&
    getCapabilityState('webcrypto') !== 'unavailable',
)

async function invokeModule(moduleId: string, request: Record<string, unknown>): Promise<unknown> {
  return Promise.resolve(getBox().then((b) => b.invoke(moduleId, request)))
}

const textResult = computed(() => {
  const r = result.value as { text?: unknown } | null
  return typeof r?.text === 'string' ? r.text : null
})

/* ---- 对称（security.aes / security.legacy / security.sm） ---- */
type SymAlgo = 'aes' | 'des' | '3des' | 'rc4' | 'sm4'
// 从 security.legacy / security.sm 直链进入时预选对应算法
const symAlgo = ref<SymAlgo>(
  props.module.id === 'security.sm'
    ? 'sm4'
    : props.module.id === 'security.legacy'
      ? 'des'
      : 'aes',
)
const isLegacy = computed(() => symAlgo.value === 'des' || symAlgo.value === '3des' || symAlgo.value === 'rc4')
const isStream = computed(() => symAlgo.value === 'rc4')
const aes = reactive({
  text: '',
  key: '',
  op: 'encrypt',
  format: props.module.id === 'security.sm' ? 'openssl' : 'cryptojs',
  mode: 'cbc',
  bits: 128,
  padding: 'pkcs7',
  iv: '',
  salt: '',
  tag: '',
  aad: '',
  combined: false,
})
// 口令信封的格式名：AES / 旧算法沿用 CryptoJS；SM4 的口令信封与 openssl enc -md md5 互通
const envelopeFormat = computed(() => (symAlgo.value === 'sm4' ? 'openssl' : 'cryptojs'))
// 切换算法时把不适用的模式 / 格式收敛到合法值
watch(symAlgo, (a) => {
  if (a !== 'aes' && (aes.mode === 'ctr' || aes.mode === 'gcm')) aes.mode = 'cbc'
  if (aes.format !== 'raw') aes.format = envelopeFormat.value
})
const aesErr = ref('')
// 模块响应里的安全提示（如「DES 已不安全，仅用于兼容历史数据」）
const symWarning = computed(() => {
  const v = (result.value as Record<string, unknown> | null)?.warning
  return typeof v === 'string' ? v : ''
})
async function runAes(): Promise<void> {
  aesErr.value = ''
  err.value = ''
  result.value = null
  if (!aes.text || !aes.key) {
    aesErr.value = 'text 与 key 不能为空'
    return
  }
  busy.value = true
  try {
    const req: Record<string, unknown> = {
      text: aes.text,
      key: aes.key,
      op: aes.op,
      format: aes.format,
      mode: aes.mode,
      padding: aes.padding,
    }
    let moduleId = 'security.aes'
    if (symAlgo.value === 'sm4') {
      moduleId = 'security.sm'
    } else if (isLegacy.value) {
      moduleId = 'security.legacy'
      req.algo = symAlgo.value
    } else {
      req.combined = aes.combined
      if (aes.format === 'raw') req.bits = aes.bits
      if (aes.tag && aes.op === 'decrypt' && aes.mode === 'gcm') req.tag = aes.tag
      if (aes.aad && aes.mode === 'gcm') req.aad = aes.aad
    }
    if (aes.iv && aes.mode !== 'ecb' && !isStream.value) req.iv = aes.iv
    if (aes.salt && aes.op === 'encrypt' && aes.format !== 'raw') req.salt = aes.salt
    result.value = await invokeModule(moduleId, req)
  } catch (e: unknown) {
    aesErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

/* ---- KDF（security.kdf） ---- */
const kdf = reactive({ pass: '', salt: '', iterations: '100000', dkLen: '32', format: 'hex' })
const kdfErr = ref('')
async function runKdf(): Promise<void> {
  kdfErr.value = ''
  result.value = null
  if (!kdf.pass) {
    kdfErr.value = 'pass 不能为空'
    return
  }
  busy.value = true
  try {
    result.value = await invokeModule('security.kdf', {
      pass: kdf.pass,
      salt: kdf.salt,
      iterations: Number(kdf.iterations),
      dk_len: Number(kdf.dkLen),
      format: kdf.format,
    })
  } catch (e: unknown) {
    kdfErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

/* ---- 密钥 / 证书（security.key.info） ---- */
const keyinfoText = ref('')
const keyinfoErr = ref('')
async function runKeyinfo(): Promise<void> {
  keyinfoErr.value = ''
  result.value = null
  if (!keyinfoText.value.trim()) {
    keyinfoErr.value = '请粘贴 PEM 或 hex DER'
    return
  }
  busy.value = true
  try {
    result.value = await invokeModule('security.key.info', { text: keyinfoText.value })
  } catch (e: unknown) {
    keyinfoErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}

/* ---- 非对称（WebCrypto） ---- */
const asym = reactive({
  alg: 'RSASSA-PKCS1-v1_5' as KeyAlg,
  bits: 2048 as 2048 | 3072 | 4096,
  curve: 'P-256' as 'P-256' | 'P-384' | 'P-521',
  importPem: '',
})
const asymErr = ref('')
const asymResult = shallowRef<GeneratedKey | null>(null)
const importedFp = ref('')
async function runKeygen(): Promise<void> {
  asymErr.value = ''
  importedFp.value = ''
  if (!webcryptoOk.value) {
    asymErr.value = '当前环境无 WebCrypto（crypto.subtle），密钥生成不可用'
    return
  }
  busy.value = true
  try {
    asymResult.value = await generateKeyPair({ subtle: crypto.subtle }, {
      alg: asym.alg,
      bits: asym.alg.startsWith('RSA') ? asym.bits : undefined,
      curve: asym.alg === 'ECDSA' ? asym.curve : undefined,
    })
  } catch (e: unknown) {
    asymErr.value = e instanceof Error ? e.message : String(e)
    asymResult.value = null
  } finally {
    busy.value = false
  }
}
async function runImportFp(): Promise<void> {
  asymErr.value = ''
  importedFp.value = ''
  if (!webcryptoOk.value) {
    asymErr.value = '当前环境无 WebCrypto（crypto.subtle）'
    return
  }
  try {
    importedFp.value = await fingerprintDer({ subtle: crypto.subtle }, pemDecode(asym.importPem))
  } catch (e: unknown) {
    asymErr.value = e instanceof Error ? e.message : String(e)
  }
}

/* ---- JWT（devtools.jwt 解码 + WebCrypto 验签） ---- */
const jwt = reactive({ token: '', publicKeyPem: '' })
const jwtErr = ref('')
const jwtVerifyResult = shallowRef<Awaited<ReturnType<typeof verifyJwt>> | null>(null)
const jwtDecoded = computed(() => {
  if (jwtVerifyResult.value?.payload) return jwtVerifyResult.value.payload
  return null
})
async function runJwtVerify(): Promise<void> {
  jwtErr.value = ''
  jwtVerifyResult.value = null
  result.value = null
  if (!jwt.token.trim()) {
    jwtErr.value = '请粘贴 JWT'
    return
  }
  busy.value = true
  try {
    const host = { subtle: crypto.subtle }
    jwtVerifyResult.value = await verifyJwt(host, jwt.token.trim(), jwt.publicKeyPem)
  } catch (e: unknown) {
    jwtErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}
async function runJwtDecode(): Promise<void> {
  jwtErr.value = ''
  jwtVerifyResult.value = null
  result.value = null
  busy.value = true
  try {
    result.value = await invokeModule('devtools.jwt', { token: jwt.token.trim() })
  } catch (e: unknown) {
    jwtErr.value = e instanceof Error ? e.message : String(e)
  } finally {
    busy.value = false
  }
}
</script>

<template>
  <div class="lab">
    <div class="toolbar">
      <Tabs v-model="sectionModel" :items="sectionItems" />
    </div>

    <p v-if="busy" class="muted">执行中…</p>
    <ErrorPanel v-if="err" :title="err" />

    <!-- 对称 -->
    <div v-if="section === 'aes'" class="section">
      <p class="muted note">
        口令信封与 CryptoJS（SM4 为 openssl）互通；raw 为显式 hex 密钥与 IV。
      </p>
      <div class="opts">
        <label class="opt">算法
          <select v-model="symAlgo" class="mini-select">
            <option value="aes">AES</option>
            <option value="des">DES（不安全）</option>
            <option value="3des">3DES（不安全）</option>
            <option value="rc4">RC4（不安全）</option>
            <option value="sm4">SM4（国密）</option>
          </select>
        </label>
        <StatusBadge v-if="isLegacy" tone="danger">不安全，仅用于兼容历史数据</StatusBadge>
      </div>
      <label class="field">
        文本
        <textarea v-model="aes.text" rows="4" class="ta mono" />
      </label>
      <label class="field">
        密钥 / 口令
        <Input
          v-model="aes.key"
          :placeholder="aes.format === 'raw' ? 'hex 密钥' : '口令'"
        />
      </label>
      <div class="opts">
        <label class="opt">方向
          <select v-model="aes.op" class="mini-select">
            <option value="encrypt">encrypt</option>
            <option value="decrypt">decrypt</option>
          </select>
        </label>
        <label class="opt">格式
          <select v-model="aes.format" class="mini-select">
            <option :value="envelopeFormat">{{ envelopeFormat }}</option>
            <option value="raw">raw</option>
          </select>
        </label>
        <label v-if="!isStream" class="opt">模式
          <select v-model="aes.mode" class="mini-select">
            <option value="cbc">cbc</option>
            <option v-if="symAlgo === 'aes'" value="ctr">ctr</option>
            <option value="ecb">ecb（不安全）</option>
            <option v-if="symAlgo === 'aes'" value="gcm">gcm</option>
          </select>
        </label>
        <label v-if="symAlgo === 'aes' && aes.format === 'raw'" class="opt">位数
          <select v-model.number="aes.bits" class="mini-select">
            <option :value="128">128</option>
            <option :value="192">192</option>
            <option :value="256">256</option>
          </select>
        </label>
        <label v-if="!isStream && (aes.mode === 'cbc' || aes.mode === 'ecb')" class="opt">填充
          <select v-model="aes.padding" class="mini-select">
            <option value="pkcs7">pkcs7</option>
            <option value="none">none</option>
          </select>
        </label>
        <label v-if="symAlgo === 'aes' && aes.mode === 'gcm' && aes.format === 'raw'" class="opt">
          combined（单串）
          <Switch v-model="aes.combined" />
        </label>
      </div>
      <div class="opts">
        <label v-if="!isStream" class="opt grow">IV / nonce（hex）
          <Input
            v-model="aes.iv"
            :placeholder="aes.mode === 'gcm' ? 'GCM 24 hex' : 'CBC 16 或 32 hex；留空由界面注入熵'"
          />
        </label>
        <label v-if="aes.format !== 'raw' && aes.op === 'encrypt'" class="opt grow">盐（16 hex）
          <Input v-model="aes.salt" placeholder="留空由界面注入熵" />
        </label>
        <label v-if="aes.mode === 'gcm'" class="opt grow">tag（base64，解密分离字段）
          <Input v-model="aes.tag" />
        </label>
        <label v-if="aes.mode === 'gcm'" class="opt grow">AAD
          <Input v-model="aes.aad" />
        </label>
      </div>
      <ErrorPanel v-if="aesErr" :title="aesErr" />
      <Button variant="primary" :disabled="busy" @click="runAes">执行</Button>
      <pre v-if="textResult !== null" class="result mono">{{ textResult }}</pre>
      <pre v-else-if="result" class="result mono">{{ JSON.stringify(result, null, 2) }}</pre>
      <p v-if="textResult !== null && symWarning" class="muted note">{{ symWarning }}</p>
    </div>

    <!-- KDF -->
    <div v-else-if="section === 'kdf'" class="section">
      <p class="muted note">PBKDF2-HMAC-SHA256（RFC 8018）；iterations 上限 10,000,000，dk_len ≤ 512。</p>
      <label class="field">口令
        <Input v-model="kdf.pass" type="password" />
      </label>
      <label class="field">盐
        <Input v-model="kdf.salt" placeholder="任意长度，建议 ≥ 8 字节" />
      </label>
      <div class="opts">
        <label class="opt">迭代次数
          <Input v-model="kdf.iterations" class="w-16" />
        </label>
        <label class="opt">派生长度（字节）
          <Input v-model="kdf.dkLen" class="w-16" />
        </label>
        <label class="opt">输出格式
          <select v-model="kdf.format" class="mini-select">
            <option value="hex">hex</option>
            <option value="base64">base64</option>
          </select>
        </label>
      </div>
      <ErrorPanel v-if="kdfErr" :title="kdfErr" />
      <Button variant="primary" :disabled="busy" @click="runKdf">派生</Button>
      <pre v-if="textResult !== null" class="result mono">{{ textResult }}</pre>
    </div>

    <!-- 密钥 / 证书 -->
    <div v-else-if="section === 'keyinfo'" class="section">
      <p class="muted note">
        解析 X.509 证书 / PKCS#1 / PKCS#8 / SPKI / SEC1：字段 + SHA-256 指纹。未知 OID
        原样展示。
      </p>
      <label class="field">
        PEM / hex DER
        <textarea v-model="keyinfoText" rows="8" class="ta mono" placeholder="-----BEGIN CERTIFICATE-----" />
      </label>
      <ErrorPanel v-if="keyinfoErr" :title="keyinfoErr" />
      <Button variant="primary" :disabled="busy" @click="runKeyinfo">解析</Button>
      <pre v-if="result" class="result mono">{{ JSON.stringify(result, null, 2) }}</pre>
    </div>

    <!-- 非对称 -->
    <div v-else-if="section === 'asym'" class="section">
      <div class="opt">
        <StatusBadge :tone="webcryptoOk ? 'success' : 'danger'">
          {{ webcryptoOk ? 'WebCrypto 可用' : 'WebCrypto 不可用' }}
        </StatusBadge>
        <span class="muted note">私钥只存内存，刷新即清，不会写入任何存储。</span>
      </div>
      <div class="opts">
        <label class="opt">算法
          <select v-model="asym.alg" class="mini-select">
            <option value="RSASSA-PKCS1-v1_5">RSASSA-PKCS1-v1_5（签名）</option>
            <option value="RSA-OAEP">RSA-OAEP（加密）</option>
            <option value="RSA-PSS">RSA-PSS（签名）</option>
            <option value="ECDSA">ECDSA</option>
            <option value="Ed25519">Ed25519（探测支持）</option>
          </select>
        </label>
        <label v-if="asym.alg.startsWith('RSA')" class="opt">位数
          <select v-model.number="asym.bits" class="mini-select">
            <option :value="2048">2048</option>
            <option :value="3072">3072</option>
            <option :value="4096">4096</option>
          </select>
        </label>
        <label v-if="asym.alg === 'ECDSA'" class="opt">曲线
          <select v-model="asym.curve" class="mini-select">
            <option value="P-256">P-256</option>
            <option value="P-384">P-384</option>
            <option value="P-521">P-521</option>
          </select>
        </label>
      </div>
      <Button variant="primary" :disabled="busy" @click="runKeygen">生成密钥对</Button>
      <ErrorPanel v-if="asymErr" :title="asymErr" />
      <template v-if="asymResult">
        <StatusBadge tone="info">{{ asymResult.algorithm }}</StatusBadge>
        <label class="field">公钥（SPKI PEM）
          <textarea :value="asymResult.publicKeyPem" rows="6" readonly class="ta mono" />
        </label>
        <label class="field">私钥（PKCS#8 PEM，仅内存）
          <textarea :value="asymResult.privateKeyPem" rows="6" readonly class="ta mono" />
        </label>
        <p class="mono fp">公钥指纹（SHA-256）：{{ asymResult.fingerprint }}</p>
      </template>
      <label class="field">导入公钥 PEM 算指纹
        <textarea v-model="asym.importPem" rows="4" class="ta mono" placeholder="-----BEGIN PUBLIC KEY-----" />
      </label>
      <Button variant="ghost" :disabled="busy || !asym.importPem" @click="runImportFp">计算指纹</Button>
      <p v-if="importedFp" class="mono fp">{{ importedFp }}</p>
    </div>

    <!-- JWT -->
    <div v-else-if="section === 'jwt'" class="section">
      <p class="muted note">
        「解码」走核心 devtools.jwt（exp/iat/nbf 可读化）；「验签」走宿主
        WebCrypto（RS/ES 系，公钥 SPKI PEM 只存内存）。
      </p>
      <label class="field">JWT
        <textarea v-model="jwt.token" rows="5" class="ta mono" placeholder="header.payload.signature" />
      </label>
      <label class="field">公钥 SPKI PEM（验签用）
        <textarea v-model="jwt.publicKeyPem" rows="5" class="ta mono" />
      </label>
      <div class="opts">
        <Button variant="primary" :disabled="busy" @click="runJwtVerify">验签（RS/ES）</Button>
        <Button variant="ghost" :disabled="busy" @click="runJwtDecode">仅解码</Button>
      </div>
      <template v-if="jwtVerifyResult">
        <StatusBadge :tone="jwtVerifyResult.valid ? 'success' : 'danger'">
          {{ jwtVerifyResult.valid ? `验签通过（${jwtVerifyResult.alg}）` : '验签失败' }}
        </StatusBadge>
        <p v-if="jwtVerifyResult.error" class="step-error">{{ jwtVerifyResult.error }}</p>
        <pre v-if="jwtDecoded" class="result mono">{{ JSON.stringify(jwtDecoded, null, 2) }}</pre>
      </template>
      <pre v-else-if="result" class="result mono">{{ JSON.stringify(result, null, 2) }}</pre>
    </div>

    <EmptyState v-else title="选择分区。" />
  </div>
</template>

<style scoped>
.lab {
  display: flex;
  flex-direction: column;
  gap: var(--space-4);
}
.toolbar .ops {
  display: flex;
  gap: var(--space-1);
  flex-wrap: wrap;
}
.section {
  display: flex;
  flex-direction: column;
  gap: var(--space-3);
}
.note {
  font-size: 12px;
  margin: 0;
}
.field {
  display: flex;
  flex-direction: column;
  gap: var(--space-1);
  font-size: 12px;
  color: var(--text-muted);
}
.opts {
  display: flex;
  gap: var(--space-4);
  flex-wrap: wrap;
  align-items: center;
}
.opt {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 12px;
  color: var(--text-muted);
}
.opt.grow {
  flex: 1;
  min-width: 220px;
  flex-direction: column;
  align-items: flex-start;
}
.mini-select {
  font-size: 12px;
  padding: 4px 6px;
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--surface);
  color: var(--text);
}
.ta {
  width: 100%;
  padding: var(--space-2);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--surface);
  color: var(--text);
  font-size: 12px;
  resize: vertical;
}
.mono {
  font-family: var(--font-mono, monospace);
}
.result {
  margin: 0;
  padding: var(--space-3);
  border: 1px solid var(--border);
  border-radius: var(--radius-sm);
  background: var(--surface);
  font-size: 12px;
  white-space: pre-wrap;
  word-break: break-all;
  max-height: 320px;
  overflow: auto;
}
.fp {
  font-size: 12px;
  word-break: break-all;
}
.step-error {
  font-size: 12px;
  color: var(--danger, #f04438);
}
</style>
