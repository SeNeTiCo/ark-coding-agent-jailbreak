#include "frontend/main_window.hpp"
#include <QApplication>
#include <QAction>
#include <QInputDialog>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QTextBrowser>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QTextStream>
#include <QUuid>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (argc != 2 && argc != 4) return 2;
    const bool genuinePackageCheck=argc==4;
    QStandardPaths::setTestModeEnabled(true);
    app.setOrganizationName("ARKTests");
    app.setApplicationName("LoaderUI-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
    QTemporaryDir data(QDir::currentPath() + "/frontend-check-XXXXXX");
    if (!data.isValid()) return 2;
    const auto dataPath = data.path();
    LibraryStore store(dataPath + "/library.json");
    GameEntry entry;
    entry.path = QString::fromLocal8Bit(argv[1]);
    entry.id = entry.path;
    entry.name = genuinePackageCheck?"Local PKG experiment":"Synthetic original PKG";
    entry.format = "PKG";
    entry.compatibility = "Arquivo aceito, não validado";
    QString error;
    if (!store.save({entry}, &error)) return 2;
    MainWindow window(nullptr, store.filePath());
    window.show();
    auto* library = window.findChild<QListWidget*>();
    if (!library || library->count() != 1) return 2;
    library->setCurrentRow(0);
    bool passed = false;
    int acceptedLimits = 0;
    QTimer tick;
    QObject::connect(&tick, &QTimer::timeout, &app, [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            if (auto* input = qobject_cast<QInputDialog*>(widget); input && input->isVisible()) {
                ++acceptedLimits;
                if(input->windowTitle()=="Categoria da entrada")input->setTextValue(genuinePackageCheck?QString::fromLocal8Bit(argv[2]):"Fixture sintético");
                input->accept();
                return;
            }
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible() && dialog->windowTitle() == "Resultado do teste científico") {
                auto* browser = dialog->findChild<QTextBrowser*>();
                const auto reports = QDir(dataPath + "/reports").entryList({"*.json"}, QDir::Files);
                if (browser && reports.size() == 1) {
                    QFile file(dataPath + "/reports/" + reports.first());
                    if (file.open(QIODevice::ReadOnly)) {
                        const auto evidence = QJsonDocument::fromJson(file.readAll()).object();
                        passed = acceptedLimits == 3 && browser->toPlainText().contains("COMPROVADO") &&
                            evidence["experimentCriteriaMet"].toBool() &&
                            (genuinePackageCheck?evidence["instructionsExecuted"].toInt()>0:evidence["instructionsExecuted"].toInt()==2) &&
                            evidence["inputCategory"].toString()==(genuinePackageCheck?QString::fromLocal8Bit(argv[2]):"Fixture sintético") &&
                            evidence["importCompatibility"].toString() == "Não comprovada";
                        if(genuinePackageCheck) {
                            QFile saved(QString::fromLocal8Bit(argv[3]));
                            passed=passed && saved.open(QIODevice::WriteOnly) && saved.write(QJsonDocument(evidence).toJson())>0;
                        }
                    }
                }
                app.quit();
                return;
            }
        }
    });
    tick.start(50);
    QTimer::singleShot(0, &window, [&] {
        for (auto* action : window.findChildren<QAction*>()) {
            if (action->text() == "Executar teste científico") { action->trigger(); return; }
        }
        app.quit();
    });
    QTimer::singleShot(15000, &app, &QCoreApplication::quit);
    app.exec();
    QTextStream(stdout) << "Frontend action, limits, result dialog and saved report: " << (passed ? "PASS" : "FAIL") << '\n';
    return passed ? 0 : 1;
}
