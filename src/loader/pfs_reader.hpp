#pragma once
#include <QFile>
#include <QJsonObject>
QByteArray readPfsExecutable(QFile& file, quint64 offset, quint64 length, QJsonObject& evidence);
