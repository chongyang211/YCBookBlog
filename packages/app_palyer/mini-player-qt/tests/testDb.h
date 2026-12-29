// 测试共用一个临时目录与数据库连接：DbManager 是进程级单例，init() 只生效一次。
#pragma once

#include <QTemporaryDir>
#include "data/DbManager.h"

inline QTemporaryDir& sharedTestDbDir() {
    static QTemporaryDir dir;
    return dir;
}

inline bool initTestDb() {
    return mp::DbManager::instance().init(sharedTestDbDir().path() + QStringLiteral("/library.db"));
}
