#include "loader/pkg_reader.hpp"
#include <QCryptographicHash>
#include <QJsonArray>
#include <QFileInfo>
#include <QJsonDocument>
#include <stdexcept>
#include <vector>

namespace {
using U = quint64;
void check(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}
U big32(const QByteArray& data, qsizetype offset) {
    check(offset >= 0 && offset <= data.size() - 4, "Campo PKG truncado");
    U value = 0;
    for (int b = 0; b < 4; ++b) value = value * 256 + quint8(data[offset + b]);
    return value;
}
QByteArray readRange(QFile& file, U offset, U size) {
    check(size <= 64 * 1024 * 1024 && offset <= U(file.size()) && size <= U(file.size()) - offset,
          "Entrada PKG fora do arquivo ou acima do limite de leitura");
    check(file.seek(qint64(offset)), "Falha ao posicionar leitura do PKG");
    const auto result = file.read(qint64(size));
    check(U(result.size()) == size, "Leitura PKG incompleta");
    return result;
}
struct Entry { U id, name, flags1, flags2, offset, size; };
}

QByteArray readPkgExecutable(QFile& file, QJsonObject& report, quint64 baseOffset, quint64 boundedLength, bool requireExecutable) {
    check(baseOffset<=U(file.size()),"Container CNT fora do arquivo");
    const U length=boundedLength?boundedLength:U(file.size())-baseOffset;
    check(length<=U(file.size())-baseOffset,"Container CNT truncado");
    auto range=[&](U offset,U size) { check(offset<=length && size<=length-offset,"Entrada CNT fora do container");
        return readRange(file,baseOffset+offset,size); };
    const auto header = range(0, 4096);
    check(header.startsWith(QByteArray::fromHex("7f434e54")), "Assinatura CNT ausente");
    report["headerSha256"] = QString::fromLatin1(QCryptographicHash::hash(header, QCryptographicHash::Sha256).toHex());
    report["containerHashScope"] = "Cabeçalho de 4096 bytes, não o pacote inteiro";
    const U count = big32(header, 0x10), offset = big32(header, 0x18);
    report["pkgEntryCount"] = double(count);
    report["pkgTableOffset"] = QString("0x") + QString::number(offset, 16);
    check(count <= 8192 && offset >= 4096, "Tabela PKG inválida ou acima de 8192 entradas");
    const auto table = range(offset, count * 32);
    std::vector<Entry> entries;
    QByteArray names;
    int nameTables = 0;
    for (U i = 0; i < count; ++i) {
        const auto p = qsizetype(i * 32);
        Entry entry{big32(table, p), big32(table, p+4), big32(table, p+8), big32(table, p+12),
                    big32(table, p+16), big32(table, p+20)};
        check(entry.offset <= length && entry.size <= length - entry.offset, "Entrada PKG truncada");
        // Metadata ID 0x100 is a descriptor of the table itself. Other entries
        // may precede the table; only a real interval intersection is invalid.
        const bool tableDescriptor=entry.id==0x100 && entry.offset==offset && entry.size==count*32;
        check(!entry.size || tableDescriptor ||
              (entry.offset>=4096 && !(entry.offset<offset+count*32 && offset<entry.offset+entry.size)),
              "Entrada PKG sobrepõe cabeçalho ou tabela");
        if (entry.id == 0x200) {
            check(++nameTables == 1, "Mais de uma tabela de nomes PKG: estrutura ambígua");
            check((entry.flags1&~U(0x48000000))==0 && entry.flags2==0, "Tabela de nomes PKG com flags não suportadas/proteção possível");
            check(entry.size <= 1024 * 1024, "Tabela de nomes PKG acima de 1 MiB");
            names = range(entry.offset, entry.size);
        }
        entries.push_back(entry);
    }
    QJsonArray listing;
    std::vector<Entry> candidates;
    QString selectedName;
    for (const auto& entry : entries) {
        QString name;
        if (!names.isEmpty()) {
            check(entry.name < U(names.size()), "Offset de nome PKG fora da tabela");
            const auto end = names.indexOf('\0', qsizetype(entry.name));
            check(end >= 0 && end - qsizetype(entry.name) <= 4096, "Nome PKG inválido ou sem terminador");
            name = QString::fromUtf8(names.mid(qsizetype(entry.name), end - qsizetype(entry.name)));
        }
        listing.append(QJsonObject{{"id", double(entry.id)}, {"name", name}, {"offset", double(entry.offset)},
            {"size", double(entry.size)}, {"flags1", double(entry.flags1)}, {"flags2", double(entry.flags2)}});
        const auto base = QFileInfo(name).fileName();
        if ((base=="param.json" || entry.id==0x2000) && (entry.flags1&~U(0x48000000))==0 && entry.flags2==0 && entry.size<=1024*1024) {
            const auto metadata=QJsonDocument::fromJson(range(entry.offset,entry.size));
            if(metadata.isObject()) report["pkgMetadata"]=metadata.object();
        }
        if (base.compare("eboot.bin", Qt::CaseInsensitive) == 0) {
            candidates.push_back(entry);
            selectedName = name;
        }
    }
    report["pkgEntries"] = listing;
    report["containerStructureRead"] = true;
    report["structureScope"] = "Cabeçalho CNT, tabela, limites e nomes acessíveis; PFS não interpretado";
    if(!requireExecutable) return {};
    check(!candidates.empty(), "Executável principal não encontrado nas entradas PKG acessíveis; PFS/proteção ou layout não suportado");
    check(candidates.size() == 1, "Mais de um eboot.bin no PKG: executável ambíguo");
    const auto executable = candidates.front();
    report["pkgExecutableName"] = selectedName;
    report["pkgExecutableOffset"] = double(baseOffset+executable.offset);
    check(executable.flags1 == 0 && executable.flags2 == 0, "Executável PKG com flags não suportadas/proteção possível; sem descriptografia");
    check(executable.size >= 64, "Executável PKG truncado");
    const auto bytes = range(executable.offset, executable.size);
    report["executableLocated"]=true;
    return bytes;
}
