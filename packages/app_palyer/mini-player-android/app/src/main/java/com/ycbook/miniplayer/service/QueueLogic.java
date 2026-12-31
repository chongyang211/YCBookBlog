// service/QueueLogic.java —— 队列推进的纯决策逻辑（对照 shared-contract/queueLogic.ts，2026-12-30 契约）
// 无 Android 依赖，可直接 JUnit（对照 Qt tst_queueLogic / Web queueLogic.test）。
//
// 口径约定（与契约一致）：
//   - 非法下标（空队列 / currentIndex 越界）一律返回 -1（调用方视为"无有效下一首"，不得用作数组下标）
//   - 单曲循环：仅自动续播（autoAdvance=true）停留当前，手动切歌前进（修正 v0.1 的语义分叉）
//   - 随机：取一个不同于当前的下标；在 [0, size-1) 取值后跳过当前下标，保证每个其他项概率相同
package com.ycbook.miniplayer.service;

import java.util.Random;

public final class QueueLogic {

    private QueueLogic() {}

    /**
     * "下一首"的下标。
     *   - 自动续播（一曲播完）且单曲循环：重放当前
     *   - 随机：取一个不同于当前的下标（队列只有一项时就是它自己）
     *   - 其余（顺序 / 手动切歌）：下一个，到尾回到开头
     * 队列为空或 currentIndex 越界返回 -1。
     */
    public static int pickNextIndex(int size, int currentIndex,
                                    PlayerState.PlayMode mode, boolean autoAdvance) {
        return pickNextIndex(size, currentIndex, mode, autoAdvance, new Random());
    }

    /** 同上，Random 可注入以便测试（rand.nextInt(n) 返回 [0, n)） */
    public static int pickNextIndex(int size, int currentIndex,
                                    PlayerState.PlayMode mode, boolean autoAdvance,
                                    Random rand) {
        if (size <= 0) return -1;
        if (currentIndex < 0 || currentIndex >= size) return -1;
        if (autoAdvance && mode == PlayerState.PlayMode.REPEAT_ONE) return currentIndex;
        if (mode == PlayerState.PlayMode.SHUFFLE) {
            if (size == 1) return 0;
            int r = rand.nextInt(size - 1);
            return r >= currentIndex ? r + 1 : r;
        }
        return (currentIndex + 1) % size;
    }

    /** "上一首"的下标（按列表顺序倒退，到头回到末尾）。队列为空或越界返回 -1 */
    public static int pickPrevIndex(int size, int currentIndex) {
        if (size <= 0 || currentIndex < 0 || currentIndex >= size) return -1;
        return (currentIndex - 1 + size) % size;
    }

    /**
     * 从队列移除 removedIndex 后，接替播放的下标（三参契约，对齐 Electron/Qt）。
     *   - 移除的是当前曲之前的项：当前下标前移一位
     *   - 移除的是当前曲之后的项：当前下标不变
     *   - 移除的恰是当前曲：落到原位置上的下一首，已是末尾则落到新的末尾
     * 队列空了返回 -1。
     */
    public static int pickAfterRemove(int sizeBefore, int removedIndex, int currentIndex) {
        if (sizeBefore <= 1) return -1;
        if (removedIndex < currentIndex) return currentIndex - 1;
        if (removedIndex > currentIndex) return currentIndex;
        int sizeAfter = sizeBefore - 1;
        return removedIndex < sizeAfter ? removedIndex : sizeAfter - 1;
    }
}
