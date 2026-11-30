#pragma once
#include <QByteArray>
#include <QFile>
#include <stdexcept>
namespace binary {
using U = quint64;
inline void require(bool ok, const char* why) { if (!ok) throw std::runtime_error(why); }
inline U le(const QByteArray& b, U p, int n) {
    require(p <= U(b.size()) && U(n) <= U(b.size())-p, "Campo binário truncado");
    U value = 0;
    for (int i=0; i<n; ++i) value |= U(quint8(b[qsizetype(p+i)])) << (8*i);
    return value;
}
inline QByteArray read(QFile& file, U offset, U size) {
    require(size <= 64*1024*1024 && offset <= U(file.size()) && size <= U(file.size())-offset, "Intervalo binário fora do arquivo/limite");
    require(file.seek(qint64(offset)), "Falha no seek binário");
    auto result=file.read(qint64(size));
    require(U(result.size())==size, "Leitura binária incompleta");
    return result;
}
}
