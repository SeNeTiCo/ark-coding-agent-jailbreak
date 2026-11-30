#include "importer/import_service.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

// Synthetic inputs exercise structural classification only. Executable payloads
// are inert placeholders, not valid console binaries or executable game backups.
static bool writeFixture(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

struct Outcome {
    bool finished = false;
    bool timedOut = false;
    QString error;
    GameEntry entry;
};

static Outcome import(const QString& path, bool pkg = false) {
    ImportService service;
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    Outcome result;
    QObject::connect(&service, &ImportService::finished, &loop, [&](GameEntry entry) {
        result.finished = true;
        result.entry = std::move(entry);
        loop.quit();
    });
    QObject::connect(&service, &ImportService::failed, &loop, [&](QString error) {
        result.error = std::move(error);
        loop.quit();
    });
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        result.timedOut = true;
        loop.quit();
    });
    timer.start(10000);
    if (pkg) service.importPkg(path);
    else service.importFolder(path);
    if (!result.finished && result.error.isEmpty()) loop.exec();
    return result;
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir fixtures;
    if (!fixtures.isValid()) return 2;
    const QString ps5 = fixtures.path() + "/PS5-synthetic";
    const QString incomplete = fixtures.path() + "/incomplete";
    const QString ps4 = fixtures.path() + "/PS4-synthetic";
    const QString pkg = fixtures.path() + "/extension-only.pkg";
    const bool created =
        writeFixture(ps5 + "/eboot.bin", "SYNTHETIC-NONEXECUTABLE") &&
        writeFixture(ps5 + "/sce_sys/param.json", R"({"titleId":"PPSA00000","titleName":"Synthetic PS5"})") &&
        writeFixture(incomplete + "/data/resource.custom", "SYNTHETIC") &&
        writeFixture(ps4 + "/eboot.bin", "SYNTHETIC-NONEXECUTABLE") &&
        writeFixture(ps4 + "/sce_sys/param.sfo", "SYNTHETIC-PS4-METADATA-CUSA00000") &&
        writeFixture(pkg, "NOT-A-VALID-PKG");
    if (!created) return 2;

    QJsonArray results;
    int failures = 0;
    auto record = [&](const QString& name, const Outcome& outcome, bool pass, const QString& scope) {
        if (!pass) ++failures;
        results.append(QJsonObject{{"test", name}, {"pass", pass}, {"scope", scope},
            {"finished", outcome.finished}, {"timeout", outcome.timedOut},
            {"format", outcome.entry.format}, {"compatibility", outcome.entry.compatibility},
            {"files", outcome.entry.fileCount}, {"error", outcome.error}});
    };
    const auto valid = import(ps5);
    record("Folder Dump sintético PS5", valid,
        valid.finished && valid.entry.importCompatible && valid.entry.compatibility.startsWith("100%") && valid.entry.fileCount == 2,
        "Apenas estrutura sintética: não valida plataforma ou binários PS5.");
    const auto missing = import(incomplete);
    record("Folder Dump incompleto", missing,
        missing.finished && !missing.entry.compatibility.startsWith("100%") &&
        missing.entry.compatibility.contains("executável", Qt::CaseInsensitive) &&
        missing.entry.compatibility.contains("metadados", Qt::CaseInsensitive),
        "Deve identificar nominalmente os requisitos ausentes (executável e metadados).");
    const auto package = import(pkg, true);
    record("PKG: seleção por extensão", package,
        package.finished && package.entry.format == "PKG" && package.entry.compatibility.contains("não validado"),
        "Não existe parser PKG: arquivo deliberadamente inválido demonstra que apenas extensão é reconhecida. Pacote válido não foi fornecido.");
    const auto platform = import(ps4);
    record("Estrutura PS4 não recebe indicador PS5", platform,
        platform.finished && !platform.entry.importCompatible && !platform.entry.compatibility.startsWith("100%"),
        "Estrutura PS4 não deve receber o indicador PS5 de importação. Identificação nominal PS4 ainda não implementada.");
    const QString invalid = fixtures.path() + "/invalid-json";
    if (!writeFixture(invalid + "/eboot.bin", "SYNTHETIC") ||
        !writeFixture(invalid + "/sce_sys/param.json", "invalid JSON")) return 2;
    const auto invalidMetadata = import(invalid);
    record("JSON inválido não recebe compatibilidade", invalidMetadata,
        invalidMetadata.finished && !invalidMetadata.entry.importCompatible,
        "A presença de param.json sozinha não basta.");
    if (!writeFixture(invalid + "/sce_sys/param.json", R"({"titleId":"CUSA00000"})")) return 2;
    const auto otherId = import(invalid);
    record("Identificador de outra plataforma", otherId,
        otherId.finished && !otherId.entry.importCompatible,
        "CUSA não deve acender o indicador PS5.");
    QTextStream(stdout) << QJsonDocument(results).toJson(QJsonDocument::Indented);
    return failures ? 1 : 0;
}
