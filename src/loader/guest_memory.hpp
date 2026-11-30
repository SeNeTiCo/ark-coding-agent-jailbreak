#pragma once
#include <QByteArray>
#include <QtGlobal>
struct GuestSegment { quint64 address; quint32 flags; QByteArray bytes; };
