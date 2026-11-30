#include "library/library_store.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <utility>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

QJsonObject GameEntry::toJson() const {
    return {{"id", id}, {"name", name}, {"path", path}, {"format", format},
            {"compatibility", compatibility}, {"sizeBytes", static_cast<double>(sizeBytes)},
            {"fileCount", fileCount}, {"coverPath", coverPath},
            {"recognitionVersion", 1}, {"importCompatible", importCompatible}};
}

GameEntry GameEntry::fromJson(const QJsonObject& object) {
    GameEntry entry;
    entry.id = object.value("id").toString();
    entry.name = object.value("name").toString();
    entry.path = object.value("path").toString();
    entry.format = object.value("format").toString();
    entry.compatibility = object.value("compatibility").toString("Pendente");
    entry.importCompatible = object.value("recognitionVersion").toInt() == 1 &&
                             object.value("importCompatible").toBool();
    if (object.value("recognitionVersion").toInt() != 1)
        entry.compatibility = "Pendente: importe novamente para reconhecer a estrutura.";
    entry.sizeBytes = static_cast<qint64>(object.value("sizeBytes").toDouble());
    entry.fileCount = object.value("fileCount").toInt();
    entry.coverPath = object.value("coverPath").toString();
    return entry;
}

LibraryStore::LibraryStore(QString filePath) : m_filePath(std::move(filePath)) {}

QList<GameEntry> LibraryStore::load(QString* error) const {
    QFile file(m_filePath);
    if (!file.exists()) return {};
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) *error = file.errorString();
        return {};
    }
    QJsonParseError parseError{};
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        if (error) *error = parseError.errorString().isEmpty() ? "Formato da biblioteca inválido." : parseError.errorString();
        return {};
    }
    QList<GameEntry> entries;
    for (const auto& value : document.array())
        if (value.isObject()) entries.append(GameEntry::fromJson(value.toObject()));
    return entries;
}

bool LibraryStore::save(const QList<GameEntry>& entries, QString* error) const {
    const QFileInfo info(m_filePath);
    if (!QDir().mkpath(info.absolutePath())) {
        if (error) *error = "Não foi possível criar a pasta da biblioteca.";
        return false;
    }
    QJsonArray array;
    for (const auto& entry : entries) array.append(entry.toJson());
    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(array).toJson(QJsonDocument::Indented)) < 0 || !file.commit()) {
        if (error) *error = file.errorString();
        return false;
    }
    return true;
}
