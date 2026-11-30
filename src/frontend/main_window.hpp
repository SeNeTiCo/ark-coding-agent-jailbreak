#pragma once

#include "importer/import_service.hpp"
#include "library/library_store.hpp"

#include <QMainWindow>
#include <QListWidget>
#include <QLabel>

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr, QString libraryPath = {});

private:
    void importPkg();
    void importFolder();
    void addEntry(GameEntry entry);
    void refreshLibrary();
    void showSelectedDetails();
    void runScientificTest();
    bool m_experimentRunning = false;

    LibraryStore m_store;
    QList<GameEntry> m_entries;
    ImportService m_importer;
    QListWidget* m_library = nullptr;
    QLabel* m_details = nullptr;
    QLabel* m_status = nullptr;
};
