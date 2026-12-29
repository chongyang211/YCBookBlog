#include "QueueLogic.h"

#include <QRandomGenerator>

namespace mp {

namespace QueueLogic {

int pickNextIndex(int size, int currentIndex, LoopMode mode, bool autoAdvance) {
    if (size <= 0 || currentIndex < 0 || currentIndex >= size) return -1;
    if (autoAdvance && mode == LoopMode::Single) return currentIndex;
    if (mode == LoopMode::Random) {
        if (size == 1) return 0;
        int next = QRandomGenerator::global()->bounded(size - 1);
        if (next >= currentIndex) ++next;   // 跳过当前曲
        return next;
    }
    return (currentIndex + 1) % size;
}

int pickPrevIndex(int size, int currentIndex) {
    if (size <= 0 || currentIndex < 0 || currentIndex >= size) return -1;
    return (currentIndex - 1 + size) % size;
}

int pickAfterRemove(int sizeBefore, int removedIndex, int currentIndex) {
    if (sizeBefore <= 1) return -1;
    if (removedIndex < currentIndex) return currentIndex - 1;
    if (removedIndex > currentIndex) return currentIndex;
    const int sizeAfter = sizeBefore - 1;
    return removedIndex < sizeAfter ? removedIndex : sizeAfter - 1;
}

int indexOf(const QVector<MediaItem>& queue, const QString& id) {
    for (int i = 0; i < queue.size(); ++i)
        if (queue[i].id == id) return i;
    return -1;
}

QVector<MediaItem> moved(const QVector<MediaItem>& queue, int from, int to) {
    if (from < 0 || to < 0 || from >= queue.size() || to >= queue.size() || from == to) return queue;
    QVector<MediaItem> out = queue;
    const MediaItem item = out.takeAt(from);
    out.insert(to, item);
    return out;
}

} // namespace QueueLogic

} // namespace mp
