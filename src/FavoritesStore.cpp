#include "FavoritesStore.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>

void FavoritesStore::load(const QString& folder) {
    m_filePath = QDir(folder).filePath(".favorites.json");
    m_favorites.clear();

    QFile f(m_filePath);
    if (!f.open(QIODevice::ReadOnly)) return;

    auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;

    for (const auto& v : doc.array())
        m_favorites.insert(v.toString());
}

void FavoritesStore::save() {
    if (m_filePath.isEmpty()) return;

    if (m_favorites.isEmpty()) {
        QFile::remove(m_filePath);
        return;
    }

    QJsonArray arr;
    auto sorted = m_favorites.values();
    std::sort(sorted.begin(), sorted.end());
    for (const auto& s : sorted)
        arr.append(s);

    QFile f(m_filePath);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

bool FavoritesStore::isFavorite(const QString& filename) const {
    return m_favorites.contains(filename);
}

void FavoritesStore::toggle(const QString& filename) {
    if (m_favorites.contains(filename))
        m_favorites.remove(filename);
    else
        m_favorites.insert(filename);
    save();
}

void FavoritesStore::remove(const QString& filename) {
    if (m_favorites.remove(filename))
        save();
}