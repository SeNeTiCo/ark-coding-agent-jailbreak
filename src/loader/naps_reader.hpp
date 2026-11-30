#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <functional>
using LogicalRead=std::function<QByteArray(quint64,quint64)>;
QByteArray readNapsExecutable(const QByteArray& layout,quint64 storedSize,LogicalRead stored,QJsonObject& report);
