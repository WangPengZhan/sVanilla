#include <QStandardPaths>
#include <QMenu>
#include <QFileInfo>

#include <BaseVideoView.h>
#include <Download/FileDownloader.h>
#include <Download/AriaDownloader.h>

#include "DownloadWidget.h"
#include "ui_DownloadWidget.h"
#include "UiDownloader.h"
#include "SUI/Tips/Toast.h"
#include "SUI/Tips/ToastTip.h"
#include "VideoList/VideoData.h"
#include "Utils/UrlProcess.h"
#include "Utils/RunTask.h"
#include "Util/TimerUtil.h"
#include "Storage/StorageManager.h"
#include "Config/SingleConfig.h"
#include "Download/DownloadedListWidget.h"
#include "Storage/DownloadedItemStorage.h"
#include "Storage/DownloadingItemStorage.h"
#include "MainWindow/SApplication.h"
#include "ClientLog.h"
#include "const_string.h"

constexpr bool isMp4 = false;

DownloadWidget::DownloadWidget(QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::DownloadWidget)
    , m_downloadManager(new DownloadManager(this))
{
    ui->setupUi(this);
    setUi();
    signalsAndSlots();
    initHistoryData();
}

DownloadWidget::~DownloadWidget()
{
    delete ui;
}

void DownloadWidget::addDownloadTask(std::shared_ptr<VideoInfoFull> videoInfo)
{
    bool isDownload = sqlite::StorageManager::instance().isDownloaded(videoInfo->getGuid());
    if (isDownload)
    {
        ToastTip::showTip(tr("video has exist"), ToastTip::Warn);
        MLogW(svanilla::cDownloadModule, "addDownloadTask has exist: {}", videoInfo->getGuid());
        return;
    }

    auto copyedVideoInfo = videoInfo;
    copyedVideoInfo->downloadConfig = std::make_shared<DownloadConfig>(*(videoInfo->downloadConfig));
    MLogI(svanilla::cDownloadModule, "addDownloadTask guid: {}, filename: {}", videoInfo->getGuid(), videoInfo->fileName());
    auto taskFunc = [this, copyedVideoInfo]() {
        auto plugin = sApp->pluginManager().getPlugin(copyedVideoInfo->videoView->pluginId);
        if (!plugin)
        {
            return std::shared_ptr<download::FileDownloader>{};
        }
        auto downloader = plugin->getDownloader(*copyedVideoInfo);
        return downloader;
    };
    auto callback = [this, copyedVideoInfo](std::shared_ptr<download::FileDownloader> downloader) {
        if (!downloader)
        {
            MLogI(svanilla::cDownloadModule, "downloader error, path: {}, filename: {}", copyedVideoInfo->downloadConfig->downloadDir,
                  copyedVideoInfo->fileName());
            ToastTip::showTip(tr("add video download failed!"), ToastTip::Error);
            return;
        }
        addDownloadingItem(downloader, copyedVideoInfo);
    };
    runTask(taskFunc, callback, this);
}

void DownloadWidget::addDownloadingItem(std::shared_ptr<download::FileDownloader> downloader, std::shared_ptr<VideoInfoFull> videoInfo)
{
    MLogI(svanilla::cDownloadModule, "addDownloadTask: {}", videoInfo->getGuid());
    if (downloader->path().empty())
    {
        return;
    }
    std::string fullPath = downloader->path();
    if (fullPath.back() != '/' && fullPath.back() != '\\')
    {
        fullPath += '/';
    }
    fullPath += downloader->filename();

    std::string uri;
    if (auto ariaDownloader = std::dynamic_pointer_cast<download::AriaDownloader>(downloader); ariaDownloader && !ariaDownloader->uris().empty())
    {
        uri = ariaDownloader->uris().front();
    }
    auto uiDownloader = std::make_shared<UiDownloader>(downloader, videoInfo, std::move(fullPath), std::move(uri));
    uiDownloader->setStatus(UiDownloader::Ready);

    addDownloadingItem(uiDownloader);
}

void DownloadWidget::addDownloadedItem(std::shared_ptr<VideoInfoFull> videoInfo)
{
    MLogI(svanilla::cDownloadModule, "addDownloadedItem: {}", videoInfo->getGuid());
    ui->downloadedListWidget->addDownloadedItem(videoInfo);
}

std::shared_ptr<VideoInfoFull> DownloadWidget::downloadingItemToVideoInfoFull(const DownloadingItem& item)
{
    auto res = std::make_shared<VideoInfoFull>();
    res->downloadConfig = std::make_shared<DownloadConfig>();
    QFileInfo info(QString::fromStdString(item.filePath));
    res->downloadConfig->downloadDir = info.absolutePath().toStdString();
    res->downloadConfig->nameRule = info.completeBaseName().toStdString();
    res->videoView = std::make_shared<adapter::BaseVideoView>();
    res->videoView->pluginId = item.pluginId;
    res->videoView->fileType = static_cast<adapter::FileType>(item.fileType);
    res->videoView->Identifier = item.id;
    res->videoView->IdType = item.idType;
    res->videoView->Cover = item.coverPath;
    res->videoView->Title = item.title;
    res->videoView->Publisher = item.author;
    res->videoView->Option1 = item.option1;
    res->videoView->Option2 = item.option2;
    res->videoView->Option3 = item.option3;
    res->videoView->Duration = formatDuration(item.duration);
    res->videoView->fileExtension = item.fileExtension;
    return res;
}

std::shared_ptr<VideoInfoFull> DownloadWidget::finishItemToVideoInfoFull(const DownloadedItem& item)
{
    auto res = std::make_shared<VideoInfoFull>();
    res->downloadConfig = std::make_shared<DownloadConfig>();
    QFileInfo info(QString::fromStdString(item.filePath));
    res->downloadConfig->downloadDir = info.absolutePath().toStdString();
    res->downloadConfig->nameRule = info.completeBaseName().toStdString();
    res->videoView = std::make_shared<adapter::BaseVideoView>();
    res->videoView->pluginId = item.pluginId;
    res->videoView->fileType = static_cast<adapter::FileType>(item.fileType);
    res->videoView->Option1 = item.option1;
    res->videoView->Option2 = item.option2;
    res->videoView->Option3 = item.option3;
    res->videoView->Cover = item.coverPath;
    res->videoView->Identifier = item.id;
    res->videoView->IdType = item.idType;
    res->videoView->Title = item.title;
    res->videoView->Publisher = item.author;
    res->videoView->Duration = formatDuration(item.duration);
    res->videoView->fileExtension = item.fileExtension;
    return res;
}

void DownloadWidget::resizeEvent(QResizeEvent* event)
{
    const auto needHide = this->width() < 650;
    ui->btnFilter->setVisible(!needHide);
    ui->btnSort->setVisible(!needHide);
    ui->lineEditSearch->setVisible(!needHide);
    QWidget::resizeEvent(event);
}

void DownloadWidget::setUi()
{
    const QStringList textList = {tr("Downloading"), tr("Completed")};
    ui->horizonNavigation->setItemList(textList);
    const QStringList iconList({QStringLiteral(":/icon/downloading.svg"), QStringLiteral(":/icon/completed.svg")});
    ui->horizonNavigation->setIconList(iconList);
    constexpr int horizonNavigationWidth = 120;
    ui->horizonNavigation->setColumnWidth(horizonNavigationWidth);
    ui->horizonNavigation->setFixedHeight(30);
    ui->stackedWidget->setCurrentWidget(ui->widgetDownloading);
    ui->downloadingListWidget->setInfoPanelSignal(ui->downloadingInfoWidget);
    ui->downloadedListWidget->setInfoPanelSignal(ui->downloadedInfoWidget);
    createSelectedActionMenu();
}

void DownloadWidget::signalsAndSlots()
{
    connect(ui->horizonNavigation, &Vanilla::ToggleButton::currentItemChanged, this, &DownloadWidget::onNavigationChanged);

    connect(this, &DownloadWidget::sigDownloadTask, this, &DownloadWidget::addDownloadTask);
    connect(ui->btnStartAll, &QPushButton::clicked, ui->downloadingListWidget, &DownloadingListWidget::startAll);
    connect(ui->btnStopAll, &QPushButton::clicked, ui->downloadingListWidget, &DownloadingListWidget::pauseAll);
    connect(ui->btnDeleteAll, &QPushButton::clicked, ui->downloadingListWidget, &DownloadingListWidget::deleteAll);
    connect(ui->downloadingListWidget, &DownloadingListWidget::finished, this, &DownloadWidget::addDownloadedItem);
    connect(ui->downloadingListWidget, &DownloadingListWidget::downloadingCountChanged, this, [&](int downloading, int downloadError) {
        setDownloadingNumber(downloading);
        setDownloadErrorNumber(downloadError);
    });
    connect(ui->downloadedListWidget, &DownloadedListWidget::downloadedCountChanged, this, &DownloadWidget::setDownloadedNumber);

    connect(ui->btnClearAll, &QPushButton::clicked, ui->downloadedListWidget, &DownloadedListWidget::clearAll);
    connect(ui->btnRedownload, &QPushButton::clicked, ui->downloadedListWidget, &DownloadedListWidget::reloadAll);
    connect(ui->btnScaned, &QPushButton::clicked, ui->downloadedListWidget, &DownloadedListWidget::scan);
    connect(ui->downloadedListWidget, &DownloadedListWidget::reloadItem, this, &DownloadWidget::addDownloadTask);
    connect(ui->downloadingListWidget, &DownloadingListWidget::reloadItem, this, &DownloadWidget::addDownloadTask);
}

void DownloadWidget::initHistoryData()
{
    auto taskHistoryDownloading = [this]() {
        auto downloadingStorage = sqlite::StorageManager::instance().downloadingStorage();
        auto downloadingItems = downloadingStorage->lastItems();
        for (const auto& item : downloadingItems)
        {
            addDownloadTask(downloadingItemToVideoInfoFull(item));
        }
    };
    sApp->threadPool().enqueue(taskHistoryDownloading);
    auto taskHistoryDownloaded = [this]() {
        auto downloadedStorage = sqlite::StorageManager::instance().downloadedItemStorage();
        auto downloadedItems = downloadedStorage->lastItems();
        for (auto it = downloadedItems.rbegin(); it != downloadedItems.rend(); ++it)
        {
            emit ui->downloadingListWidget->finished(finishItemToVideoInfoFull(*it));
        }
    };
    sApp->threadPool().enqueue(taskHistoryDownloaded);
}

void DownloadWidget::addDownloadingItem(const std::shared_ptr<UiDownloader>& uiDownloader)
{
    ToastTip::showTip(tr("video add to download!"), ToastTip::Success);
    ui->downloadingListWidget->addDownloadItem(uiDownloader);
    m_downloadManager->addItem(uiDownloader);
}

void DownloadWidget::createSelectedActionMenu()
{
    const auto& btn = ui->btnSelectionAciton;
    auto* const menu = new QMenu(btn);
    connect(btn, &QPushButton::clicked, [btn, menu]() {
        const QPoint pos = btn->mapToGlobal(QPoint(0, -menu->sizeHint().height()));
        menu->exec(pos);
    });

    auto* startAction = new QAction(tr("Start Selected"), menu);
    menu->addAction(startAction);
    connect(startAction, &QAction::triggered, ui->downloadingListWidget, &DownloadingListWidget::startSelectedItem);

    auto* pauseAction = new QAction(tr("Pause Selected"), menu);
    menu->addAction(pauseAction);

    auto* deleteAction = new QAction(tr("Delete Selected"), menu);
    menu->addAction(deleteAction);
    connect(deleteAction, &QAction::triggered, ui->downloadingListWidget, &DownloadingListWidget::deleteSelectedItem);
}

void DownloadWidget::setDownloadingNumber(int number)
{
    ui->widgetDownNumber->setDownloadingNumber(number);
    emit downloadingCountChanged(number);
}

void DownloadWidget::setDownloadErrorNumber(int number)
{
    ui->widgetDownNumber->setDownloadErrorNumber(number);
}

void DownloadWidget::setDownloadedNumber(int number)
{
    emit downloadedCountChanged(number);
}

void DownloadWidget::onNavigationChanged(int index)
{
    ui->stackedWidget->setCurrentIndex(index);

    switch (static_cast<NavigationIndex>(index))
    {
    case NavigationIndex::Downloading:
    {
        break;
    }
    case NavigationIndex::Completed:
    {
        ui->downloadedListWidget->scan();
        break;
    }
    default:
    {
        break;
    }
    }
}
