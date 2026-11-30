#pragma once
#include <QFile>
#include <QJsonObject>
QByteArray readDataFirstPfs(QFile& file,quint64 base,quint64 size,quint64 superblock,QJsonObject& report);
