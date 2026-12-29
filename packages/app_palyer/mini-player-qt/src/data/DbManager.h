// DbManager：全局 SQLite 连接。
// 对应书中 §06 阶段④ Step 6.1-6.3。
//
// 为什么是单例？
//   QSqlDatabase 每"连接名"维护一个连接，而默认连接可以跨线程使用（Qt 6 已线程安全化）。
//   我们用默认连接名，把它封装在 DbManager::instance() 里保证只 open 一次。
#pragma once

#include <QObject>
#include <QString>
#include <QSqlDatabase>

namespace mp {

class DbManager : public QObject {
    Q_OBJECT
public:
    static DbManager& instance();

    /** 初始化并打开数据库；重复调用安全。返回 true 表示 open 成功。 */
    bool init(const QString& dbFilePath);

    QSqlDatabase database() const;
    QString dbPath() const { return m_path; }
    bool isOpen() const;

private:
    DbManager();
    bool createTables();
    bool applyPragmas();

    QString m_path;
    bool m_opened = false;
};

} // namespace mp
