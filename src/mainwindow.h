#pragma once

#include <QMainWindow>
#include <QStringList>

class HttpServer;
class MdnsResponder;
class QDragEnterEvent;
class QDropEvent;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPoint;
class QTableWidget;
class QTableWidgetItem;
class QPushButton;
class QTimer;
class QNetworkAccessManager;
class QNetworkReply;
class QWidget;
class QVBoxLayout;
class QHBoxLayout;
class QComboBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onTextReceived(const QString &text);
    void onFileReceived(const QString &path, qint64 size);
    void onUploadProgress(const QString &name, qint64 done, qint64 total);
    void onServerError(const QString &message);
    void onClientsChanged(const QStringList &devices);
    void openReceivedFolder();
    void chooseFilesToShare();
    void shareTextFromInput();
    void previewSelected();
    void removeSelectedItems();
    void clearAll();
    void showListMenu(const QPoint &pos);
    void onItemSelectionChanged();
    void convertToPdf();
    void downloadItem(int row);
    void onBulkPreview();
    void onBulkDownload();
    void onConvertChecked();

private:
    void buildUi();
    void startServer();
    void updateAddress();
    void shareFiles(const QStringList &paths);
    void addHistoryItem(const QString &title, const QString &subtitle, const QString &type,
                        const QString &payload, int sharedId = 0, bool received = false);
    void previewItem(QTableWidgetItem *item);
    void showPreviewDialog(const QList<QTableWidgetItem*> &items, int index);
    void previewItemByPayload(const QString &payload);
    void removeRow(int row);
    void deleteFileOfItem(QTableWidgetItem *item);
    void showInFolder(const QString &path);
    static QString formatSize(qint64 bytes);
    void updateSelectionActions();
    void setupConverterPanel();
    QStringList getCheckedFilePaths() const;
    QList<QTableWidgetItem*> getPreviewableItems() const;

    HttpServer *m_server = nullptr;
    MdnsResponder *m_mdns = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_addressLabel = nullptr;
    QLabel *m_qrLabel = nullptr;
    QLabel *m_clientsLabel = nullptr;
    QLabel *m_progressLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QLineEdit *m_textInput = nullptr;
    QTableWidget *m_table = nullptr;
    QPushButton *m_previewBtn = nullptr;
    QPushButton *m_removeBtn = nullptr;
    QPushButton *m_clearBtn = nullptr;
    QPushButton *m_convertBtn = nullptr;
    QString m_lastQrText;

    // Bulk action bar (shown when items are checked)
    QWidget *m_bulkBar = nullptr;
    QPushButton *m_bulkPreviewBtn = nullptr;
    QPushButton *m_bulkDownloadBtn = nullptr;
    QPushButton *m_bulkConvertBtn = nullptr;
    QPushButton *m_bulkClearBtn = nullptr;
    QLabel *m_bulkCountLabel = nullptr;

    // Document Converter Panel
    QWidget *m_converterPanel = nullptr;
    QComboBox *m_convertFormatCombo = nullptr;
    QPushButton *m_convertRunBtn = nullptr;
};
