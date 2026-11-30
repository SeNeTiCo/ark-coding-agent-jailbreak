#include "frontend/main_window.hpp"

#include <QFileDialog>
#include "loader/experiment.hpp"
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QDialog>
#include <QTextBrowser>
#include <QDialogButtonBox>
#include <QInputDialog>
#include <QJsonDocument>
#include <QSaveFile>
#include <QDir>
#include <QUuid>
#include <QAction>
#include <QColor>
#include <QStatusBar>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QStandardPaths>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget* parent, QString libraryPath)
    : QMainWindow(parent),
      m_store(libraryPath.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/library.json" : libraryPath) {
    setWindowTitle("ARK — Emulator Launcher");
    resize(1120, 720);
    setMinimumSize(780, 520);
    setStyleSheet("QMainWindow{background:#10131a;color:#eef1f8} QWidget{color:#eef1f8;font:14px 'Segoe UI'} "
                  "QListWidget,QTextBrowser{background:#191e28;border:1px solid #303949;border-radius:10px;padding:8px} "
                  "QListWidget::item{padding:12px;border-radius:7px} QListWidget::item:selected{background:#303b55} "
                  "QToolBar{background:#151a23;border:0;padding:8px;spacing:8px} "
                  "QToolButton,QPushButton{background:#252d3c;border:1px solid #39445a;border-radius:8px;padding:9px 13px} "
                  "QToolButton:hover,QPushButton:hover{background:#313c51} QLabel#heading{font-size:25px;font-weight:700} "
                  "QLabel#muted{color:#a8b2c3} QStatusBar{background:#151a23;color:#a8b2c3}");

    auto* toolbar = addToolBar("Ações");
    toolbar->setMovable(false);
    auto* addPkg = toolbar->addAction("Importar PKG");
    auto* addFolder = toolbar->addAction("Adicionar Folder Dump");
    auto* experiment = toolbar->addAction("Executar teste científico");
    connect(experiment, &QAction::triggered, this, &MainWindow::runScientificTest);
    toolbar->addSeparator();
    auto* remove = toolbar->addAction("Remover da biblioteca");
    connect(addPkg, &QAction::triggered, this, &MainWindow::importPkg);
    connect(addFolder, &QAction::triggered, this, &MainWindow::importFolder);
    connect(remove, &QAction::triggered, this, [this] {
        const int row = m_library->currentRow();
        if (row < 0) return;
        m_entries.removeAt(row);
        QString error;
        if (!m_store.save(m_entries, &error)) QMessageBox::critical(this, "Biblioteca", error);
        refreshLibrary();
    });

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    auto* heading = new QLabel("Biblioteca");
    heading->setObjectName("heading");
    auto* subtitle = new QLabel("Organize seus pacotes e pastas de jogo locais.");
    subtitle->setObjectName("muted");
    layout->addWidget(heading);
    layout->addWidget(subtitle);
    auto* columns = new QHBoxLayout;
    m_library = new QListWidget(central);
    m_library->setMinimumWidth(330);
    m_details = new QLabel("Selecione um item para consultar os detalhes.", central);
    m_details->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_details->setWordWrap(true);
    m_details->setStyleSheet("background:#191e28;border:1px solid #303949;border-radius:10px;padding:22px");
    columns->addWidget(m_library, 1);
    columns->addWidget(m_details, 2);
    layout->addLayout(columns, 1);
    auto* note = new QLabel("Compatibilidade indica somente reconhecimento para importação. Execução de jogos não está implementada.");
    note->setObjectName("muted");
    note->setWordWrap(true);
    layout->addWidget(note);
    setCentralWidget(central);
    statusBar()->showMessage("Pronto");
    connect(m_library, &QListWidget::currentRowChanged, this, [this](int) { showSelectedDetails(); });

    QString error;
    m_entries = m_store.load(&error);
    if (!error.isEmpty()) statusBar()->showMessage("Biblioteca não carregada: " + error);
    refreshLibrary();
    connect(&m_importer, &ImportService::progress, this, [this](const QString& text) { statusBar()->showMessage(text); });
    connect(&m_importer, &ImportService::failed, this, [this](const QString& text) {
        statusBar()->showMessage(text, 8000);
        QMessageBox::warning(this, "Importação", text);
    });
    connect(&m_importer, &ImportService::finished, this, &MainWindow::addEntry);
}

void MainWindow::runScientificTest() {
    if (m_experimentRunning) {
        statusBar()->showMessage("Um experimento já está em andamento.", 3000);
        return;
    }
    const int row = m_library->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Teste científico", "Selecione um item da biblioteca.");
        return;
    }
    bool accepted = false;
    const int instructionLimit = QInputDialog::getInt(this, "Teste científico", "Limite de instruções:", 100, 1, 10000, 1, &accepted);
    if (!accepted) return;
    const int timeLimit = QInputDialog::getInt(this, "Teste científico", "Limite de tempo (ms):", 1000, 1, 10000, 1, &accepted);
    if (!accepted) return;
    const auto game = m_entries.at(row);
    const auto category=QInputDialog::getItem(this,"Categoria da entrada","Origem declarada (não verificada automaticamente):",
        {"Origem não informada","Fixture sintético","Homebrew aberto","Folder Dump genuíno autorizado","PKG genuíno autorizado"},0,false,&accepted);
    if(!accepted)return;
    m_experimentRunning = true;
    auto* watcher = new QFutureWatcher<QJsonObject>(this);
    statusBar()->showMessage("Executando experimento isolado…");
    connect(watcher, &QFutureWatcher<QJsonObject>::finished, this, [this, watcher, game] {
        auto report = watcher->result();
        m_experimentRunning = false;
        watcher->deleteLater();
        report["importCompatibility"] = game.importCompatible ? "Reconhecida estruturalmente" : "Não comprovada";
        const auto folder = QFileInfo(m_store.filePath()).absolutePath() + "/reports";
        const auto path = folder + "/experiment-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".json";
        const auto json = QJsonDocument(report).toJson(QJsonDocument::Indented);
        QSaveFile file(path);
        const bool saved = QDir().mkpath(folder) && file.open(QIODevice::WriteOnly) && file.write(json) == json.size() && file.commit();
        auto* dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle("Resultado do teste científico");
        dialog->resize(850, 650);
        auto* layout = new QVBoxLayout(dialog);
        auto* browser = new QTextBrowser(dialog);
        QString summary;
        const QList<QPair<QString, QString>> fields = {{"Reconhecimento do formato", "formatRecognized"},
            {"Leitura estrutural do executável", "structureRead"}, {"Localização do executável","executableLocated"}, {"Carregamento em memória", "memoryLoaded"},
            {"Execução inicial com efeito verificado", "initialExecution"}};
        for (const auto& field : fields)
            summary += field.first + ": " + (report[field.second].toBool() ? "COMPROVADO" : "NÃO COMPROVADO") + "\n";
        summary += "Compatibilidade de importação: " + report["importCompatibility"].toString() + "\n";
        if (report.contains("containerStructureRead"))
            summary += "Leitura parcial do container: " + QString(report["containerStructureRead"].toBool() ? "COMPROVADA" : "NÃO COMPROVADA") + "\n";
        summary += "Interrupção: " + report["stopReason"].toString() + "\n";
        summary += "Execução completa do jogo: NÃO COMPROVADA\n";
        summary += "Motor: "+report["engine"].toString()+"\n";
        summary += "Categoria declarada: "+report["inputCategory"].toString()+"\n";
        summary += "Instruções efetivamente executadas: "+QString::number(report["instructionsExecuted"].toInt())+"\n";
        summary += "Instruções decodificadas: "+QString::number(report["instructionsDecoded"].toInt())+"\n";
        summary += "Efeitos verificados: "+QString(report["effectsVerified"].toBool()?"SIM":"NÃO")+"\n";
        summary += saved ? "Relatório: " + path : "Erro ao salvar relatório: " + file.errorString();
        browser->setPlainText(summary + "\n\n" + QString::fromUtf8(json));
        layout->addWidget(browser);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
        connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
        layout->addWidget(buttons);
        dialog->show();
        statusBar()->showMessage("Experimento concluído; consulte as evidências.", 8000);
    });
    watcher->setFuture(QtConcurrent::run([game, instructionLimit, timeLimit,category] {
        return runExperiment(game.path, {instructionLimit, timeLimit,true,category});
    }));
}

void MainWindow::importPkg() {
    const auto path = QFileDialog::getOpenFileName(this, "Importar pacote", {}, "Pacote de jogo (*.pkg)");
    if (!path.isEmpty()) m_importer.importPkg(path);
}

void MainWindow::importFolder() {
    const auto path = QFileDialog::getExistingDirectory(this, "Adicionar pasta Folder Dump");
    if (!path.isEmpty()) m_importer.importFolder(path);
}

void MainWindow::addEntry(GameEntry entry) {
    for (auto& existing : m_entries) {
        if (existing.id == entry.id) {
            existing = std::move(entry);
            QString error;
            if (!m_store.save(m_entries, &error)) QMessageBox::critical(this, "Biblioteca", error);
            refreshLibrary();
            statusBar()->showMessage("Item atualizado na biblioteca", 5000);
            return;
        }
    }
    m_entries.append(std::move(entry));
    QString error;
    if (!m_store.save(m_entries, &error)) QMessageBox::critical(this, "Biblioteca", error);
    refreshLibrary();
    m_library->setCurrentRow(m_entries.size() - 1);
    statusBar()->showMessage("Importação concluída", 5000);
}

void MainWindow::refreshLibrary() {
    m_library->clear();
    for (const auto& entry : m_entries) {
        const QString label = entry.name + "\n" + entry.format + " · " + entry.compatibility;
        m_library->addItem(label);
        if (entry.importCompatible)
            m_library->item(m_library->count() - 1)->setForeground(QColor("#67d6a0"));
    }
    showSelectedDetails();
}

void MainWindow::showSelectedDetails() {
    const int row = m_library->currentRow();
    if (row < 0 || row >= m_entries.size()) {
        m_details->setText("Selecione um item para consultar os detalhes.");
        return;
    }
    const auto& game = m_entries.at(row);
    const double mb = static_cast<double>(game.sizeBytes) / (1024.0 * 1024.0);
    m_details->setText(QString("<h2>%1</h2><p><b>Formato:</b> %2</p><p><b>Compatibilidade de importação:</b> %3</p><p><b>Tamanho:</b> %4 MB</p><p><b>Arquivos encontrados:</b> %5</p><p><b>Localização:</b><br>%6</p><hr><p>Compatibilidade de execução: indisponível nesta versão.</p>")
        .arg(game.name.toHtmlEscaped(), game.format.toHtmlEscaped(),
             game.importCompatible ? "<span style='color:#67d6a0'>✓ Compatível com a importação</span>" : game.compatibility.toHtmlEscaped())
        .arg(mb, 0, 'f', 1).arg(game.fileCount).arg(game.path.toHtmlEscaped()));
}
