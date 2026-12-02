#pragma once
#include "RootCanvas.h"

#include <QMainWindow>
#include <QSettings>
#include <functional>

class QAction;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QStackedWidget;
class QTabWidget;
class QTimer;
class QTreeWidget;

namespace compare {
class ProjectWindow : public QMainWindow {
    Q_OBJECT

public:
    using Relaunch = std::function<bool(const QStringList &)>;
    explicit ProjectWindow(QWidget *parent = nullptr, Relaunch relaunch = {},
                           const QString &language = QStringLiteral("zh_CN"));
    bool openProject(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct RangeFields {
        QDoubleSpinBox *low = nullptr;
        QDoubleSpinBox *high = nullptr;
        QWidget *create(QWidget *parent, const QString &id = {});
        void set(Range value) const;
        Range get() const;
    };
    struct NormFields {
        QComboBox *mode = nullptr;
        QCheckBox *percent = nullptr;
        QCheckBox *baseline = nullptr;
        RangeFields edge, background;
        void add(QFormLayout *form, QWidget *parent);
        void set(const Normalization &settings) const;
        Normalization get() const;
    };
    QWidget *startup();
    QWidget *editor();
    QWidget *groupPanel();
    QWidget *seriesPanel();
    void setupMenus();
    bool restartForLanguage(const QString &language);
    void recent();
    void remember();
    void startProject();
    void chooseProject();
    bool allowClose();
    bool save(bool asNew = false);
    void modified();
    void title();
    EnergyGroup *group();
    SpectrumSeries *series();
    void refresh(const QString &selected = {});
    void loadControls();
    bool resolveWindow(EnergyGroup &group);
    void draw();
    void applyGroup();
    void applySeries();
    void editDefaults();
    void editOverride();
    void editGroup(int operation);
    void addFiles(const QStringList &paths);
    QString insertSeries(EnergyGroup &target, SpectrumSeries entry, bool reload);
    void copySeries();
    void exportCurrent(bool all);

    QSettings settings_;
    Relaunch relaunch_;
    QString language_;
    std::optional<CompareProject> project_;
    QHash<QString, SpectrumFile> files_;
    QString path_, selection_;
    bool dirty_ = false, updating_ = false;
    QTimer *autosave_ = nullptr;
    QStackedWidget *pages_ = nullptr;
    QListWidget *recent_ = nullptr;
    QTreeWidget *tree_ = nullptr;
    QTabWidget *panels_ = nullptr;
    RootCanvas *canvas_ = nullptr;
    QMenu *groupMenu_ = nullptr, *seriesMenu_ = nullptr;
    QList<QAction *> projectActions_;
    QAction *up_ = nullptr, *down_ = nullptr, *delete_ = nullptr;
    QAction *remove_ = nullptr, *copy_ = nullptr;

    RangeFields window_, xRange_, yRange_;
    NormFields norm_;
    QCheckBox *autoWindow_ = nullptr;
    QComboBox *comparison_ = nullptr, *reference_ = nullptr;
    QDoubleSpinBox *step_ = nullptr;
    QCheckBox *reverse_ = nullptr, *manualX_ = nullptr, *manualY_ = nullptr;
    QCheckBox *log_ = nullptr, *grid_ = nullptr, *invert_ = nullptr;
    QLabel *status_ = nullptr;

    QLineEdit *label_ = nullptr;
    QComboBox *channel_ = nullptr, *marker_ = nullptr;
    QPushButton *color_ = nullptr, *override_ = nullptr;
    QCheckBox *visible_ = nullptr;
    QDoubleSpinBox *scale_ = nullptr, *offset_ = nullptr, *width_ = nullptr;
    QLabel *info_ = nullptr;
};
} // namespace compare
