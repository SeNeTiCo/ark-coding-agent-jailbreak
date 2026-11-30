#pragma once
#include <QByteArray>
#include <QFile>
#include <QJsonObject>

// Read-only, bounded access to plaintext CNT table entries. No PFS extraction.
QByteArray readPkgExecutable(QFile& file, QJsonObject& evidence, quint64 baseOffset=0,
                             quint64 boundedLength=0, bool requireExecutable=true);
