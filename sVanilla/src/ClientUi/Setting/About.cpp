#include <QClipboard>

#include <BaseQt/Utility.h>

#include "About.h"
#include "ui_About.h"
#include "version.h"
#include "MainWindow/SApplication.h"
#include "ClientUi/Config/SingleConfig.h"
#include "Logger/Logger.h"

About::About(QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::About)
{
    ui->setupUi(this);
    setUi();
    signalsAndSlots();
}

About::~About()
{
    delete ui;
}

void About::setUi()
{
    const QStringList textList = {tr("About"), tr("Authors"), tr("License")};
    ui->verticalNavigationWidget->setItemList(textList);
    const QStringList iconList({QStringLiteral(":/icon/about.svg"), QStringLiteral(":/icon/author.svg"), QStringLiteral(":/icon/license.svg")});
    ui->verticalNavigationWidget->setIconList(iconList);
    ui->verticalNavigationWidget->setVertical();
    constexpr int navigationWidth = 100;
    ui->verticalNavigationWidget->setColumnWidth(navigationWidth);
    constexpr int navigationRowHeight = 35;
    ui->verticalNavigationWidget->setRowHeight(navigationRowHeight);

    ui->verticalLayoutAppInfo->setAlignment(ui->labelIcon, Qt::AlignCenter);
    ui->labelVerContext->setText(SVNLA_VERSION_STR);
    ui->labelGitHashContext->setText(GIT_HASH);
    ui->labelBranchName->setText(GIT_BRANCH);
    ui->labelBuildTimeContext->setText(SVNLA_BUILD_STR);
    ui->checkDebugLogging->setChecked(SingleConfig::instance().debugLoggingEnabled());
}

void About::signalsAndSlots()
{
    connect(ui->checkDebugLogging, &QCheckBox::toggled, this, [](bool enabled) {
        SingleConfig::instance().setDebugLoggingEnabled(enabled);
        Logger::setDebugLoggingEnabled(enabled);
    });
    connect(ui->verticalNavigationWidget, &Vanilla::ToggleButton::currentItemChanged, ui->stackedWidget, &QStackedWidget::setCurrentIndex);
    connect(ui->btnCopyInfo, &QPushButton::clicked, this, [&]() {
        QString split = ": ";
        QString text = ui->labelVersion->text() + split + ui->labelVerContext->text() + "\r\n" + ui->labelGitHash->text() + split +
                       ui->labelGitHashContext->text() + "\r\n" + ui->labelBransh->text() + split + ui->labelBranchName->text() + "\r\n" +
                       ui->labelBuildTime->text() + split + ui->labelBuildTimeContext->text() + "\r\n";
        QClipboard* clipboard = QGuiApplication::clipboard();
        clipboard->setText(text);
    });
    connect(ui->btnOpenLogDir, &QPushButton::clicked, this, [&]() {
        QString dir = SApplication::appDir() + "/log";
        util::showInFileExplorer(dir);
    });
}
