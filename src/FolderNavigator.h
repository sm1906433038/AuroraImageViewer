#pragma once
#include <QString>
#include <QStringList>
#include <QSet>
#include <functional>

class FolderNavigator {
public:
    static const QSet<QString>& imageExtensions();

    void scanFolder(const QString& filePath);
    QString currentPath() const;
    QString currentFolder() const;
    int currentIndex() const;
    int totalCount() const;
    bool isEmpty() const;

    QString next();
    QString prev();
    void removeCurrentAndAdvance();
    void reloadCurrent(const QString& path);
    void rescan();

private:
    QStringList m_files;
    int m_index = -1;
    QString m_folder;

    static bool naturalLessThan(const QString& a, const QString& b);
};