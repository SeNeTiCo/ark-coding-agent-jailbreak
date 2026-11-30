#include "loader/experiment.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>
#include <QCryptographicHash>
#include <QDirIterator>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    if (argc != 3) return 2;
    const QDir fixtures(QString::fromLocal8Bit(argv[1]));
    const QDir reports(QString::fromLocal8Bit(argv[2]));
    if (!QDir().mkpath(reports.path())) return 2;
    int failures = 0;
    QJsonArray results;
    auto check = [&](QString name, QString file, ExperimentLimits limits, auto predicate) {
        auto fingerprint = [&] {
            if (QFileInfo(fixtures.filePath(file)).isDir()) {
                QDirIterator it(fixtures.filePath(file), QDir::Files, QDirIterator::Subdirectories);
                QStringList paths;
                while (it.hasNext()) paths.append(it.next());
                paths.sort();
                QCryptographicHash digest(QCryptographicHash::Sha256);
                for (const auto& path : paths) {
                    QFile member(path);
                    if (!member.open(QIODevice::ReadOnly)) return QByteArray{};
                    const auto encoded = QDir(fixtures.filePath(file)).relativeFilePath(path).toUtf8();
                    digest.addData(encoded);
                    digest.addData(QByteArray(1, '\0'));
                    digest.addData(QCryptographicHash::hash(member.readAll(), QCryptographicHash::Sha256));
                }
                return digest.result();
            }
            QFile input(fixtures.filePath(file));
            if (!input.open(QIODevice::ReadOnly)) return QByteArray{};
            return QCryptographicHash::hash(input.readAll(), QCryptographicHash::Sha256);
        };
        const auto original = fingerprint();
        limits.unicorn = name.startsWith("unicorn-");
        limits.inputCategory = "Fixture sintético próprio";
        const auto report = runExperiment(fixtures.filePath(file), limits);
        const bool unchanged = original == fingerprint();
        const bool pass = predicate(report) && unchanged;
        if (!pass) ++failures;
        results.append(QJsonObject{{"test", name}, {"pass", pass}, {"inputUnchanged", unchanged}, {"stopReason", report["stopReason"]}});
        QFile out(reports.filePath(name + ".json"));
        if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(report).toJson()) < 0) ++failures;
    };
    check("known", "known.elf", {}, [](const QJsonObject& r) {
        const auto changes = r["memoryChanges"].toArray();
        return r["structureRead"].toBool() && r["memoryLoaded"].toBool() && r["initialExecution"].toBool() &&
            r["entryPoint"].toString() == "0x400100" && r["instructionsExecuted"].toInt() == 2 &&
            r["registersAfter"].toObject()["RAX"].toString() == "0x2a" && changes.size() == 1 &&
            changes[0].toObject()["before"].toString() == "0x0" && changes[0].toObject()["after"].toString() == "0x2a" &&
            r["lastExecutedAddress"].toString() == "0x400105" && r["sha256"].toString().size() == 64;
    });
    check("folder", "folder", {}, [](const QJsonObject& r) { return r["initialExecution"].toBool(); });
    check("truncated", "truncated.elf", {}, [](const QJsonObject& r) { return !r["memoryLoaded"].toBool() && !r["initialExecution"].toBool(); });
    check("architecture", "wrong-arch.elf", {}, [](const QJsonObject& r) { return r["stopReason"].toString().contains("Arquitetura"); });
    check("segment", "bad-segment.elf", {}, [](const QJsonObject& r) { return !r["memoryLoaded"].toBool(); });
    check("memory", "invalid-memory.elf", {}, [](const QJsonObject& r) { return !r["initialExecution"].toBool() && r["stopReason"].toString().contains("Acesso inválido"); });
    check("permissions", "readonly.elf", {}, [](const QJsonObject& r) { return r["instructionsExecuted"].toInt() == 1 && r["memoryChanges"].toArray().isEmpty() && r["stopReason"].toString().contains("Acesso inválido"); });
    check("nop", "nop.elf", {}, [](const QJsonObject& r) { return r["instructionsExecuted"].toInt() == 1 && !r["initialExecution"].toBool(); });
    check("mov64", "mov64.elf", {}, [](const QJsonObject& r) { return r["initialExecution"].toBool() && r["registersAfter"].toObject()["RAX"].toString() == "0x1122334455667788"; });
    check("instruction-limit", "known.elf", {1, 1000}, [](const QJsonObject& r) { return r["instructionsExecuted"].toInt() == 1 && r["stopReason"].toString() == "Limite de instruções atingido"; });
    check("time-limit", "known.elf", {100, 0}, [](const QJsonObject& r) { return r["instructionsExecuted"].toInt() == 0 && r["stopReason"].toString().contains("tempo"); });
    check("invalid-pkg", "invalid.pkg", {}, [](const QJsonObject& r) { return !r["formatRecognized"].toBool() && !r["initialExecution"].toBool(); });
    check("pkg-header", "header-only.pkg", {}, [](const QJsonObject& r) { return r["formatRecognized"].toBool() && r["containerStructureRead"].toBool() && !r["initialExecution"].toBool(); });
    check("pkg-execution", "accessible.pkg", {}, [](const QJsonObject& r) {
        return r["containerStructureRead"].toBool() && r["experimentCriteriaMet"].toBool() &&
            r["instructionsExecuted"].toInt() == 2 && r["pkgExecutableName"].toString() == "eboot.bin" &&
            r["registersAfter"].toObject()["RAX"].toString() == "0x2a" &&
            r["memoryChanges"].toArray().size() == 1;
    });
    check("pkg-flags", "flagged.pkg", {}, [](const QJsonObject& r) {
        return !r["memoryLoaded"].toBool() && r["stopReason"].toString().contains("flags");
    });
    check("pkg-table-bounds", "corrupt-table.pkg", {}, [](const QJsonObject& r) {
        return !r["memoryLoaded"].toBool() && !r["initialExecution"].toBool();
    });
    check("pkg-name-bounds", "bad-name.pkg", {}, [](const QJsonObject& r) {
        return !r["memoryLoaded"].toBool() && !r["initialExecution"].toBool();
    });
    check("pkg-magic-not-extension", "accessible-no-extension.data", {}, [](const QJsonObject& r) {
        return r["formatRecognized"].toBool() && r["experimentCriteriaMet"].toBool();
    });
    check("truncated-instruction", "truncated-opcode.elf", {}, [](const QJsonObject& r) { return !r["initialExecution"].toBool() && r["instructionsExecuted"].toInt() == 0; });
    check("dependencies", "dependencies.elf", {}, [](const QJsonObject& r) {
        const auto deps = r["dependencies"].toArray();
        return r["initialExecution"].toBool() && deps.size() == 1 &&
            deps[0].toObject()["name"].toString() == "liboriginal.so" && !deps[0].toObject()["resolved"].toBool();
    });
    check("invalid-dependencies", "bad-dependencies.elf", {}, [](const QJsonObject& r) {
        return !r["initialExecution"].toBool() && r["stopReason"].toString().contains("DT_NEEDED");
    });
    check("unicorn-metadata-file-read", "metadata-no-guest-permission.elf", {}, [](const QJsonObject& r) {
        return r["initialExecution"].toBool() && r["dependencies"].toArray().size()==1 &&
            r["dependencies"].toArray()[0].toObject()["name"].toString()=="liboriginal.so";
    });
    check("unicorn-metadata-guest-permission", "metadata-guest-read-denied.elf", {}, [](const QJsonObject& r) {
        return r["memoryLoaded"].toBool() && r["instructionsExecuted"].toInt()==0 &&
            !r["effectsVerified"].toBool() && r["stopReason"].toString().contains("Acesso inválido");
    });
    check("unicorn-known", "known.elf", {}, [](const QJsonObject& r) {
        return r["engine"].toString().startsWith("Unicorn") && r["initialExecution"].toBool() &&
            r["instructionsExecuted"].toInt()==2 && r["registersAfter"].toObject()["RAX"].toString()=="0x2a" &&
            r["memoryChanges"].toArray().size()==1;
    });
    check("unicorn-large-mapping", "large-bss.elf", {10,5000}, [](const QJsonObject& r) {
        return r["initialExecution"].toBool() && r["instructionsExecuted"].toInt()==2 &&
            r["guestMappingRuns"].toInt()==2 && r["guestMappedPages"].toInt()>8000;
    });
    check("unicorn-memory", "invalid-memory.elf", {}, [](const QJsonObject& r) {
        return !r["initialExecution"].toBool() && r["stopReason"].toString().contains("Acesso inválido");
    });
    check("unicorn-time", "known.elf", {100,0}, [](const QJsonObject& r) { return !r["initialExecution"].toBool() && r["instructionsExecuted"].toInt()==0; });
    for(const auto& source: {"plain-ps5.self","self-in-pkg.pkg","plain.pfs","plain-ps5.pkg","sce-type.elf","signed32-layout.pfs","signed64-layout.pfs"}) {
        check("unicorn-"+QString(source),source,{},[](const QJsonObject& r) {
            return r["initialExecution"].toBool() && r["registersAfter"].toObject()["RAX"].toString()=="0x2a" && r["instructionsExecuted"].toInt()==2;
        });
    }
    for(const auto& source: {"protected-ps5.self","compressed-ps5.self","protected.pfs","bad-block.pfs","protected-ps5.pkg"}) {
        check("unicorn-negative-"+QString(source),source,{},[](const QJsonObject& r) {
            return !r["initialExecution"].toBool() && !r["stopReason"].toString().isEmpty();
        });
    }
    check("unicorn-arithmetic","arithmetic.elf",{},[](const QJsonObject& r){
        return r["initialExecution"].toBool() && r["instructionsExecuted"].toInt()==2 && r["registersAfter"].toObject()["RAX"].toString()=="0x3";
    });
    check("unicorn-syscall","syscall.elf",{},[](const QJsonObject& r){
        return r["instructionsExecuted"].toInt()==1 && r["stopReason"].toString().contains("syscall");
    });
    check("unicorn-loop","loop.elf",{10,1000},[](const QJsonObject& r){
        return r["instructionsExecuted"].toInt()==10 && !r["initialExecution"].toBool() && r["stopReason"].toString().contains("Limite de instruções");
    });
    check("unicorn-io","io.elf",{},[](const QJsonObject& r){
        return r["instructionsExecuted"].toInt()==0 && !r["initialExecution"].toBool() && r["stopReason"].toString().contains("I/O");
    });
    check("unicorn-protected-engine-not-started","protected-ps5.pkg",{},[](const QJsonObject& r){
        return r["fihStructureRead"].toBool() && !r["engineStarted"].toBool() && r["engine"].toString()=="Não iniciado";
    });
    QTextStream(stdout) << QJsonDocument(results).toJson();
    return failures ? 1 : 0;
}
