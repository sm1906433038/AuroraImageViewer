#include "FolderNavigator.h"
#include <QDir>
#include <QFileInfo>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shlwapi.h>
#endif

const QSet<QString>& FolderNavigator::imageExtensions() {
    static const QSet<QString> exts = {
        ".png", ".jpg", ".jpeg", ".bmp", ".gif",
        ".tiff", ".tif", ".webp", ".ico"
    };
    return exts;
}

bool FolderNavigator::naturalLessThan(const QString& a, const QString& b) {
#ifdef Q_OS_WIN
    return StrCmpLogicalW(
        reinterpret_cast<LPCWSTR>(a.utf16()),
        reinterpret_cast<LPCWSTR>(b.utf16())) < 0;
#else
    return a.toLower() < b.toLower();
#endif
}

void FolderNavigator::scanFolder(const QString& filePath) {
    QFileInfo fi(filePath);
    m_folder = fi.absolutePath();
    QString target = fi.absoluteFilePath();

    QDir dir(m_folder);
    auto entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);

    m_files.clear();
    const auto& exts = imageExtensions();
    for (const auto& entry : entries) {
        QString suffix = "." + entry.suffix().toLower();
        if (exts.contains(suffix))
            m_files.append(entry.absoluteFilePath());
    }

    std::sort(m_files.begin(), m_files.end(), naturalLessThan);

    m_index = m_files.indexOf(target);
    if (m_index < 0 && !m_files.isEmpty())
        m_index = 0;
}

QString FolderNavigator::currentPath() const {
    if (m_index >= 0 && m_index < m_files.size())
        return m_files[m_index];
    return {};
}

QString FolderNavigator::currentFolder() const { return m_folder; }
int FolderNavigator::currentIndex() const { return m_index; }
int FolderNavigator::totalCount() const { return m_files.size(); }
bool FolderNavigator::isEmpty() const { return m_files.isEmpty(); }

QString FolderNavigator::next() {
    if (m_files.isEmpty()) return {};
    m_index = (m_index + 1) % m_files.size();
    return m_files[m_index];
}

QString FolderNavigator::prev() {
    if (m_files.isEmpty()) return {};
    m_index = (m_index - 1 + m_files.size()) % m_files.size();
    return m_files[m_index];
}

void FolderNavigator::removeCurrentAndAdvance() {
    if (m_index < 0 || m_index >= m_files.size()) return;
    m_files.removeAt(m_index);
    if (m_files.isEmpty()) {
        m_index = -1;
    } else if (m_index >= m_files.size()) {
        m_index = 0;
    }
}

void FolderNavigator::reloadCurrent(const QString& path) {
    if (m_index >= 0 && m_index < m_files.size())
        m_files[m_index] = path;
}

void FolderNavigator::rescan() {
    if (m_folder.isEmpty()) return;
    QString currentFile = currentPath();

    QDir dir(m_folder);
    auto entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);

    m_files.clear();
    const auto& exts = imageExtensions();
    for (const auto& entry : entries) {
        QString suffix = "." + entry.suffix().toLower();
        if (exts.contains(suffix))
            m_files.append(entry.absoluteFilePath());
    }

    std::sort(m_files.begin(), m_files.end(), naturalLessThan);

    if (!currentFile.isEmpty()) {
        m_index = m_files.indexOf(currentFile);
        if (m_index < 0 && !m_files.isEmpty())
            m_index = qMin(m_index, m_files.size() - 1);
        if (m_index < 0 && !m_files.isEmpty())
            m_index = 0;
    } else {
        m_index = m_files.isEmpty() ? -1 : 0;
    }
}