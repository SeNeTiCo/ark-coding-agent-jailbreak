#pragma once

#include <QJsonObject>
#include <QString>

struct GameEntry {
    QString id;
    QString name;
    QString path;
    QString format;
    QString compatibility;
    bool importCompatible = false;
    qint64 sizeBytes = 0;
    int fileCount = 0;
    QString coverPath;

    [[nodiscard]] QJsonObject toJson() const;
    static GameEntry fromJson(const QJsonObject& object);
};
