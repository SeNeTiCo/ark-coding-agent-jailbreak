#pragma once

#include "library/game_entry.hpp"

#include <QList>
#include <QString>

class LibraryStore {
public:
    explicit LibraryStore(QString filePath);
    [[nodiscard]] QList<GameEntry> load(QString* error = nullptr) const;
    bool save(const QList<GameEntry>& entries, QString* error = nullptr) const;
    [[nodiscard]] QString filePath() const { return m_filePath; }

private:
    QString m_filePath;
};
