#pragma once
#include "SampleCatalog.h"
#include "compare/SpectrumFile.h"
#include <QWidget>
#include <memory>

class QLabel;
class QPushButton;
class QComboBox;
class QLineEdit;
class QListWidget;
class QFileSystemWatcher;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;
class SpectrumPlot;

class SampleBrowser : public QWidget {
    Q_OBJECT
  public:
    explicit SampleBrowser(QWidget *parent = nullptr);
    ~SampleBrowser() override;
    void setContext(const QString &root, const QList<SampleStore::Sample> &samples, bool canReturn,
                    const QString &preferred = {});
    void setDirectory(const QString &path);
    QString directory() const {
        return m_root;
    }
    QString chosenDirectory() const {
        return m_manual ? m_root : QString{};
    }
    bool scanning() const {
        return m_scanning;
    }
    bool loading() const {
        return m_scanning || m_previewPending;
    }
    qsizetype spectrumCount() const {
        return m_catalog.entries.size();
    }
    bool initialized() const {
        return m_initialized;
    }
    void refresh();

  signals:
    void openRequested(const QStringList &paths, const QHash<QString, QString> &labels,
                       const QHash<QString, QString> &projectPaths = {});
    void returnRequested();
    void directoryChanged(const QString &directory);

  private:
    void fill(SampleCatalog catalog);
    void filter();
    void updateSelection();
    void selectVisible(bool checked);
    void showPreview();
    void plotChannel();
    void compareChecked();
    QString kindLabel(SampleCatalog::Kind kind) const;
    const SampleCatalog::Entry *entry(QTreeWidgetItem *item) const;
    SampleCatalog m_catalog;
    QList<SampleStore::Sample> m_samples;
    QString m_root, m_defaultRoot;
    QSet<QString> m_checked;
    QFileSystemWatcher *m_watcher = nullptr;
    QTimer *m_rescan = nullptr;
    std::shared_ptr<std::atomic_bool> m_cancel;
    quint64 m_previewId = 0;
    bool m_scanning = false, m_manual = false, m_initialized = false, m_previewPending = false;
    compare::SpectrumFile m_spectrum;
    QLineEdit *m_directory = nullptr, *m_search = nullptr;
    QLabel *m_status = nullptr, *m_summary = nullptr, *m_previewInfo = nullptr, *m_location = nullptr;
    QLabel *m_empty = nullptr, *m_previewMessage = nullptr;
    QPushButton *m_compare = nullptr, *m_return = nullptr, *m_home = nullptr, *m_selectAll = nullptr,
                *m_clear = nullptr;
    QListWidget *m_sampleList = nullptr;
    QPushButton *m_checkedOnly = nullptr;
    QTreeWidget *m_results = nullptr;
    QComboBox *m_type = nullptr, *m_channel = nullptr;
    SpectrumPlot *m_plot = nullptr;
};
