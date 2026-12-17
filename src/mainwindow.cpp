#include "mainwindow.h"

#include "server/httpserver.h"
#include "util/fileicons.h"
#include "util/mdnsresponder.h"
#include "util/netutil.h"
#include "util/qrutil.h"

#include <QAction>
#include <QAbstractItemModel>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPrinter>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaMetaData>

namespace {

constexpr quint16 kFallbackPort = 8080;
constexpr const char *kLocalName = "dadrop";

constexpr int TypeRole = Qt::UserRole;
constexpr int PayloadRole = Qt::UserRole + 1;
constexpr int SharedIdRole = Qt::UserRole + 2;
constexpr int ReceivedRole = Qt::UserRole + 3;

QPixmap asset(const QString &name, int height)
{
    QPixmap pm(QStringLiteral(":/assets/") + name);
    if (pm.isNull())
        return pm;
    return pm.scaledToHeight(height, Qt::FastTransformation);
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Da Drop");
    resize(1280, 760);
    setMinimumSize(980, 680);
    setAcceptDrops(true);
    buildUi();

    m_server = new HttpServer(this);
    connect(m_server, &HttpServer::textReceived, this, &MainWindow::onTextReceived);
    connect(m_server, &HttpServer::fileReceived, this, &MainWindow::onFileReceived);
    connect(m_server, &HttpServer::uploadProgress, this, &MainWindow::onUploadProgress);
    connect(m_server, &HttpServer::errorOccurred, this, &MainWindow::onServerError);
    connect(m_server, &HttpServer::connectedClientsChanged, this, &MainWindow::onClientsChanged);
    startServer();

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::updateAddress);
    timer->start(5000);
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    central->setObjectName("root");
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(20, 12, 20, 14);
    root->setSpacing(9);

    // Header: 大Drop logo, "Da Drop" badge, w cat mascot meowwww
    auto *header = new QHBoxLayout();
    header->setSpacing(16);

    auto *logoLabel = new QLabel(central);
    const QPixmap logo = asset("logo.png", 64);
    if (logo.isNull()) {
        logoLabel->setText("&#22823; Drop");
        logoLabel->setObjectName("title");
    } else {
        logoLabel->setPixmap(logo);
        logoLabel->setObjectName("logoImg");
    }

    auto *badgeLabel = new QLabel("Da Drop", central);
    badgeLabel->setObjectName("badge");

    auto *catLabel = new QLabel(central);
    const QPixmap cat = asset("cat.png", 58);
    catLabel->setPixmap(cat);
    catLabel->setObjectName("catImg");

    header->addWidget(logoLabel, 0, Qt::AlignLeft | Qt::AlignVCenter);
    header->addWidget(badgeLabel, 0, Qt::AlignLeft | Qt::AlignVCenter);
    auto *subtitle = new QLabel("Send text and files between your laptop and phone. No internet needed.", central);
    subtitle->setObjectName("subtitle");
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setWordWrap(true);
    header->addWidget(subtitle, 2);
    header->addStretch(1);
    header->addWidget(catLabel, 0, Qt::AlignRight | Qt::AlignVCenter);

    // Connection card: QR code + address + status pill
    auto *card = new QFrame(central);
    card->setObjectName("card");
    auto *cardLayout = new QHBoxLayout(card);
    cardLayout->setContentsMargins(14, 12, 14, 12);
    cardLayout->setSpacing(18);

    m_qrLabel = new QLabel(card);
    m_qrLabel->setObjectName("qr");
    m_qrLabel->setFixedSize(140, 140);
    m_qrLabel->setAlignment(Qt::AlignCenter);

    auto *info = new QVBoxLayout();
    info->setSpacing(7);

    auto *hint = new QLabel("Scan with your phone's camera,\nor open this address:", card);
    hint->setObjectName("hint");

    m_addressLabel = new QLabel("Starting...", card);
    m_addressLabel->setObjectName("address");
    m_addressLabel->setWordWrap(true);
    m_addressLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_addressLabel->setTextFormat(Qt::RichText);

    auto *addressRow = new QHBoxLayout();
    addressRow->setSpacing(8);
    addressRow->addWidget(m_addressLabel, 1);
    auto *copyAddressBtn = new QPushButton("Copy", card);
    copyAddressBtn->setObjectName("ghostBtn");
    copyAddressBtn->setCursor(Qt::PointingHandCursor);
    copyAddressBtn->setToolTip("Copy the phone connection address");
    connect(copyAddressBtn, &QPushButton::clicked, this, [this]() {
        if (!m_lastQrText.isEmpty()) {
            QGuiApplication::clipboard()->setText(m_lastQrText);
            m_progressLabel->setText("Connection address copied");
        }
    });
    addressRow->addWidget(copyAddressBtn, 0, Qt::AlignVCenter);

    m_clientsLabel = new QLabel(card);
    m_clientsLabel->setObjectName("connPill");
    m_clientsLabel->setText("Waiting for a phone...");
    m_clientsLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_clientsLabel->setProperty("connected", false);

    info->addWidget(hint);
    info->addLayout(addressRow);
    info->addWidget(m_clientsLabel);
    info->addStretch(1);
    cardLayout->addWidget(m_qrLabel);
    cardLayout->addLayout(info, 2);

    auto *tipsCard = new QFrame(card);
    tipsCard->setObjectName("tipsCard");
    auto *tipsLayout = new QVBoxLayout(tipsCard);
    tipsLayout->setContentsMargins(14, 10, 14, 10);
    tipsLayout->setSpacing(6);
    auto *tipsTitle = new QLabel("Connection Tips", tipsCard);
    tipsTitle->setObjectName("tipsTitle");
    auto *tipsText = new QLabel(
        "★ Make sure both devices are on the same Wi-Fi or hotspot.\n"
        "★ Keep Da Drop running while you transfer files.",
        tipsCard);
    tipsText->setObjectName("tipsText");
    tipsText->setWordWrap(true);
    tipsLayout->addWidget(tipsTitle);
    tipsLayout->addWidget(tipsText);
    cardLayout->addWidget(tipsCard, 2);

    // Share with your phone section type shi
    auto *shareTitle = new QLabel("➤  Share with your phone", central);
    shareTitle->setObjectName("section");

    // Share text row
    auto *textRow = new QHBoxLayout();
    textRow->setSpacing(8);
    m_textInput = new QLineEdit(central);
    m_textInput->setPlaceholderText("Type text to share with your phone...");
    m_textInput->setObjectName("textInput");
    auto *textBtn = new QPushButton("Share text", central);
    textBtn->setObjectName("smallBtn");
    textBtn->setCursor(Qt::PointingHandCursor);
    textRow->addWidget(m_textInput, 1);
    textRow->addWidget(textBtn);

    connect(textBtn, &QPushButton::clicked, this, &MainWindow::shareTextFromInput);
    connect(m_textInput, &QLineEdit::returnPressed, this, &MainWindow::shareTextFromInput);

    // Activity table
    auto *activityTitle = new QLabel("▮  Activity", central);
    activityTitle->setObjectName("section");

    m_table = new QTableWidget(central);
    m_table->setObjectName("list");
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({"", "Name", "Info", "Actions"});
    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 72);   // checkbox + icon (wider for checkbox visibility & hit area)
    m_table->setColumnWidth(3, 260);  // actions (wider for all buttons at 1366x768 & 1920x1080)
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);  // multi-select (Ctrl/Shift)
    m_table->setFocusPolicy(Qt::StrongFocus);  // ensure keyboard selection works
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(56);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QTableWidget::customContextMenuRequested, this, &MainWindow::showListMenu);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &MainWindow::onItemSelectionChanged);

    // Ensure header labels align with content
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignVCenter | Qt::AlignLeft);

    m_countLabel = new QLabel("", central);
    m_countLabel->setObjectName("hint");

    auto *activityStack = new QStackedWidget(central);
    auto *emptyState = new QFrame(activityStack);
    emptyState->setObjectName("emptyState");
    auto *emptyLayout = new QVBoxLayout(emptyState);
    emptyLayout->setContentsMargins(12, 12, 12, 12);
    emptyLayout->setSpacing(5);
    emptyLayout->setAlignment(Qt::AlignCenter);
    auto *emptyArt = new QLabel(emptyState);
    emptyArt->setPixmap(asset("cat.png", 82));
    emptyArt->setAlignment(Qt::AlignCenter);
    auto *emptyTitle = new QLabel("No files received yet!", emptyState);
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto *emptyCaption = new QLabel("Send something from your phone to get started.", emptyState);
    emptyCaption->setObjectName("emptyCaption");
    emptyCaption->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyArt);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyCaption);
    activityStack->addWidget(emptyState);
    activityStack->addWidget(m_table);
    const auto updateActivityView = [this, activityStack, emptyState]() {
        m_countLabel->setText(QString("(%1)").arg(m_table->rowCount()));
        if (m_table->rowCount() == 0)
            activityStack->setCurrentWidget(emptyState);
        else
            activityStack->setCurrentWidget(m_table);
    };
    connect(m_table->model(), &QAbstractItemModel::rowsInserted, this,
            [updateActivityView]() { updateActivityView(); });
    connect(m_table->model(), &QAbstractItemModel::rowsRemoved, this,
            [updateActivityView]() { updateActivityView(); });
    updateActivityView();

    // Action buttons (ghost style)
    m_previewBtn = new QPushButton("Preview", central);
    m_previewBtn->setObjectName("ghostBtn");
    m_previewBtn->setCursor(Qt::PointingHandCursor);
    m_previewBtn->setEnabled(false);
    m_removeBtn = new QPushButton("Remove", central);
    m_removeBtn->setObjectName("ghostBtn");
    m_removeBtn->setCursor(Qt::PointingHandCursor);
    m_removeBtn->setEnabled(false);
    m_clearBtn = new QPushButton("Clear all", central);
    m_clearBtn->setObjectName("ghostBtn");
    m_clearBtn->setCursor(Qt::PointingHandCursor);
    m_convertBtn = new QPushButton("Create PDF", central);
    m_convertBtn->setObjectName("ghostBtn");
    m_convertBtn->setCursor(Qt::PointingHandCursor);
    m_convertBtn->setEnabled(false);

    connect(m_previewBtn, &QPushButton::clicked, this, &MainWindow::previewSelected);
    connect(m_removeBtn, &QPushButton::clicked, this, &MainWindow::removeSelectedItems);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::clearAll);
    connect(m_convertBtn, &QPushButton::clicked, this, &MainWindow::convertToPdf);

    // Bulk action bar (shown when items are checked)
    m_bulkBar = new QWidget(central);
    m_bulkBar->setObjectName("bulkBar");
    auto *bulkLayout = new QHBoxLayout(m_bulkBar);
    bulkLayout->setContentsMargins(12, 8, 12, 8);
    bulkLayout->setSpacing(8);
    m_bulkCountLabel = new QLabel("", m_bulkBar);
    m_bulkCountLabel->setObjectName("bulkCount");
    bulkLayout->addWidget(m_bulkCountLabel);
    bulkLayout->addStretch(1);
    m_bulkPreviewBtn = new QPushButton("Preview", m_bulkBar);
    m_bulkPreviewBtn->setObjectName("ghostBtn");
    m_bulkPreviewBtn->setCursor(Qt::PointingHandCursor);
    m_bulkDownloadBtn = new QPushButton("Download", m_bulkBar);
    m_bulkDownloadBtn->setObjectName("ghostBtn");
    m_bulkDownloadBtn->setCursor(Qt::PointingHandCursor);
    m_bulkConvertBtn = new QPushButton("Convert", m_bulkBar);
    m_bulkConvertBtn->setObjectName("ghostBtn");
    m_bulkConvertBtn->setCursor(Qt::PointingHandCursor);
    m_bulkClearBtn = new QPushButton("Clear selection", m_bulkBar);
    m_bulkClearBtn->setObjectName("ghostBtn");
    m_bulkClearBtn->setCursor(Qt::PointingHandCursor);
    connect(m_bulkPreviewBtn, &QPushButton::clicked, this, &MainWindow::onBulkPreview);
    connect(m_bulkDownloadBtn, &QPushButton::clicked, this, &MainWindow::onBulkDownload);
    connect(m_bulkConvertBtn, &QPushButton::clicked, this, &MainWindow::onConvertChecked);
    connect(m_bulkClearBtn, &QPushButton::clicked, this, [this]() { m_table->clearSelection(); });
    bulkLayout->addWidget(m_bulkPreviewBtn);
    bulkLayout->addWidget(m_bulkDownloadBtn);
    bulkLayout->addWidget(m_bulkConvertBtn);
    bulkLayout->addWidget(m_bulkClearBtn);

    // Document Converter Panel
    setupConverterPanel();

    auto *tableHeader = new QHBoxLayout();
    tableHeader->setSpacing(8);
    tableHeader->addWidget(activityTitle);
    tableHeader->addWidget(m_countLabel);
    tableHeader->addStretch(1);
    auto *filesBtn = new QPushButton("Select files", central);
    filesBtn->setObjectName("ghostBtn");
    filesBtn->setCursor(Qt::PointingHandCursor);
    filesBtn->setToolTip("Choose files to share, or drag them into this window");
    connect(filesBtn, &QPushButton::clicked, this, &MainWindow::chooseFilesToShare);
    tableHeader->addWidget(filesBtn);
    tableHeader->addWidget(m_previewBtn);
    tableHeader->addWidget(m_removeBtn);
    tableHeader->addWidget(m_clearBtn);
    tableHeader->addWidget(m_convertBtn);

    m_progressLabel = new QLabel("", central);
    m_progressLabel->setObjectName("status");

    // Footer
    auto *footer = new QFrame(central);
    footer->setObjectName("footer");
    auto *bottom = new QHBoxLayout(footer);
    bottom->setContentsMargins(12, 6, 8, 6);
    m_statusLabel = new QLabel("Server running - ready to receive files!", footer);
    m_statusLabel->setObjectName("footerStatus");
    auto *folderBtn = new QPushButton("Open received folder", footer);
    folderBtn->setObjectName("primaryBtn");
    folderBtn->setCursor(Qt::PointingHandCursor);
    connect(folderBtn, &QPushButton::clicked, this, &MainWindow::openReceivedFolder);
    bottom->addWidget(m_statusLabel, 1);
    bottom->addWidget(folderBtn);

    root->addLayout(header);
    root->addWidget(card);
    root->addWidget(shareTitle);
    root->addLayout(textRow);
    root->addLayout(tableHeader);
    root->addWidget(activityStack, 1);
    root->addWidget(m_bulkBar);
    root->addWidget(m_progressLabel);
    root->addWidget(m_converterPanel);
    root->addWidget(footer);
    setCentralWidget(central);

    setStyleSheet(R"(
        #root { background: #f5eee5; }
        QLabel { color: #1d1815; font-family: "Courier New"; font-weight: bold; }
        #title { font-size: 22px; }
        #logoImg, #catImg { image-rendering: pixelated; }
        #badge { font-size: 16px; color: #1d1815; margin-left: 6px; }
        #subtitle { font-size: 13px; color: #1d1815; font-weight: normal; }

        #card {
            background: #fbf7ef; border: 3px solid #1d1815; border-radius: 16px;
        }
        #qr { background: #ffffff; border: 2px solid #1d1815; border-radius: 8px; }
        #hint { font-size: 12px; color: #6f655b; font-weight: normal; }
        #address { font-size: 15px; padding: 2px 0; }
        #tipsCard { background: #f5eee5; border: 2px solid #1d1815; border-radius: 12px; }
        #tipsTitle { font-size: 14px; }
        #tipsText { font-size: 12px; font-weight: normal; }
        #connPill {
            border: 2px solid #1d1815; border-radius: 999px;
            padding: 4px 10px; font-size: 12px; background: #fbf7ef; min-width: 0;
        }
        #connPill[connected="false"] { color: #6f655b; }
        #connPill[connected="true"] { color: #2e9e5b; }
        #section { font-size: 14px; }
        #status { font-size: 12px; color: #6f655b; font-weight: normal; }
        #footer { background: #fbf7ef; border: 3px solid #1d1815; border-radius: 18px; }
        #footerStatus {
            background: #1d1815; color: #f5eee5; border-radius: 999px;
            padding: 8px 14px; font-size: 12px;
        }

        QLineEdit#textInput { background: #fbf7ef; border: 2px solid #1d1815; border-radius: 10px;
                              padding: 8px 10px; font-size: 15px; color: #1d1815; }
        QLineEdit#textInput:focus { background: #ffffff; }

        QStackedWidget { background: transparent; }
        #emptyState {
            background: #fbf7ef; border: 2px dashed #1d1815; border-radius: 12px;
        }
        #emptyTitle { font-size: 20px; }
        #emptyCaption { font-size: 14px; color: #6f655b; font-weight: normal; }

        /* Table/List - match phone .list style */
        #list {
            background: #f5eee5;  /* phone uses --bg for list bg */
            border: 2px solid #1d1815; border-radius: 10px;
            font-size: 12px; color: #1d1815; outline: 0;
        }
        #list::item { border: none; }
        QHeaderView::section {
            background: #fbf7ef; border: none; border-bottom: 2px solid #1d1815;
            font-size: 12px; color: #6f655b; font-weight: bold; padding: 6px; font-family: "Courier New";
        }
        /* Row styling like phone: dashed separator, padding */
        QTableWidget::item {
            padding: 8px 10px; border-bottom: 2px dashed #cfc5b3;
        }
        QTableWidget::item:selected { background: #e9e0cf; color: #1d1815; }
        /* Checked row tint (bulk selection) */
        QTableWidget::item[checked="true"] { background: #e9e0cf; }
        QTableWidget { gridline-color: transparent; show-grid: false; }

        QScrollBar:vertical { background: #f5eee5; width: 14px; border-left: 2px solid #1d1815; }
        QScrollBar::handle:vertical { background: #1d1815; min-height: 28px; margin: 2px; border-radius: 3px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }

        /* Buttons with double-border shadow like phone */
        #primaryBtn {
            background: #1d1815; color: #f5eee5; border: 0; border-radius: 10px;
            padding: 12px 20px; font-weight: bold; font-size: 15px; font-family: "Courier New";
            /* box-shadow: 0 0 0 3px #fbf7ef, 0 0 0 5px #1d1815; */  /* Qt doesn't support box-shadow */
        }
        #primaryBtn:hover { background: #3a322c; }
        #ghostBtn {
            background: transparent; color: #1d1815; border: 2px solid #1d1815;
            border-radius: 8px; padding: 6px 10px; font-weight: bold; font-size: 12px; font-family: "Courier New";
        }
        #ghostBtn:hover { background: #e9e0cf; }
        #ghostBtn:disabled { color: #bdb2a0; border-color: #bdb2a0; }
        #smallBtn { background: #1d1815; color: #f5eee5; border: 0; border-radius: 8px;
                    padding: 6px 10px; font-weight: bold; font-size: 12px; font-family: "Courier New"; }
        #smallBtn:hover { background: #3a322c; }

        QMenu { background: #fbf7ef; border: 2px solid #1d1815; color: #1d1815; font-family: "Courier New"; }
        QMenu::item { padding: 6px 18px; }
        QMenu::item:selected { background: #e9e0cf; }

        /* Preview dialog - dark overlay like phone modal */
        QDialog#previewDialog {
            background: rgba(20, 16, 14, 0.9);
        }
        QDialog#previewDialog > QWidget {
            background: #f5eee5;  /* inner content panel */
            border: 3px solid #1d1815; border-radius: 16px;
        }

        QPlainTextEdit { background: #fbf7ef; border: 2px solid #1d1815; border-radius: 10px;
                         font-size: 13px; color: #1d1815; font-family: "Courier New"; }

        QCheckBox { font-family: "Courier New"; color: #1d1815; spacing: 6px; }
        QCheckBox::indicator { width: 20px; height: 20px; border: 2px solid #1d1815; border-radius: 3px; background: #fbf7ef; }
        QCheckBox::indicator:checked { background: #1d1815; image: url(data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHdpZHRoPSIxMiIgaGVpZ2h0PSI5IiB2aWV3Qm94PSIwIDAgMTIgOSI+PHBhdGggZmlsbD0iI2Y1ZWVlNSIgZD0iTTEwLjUgMUwyLjUgOWwtMy0zIDEuNS0xLjUgMS41IDEuNSA1LjUtNS41eiIvPjwvc3ZnPg==); }
        QCheckBox::indicator:hover { border-color: #3a322c; }

        #bulkBar { background: #e9e0cf; border: 2px solid #1d1815; border-radius: 10px; padding: 8px; }
        #bulkCount { font-size: 12px; color: #1d1815; }

        #converterPanel { background: #fbf7ef; border: 3px solid #1d1815; border-radius: 14px; padding: 12px; }
        #converterLabel { font-size: 14px; color: #1d1815; }

        QComboBox { background: #fbf7ef; border: 2px solid #1d1815; border-radius: 8px; padding: 6px 10px; font-size: 13px; color: #1d1815; font-family: "Courier New"; min-width: 120px; }
        QComboBox:focus { background: #ffffff; }
        QComboBox::drop-down { border: none; width: 24px; }
        QComboBox::down-arrow { image: url(data:image/svg+xml;base64,PHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHdpZHRoPSIxMiIgaGVpZ2h0PSI5IiB2aWV3Qm94PSIwIDAgMTIgOSI+PHBhdGggZmlsbD0iIzFkMTgxNSIgZD0iTTEwLjUgMUwyLjUgOWwtMy0zIDEuNS0xLjUgMS41IDEuNSA1LjUtNS41eiIvPj48L3N2Zz4=); width: 12px; height: 9px; }
    )");

    m_bulkBar->hide();
    m_converterPanel->hide();
}

void MainWindow::startServer()
{
    const QString folder =
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/DaDrop";
    QDir().mkpath(folder);
    m_server->setSaveFolder(folder);

    if (m_server->start(80) || m_server->start(kFallbackPort)) {
        m_statusLabel->setText("Server running - ready to receive files!");
        m_mdns = new MdnsResponder(this);
        if (!m_mdns->start(kLocalName)) {
            delete m_mdns;
            m_mdns = nullptr;
        }
    } else {
        m_statusLabel->setText("Could not start the server (ports 80 and 8080 are both in use)");
    }
    updateAddress();
}

void MainWindow::updateAddress()
{
    QString url;
    QString html;
    if (!m_server->isRunning()) {
        html = "Server not running";
    } else {
        const QString ip = NetUtil::bestLocalAddress();
        if (ip.isEmpty()) {
            html = "No network found.<br>Connect to Wi-Fi or a hotspot.";
        } else {
            const QString suffix =
                m_server->port() == 80 ? QString() : QString(":%1").arg(m_server->port());
            url = "http://" + ip + suffix;
            html = url;
            if (m_mdns) {
                html += QString("<br><span style='font-size:12px;color:#6f655b'>or <b>http://%1%2</b></span>")
                            .arg(m_mdns->hostName(), suffix);
            }
        }
    }
    m_addressLabel->setText(html);

    if (url != m_lastQrText) {
        m_lastQrText = url;
        if (url.isEmpty())
            m_qrLabel->clear();
        else
            m_qrLabel->setPixmap(QPixmap::fromImage(QrUtil::makeQrImage(url, 128)));
    }
}

void MainWindow::onClientsChanged(const QStringList &devices)
{
    if (devices.isEmpty()) {
        m_clientsLabel->setText("Waiting for a phone...");
        m_clientsLabel->setProperty("connected", false);
    } else {
        m_clientsLabel->setText("Connected to " + devices.join(", "));
        m_clientsLabel->setProperty("connected", true);
    }
    m_clientsLabel->style()->unpolish(m_clientsLabel);
    m_clientsLabel->style()->polish(m_clientsLabel);
}

void MainWindow::addHistoryItem(const QString &title, const QString &subtitle, const QString &type,
                                const QString &payload, int sharedId, bool received)
{
    const int row = 0;
    m_table->insertRow(row);

    // Column 0: Checkbox + Icon (wider column for checkbox visibility)
    auto *cellWidget = new QWidget();
    cellWidget->setObjectName("listItem");
    auto *cellLayout = new QHBoxLayout(cellWidget);
    cellLayout->setContentsMargins(8, 4, 8, 4);  // Balanced margins
    cellLayout->setSpacing(12);
    cellLayout->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

    auto *checkbox = new QCheckBox(cellWidget);
    checkbox->setProperty("row", row);
    checkbox->setFixedSize(28, 28);  // Larger hit area for touch/mouse
    checkbox->setCursor(Qt::PointingHandCursor);
    // NoFocus removed - let checkbox handle focus naturally for accessibility
    connect(checkbox, &QCheckBox::toggled, this, &MainWindow::updateSelectionActions);
    cellLayout->addWidget(checkbox, 0, Qt::AlignVCenter);

    auto *iconLabel = new QLabel(cellWidget);
    const QPixmap iconPix = FileIcons::iconForKind(
        type == "text" ? QStringLiteral("text") : FileIcons::kindForName(title), 28).pixmap(28, 28);
    iconLabel->setPixmap(iconPix);
    iconLabel->setFixedSize(28, 28);
    cellLayout->addWidget(iconLabel, 0, Qt::AlignVCenter);
    cellLayout->addStretch(1);
    m_table->setCellWidget(row, 0, cellWidget);

    // Column 1: Name
    auto *nameItem = new QTableWidgetItem(title);
    nameItem->setData(TypeRole, type);
    nameItem->setData(PayloadRole, payload);
    nameItem->setData(SharedIdRole, sharedId);
    nameItem->setData(ReceivedRole, received);
    nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
    nameItem->setToolTip(type == "text" ? payload : QDir::toNativeSeparators(payload));
    nameItem->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);  // Vertical alignment
    m_table->setItem(row, 1, nameItem);

    // Column 2: Info
    auto *infoItem = new QTableWidgetItem(subtitle);
    infoItem->setFlags(infoItem->flags() & ~Qt::ItemIsEditable);
    infoItem->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    m_table->setItem(row, 2, infoItem);

    // Column 3: Actions
    auto *actionsWidget = new QWidget();
    auto *actionsLayout = new QHBoxLayout(actionsWidget);
    actionsLayout->setContentsMargins(4, 4, 8, 4);
    actionsLayout->setSpacing(6);
    actionsLayout->setAlignment(Qt::AlignVCenter | Qt::AlignRight);

    if (type == "text") {
        auto *copyBtn = new QPushButton("Copy", actionsWidget);
        copyBtn->setObjectName("ghostBtn");
        copyBtn->setCursor(Qt::PointingHandCursor);
        copyBtn->setProperty("payload", payload);
        connect(copyBtn, &QPushButton::clicked, this, [this, payload]() {
            QGuiApplication::clipboard()->setText(payload);
            m_progressLabel->setText("Copied to clipboard");
        });
        actionsLayout->addWidget(copyBtn);
    } else {
        auto *previewBtn = new QPushButton("Preview", actionsWidget);
        previewBtn->setObjectName("ghostBtn");
        previewBtn->setCursor(Qt::PointingHandCursor);
        previewBtn->setProperty("payload", payload);
        connect(previewBtn, &QPushButton::clicked, this, [this, payload]() {
            previewItemByPayload(payload);
        });
        actionsLayout->addWidget(previewBtn);

        // Download button for files
        auto *downloadBtn = new QPushButton("Download", actionsWidget);
        downloadBtn->setObjectName("ghostBtn");
        downloadBtn->setCursor(Qt::PointingHandCursor);
        downloadBtn->setProperty("row", row);
        connect(downloadBtn, &QPushButton::clicked, this, [this, row]() {
            downloadItem(row);
        });
        actionsLayout->addWidget(downloadBtn);
    }

    auto *removeBtn = new QPushButton("\u2715", actionsWidget);
    removeBtn->setObjectName("ghostBtn");
    removeBtn->setCursor(Qt::PointingHandCursor);
    removeBtn->setFixedSize(28, 28);
    removeBtn->setToolTip("Remove from list");
    removeBtn->setProperty("row", row);
    connect(removeBtn, &QPushButton::clicked, this, [this, row]() {
        if (row >= 0 && row < m_table->rowCount()) {
            removeRow(row);
        }
    });
    actionsLayout->addWidget(removeBtn);
    m_table->setCellWidget(row, 3, actionsWidget);

    updateSelectionActions();
}

void MainWindow::removeRow(int row)
{
    if (row < 0 || row >= m_table->rowCount())
        return;
    auto *nameItem = m_table->item(row, 1);
    if (!nameItem)
        return;
    const int sharedId = nameItem->data(SharedIdRole).toInt();
    if (sharedId > 0)
        m_server->removeShared(sharedId);
    m_table->removeRow(row);
    // Update row properties on remaining checkboxes/buttons
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cw = qobject_cast<QWidget*>(m_table->cellWidget(r, 0));
        if (cw) {
            auto *cb = cw->findChild<QCheckBox*>();
            if (cb) cb->setProperty("row", r);
        }
        auto *aw = qobject_cast<QWidget*>(m_table->cellWidget(r, 3));
        if (aw) {
            auto *rb = aw->findChild<QPushButton*>("ghostBtn");
            // removeBtn doesn't have objectName, find by property
            for (auto *btn : aw->findChildren<QPushButton*>()) {
                if (btn->toolTip() == "Remove from list") {
                    btn->setProperty("row", r);
                    break;
                }
            }
        }
    }
    updateSelectionActions();
}

void MainWindow::previewItemByPayload(const QString &payload)
{
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *item = m_table->item(r, 1);
        if (item && item->data(PayloadRole).toString() == payload) {
            previewItem(item);
            return;
        }
    }
}

// ---- Phone -> laptop ------------------------------------------------------

void MainWindow::onTextReceived(const QString &text)
{
    const QString time = QDateTime::currentDateTime().toString("hh:mm");
    addHistoryItem(text.simplified().left(80), "Received text - " + time, "text", text, 0, true);
}

void MainWindow::onFileReceived(const QString &path, qint64 size)
{
    m_progressLabel->clear();
    const QString time = QDateTime::currentDateTime().toString("hh:mm");
    addHistoryItem(QFileInfo(path).fileName(),
                   "Received file - " + formatSize(size) + " - " + time, "file", path, 0, true);
}

void MainWindow::onUploadProgress(const QString &name, qint64 done, qint64 total)
{
    const int percent = total > 0 ? static_cast<int>(done * 100 / total) : 0;
    m_progressLabel->setText(QString("Receiving %1: %2%").arg(name).arg(percent));
}

// ---- Document Converter Panel ----------------------------------------------

void MainWindow::setupConverterPanel()
{
    m_converterPanel = new QWidget();
    m_converterPanel->setObjectName("converterPanel");
    auto *layout = new QVBoxLayout(m_converterPanel);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    auto *titleRow = new QHBoxLayout();
    auto *title = new QLabel("Document Converter", m_converterPanel);
    title->setObjectName("converterLabel");
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    layout->addLayout(titleRow);

    auto *comboRow = new QHBoxLayout();
    comboRow->setSpacing(8);
    auto *comboLabel = new QLabel("Convert to:", m_converterPanel);
    comboLabel->setObjectName("hint");
    m_convertFormatCombo = new QComboBox(m_converterPanel);
    m_convertFormatCombo->addItem("PDF", "pdf");
    m_convertFormatCombo->addItem("DOCX", "docx");
    m_convertFormatCombo->addItem("DOC", "doc");
    m_convertFormatCombo->setToolTip("Target format for checked files");
    comboRow->addWidget(comboLabel);
    comboRow->addWidget(m_convertFormatCombo, 1);
    layout->addLayout(comboRow);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    m_convertRunBtn = new QPushButton("Convert Checked Files", m_converterPanel);
    m_convertRunBtn->setObjectName("primaryBtn");
    m_convertRunBtn->setCursor(Qt::PointingHandCursor);
    connect(m_convertRunBtn, &QPushButton::clicked, this, &MainWindow::onConvertChecked);
    btnRow->addStretch(1);
    btnRow->addWidget(m_convertRunBtn);
    layout->addLayout(btnRow);
}

// ---- Bulk Actions ----------------------------------------------------------

void MainWindow::onBulkPreview()
{
    const auto paths = getCheckedFilePaths();
    if (paths.isEmpty())
        return;
    // Preview first checked item
    previewItemByPayload(paths.first());
}

void MainWindow::onBulkDownload()
{
    const auto paths = getCheckedFilePaths();
    if (paths.isEmpty())
        return;
    for (const QString &path : paths) {
        const QString savePath = QFileDialog::getSaveFileName(this, "Save File",
            QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/" + QFileInfo(path).fileName());
        if (!savePath.isEmpty() && QFile::copy(path, savePath)) {
            m_progressLabel->setText("Saved to " + QFileInfo(savePath).fileName());
        }
    }
}

void MainWindow::onConvertChecked()
{
    const auto paths = getCheckedFilePaths();
    if (paths.isEmpty()) {
        m_progressLabel->setText("No files checked for conversion.");
        return;
    }

    const QString format = m_convertFormatCombo->currentData().toString();
    const QString filter = format == "pdf" ? "PDF Files (*.pdf)" :
                          format == "docx" ? "Word Documents (*.docx)" : "Word 97-2003 (*.doc)";
    const QString ext = format == "pdf" ? ".pdf" : (format == "docx" ? ".docx" : ".doc");
    const QString savePath = QFileDialog::getSaveFileName(this, "Save " + format.toUpper(),
        "converted" + ext, filter);
    if (savePath.isEmpty())
        return;

    // For now, only PDF conversion is implemented via QPrinter
    if (format == "pdf") {
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(savePath);
        printer.setPageSize(QPageSize(QPageSize::A4));
        printer.setPageMargins(QMarginsF(20, 20, 20, 20), QPageLayout::Millimeter);

        QPainter painter(&printer);
        if (!painter.isActive()) {
            m_progressLabel->setText("Failed to create PDF.");
            return;
        }

        const QRectF pageRect = printer.pageLayout().paintRectPixels(printer.resolution());
        int imgCount = 0;
        for (const QString &imgPath : paths) {
            QImage img(imgPath);
            if (img.isNull())
                continue;

            const qreal scale = qMin(pageRect.width() / img.width(), pageRect.height() / img.height());
            const QSize scaledSize(img.width() * scale, img.height() * scale);
            const QPointF pos((pageRect.width() - scaledSize.width()) / 2, (pageRect.height() - scaledSize.height()) / 2);

            painter.drawImage(QRectF(pos, scaledSize), img);
            ++imgCount;

            if (imgCount < paths.size())
                printer.newPage();
        }
        painter.end();

        // Add converted PDF to activity
        if (imgCount > 0) {
            const QString time = QDateTime::currentDateTime().toString("hh:mm");
            addHistoryItem(QFileInfo(savePath).fileName(),
                           "Converted " + QString::number(imgCount) + " file(s) to PDF - " + time,
                           "file", savePath, 0, true);
        }
        m_progressLabel->setText(QString("Saved %1 file(s) to PDF: %2").arg(imgCount).arg(QFileInfo(savePath).fileName()));
    } else {
        m_progressLabel->setText("DOC/DOCX conversion requires LibreOffice. Only PDF is supported for now.");
    }
}

QStringList MainWindow::getCheckedFilePaths() const
{
    QStringList paths;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cw = qobject_cast<QWidget*>(m_table->cellWidget(r, 0));
        if (cw) {
            auto *cb = cw->findChild<QCheckBox*>();
            if (cb && cb->isChecked()) {
                auto *item = m_table->item(r, 1);
                if (item) {
                    const QString type = item->data(TypeRole).toString();
                    const QString payload = item->data(PayloadRole).toString();
                    if (type != "text" && QFileInfo::exists(payload)) {
                        paths << payload;
                    }
                }
            }
        }
    }
    return paths;
}

// ---- Download --------------------------------------------------------------

void MainWindow::downloadItem(int row)
{
    if (row < 0 || row >= m_table->rowCount())
        return;
    auto *item = m_table->item(row, 1);
    if (!item)
        return;
    const QString type = item->data(TypeRole).toString();
    const QString payload = item->data(PayloadRole).toString();
    const int sharedId = item->data(SharedIdRole).toInt();

    if (type == "file" && QFileInfo::exists(payload)) {
        const QString savePath = QFileDialog::getSaveFileName(this, "Save File",
            QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/" + QFileInfo(payload).fileName());
        if (!savePath.isEmpty()) {
            if (QFile::copy(payload, savePath)) {
                m_progressLabel->setText("Saved to " + QFileInfo(savePath).fileName());
            } else {
                m_progressLabel->setText("Failed to save file");
            }
        }
    }
}

// ---- Laptop -> phone ------------------------------------------------------

void MainWindow::chooseFilesToShare()
{
    shareFiles(QFileDialog::getOpenFileNames(this, "Choose files to share"));
}

void MainWindow::shareFiles(const QStringList &paths)
{
    const QString time = QDateTime::currentDateTime().toString("hh:mm");
    int shared = 0;
    int skipped = 0;
    for (const QString &path : paths) {
        const QFileInfo info(path);
        const int id = info.isFile() ? m_server->addSharedFile(path) : -1;
        if (id < 0) {
            ++skipped;
            continue;
        }
        addHistoryItem(info.fileName(),
                       "Shared with phone - " + formatSize(info.size()) + " - " + time,
                       "file", info.absoluteFilePath(), id, false);
        ++shared;
    }
    if (shared > 0)
        m_progressLabel->setText(QString("%1 file(s) ready on your phone's page").arg(shared));
    else if (skipped > 0)
        m_progressLabel->setText("Only files can be shared (folders are not supported yet).");
}

void MainWindow::shareTextFromInput()
{
    const QString text = m_textInput->text();
    const int id = m_server->addSharedText(text);
    if (id < 0)
        return;
    const QString time = QDateTime::currentDateTime().toString("hh:mm");
    addHistoryItem(text.simplified().left(80), "Shared text - " + time, "text", text, id, false);
    m_textInput->clear();
    m_progressLabel->setText("Text is ready on your phone's page");
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QStringList files;
    const QList<QUrl> urls = event->mimeData()->urls();
    for (const QUrl &url : urls) {
        if (url.isLocalFile())
            files << url.toLocalFile();
    }
    shareFiles(files);
    event->acceptProposedAction();
}

// ---- Preview with navigation -----------------------------------------------

void MainWindow::previewSelected()
{
    const auto indexes = m_table->selectionModel()->selectedRows();
    if (indexes.isEmpty())
        return;
    auto *item = m_table->item(indexes.first().row(), 1);
    previewItem(item);
}

// Build list of previewable items from checked rows, or all rows if none checked
QList<QTableWidgetItem*> MainWindow::getPreviewableItems() const
{
    QList<QTableWidgetItem*> items;
    bool hasChecked = false;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cw = qobject_cast<QWidget*>(m_table->cellWidget(r, 0));
        if (cw) {
            auto *cb = cw->findChild<QCheckBox*>();
            if (cb && cb->isChecked()) {
                hasChecked = true;
                break;
            }
        }
    }

    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cw = qobject_cast<QWidget*>(m_table->cellWidget(r, 0));
        bool checked = false;
        if (cw) {
            auto *cb = cw->findChild<QCheckBox*>();
            if (cb && cb->isChecked()) checked = true;
        }
        if (hasChecked && !checked) continue;

        auto *item = m_table->item(r, 1);
        if (!item) continue;
        const QString type = item->data(TypeRole).toString();
        const QString payload = item->data(PayloadRole).toString();
        if (type != "text") {
            const QString kind = FileIcons::kindForName(payload);
            if (FileIcons::isPreviewable(kind) && QFileInfo::exists(payload)) {
                items << item;
            }
        }
    }
    return items;
}

void MainWindow::previewItem(QTableWidgetItem *item)
{
    if (!item)
        return;
    const QString type = item->data(TypeRole).toString();
    const QString payload = item->data(PayloadRole).toString();

    if (type == "text") {
        auto *dlg = new QDialog(this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->setWindowTitle("Text");
        dlg->resize(460, 320);
        auto *layout = new QVBoxLayout(dlg);
        auto *edit = new QPlainTextEdit(dlg);
        edit->setReadOnly(true);
        edit->setPlainText(payload);
        auto *btnRow = new QHBoxLayout();
        auto *copyBtn = new QPushButton("Copy text", dlg);
        copyBtn->setObjectName("primaryBtn");
        connect(copyBtn, &QPushButton::clicked, dlg, [this, payload] {
            QGuiApplication::clipboard()->setText(payload);
            m_progressLabel->setText("Copied to clipboard");
        });
        auto *downloadBtn = new QPushButton("Download", dlg);
        downloadBtn->setObjectName("ghostBtn");
        downloadBtn->setCursor(Qt::PointingHandCursor);
        connect(downloadBtn, &QPushButton::clicked, this, [this, payload]() {
            const QString savePath = QFileDialog::getSaveFileName(this, "Save Text",
                QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/clipboard.txt");
            if (!savePath.isEmpty()) {
                QFile f(savePath);
                if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                    f.write(payload.toUtf8());
                    m_progressLabel->setText("Saved to " + QFileInfo(savePath).fileName());
                }
            }
        });
        btnRow->addStretch(1);
        btnRow->addWidget(downloadBtn);
        btnRow->addWidget(copyBtn);
        layout->addWidget(edit, 1);
        layout->addLayout(btnRow);
        dlg->show();
        return;
    }

    if (!QFileInfo::exists(payload)) {
        m_progressLabel->setText("That file is no longer there.");
        return;
    }

    const QString kind = FileIcons::kindForName(payload);
    if (!FileIcons::isPreviewable(kind)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(payload));
        return;
    }

    // Build previewable list and find starting index
    const auto previewableItems = getPreviewableItems();
    int startIndex = previewableItems.indexOf(item);
    if (startIndex < 0) startIndex = 0;

    showPreviewDialog(previewableItems, startIndex);
}

void MainWindow::showPreviewDialog(const QList<QTableWidgetItem*> &items, int index)
{
    if (items.isEmpty() || index < 0 || index >= items.size())
        return;

    auto *item = items[index];
    const QString payload = item->data(PayloadRole).toString();
    const QString title = item->text();
    const QString kind = FileIcons::kindForName(payload);

    auto *dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setObjectName("previewDialog");  // for dark overlay background
    dlg->setWindowTitle(title);
    dlg->resize(900, 700);
    dlg->setMinimumSize(400, 300);

    // Outer layout with margins for the dark overlay to show around inner panel
    auto *outerLayout = new QVBoxLayout(dlg);
    outerLayout->setContentsMargins(24, 24, 24, 24);  // gap for dark bg to show
    outerLayout->setSpacing(0);

    // Inner panel - cream bg with thick border like phone modal content
    auto *panel = new QWidget(dlg);
    panel->setObjectName("previewPanel");
    panel->setStyleSheet(R"(
        #previewPanel {
            background: #f5eee5;
            border: 3px solid #1d1815;
            border-radius: 16px;
        }
    )");
    auto *layout = new QVBoxLayout(panel);
    layout->setSpacing(8);
    layout->setContentsMargins(16, 16, 16, 16);

    // Top bar: counter + download button
    auto *topBar = new QHBoxLayout();
    auto *counterLabel = new QLabel(QString("%1 / %2").arg(index + 1).arg(items.size()), panel);
    counterLabel->setObjectName("hint");
    counterLabel->setStyleSheet("font-size: 13px; color: #6f655b; font-family: \"Courier New\";");
    topBar->addWidget(counterLabel);
    topBar->addStretch(1);

    auto *downloadBtn = new QPushButton("Download", panel);
    downloadBtn->setObjectName("ghostBtn");
    downloadBtn->setCursor(Qt::PointingHandCursor);
    connect(downloadBtn, &QPushButton::clicked, this, [this, payload]() {
        const QString savePath = QFileDialog::getSaveFileName(this, "Save File",
            QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/" + QFileInfo(payload).fileName());
        if (!savePath.isEmpty() && QFile::copy(payload, savePath)) {
            m_progressLabel->setText("Saved to " + QFileInfo(savePath).fileName());
        }
    });
    topBar->addWidget(downloadBtn);
    layout->addLayout(topBar);

    // Content area with navigation
    auto *contentWidget = new QWidget(panel);
    auto *contentLayout = new QHBoxLayout(contentWidget);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    outerLayout->addWidget(panel, 1);

    // Previous button (left)
    auto *prevBtn = new QPushButton("‹", contentWidget);
    prevBtn->setFixedSize(48, 48);
    prevBtn->setCursor(Qt::PointingHandCursor);
    prevBtn->setStyleSheet(R"(
        QPushButton { background: rgba(29,24,21,0.7); color: #f5eee5; border: 2px solid #f5eee5;
                      border-radius: 24px; font-size: 24px; font-family: "Courier New"; font-weight: bold; }
        QPushButton:hover { background: rgba(29,24,21,0.9); }
        QPushButton:disabled { color: rgba(245,238,229,0.3); border-color: rgba(245,238,229,0.3); }
    )");
    prevBtn->setEnabled(index > 0);
    connect(prevBtn, &QPushButton::clicked, dlg, [this, items, index, dlg]() {
        dlg->close();
        showPreviewDialog(items, index - 1);
    });
    contentLayout->addWidget(prevBtn, 0, Qt::AlignVCenter);

    // Center content
    auto *centerWidget = new QWidget(contentWidget);
    centerWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto *centerLayout = new QVBoxLayout(centerWidget);
    centerLayout->setContentsMargins(8, 0, 8, 0);
    centerLayout->setAlignment(Qt::AlignCenter);

    if (kind == "image") {
        QImageReader reader(payload);
        reader.setAutoTransform(true);
        const QSize size = reader.size();
        if (size.isValid() && (size.width() > 1600 || size.height() > 1200))
            reader.setScaledSize(size.scaled(1600, 1200, Qt::KeepAspectRatio));
        const QImage image = reader.read();
        if (!image.isNull()) {
            auto *label = new QLabel(centerWidget);
            label->setAlignment(Qt::AlignCenter);
            label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
            label->setMinimumSize(300, 200);  // Ensure initial size for pixmap
            label->setScaledContents(false);
            // Scale on resize - use a local event filter class
            class ImageResizeFilter : public QObject {
                QLabel *m_label;
                QImage m_image;
            public:
                explicit ImageResizeFilter(QLabel *label, const QImage &image) : QObject(label), m_label(label), m_image(image) {}
                bool eventFilter(QObject *obj, QEvent *ev) override {
                    if (obj == m_label && ev->type() == QEvent::Resize) {
                        if (m_label->width() > 1 && m_label->height() > 1) {
                            m_label->setPixmap(QPixmap::fromImage(m_image).scaled(
                                QSize(m_label->width(), m_label->height()), Qt::KeepAspectRatio, Qt::SmoothTransformation));
                        }
                    }
                    return false;
                }
            };
            label->installEventFilter(new ImageResizeFilter(label, image));
            // Defer initial pixmap until label has valid size (after show)
            QTimer::singleShot(0, label, [label, image]() {
                if (label && label->width() > 1 && label->height() > 1) {
                    label->setPixmap(QPixmap::fromImage(image).scaled(
                        QSize(label->width(), label->height()), Qt::KeepAspectRatio, Qt::SmoothTransformation));
                }
            });
            centerLayout->addWidget(label, 1);
        } else {
            m_progressLabel->setText("Unsupported image format. Opening externally...");
            QDesktopServices::openUrl(QUrl::fromLocalFile(payload));
            dlg->close();
            return;
        }
    } else if (kind == "video") {
        auto *videoWidget = new QVideoWidget(centerWidget);
        videoWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        videoWidget->setMinimumSize(320, 180);
        auto *player = new QMediaPlayer(dlg);
        player->setSource(QUrl::fromLocalFile(payload));
        player->setVideoOutput(videoWidget);
        centerLayout->addWidget(videoWidget, 1);
        player->play();
    } else if (kind == "audio") {
        auto *player = new QMediaPlayer(dlg);
        player->setSource(QUrl::fromLocalFile(payload));
        auto *playBtn = new QPushButton("Play", centerWidget);
        playBtn->setObjectName("primaryBtn");
        connect(playBtn, &QPushButton::clicked, player, &QMediaPlayer::play);
        centerLayout->addWidget(playBtn, 0, Qt::AlignHCenter);
    } else if (kind == "pdf") {
        // PDF - open externally for now, but show a placeholder
        auto *label = new QLabel("PDF Preview - Click Download to view", centerWidget);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet("font-size: 16px; color: #6f655b; font-family: \"Courier New\";");
        centerLayout->addWidget(label, 1);
    }

    contentLayout->addWidget(centerWidget, 1);

    // Next button (right)
    auto *nextBtn = new QPushButton("›", contentWidget);
    nextBtn->setFixedSize(48, 48);
    nextBtn->setCursor(Qt::PointingHandCursor);
    nextBtn->setStyleSheet(R"(
        QPushButton { background: rgba(29,24,21,0.7); color: #f5eee5; border: 2px solid #f5eee5;
                      border-radius: 24px; font-size: 24px; font-family: "Courier New"; font-weight: bold; }
        QPushButton:hover { background: rgba(29,24,21,0.9); }
        QPushButton:disabled { color: rgba(245,238,229,0.3); border-color: rgba(245,238,229,0.3); }
    )");
    nextBtn->setEnabled(index < items.size() - 1);
    connect(nextBtn, &QPushButton::clicked, dlg, [this, items, index, dlg]() {
        dlg->close();
        showPreviewDialog(items, index + 1);
    });
    contentLayout->addWidget(nextBtn, 0, Qt::AlignVCenter);

    layout->addWidget(contentWidget, 1);

    // Keyboard navigation - use a local event filter class
    class KeyNavFilter : public QObject {
        QList<QTableWidgetItem*> m_items;
        int m_index;
        QDialog *m_dlg;
        MainWindow *m_main;
    public:
        explicit KeyNavFilter(const QList<QTableWidgetItem*> &items, int index, QDialog *dlg, MainWindow *main)
            : QObject(dlg), m_items(items), m_index(index), m_dlg(dlg), m_main(main) {}

        bool eventFilter(QObject *obj, QEvent *ev) override {
            if (ev->type() == QEvent::KeyPress) {
                auto *ke = static_cast<QKeyEvent*>(ev);
                if (ke->key() == Qt::Key_Left || ke->key() == Qt::Key_PageUp) {
                    if (m_index > 0) {
                        m_dlg->close();
                        m_main->showPreviewDialog(m_items, m_index - 1);
                        return true;
                    }
                } else if (ke->key() == Qt::Key_Right || ke->key() == Qt::Key_PageDown || ke->key() == Qt::Key_Space) {
                    if (m_index < m_items.size() - 1) {
                        m_dlg->close();
                        m_main->showPreviewDialog(m_items, m_index + 1);
                        return true;
                    }
                } else if (ke->key() == Qt::Key_Escape) {
                    m_dlg->close();
                    return true;
                }
            }
            return false;
        }
    };
    dlg->installEventFilter(new KeyNavFilter(items, index, dlg, this));

    // Touch swipe support - use a local event filter class
    class TouchSwipeFilter : public QObject {
        QPoint m_startPos;
        QList<QTableWidgetItem*> m_items;
        int m_index;
        QDialog *m_dlg;
        MainWindow *m_main;
    public:
        explicit TouchSwipeFilter(const QList<QTableWidgetItem*> &items, int index, QDialog *dlg, MainWindow *main)
            : QObject(dlg), m_items(items), m_index(index), m_dlg(dlg), m_main(main) {}

        bool eventFilter(QObject *obj, QEvent *ev) override {
            if (ev->type() == QEvent::TouchBegin) {
                auto *te = static_cast<QTouchEvent*>(ev);
                if (!te->points().isEmpty())
                    m_startPos = te->points().first().position().toPoint();
                return true;
            } else if (ev->type() == QEvent::TouchEnd) {
                auto *te = static_cast<QTouchEvent*>(ev);
                if (!te->points().isEmpty()) {
                    QPoint endPos = te->points().first().position().toPoint();
                    int diff = m_startPos.x() - endPos.x();
                    if (qAbs(diff) > 50) {  // swipe threshold
                        if (diff > 0 && m_index < m_items.size() - 1) {
                            m_dlg->close();
                            m_main->showPreviewDialog(m_items, m_index + 1);
                        } else if (diff < 0 && m_index > 0) {
                            m_dlg->close();
                            m_main->showPreviewDialog(m_items, m_index - 1);
                        }
                    }
                }
                return true;
            }
            return false;
        }
    };
    contentWidget->setAttribute(Qt::WA_AcceptTouchEvents);
    contentWidget->installEventFilter(new TouchSwipeFilter(items, index, dlg, this));

    dlg->show();
}

void MainWindow::removeSelectedItems()
{
    const auto indexes = m_table->selectionModel()->selectedRows();
    if (indexes.isEmpty())
        return;
    // Remove from bottom to top to keep row indices valid
    QList<int> rows;
    for (const auto &idx : indexes)
        rows << idx.row();
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int row : rows)
        removeRow(row);
}

void MainWindow::clearAll()
{
    while (m_table->rowCount() > 0)
        removeRow(0);
    m_server->clearShared();
    m_progressLabel->setText("List cleared and sharing stopped. Your files are still on disk.");
}

void MainWindow::showInFolder(const QString &path)
{
    QProcess::startDetached("explorer.exe", {"/select,", QDir::toNativeSeparators(path)});
}


void MainWindow::deleteFileOfItem(QTableWidgetItem *item)
{
    if (!item || !item->data(ReceivedRole).toBool())
        return;
    const QString path = item->data(PayloadRole).toString();
    const auto answer = QMessageBox::question(
        this, "Delete file",
        "Move this file to the Recycle Bin?\n\n" + QFileInfo(path).fileName(),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;
    const int row = m_table->row(item);
    if (QFile::moveToTrash(path))
        removeRow(row);
    else
        m_progressLabel->setText("Could not delete the file (is it open in another program?).");
}

void MainWindow::showListMenu(const QPoint &pos)
{
    const int row = m_table->rowAt(pos.y());
    if (row < 0)
        return;
    m_table->selectRow(row);

    auto *item = m_table->item(row, 1);
    if (!item)
        return;

    const QString type = item->data(TypeRole).toString();
    const QString payload = item->data(PayloadRole).toString();
    const bool received = item->data(ReceivedRole).toBool();

    QMenu menu(this);
    QAction *previewAct = menu.addAction("Preview");
    QAction *copyAct = nullptr;
    QAction *showAct = nullptr;
    QAction *deleteAct = nullptr;
    if (type == "text") {
        copyAct = menu.addAction("Copy text");
    } else {
        showAct = menu.addAction("Show in folder");
        if (received)
            deleteAct = menu.addAction("Delete file from laptop...");
    }
    QAction *removeAct = menu.addAction("Remove from list");

    QAction *chosen = menu.exec(m_table->viewport()->mapToGlobal(pos));
    if (!chosen)
        return;
    if (chosen == previewAct)
        previewItem(item);
    else if (chosen == copyAct) {
        QGuiApplication::clipboard()->setText(payload);
        m_progressLabel->setText("Copied to clipboard");
    } else if (chosen == showAct)
        showInFolder(payload);
    else if (chosen == deleteAct)
        deleteFileOfItem(item);
    else if (chosen == removeAct)
        removeRow(row);
}

void MainWindow::onItemSelectionChanged()
{
    const auto indexes = m_table->selectionModel()->selectedRows();
    const bool hasSelection = !indexes.isEmpty();
    const bool singleSelection = indexes.size() == 1;

    m_previewBtn->setEnabled(singleSelection);
    m_removeBtn->setEnabled(hasSelection);
    m_clearBtn->setEnabled(m_table->rowCount() > 0);
    m_convertBtn->setEnabled(hasSelection);

    // Count checked items (checkboxes) - independent of row selection
    int checkedCount = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cw = qobject_cast<QWidget*>(m_table->cellWidget(r, 0));
        if (cw) {
            auto *cb = cw->findChild<QCheckBox*>();
            if (cb && cb->isChecked())
                ++checkedCount;
        }
    }

    // Show/hide bulk action bar
    if (checkedCount > 0) {
        m_bulkCountLabel->setText(QString("%1 item(s) selected").arg(checkedCount));
        m_bulkBar->show();
    } else {
        m_bulkBar->hide();
    }

    // Tint checked rows (checkbox-driven, not selection-driven)
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto *cw = qobject_cast<QWidget*>(m_table->cellWidget(r, 0));
        bool checked = false;
        if (cw) {
            auto *cb = cw->findChild<QCheckBox*>();
            if (cb) checked = cb->isChecked();
        }
        const QColor checkedBg = QColor("#e9e0cf");
        const QColor normalBg = QColor("#f5eee5");  // match #list bg
        for (int c = 0; c < m_table->columnCount(); ++c) {
            auto *item = m_table->item(r, c);
            if (item) {
                item->setBackground(checked ? checkedBg : normalBg);
            }
        }
    }
    m_table->viewport()->update();
}

void MainWindow::updateSelectionActions()
{
    onItemSelectionChanged();
}

void MainWindow::convertToPdf()
{
    // Use checked files (same as bulk convert)
    onConvertChecked();
}

// ---- Shared helpers -------------------------------------------------------

void MainWindow::onServerError(const QString &message)
{
    m_statusLabel->setText("Error: " + message);
}

void MainWindow::openReceivedFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_server->saveFolder()));
}

QString MainWindow::formatSize(qint64 bytes)
{
    const double kb = 1024.0;
    if (bytes < kb)
        return QString::number(bytes) + " B";
    if (bytes < kb * kb)
        return QString::number(bytes / kb, 'f', 1) + " KB";
    if (bytes < kb * kb * kb)
        return QString::number(bytes / (kb * kb), 'f', 1) + " MB";
    return QString::number(bytes / (kb * kb * kb), 'f', 2) + " GB";
}