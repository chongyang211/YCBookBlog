// service/QueueLogicTest.java —— 队列决策纯函数单测（场景对照 shared-contract queueLogic.test.ts）
package com.ycbook.miniplayer.service;

import static org.junit.Assert.assertEquals;

import com.ycbook.miniplayer.service.PlayerState.PlayMode;

import org.junit.Test;

import java.util.Random;

public class QueueLogicTest {

    // ======== pickNextIndex：顺序模式 ========

    @Test
    public void sequence_autoAdvance_wrapsToEnd() {
        // 末尾自动续播 → 回到开头
        assertEquals(0, QueueLogic.pickNextIndex(3, 2, PlayMode.SEQUENCE, true));
    }

    @Test
    public void sequence_manualNext_advances() {
        assertEquals(1, QueueLogic.pickNextIndex(3, 0, PlayMode.SEQUENCE, false));
        assertEquals(2, QueueLogic.pickNextIndex(3, 1, PlayMode.SEQUENCE, false));
    }

    @Test
    public void sequence_singleItem_wrapsToSelf() {
        assertEquals(0, QueueLogic.pickNextIndex(1, 0, PlayMode.SEQUENCE, true));
        assertEquals(0, QueueLogic.pickNextIndex(1, 0, PlayMode.SEQUENCE, false));
    }

    // ======== pickNextIndex：单曲循环（v0.1 语义分叉的回归点）========

    @Test
    public void repeatOne_autoAdvance_staysOnCurrent() {
        assertEquals(2, QueueLogic.pickNextIndex(3, 2, PlayMode.REPEAT_ONE, true));
    }

    @Test
    public void repeatOne_manualNext_advances() {
        // 修正点：手动切歌必须前进（v0.1 停在当前，与三端口径不一致）
        assertEquals(0, QueueLogic.pickNextIndex(3, 2, PlayMode.REPEAT_ONE, false));
        assertEquals(1, QueueLogic.pickNextIndex(3, 0, PlayMode.REPEAT_ONE, false));
    }

    // ======== pickNextIndex：随机模式 ========

    @Test
    public void shuffle_random_neverReturnsCurrent_andAlwaysValid() {
        // 固定种子跑足够多轮：结果合法且永远 ≠ 当前
        Random rand = new Random(42);
        for (int size = 2; size <= 6; size++) {
            for (int cur = 0; cur < size; cur++) {
                for (int i = 0; i < 500; i++) {
                    int r = QueueLogic.pickNextIndex(size, cur, PlayMode.SHUFFLE, true, rand);
                    if (r < 0 || r >= size || r == cur) {
                        throw new AssertionError(
                                "size=" + size + " cur=" + cur + " got=" + r);
                    }
                }
            }
        }
    }

    @Test
    public void shuffle_singleItem_returnsSelf() {
        assertEquals(0, QueueLogic.pickNextIndex(1, 0, PlayMode.SHUFFLE, true));
    }

    @Test
    public void shuffle_coversAllOthers_eventually() {
        // 队列 [0..3]，当前 1：足够多轮后应覆盖其余所有下标
        Random rand = new Random(7);
        boolean[] seen = new boolean[4];
        for (int i = 0; i < 2000; i++) {
            seen[QueueLogic.pickNextIndex(4, 1, PlayMode.SHUFFLE, false, rand)] = true;
        }
        for (int j = 0; j < 4; j++) {
            if (j != 1 && !seen[j]) throw new AssertionError("missing " + j);
        }
    }

    // ======== pickNextIndex：非法输入 ========

    @Test
    public void nextIndex_invalidInputs_returnMinusOne() {
        assertEquals(-1, QueueLogic.pickNextIndex(0, 0, PlayMode.SEQUENCE, true));
        assertEquals(-1, QueueLogic.pickNextIndex(3, -1, PlayMode.SEQUENCE, true));
        assertEquals(-1, QueueLogic.pickNextIndex(3, 3, PlayMode.SEQUENCE, true));
    }

    // ======== pickPrevIndex ========

    @Test
    public void prevIndex_wrapsFromHeadToTail() {
        assertEquals(2, QueueLogic.pickPrevIndex(3, 0));
        assertEquals(0, QueueLogic.pickPrevIndex(3, 1));
    }

    @Test
    public void prevIndex_invalidInputs_returnMinusOne() {
        assertEquals(-1, QueueLogic.pickPrevIndex(0, 0));
        assertEquals(-1, QueueLogic.pickPrevIndex(3, 5));
    }

    // ======== pickAfterRemove（三参契约）========

    @Test
    public void removeBeforeCurrent_shiftsIndexLeft() {
        // 移除当前之前的项：当前下标前移一位
        assertEquals(1, QueueLogic.pickAfterRemove(4, 0, 2));
        assertEquals(0, QueueLogic.pickAfterRemove(4, 0, 1));
    }

    @Test
    public void removeAfterCurrent_keepsIndex() {
        assertEquals(2, QueueLogic.pickAfterRemove(4, 3, 2));
    }

    @Test
    public void removeCurrent_fallsToNextAtSameSlot() {
        // 移除恰是当前曲：原下一位落到被删槽位上，接替它的下标 = removedIndex
        assertEquals(1, QueueLogic.pickAfterRemove(4, 1, 1));
        assertEquals(0, QueueLogic.pickAfterRemove(3, 0, 0));
    }

    @Test
    public void removeCurrentAtTail_fallsToNewTail() {
        // 末尾的当前曲被移除：落到新的末尾
        assertEquals(2, QueueLogic.pickAfterRemove(4, 3, 3));
    }

    @Test
    public void removeLastRemainingItem_returnsMinusOne() {
        assertEquals(-1, QueueLogic.pickAfterRemove(1, 0, 0));
    }
}
