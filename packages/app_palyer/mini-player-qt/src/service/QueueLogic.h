// QueueLogic：队列推进的纯函数决策（无 Qt 控件依赖，便于 QtTest 覆盖）。
// 与 Web 端 src/service/queueLogic.ts 的 pickNextIndex / pickPrevIndex / pickAfterRemove 同构。
#pragma once

#include <QString>
#include <QVector>

#include "types/MediaItem.h"

namespace mp {

namespace QueueLogic {

/**
 * 决定"下一首"在队列中的下标。
 *   - 单曲循环且是自动切歌（播放结束）：停在原曲
 *   - 随机：在 [0,size) 内随机，队列多于 1 项时不会抽到当前曲
 *   - 顺序：下标 +1，到末尾回到 0（列表循环）
 * 返回 -1 表示队列为空或当前下标非法。
 */
int pickNextIndex(int size, int currentIndex, LoopMode mode, bool autoAdvance);

/** "上一首"：下标 -1，到开头回到末尾。返回 -1 表示队列非法。 */
int pickPrevIndex(int size, int currentIndex);

/**
 * 移除下标 removed 之后，原本的当前曲应该落到哪里。
 *   - 移除的在当前曲之前：当前曲下标减 1
 *   - 移除的是当前曲：取原位置上的下一首（已是末尾则取新的末尾）
 * 返回 -1 表示移除后队列为空。
 */
int pickAfterRemove(int sizeBefore, int removedIndex, int currentIndex);

/** 按 id 在队列中查找下标，找不到返回 -1。 */
int indexOf(const QVector<MediaItem>& queue, const QString& id);

/** 把 from 位置的元素移动到 to（to 按移动后的位置计）。越界时原样返回。 */
QVector<MediaItem> moved(const QVector<MediaItem>& queue, int from, int to);

} // namespace QueueLogic

} // namespace mp
