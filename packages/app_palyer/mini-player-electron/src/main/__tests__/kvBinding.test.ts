// yc_kv / yc_log 的 koffi 绑定：直接加载 resources/native 下的共享库验证字符串、二进制与重开后的持久化
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import koffi from 'koffi';
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { loadYcCommon } from '../../../../../common_abi/bindings/typescript/yc_common';

const LIB = path.resolve(__dirname, '../../../resources/native/libyc_common.dylib');
const hasLib = fs.existsSync(LIB);

describe.skipIf(!hasLib)('yc_kv / yc_log binding', () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'miniplayer-kv-'));
  let yc: ReturnType<typeof loadYcCommon> | undefined;

  const y = () => yc!;
  beforeAll(() => {
    yc = loadYcCommon(koffi, koffi.load(LIB));
  });
  afterAll(() => {
    yc?.logShutdown();
    fs.rmSync(dir, { recursive: true, force: true });
  });

  it('字符串与二进制值 round-trip，重开后仍在', () => {
    const kv = y().kvOpen(path.join(dir, 'store'));
    expect(kv.put('title', '你好')).toBe(true);
    expect(kv.put('cover', new Uint8Array([1, 2, 3]))).toBe(true);
    expect(kv.getString('title')).toBe('你好');
    expect(Array.from(kv.get('cover') ?? [])).toEqual([1, 2, 3]);
    expect(kv.getString('missing')).toBeNull();
    expect(kv.contains('title')).toBe(true);
    expect(kv.count()).toBe(2);
    kv.sync();
    kv.close();

    const again = y().kvOpen(path.join(dir, 'store'));
    expect(again.getString('title')).toBe('你好');
    expect(again.remove('title')).toBe(true);
    expect(again.remove('title')).toBe(false);
    expect(again.count()).toBe(1);
    again.close();
    expect(() => again.getString('x')).toThrow();
  });

  it('同一目录不能重复打开', () => {
    const kv = y().kvOpen(path.join(dir, 'dup'));
    expect(() => y().kvOpen(path.join(dir, 'dup'))).toThrow();
    kv.close();
  });

  it('yc_log 写文件并滚动', () => {
    const logPath = path.join(dir, 'app.log');
    expect(y().logInit({ level: 'info', filePath: logPath, maxFileBytes: 1024, maxFiles: 2 })).toBe(true);
    for (let i = 0; i < 60; ++i) y().logWrite('info', 'test', `line ${i} ${'x'.repeat(40)}`);
    y().logWrite('error', 'test', 'boom');
    y().logFlush();
    const text = fs.readFileSync(logPath, 'utf8');
    expect(text).toContain('boom');
    expect(fs.existsSync(`${logPath}.1`)).toBe(true);
  });
});
