#include "CoverUtil.h"

#include "NetWork/CNetWork.h"
#include "ClientLog.h"
#include "const_string.h"

#include <QString>
#include <QDir>
#include <QFileInfo>

bool downloadCoverImage(const CoverInfo& coverInfo)
{
    const QString tempPath = QString::fromStdString(coverInfo.path);
    const QString fileName = QString::fromStdString(coverInfo.fileName);
    const QString fullPath = QDir::cleanPath(tempPath + QDir::separator() + fileName + ".jpg");

    QFile::remove(fullPath);

    std::string path = fullPath.toLocal8Bit().toStdString();
    FILE* file = fopen(path.c_str(), "wb");
    if (!file)
    {
        std::string str = strerror(errno);
        MLogE(svanilla::cDownloadModule, "fopen error: {}, filePath: {}", str, path);
        return false;
    }
    network::NetWork netWork;
    const bool downloaded = netWork.get(coverInfo.url, file);
    fclose(file);

    const QFileInfo coverFile(fullPath);
    if (!downloaded || !coverFile.isFile() || coverFile.size() == 0)
    {
        QFile::remove(fullPath);
        MLogW(svanilla::cDownloadModule, "cover download failed");
        return false;
    }
    return true;
}
