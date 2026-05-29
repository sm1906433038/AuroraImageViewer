#pragma once
#include <QString>
#include <QSet>
#include <QJsonArray>

class FavoritesStore {
public:
    void load(const QString& folder);
    void save();

    bool isFavorite(const QString& filename) const;
    void toggle(const QString& filename);
    void remove(const QString& filename);

private:
    QString m_filePath;
    QSet<QString> m_favorites;
};