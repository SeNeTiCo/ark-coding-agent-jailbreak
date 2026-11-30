#pragma once

#include "library/game_entry.hpp"

#include <QObject>
#include <QString>

class ImportService : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    void importPkg(const QString& path);
    void importFolder(const QString& path);

signals:
    void finished(GameEntry entry);
    void failed(QString message);
    void progress(QString message);
};
