#pragma once
#include "RoiDetectionDialog.h"
#include "RoiDialog.h"
#include "RoiReferenceDialog.h"
#include "ScientificPlot.h"
#include "SpotPairFixture.h"
#include <QtTest>
#include <QtWidgets>
#include <cmath>
#include <limits>

namespace RoiReferenceTests {
inline const QVector<QSize> sizes{{516, 516}, {256, 256}};

inline void geometry() {
    CrystalRois ref;
    QString error;
    QVERIFY2(RoiReference::load(RoiReference::builtinPath(), sizes, ref, error), qPrintable(error));
    QCOMPARE(ref.count(RoiState::Valid), 75);
    QCOMPARE(ref.items()[0].rect, QRect(35, 3, 31, 28));
    QCOMPARE(ref.items()[0].center(), QPointF(50, 16.5));
    QCOMPARE(ref.items()[23].rect.bottom(), 515);
    QCOMPARE(ref.items()[73].rect.left(), 0);
    const auto original = ref.serialize({}, sizes);
    QTemporaryFile wrongConvention;
    QVERIFY(wrongConvention.open());
    auto incompatible = original;
    incompatible.replace("[x1,x2), [y1,y2)", "[x1,x2], [y1,y2]");
    QCOMPARE(wrongConvention.write(incompatible), incompatible.size());
    wrongConvention.close();
    QVERIFY(!RoiReference::load(wrongConvention.fileName(), sizes, ref, error));
    QCOMPARE(ref.serialize({}, sizes), original);
    QVERIFY(!RoiReference::load(RoiReference::builtinPath(), {{515, 516}, {256, 256}}, ref, error));
    QCOMPARE(ref.serialize({}, sizes), original);
    CrystalRois one;
    QVERIFY(RoiReference::load(RoiReference::builtinPath(), {{0, 0}, {256, 256}}, one, error));
    QCOMPARE(one.count(RoiState::Valid), 15);
    QVERIFY(!ref.translateModule(1, {0, 2}, sizes, false, error));
    QVERIFY(error.contains("HL-C3"));
    QCOMPARE(ref.serialize({}, sizes), original);
    QVERIFY(ref.translateModule(1, {0, 2}, sizes, true, error));
    QCOMPARE(ref.items()[23].rect, QRect(113, 492, 33, 24));
    QCOMPARE(ref.items()[15].rect.top(), 282);
    QVERIFY(ref.assignMask(60, {{1, 2}, {3, 2}, {1, 3}}, sizes[1]));
    ref.invalidate(60);
    ref.clear(61);
    QVERIFY(ref.translateModule(4, {3, -2}, sizes, false, error));
    QCOMPARE(ref.items()[60].state, RoiState::Invalid);
    QCOMPARE(ref.items()[60].mask, QVector<QPoint>({{4, 0}, {6, 0}, {4, 1}}));
    QCOMPARE(ref.items()[60].rect, QRect(4, 0, 3, 2));
    QCOMPARE(ref.items()[61].state, RoiState::Pending);
    QVERIFY(ref.items()[61].rect.isEmpty());
    const auto shifted = ref.serialize({}, sizes);
    QVERIFY(!ref.translateModule(4, {0, -2}, sizes, true, error));
    QCOMPARE(ref.serialize({}, sizes), shifted);
    QVERIFY(ref.translateModule(4, {-5, 0}, sizes, true, error));
    QCOMPARE(ref.items()[60].mask, QVector<QPoint>({{1, 0}}));
    CrystalRois restored;
    QVERIFY2(restored.restore(ref.serialize({}, sizes), sizes, &error), qPrintable(error));
    QCOMPARE(restored.items()[60].mask, ref.items()[60].mask);
    QCOMPARE(restored.items()[60].state, RoiState::Invalid);
}

inline void matching() {
    DataSlice image;
    image.width = image.height = 100;
    image.values.fill(1., 10000);
    image.values[80] = 500000.;
    image.values[30] = std::numeric_limits<double>::quiet_NaN();
    QVERIFY(RoiReference::localPeaks(image).isEmpty());
    for (int y = 40; y <= 50; ++y)
        for (int x = 10; x <= 20; ++x)
            image.values[100 * y + x] += 500. * std::exp(-((x - 15) * (x - 15) + (y - 45) * (y - 45)) / 8.);
    const auto peaks = RoiReference::localPeaks(image);
    QCOMPARE(peaks.size(), 1);
    QCOMPARE(peaks[0].center.toPoint(), QPoint(15, 45));
    image.sampled = true;
    QVERIFY(RoiReference::localPeaks(image).isEmpty());

    CrystalRois current, ref;
    QVector<int> rows;
    QVector<RoiReference::Spot> spots;
    for (int i = 0; i < 15; ++i) {
        const auto center = SpotPairFixture::center(i);
        QVERIFY(ref.assign(i, QRect(center - QPoint(5, 5), QSize(11, 11)), sizes[0]));
        const auto peak = center + QPoint(18, -7);
        spots.append({QPointF(peak), i, 100 - i, {peak, peak + QPoint(1, 0)}});
        rows.append(i);
    }
    const RoiReference::Options automatic{12, true, true, false};
    const auto matches = RoiReference::suggest(0, sizes[0], current, ref, rows, spots, automatic);
    QCOMPARE(matches.size(), 15);
    for (const auto &p : matches) {
        QVERIFY(p.available());
        QCOMPARE(p.shift, QPointF(18, -7));
        QCOMPARE(p.residual, 0.);
        QCOMPARE(p.spot.id, 100 - p.row);
        QCOMPARE(p.target.mask, spots[p.row].mask);
    }
    QVERIFY(!RoiReference::suggest(0, sizes[0], current, ref, {0}, spots, {12, false, true})[0].available());
    // Missing and competing candidates, retained rectangles, and previously excluded crystals.
    auto competitor = spots[1];
    competitor.center += QPointF(1, 0);
    spots.append(competitor);
    spots.removeFirst();
    current.invalidate(3);
    QVERIFY(current.assign(9, QRect(spots[1].center.toPoint(), QSize(2, 1)), sizes[0]));
    const auto partial = RoiReference::suggest(0, sizes[0], current, ref, rows, spots, automatic);
    QCOMPARE(partial.size(), 13);
    for (const auto &p : partial) {
        QVERIFY(p.row != 3 && p.row != 9);
        QCOMPARE(p.available(), p.row > 2);
    }
    // An unselected crystal is still a competing owner, even in a single-row search.
    CrystalRois close;
    QVERIFY(close.assign(0, {8, 8, 5, 5}, sizes[0]));
    QVERIFY(close.assign(1, {18, 8, 5, 5}, sizes[0]));
    const QVector<RoiReference::Spot> middle{{{15., 10.}, -1, 0, {}}};
    QVERIFY(!RoiReference::suggest(0, sizes[0], {}, close, {0}, middle, {})[0].available());
    const QVector<RoiReference::Spot> shared{{{10., 10.}, 0, 1, {{10, 10}, {15, 10}}},
                                             {{20., 10.}, 1, 2, {{15, 10}, {20, 10}}}};
    const auto overlap = RoiReference::suggest(0, sizes[0], {}, close, {0, 1}, shared, automatic);
    QVERIFY(!overlap[0].available() && !overlap[1].available());
    SpotRoiPlan::Detection noise;
    noise.centers = {{15, 10}};
    noise.masks = {{{15, 10}}};
    noise.ids = {1};
    noise.report["spots"] = QJsonArray{QJsonObject{{"net_counts", 13}, {"integrated_counts", 13}}};
    QVERIFY(RoiReference::detectedSpots(noise).isEmpty());
}

inline void capture(QWidget &widget, const QString &name) {
    const auto folder = qEnvironmentVariable("XRI_UI_SCREENSHOTS");
    if (!folder.isEmpty()) {
        QTest::qWait(40);
        QVERIFY(widget.grab().save(QDir(folder).filePath("reference-" + name + ".png")));
    }
}

inline void manual() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto scan = SpotPairFixture::create(temp.path(), true);
    RoiDialog editor(scan, "Test", nullptr, false);
    editor.resize(1280, 730);
    editor.show();
    QTRY_VERIFY_WITH_TIMEOUT(editor.imagesReady(), 10000);
    const auto initial = editor.sampleState();
    auto *picker = editor.findChild<RoiReferencePicker *>();
    auto *table = editor.findChild<QTableWidget *>("CrystalRoiTable");
    auto *adopt = editor.findChild<QPushButton *>("AdoptReferenceRois");
    auto *clear = editor.findChild<QPushButton *>("ClearCrystalRoi");
    auto *undo = editor.findChild<QPushButton *>("UndoCrystalRois");
    auto *right = editor.findChild<QToolButton *>("MoveRoiModuleRight");
    auto *module = editor.findChild<QPushButton *>("SelectRoiModule");
    auto *find = editor.findChild<QPushButton *>("FindNearbyRois");
    QVERIFY(picker && table && adopt && clear && undo && right && module && find);
    editor.findChild<QComboBox *>("RoiReferenceChoice")->setCurrentIndex(1);
    QCOMPARE(picker->positions().count(RoiState::Valid), 75);
    QCOMPARE(editor.sampleState(), initial);
    QVERIFY(!right->isEnabled() && adopt->isEnabled());
    auto *step = editor.findChild<QSpinBox *>("RoiMoveStep");
    step->setFocus();
    QTest::keyClick(step, Qt::Key_Return);
    QCOMPARE(editor.sampleState(), initial);
    module->click();
    QCOMPARE(table->selectionModel()->selectedRows().size(), 15);
    adopt->click();
    QCOMPARE(editor.rois().count(RoiState::Valid), 15);
    QVERIFY(right->isEnabled());
    step->setValue(3);
    right->click();
    for (int i = 0; i < 15; ++i)
        QCOMPARE(editor.rois().items()[i].rect, picker->positions().items()[i].rect.translated(3, 0));
    QCOMPARE(editor.rois().items()[15].state, RoiState::Pending);
    undo->click();
    QCOMPARE(editor.rois().items()[0].rect, QRect(35, 3, 31, 28));
    table->selectionModel()->select(table->model()->index(60, 0),
                                    QItemSelectionModel::Select | QItemSelectionModel::Rows);
    QVERIFY(!right->isEnabled());
    adopt->click();
    QCOMPARE(editor.rois().count(RoiState::Valid), 16);
    QVERIFY(clear->isEnabled());
    clear->click();
    QCOMPARE(table->selectionModel()->selectedRows().size(), 16);
    QCOMPARE(editor.sampleState(), initial);
    undo->click();
    QCOMPARE(editor.rois().count(RoiState::Valid), 16);
    table->setFocus();
    QTest::keyClick(table, Qt::Key_Delete);
    QCOMPARE(editor.sampleState(), initial);
    table->setCurrentCell(0, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    auto *plot = editor.findChild<ScientificPlot *>("RoiLambdaPlot");
    QTest::mouseClick(plot, Qt::LeftButton, Qt::ShiftModifier, plot->rect().center());
    QCOMPARE(editor.rois().items()[0].rect.size(), QSize(31, 28));
    QVERIFY(editor.rois().items()[0].rect.center().x() > 190);
    table->setCurrentCell(1, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QTest::mouseClick(plot, Qt::LeftButton, Qt::ControlModifier, plot->rect().center());
    QCOMPARE(table->selectionModel()->selectedRows().size(), 2);
    QTest::mouseClick(plot, Qt::LeftButton, Qt::ControlModifier, plot->rect().center());
    QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
    undo->click();
    QCOMPARE(editor.sampleState(), initial);

    CrystalRois ref;
    for (int i = 0; i < 75; ++i)
        QVERIFY(
            ref.assign(i, QRect(SpotPairFixture::center(i) - QPoint(15, 6), QSize(13, 13)), sizes[i >= 60]));
    QFile file(temp.filePath("ROI_Reference.json"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const auto bytes = ref.serialize("different-scan.nxs", sizes);
    QCOMPARE(file.write(bytes), bytes.size());
    file.close();
    QVERIFY(picker->loadFile(file.fileName()));
    QVERIFY(!picker->loadFile(scan));
    QCOMPARE(picker->positions().items()[0].rect, ref.items()[0].rect);
    QVERIFY(picker->loadFile(file.fileName()));
    table->clearSelection();
    QVERIFY(find->isEnabled());
    table->setCurrentCell(60, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
    capture(editor, "manual");
    for (bool apply : {false, true}) {
        QTimer::singleShot(0, &editor, [&] {
            auto *preview = editor.findChild<RoiReferenceDialog *>();
            QVERIFY(preview);
            const auto close = qScopeGuard([&] {
                if (preview->isVisible())
                    preview->reject();
            });
            auto *scope = preview->findChild<QComboBox *>("RoiReferenceScope");
            auto *matches = preview->findChild<QTableWidget *>("RoiMatchProposals");
            QVERIFY(scope && matches);
            QCOMPARE(scope->currentText(), QStringLiteral("全部晶体"));
            QCOMPARE(preview->checked().size(), 75);
            matches->item(0, 0)->setCheckState(Qt::Unchecked);
            scope->setCurrentText(QStringLiteral("仅所选晶体"));
            QCOMPARE(preview->checked().size(), 1);
            QCOMPARE(preview->checked().first().row, 60);
            scope->setCurrentIndex(0);
            QCOMPARE(preview->checked().size(), 74);
            auto *check = preview->findChild<QPushButton *>("ApplyRoiMatches");
            preview->findChild<QPushButton *>("UncheckRoiMatches")->click();
            QVERIFY(!check->isEnabled());
            preview->findChild<QPushButton *>("CheckRoiMatches")->click();
            if (apply) {
                capture(*preview, "manual-preview");
                check->click();
            }
        });
        find->click();
        QCOMPARE(editor.rois().count(RoiState::Valid), apply ? 75 : 0);
        QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
        QCOMPARE(table->selectionModel()->selectedRows().first().row(), 60);
    }
    for (int i = 0; i < 75; ++i)
        QCOMPARE(editor.rois().items()[i].rect.center(), SpotPairFixture::center(i));
    auto path = temp.filePath("reference-result.roi.json");
    QVERIFY(editor.saveTo(path));
    undo->click();
    QCOMPARE(editor.sampleState(), initial);
    QVERIFY(editor.loadFrom(path));
    QCOMPARE(editor.rois().count(RoiState::Valid), 75);
    QVERIFY(!undo->isEnabled());
    auto *choice = editor.findChild<QComboBox *>("RoiModule");
    choice->setCurrentIndex(4);
    emit choice->activated(4);
    QCOMPARE(table->selectionModel()->selectedRows().size(), 15);
    step->setValue(1);
    const auto before = editor.sampleState();
    for (const auto *name : {"Up", "Left", "Down", "Right"}) {
        auto *arrow = editor.findChild<QToolButton *>("MoveRoiModule" + QString::fromLatin1(name));
        QVERIFY(arrow && arrow->isEnabled());
        arrow->click();
    }
    QCOMPARE(editor.sampleState(), before);
    QVERIFY(undo->isEnabled());
    editor.activateWindow();
    table->setFocus();
    QTRY_VERIFY(table->hasFocus());
    QSignalSpy undone(undo, &QPushButton::clicked);
    QTest::keyClick(table, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(undone.size(), 1);
    QCOMPARE(editor.rois().items()[60].rect.center(), SpotPairFixture::center(60) - QPoint(1, 0));
    QCOMPARE(editor.rois().items()[0].rect.center(), SpotPairFixture::center(0));
}

inline void automatic() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const auto scan = SpotPairFixture::create(temp.path(), true);
    QString error;
    CrystalRois ref;
    QVERIFY(RoiReference::load(RoiReference::builtinPath(), sizes, ref, error));
    SpotRoiPlan plan(scan, sizes);
    for (int d = 0; d < 2; ++d) {
        const int first = SpotRoiPlan::first(d);
        QJsonArray spots;
        for (int row = first + SpotRoiPlan::count(d) - 1; row >= first; --row) {
            const auto center = ref.items()[row].rect.center() + QPoint(row / 15 + 1, 2);
            const int offset = center.y() * sizes[d].width() + center.x();
            spots.append(QJsonObject{{"id", row + 21},
                                     {"centroid_xy", QJsonArray{center.x(), center.y()}},
                                     {"mask_runs", QJsonArray{QJsonValue(QJsonArray{offset - 1, 3})}}});
        }
        const QJsonObject report{{"schema", "xri.roi.maskrcnn.result.v1"},
                                 {"source", scan},
                                 {"detector", SpotRoiPlan::name(d)},
                                 {"shape_yx", QJsonArray{sizes[d].height(), sizes[d].width()}},
                                 {"spots", spots}};
        QCOMPARE(plan.acceptReport(report, error), d);
    }
    plan.invalidate(1);
    const QRect preserved(2, 2, 3, 3);
    QVERIFY(plan.assignRectangle(0, 0, preserved));
    RoiDetectionDialog page(scan);
    page.resize(1220, 740);
    page.restoreSampleState({plan.draft()});
    page.show();
    const auto initial = page.sampleState();
    auto *match = page.findChild<QPushButton *>("MatchReferenceSpotRois");
    auto *progress = page.findChild<QProgressBar *>("SpotRoiProgress");
    QVERIFY(match && match->isEnabled() && progress);
    QCOMPARE(progress->value(), 2);
    QSignalSpy edits(&page, &RoiDetectionDialog::edited);
    for (bool apply : {false, true}) {
        QTimer::singleShot(0, &page, [&] {
            auto *preview = page.findChild<RoiReferenceDialog *>();
            QVERIFY(preview);
            const auto close = qScopeGuard([&] {
                if (preview->isVisible())
                    preview->reject();
            });
            QCOMPARE(preview->checked().size(), 73);
            auto scope = preview->findChild<QComboBox *>("RoiReferenceScope");
            scope->setCurrentIndex(scope->findData(1));
            QCOMPARE(preview->checked().size(), 15);
            scope->setCurrentIndex(0);
            if (apply) {
                auto table = preview->findChild<QTableWidget *>("RoiMatchProposals");
                QCOMPARE(table->item(0, 1)->text(), QString("VB-A3"));
                QCOMPARE(table->item(0, 2)->text(), QString("23"));
                table->item(0, 0)->setCheckState(Qt::Unchecked);
                preview->findChild<QSpinBox *>("RoiSearchRadius")->setValue(17);
                scope->setCurrentIndex(scope->findData(1));
                scope->setCurrentIndex(0);
                QCOMPARE(table->item(0, 0)->checkState(), Qt::Unchecked);
                QCOMPARE(preview->checked().size(), 72);
                table->setCurrentCell(1, 1);
                capture(*preview, "auto-preview");
                preview->findChild<QPushButton *>("ApplyRoiMatches")->click();
            }
        });
        match->click();
        if (!apply) {
            QCOMPARE(page.sampleState(), initial);
            QCOMPARE(edits.size(), 0);
        }
    }
    QCOMPARE(edits.size(), 1);
    QCOMPARE(progress->value(), 74);
    QVERIFY(page.reviewing());
    QVERIFY(!page.findChild<QPushButton *>("SaveMatchedSpotRois")->isEnabled());
    auto *table = page.findChild<QTableWidget *>("SpotRoiCrystalMatches");
    QCOMPARE(table->item(3, 2)->text(), QString("24"));
    capture(page, "auto-review");
    SpotRoiPlan restored(scan, sizes);
    QVERIFY2(restored.restoreDraft(page.sampleState().first().toObject(), error), qPrintable(error));
    QCOMPARE(restored.rois().items()[0].rect, preserved);
    QCOMPARE(restored.rois().items()[1].state, RoiState::Invalid);
    QCOMPARE(restored.rois().items()[2].state, RoiState::Pending);
    for (int i = 3; i < 75; ++i) {
        const int d = int(i >= 60);
        const auto &detection = plan.detection(d);
        QCOMPARE(restored.rois().items()[i].mask, detection.masks[detection.ids.indexOf(i + 21)]);
    }
    QTimer::singleShot(0, &page, [&] {
        if (auto *preview = page.findChild<RoiReferenceDialog *>())
            preview->accept();
    });
    match->click();
    QCOMPARE(progress->value(), 75);
    QVERIFY(!match->isEnabled());
    QVERIFY(page.findChild<QPushButton *>("SaveMatchedSpotRois")->isEnabled());
}
} // namespace RoiReferenceTests
