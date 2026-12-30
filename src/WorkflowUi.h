#pragma once
#include "UiTheme.h"
#include <QtWidgets>
#include <algorithm>
#include <cmath>

namespace WorkflowUi {
enum class GuidePage { Browser, Spectroscopy, Comparison, Analysis, Prediction, AirScattering, QMerge };
void showGuide(QWidget *parent, GuidePage page = GuidePage::Browser);
QString selectedCells(const QTableView *table, bool headers, int role = Qt::DisplayRole);
QAction *enableTableCopy(QTableView *table, int role = Qt::DisplayRole);

// During a synchronous transfer, keep the current view in place and expose
// progress and cancellation in its footer. No separate native window is used.
class InlineProgress final : public QWidget {
  public:
    InlineProgress(QWidget *owner, const QString &title, int maximum, const QString &cancelText);
    void run();
    void finish() { m_wait.quit(); }
    QLabel *label;
    QProgressBar *bar;
    QPushButton *cancel;

  protected:
    bool event(QEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;
    bool focusNextPrevChild(bool) override { return false; }

  private:
    QEventLoop m_wait;
};

inline QIcon icon(const QString &name) {
    return QIcon(QStringLiteral(":/assets/lucide/") + name + QStringLiteral(".svg"));
}

inline QToolButton *tool(const QString &symbol, const QString &description) {
    auto *control = new QToolButton;
    control->setIcon(icon(symbol));
    control->setIconSize({16, 16});
    control->setToolTip(description);
    control->setAccessibleName(description);
    return control;
}

// Short captions keep the workflow visible on small screens. The original names
// remain available to accessibility clients, tooltips and the workflow logic.
class StageTabs final : public QTabWidget {
    class Bar final : public QTabBar {
      public:
        explicit Bar(QStringList titles) : m_titles(std::move(titles)) {}

      protected:
        QString caption(int index) const {
            const QString label = m_titles.value(index);
            return label.isEmpty() ? tabText(index) : QString::number(index + 1) + "  " + label;
        }
        void initStyleOption(QStyleOptionTab *option, int index) const override {
            QTabBar::initStyleOption(option, index);
            option->text = caption(index);
        }
        QSize tabSizeHint(int index) const override {
            return {fontMetrics().horizontalAdvance(caption(index)) + 22, std::max(30, fontMetrics().height() + 14)};
        }
        void tabInserted(int index) override {
            QTabBar::tabInserted(index);
            setTabToolTip(index, tabText(index));
        }

      private:
        QStringList m_titles;
    };

  public:
    explicit StageTabs(const QStringList &titles) {
        setTabBar(new Bar(titles));
        setUsesScrollButtons(true);
    }
};

class CommandButton final : public QPushButton {
  public:
    using QPushButton::QPushButton;

    QSize sizeHint() const override {
        auto size = QPushButton::sizeHint();
        const auto caption = property("shortCaption").toString();
        if (!caption.isEmpty())
            size.setWidth(fontMetrics().horizontalAdvance(caption) + (icon().isNull() ? 0 : iconSize().width() + 5) + 26);
        return size;
    }

    QSize minimumSizeHint() const override {
        return property("shortCaption").isValid() ? sizeHint() : QPushButton::minimumSizeHint();
    }

  protected:
    void initStyleOption(QStyleOptionButton *option) const override {
        QPushButton::initStyleOption(option);
        const auto shortText = property("shortCaption").toString();
        if (!shortText.isEmpty())
            option->text = shortText;
    }
};

inline QPushButton *button(const QString &iconName, const QString &label, UiTheme::Tone tone = UiTheme::Tone::Neutral) {
    auto action = new CommandButton(icon(iconName), label.simplified());
    action->setIconSize(QSize(16, 16));
    UiTheme::setTone(action, tone);
    return action;
}

inline void compact(QLayout *layout) {
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(4);
}

inline void resetDepthBounds(QDoubleSpinBox *from, QDoubleSpinBox *to, const QVector<double> &axis) {
    double spacing = axis[1] - axis[0];
    for (qsizetype i = 2; i < axis.size(); ++i)
        spacing = std::min(spacing, axis[i] - axis[i - 1]);
    const int decimals = std::clamp(2 - int(std::floor(std::log10(spacing))), 6, 323);
    for (auto *boundary : {from, to}) {
        const QSignalBlocker block(boundary);
        boundary->setDecimals(decimals);
        boundary->setRange(axis.first(), axis.last());
        boundary->setSingleStep(spacing);
        boundary->setValue(boundary == from ? axis.first() : axis.last());
    }
}

inline QScrollArea *scrollBody(QWidget *body) {
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(body);
    return scroll;
}

inline QWidget *cornerTools(std::initializer_list<QWidget *> controls) {
    auto bar = new QWidget;
    auto layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);
    const QStringList labels = {QCoreApplication::translate("WorkflowUi", "载入方案"),
                                QCoreApplication::translate("WorkflowUi", "保存方案"),
                                QCoreApplication::translate("WorkflowUi", "打开结果")};
    layout->setSpacing(4);
    for (auto control : controls) {
        if (auto button = qobject_cast<QPushButton *>(control)) {
            button->setAutoDefault(false);
            button->setToolTip(button->text());
            button->setAccessibleName(button->text());
            button->setProperty("shortCaption", labels.value(layout->count()));
        }
        layout->addWidget(control);
    }
    return bar;
}

inline QWidget *spectrumChooser(QComboBox *choice, const QString &suffix,
                                const QString &previousText, const QString &nextText) {
    auto bar = new QWidget;
    auto layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(choice, 1);
    const auto arrow = [&](const QString &name, const QString &symbol, const QString &text, int offset) {
        auto button = new QToolButton;
        button->setObjectName(name + suffix);
        button->setIcon(icon(symbol));
        button->setIconSize({16, 16});
        button->setToolTip(text);
        button->setAccessibleName(text);
        QObject::connect(button, &QToolButton::clicked, choice, [choice, offset] {
            const int next = choice->currentIndex() + offset;
            if (next >= 0 && next < choice->count())
                choice->setCurrentIndex(next);
        });
        layout->addWidget(button);
        return button;
    };
    auto previous = arrow("Previous", "chevron-left", previousText, -1);
    auto next = arrow("Next", "chevron-right", nextText, 1);
    const auto refresh = [choice, previous, next] {
        const int index = choice->currentIndex();
        previous->setEnabled(index > 0);
        next->setEnabled(index >= 0 && index + 1 < choice->count());
    };
    QObject::connect(choice, &QComboBox::currentIndexChanged, bar, refresh);
    QObject::connect(choice->model(), &QAbstractItemModel::rowsInserted, bar, refresh);
    QObject::connect(choice->model(), &QAbstractItemModel::rowsRemoved, bar, refresh);
    QObject::connect(choice->model(), &QAbstractItemModel::modelReset, bar, refresh);
    refresh();
    return bar;
}

inline QToolButton *sidePanelToggle(QWidget *panel, const QString &collapseText, const QString &expandText) {
    auto toggle = new QToolButton;
    toggle->setCheckable(true);
    toggle->setAutoRaise(true);
    toggle->setIconSize({12, 12});
    toggle->setProperty("sideToggle", true);
    toggle->setFixedSize(20, 30);
    toggle->setIcon(icon("chevron-left"));
    toggle->setToolTip(collapseText);
    toggle->setAccessibleName(collapseText);
    QObject::connect(toggle, &QToolButton::toggled, panel, [panel, toggle, collapseText, expandText](bool collapsed) {
        panel->setVisible(!collapsed);
        toggle->setIcon(icon(collapsed ? "chevron-right" : "chevron-left"));
        const auto &label = collapsed ? expandText : collapseText;
        toggle->setToolTip(label);
        toggle->setAccessibleName(label);
    });
    return toggle;
}

inline QSplitter *analysisSplit(const QString &name, QWidget *controls, QWidget *preview) {
    auto splitter = new QSplitter(Qt::Horizontal);
    splitter->setObjectName(name);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(6);
    auto sidebar = scrollBody(controls);
    sidebar->setMinimumWidth(240);
    splitter->addWidget(sidebar);

    auto content = new QWidget;
    auto layout = new QHBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto toggle = sidePanelToggle(
        sidebar, QCoreApplication::translate("WorkflowUi", "收起参数面板"),
        QCoreApplication::translate("WorkflowUi", "展开参数面板"));
    toggle->setObjectName(name + "Toggle");
    layout->addWidget(toggle, 0, Qt::AlignTop);
    layout->addWidget(preview, 1);
    splitter->addWidget(content);
    splitter->setStyleSheet(QStringLiteral(
        "QSplitter#%1::handle { background: palette(midlight); }"
        "QSplitter#%1::handle:hover { background: palette(mid); }").arg(name));
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({270, 930});
    return splitter;
}

inline QToolButton *disclosureButton(const QString &title, QWidget *body, bool expanded = false) {
    auto toggle = new QToolButton;
    toggle->setText(title.simplified());
    toggle->setAutoRaise(true);
    toggle->setCheckable(true);
    toggle->setChecked(expanded);
    toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    const auto collapsedIcon = icon("chevron-right");
    const auto expandedIcon = icon("chevron-down");
    toggle->setIconSize(QSize(16, 16));
    toggle->setIcon(expanded ? expandedIcon : collapsedIcon);
    body->setVisible(expanded);
    QObject::connect(toggle, &QToolButton::toggled, body, [toggle, body, collapsedIcon, expandedIcon](bool on) {
        body->setVisible(on);
        toggle->setIcon(on ? expandedIcon : collapsedIcon);
    });
    return toggle;
}

inline QWidget *disclosure(const QString &title, QWidget *body, bool expanded = false) {
    auto group = new QWidget;
    group->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto layout = new QVBoxLayout(group);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(body);
    layout->insertWidget(0, disclosureButton(title, body, expanded), 0, Qt::AlignLeft);
    return group;
}
inline QString selectSource(QWidget *parent, const QStringList &files, const QString &current,
                            const QString &title,
                            const QString &filter = "NeXus / HDF5 (*.nxs *.h5 *.hdf5)") {
    if (!files.isEmpty()) {
        QMenu menu(parent);
        auto heading = menu.addAction(QObject::tr("已导入数据浏览器的文件"));
        heading->setEnabled(false);
        for (const auto &file : files) {
            auto action = menu.addAction(QFileInfo(file).fileName());
            action->setToolTip(file);
            action->setData(file);
        }
        menu.addSeparator();
        auto browse = menu.addAction(QObject::tr("选择磁盘上的其他文件…"));
        auto chosen = menu.exec(QCursor::pos());
        if (!chosen)
            return {};
        if (chosen != browse)
            return chosen->data().toString();
    }
    return QFileDialog::getOpenFileName(parent, title, QFileInfo(current).absolutePath(), filter);
}
} // namespace WorkflowUi
