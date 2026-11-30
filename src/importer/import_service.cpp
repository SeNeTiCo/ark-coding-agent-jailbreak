#include "importer/import_service.hpp"

#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrent>

void ImportService::importPkg(const QString& path) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile() || info.suffix().compare("pkg", Qt::CaseInsensitive) != 0) {
        emit failed("Selecione um arquivo .pkg existente.");
        return;
    }
    GameEntry entry;
    entry.id = info.canonicalFilePath();
    entry.name = info.completeBaseName();
    entry.path = info.canonicalFilePath();
    entry.format = "PKG";
    entry.compatibility = "Arquivo PKG aceito; conteúdo não validado";
    entry.sizeBytes = info.size();
    emit finished(entry);
}

void ImportService::importFolder(const QString& path) {
    const QFileInfo info(path);
    if (!info.exists() || !info.isDir()) {
        emit failed("Selecione uma pasta existente.");
        return;
    }
    emit progress("Verificando estrutura da pasta em segundo plano…");
    auto* watcher = new QFutureWatcher<GameEntry>(this);
    connect(watcher, &QFutureWatcher<GameEntry>::finished, this, [this, watcher] {
        const auto entry = watcher->result();
        watcher->deleteLater();
        if (entry.id.isEmpty()) emit failed("Não foi possível ler a estrutura da pasta.");
        else emit finished(entry);
    });
    watcher->setFuture(QtConcurrent::run([path] {
        GameEntry entry;
        const QDir root(path);
        entry.id = root.canonicalPath();
        entry.path = entry.id;
        entry.name = root.dirName();
        entry.format = "Folder Dump";
        bool hasExecutable = false;
        bool hasMetadata = false;
        QDirIterator it(path, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QFileInfo file(it.next());
            ++entry.fileCount;
            entry.sizeBytes += file.size();
            const auto name = file.fileName().toLower();
            const auto relative = root.relativeFilePath(file.filePath()).toLower();
            if (!relative.contains('/') && file.size() > 0 &&
                (name == "eboot.bin" || name.endsWith(".elf") || name.endsWith(".self")))
                hasExecutable = true;
        }
        // Recognition is intentionally structural: no game code is executed.
        // Unknown JSON layouts remain pending instead of being guessed compatible.
        for (const auto& metadataPath : {QString("sce_sys/param.json"), QString("param.json")}) {
            QFile metadata(root.filePath(metadataPath));
            if (!metadata.open(QIODevice::ReadOnly) || metadata.size() > 1024 * 1024) continue;
            const auto document = QJsonDocument::fromJson(metadata.readAll());
            if (!document.isObject()) continue;
            const auto object = document.object();
            const auto titleId = object.value("titleId").toString();
            if (!QRegularExpression("^PPSA[0-9]{5}$").match(titleId).hasMatch()) continue;
            hasMetadata = true;
            const auto title = object.value("titleName").toString().trimmed();
            if (!title.isEmpty()) entry.name = title;
            break;
        }
        entry.importCompatible = hasExecutable && hasMetadata;
        QStringList missing;
        if (!hasExecutable) missing << "executável principal legível e não vazio na raiz (eboot.bin/ELF/SELF)";
        if (!hasMetadata) missing << "metadados param.json válidos com titleId PPSA reconhecido";
        entry.compatibility = entry.importCompatible
            ? "100% compatível com a importação"
            : "Pendente: " + missing.join("; ");
        return entry;
    }));
}
