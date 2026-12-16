// build-wasm.sh 的生成产物声明（真实文件不入库，运行脚本后出现）
// emcc: -s MODULARIZE=1 -s EXPORT_ES6=1 -s EXPORT_NAME=BoxCore
declare function BoxCore(options?: Record<string, unknown>): Promise<unknown>

export default BoxCore
