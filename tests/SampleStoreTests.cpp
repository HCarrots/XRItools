#include "SampleStore.h"
#include "Save.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QtTest>
#include <stdexcept>

using namespace SampleStore;

namespace {
QByteArray contents(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error(file.errorString().toStdString());
    return file.readAll();
}
QJsonObject json(const QString &path) {
    return QJsonDocument::fromJson(contents(path)).object();
}

Sample measured(const QString &name, const QString &path) {
    auto sample = Sample::create(name);
    const QJsonObject scan{{"path", path}, {"view", QJsonObject{{"dataset", "/entry/data/D_LAMBDA"}}}};
    sample.state["browser"] = QJsonObject{{"activeFile", path}, {"files", QJsonArray{scan}}};
    const QJsonObject settings{{"id", "one"},
                               {"name", "K"},
                               {"elastic_file", path},
                               {"parameters", QJsonObject{}},
                               {"scans", QJsonArray{QJsonObject{{"file", path}, {"enabled", true}}}},
                               {"last_saved_results", QJsonObject{{"raw", path + "_raw"}}}};
    sample.state["spectroscopy"] =
        QJsonObject{{"measurements", QJsonArray{settings}}, {"active_measurement_id", "one"}};
    sample.state["imaging"] = QJsonObject{{"input", QJsonObject{{"sample_nxs", path}}}};
    sample.state["ixs"] = QJsonObject{{"direct", QJsonObject{{"q_geometry", path + ".tsv"}}}};
    return sample;
}
} // namespace

class SampleStoreTests : public QObject {
    Q_OBJECT
  private slots:
    void projectRoundTripAndCopy() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const auto original = temp.filePath("实验.xri");
        const auto raw = temp.filePath("scans/14517.nxs");
        Book project;
        project.startProject("实验");
        project.samples = {measured("石墨", raw), measured("金刚石", raw)};
        project.active = 1;
        project.workspace = {{"active_module","ixs"}, {"filter","14517"}};
        project.record("打开扫描", project.samples.at(1).id);
        project.comparison = QJsonObject{{"path",raw}, {"label","C K"}};
        project.saveProject(original);
        auto manifest = json(original);
        QCOMPARE(manifest.value("schema").toString(), QStringLiteral("xri.project"));
        QCOMPARE(manifest["samples"].toArray().size(), 2);
        QVERIFY(!manifest["samples"].toArray().first().toObject().contains("path"));
        for (const auto &entry : manifest["samples"].toArray())
            QVERIFY(!entry.toObject().contains("browser"));
        const auto browser = manifest["workspace"].toObject()["browser"].toObject();
        QCOMPARE(browser["files"].toArray().size(), 1);
        QCOMPARE(browser["activeFile"].toString(), QStringLiteral("scans/14517.nxs"));
        QCOMPARE(manifest["workspace"].toObject()["directory"].toString(), QStringLiteral("实验.data"));
        const auto root = project.root;
        const auto sample = project.samples.at(1).outputFolder();
        const auto volume = QDir(sample).filePath("ixs/results/scan.h5");
        QVERIFY(QDir().mkpath(QFileInfo(volume).absolutePath()));
        FileCommit::writeBytes(volume, "hdf");
        QVERIFY(QDir().mkpath(QDir(root).filePath("Data")));
        FileCommit::writeBytes(QDir(root).filePath("Data/reference.txt"), "reference");
        project.samples[1].state["ixs"] = QJsonObject{{"last_saved_results", QJsonObject{{"volume",volume}}}};
        project.saveProject(original);
        const auto previous = contents(original);
        auto restored = Book::open(original);
        QCOMPARE(restored.active, 1);
        QCOMPARE(restored.workspace["filter"].toString(), QStringLiteral("14517"));
        QCOMPARE(restored.samples.last().state, project.samples.last().state);
        QCOMPARE(restored.comparison, project.comparison);
        QVERIFY(restored.samples.first().path.isEmpty());
        QCOMPARE(restored.samples.at(1).outputFolder(), sample);
        QVERIFY(restored.logText().contains(QStringLiteral("[金刚石]  打开扫描")));
        QVERIFY(contents(QDir(root).filePath("project.log")).endsWith(restored.logText().toUtf8()));
        const auto copy = temp.filePath("moved/copy.xri");
        restored.saveProject(copy);
        QVERIFY(restored.projectId != project.projectId);
        restored.saveProject(copy); // a live viewer may still hold the old path
        QCOMPARE(contents(original), previous);
        QCOMPARE(contents(QDir(restored.root).filePath("Data/reference.txt")), QByteArray("reference"));
        QVERIFY(QDir().rename(root, root + "-offline"));
        const auto moved = Book::open(copy);
        const auto path = moved.samples.last().state["ixs"].toObject()["last_saved_results"].toObject()["volume"].toString();
        QVERIFY(path.startsWith(moved.samples.last().outputFolder() + "/"));
        QCOMPARE(contents(path), QByteArray("hdf"));
        QCOMPARE(moved.workspace["browser"].toObject()["activeFile"].toString(), raw);
        QVERIFY(!QFileInfo::exists(QDir(restored.root).filePath("samples/石墨.sample.json")));
    }

    void migrateSampleBrowsers() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const auto path = temp.filePath("BN.xri");
        Book project;
        project.startProject("BN");
        project.samples = {Sample::create("粉末"), Sample::create("单晶")};
        project.active = 1;
        project.saveProject(path);
        auto old = json(path);
        auto samples = old["samples"].toArray();
        auto powder = samples.at(0).toObject(), crystal = samples.at(1).toObject();
        const auto scan = [](const QString &name, int frame) {
            return QJsonObject{{"path", name}, {"view", QJsonObject{{"dataset", "/entry/data/D_LAMBDA"},
                                                                    {"indices", QJsonArray{frame}}}}};
        };
        powder["browser"] = QJsonObject{{"activeFile", "a.nxs"},
                                       {"files", QJsonArray{scan("a.nxs", 3), scan("shared.nxs", 6)}}};
        crystal["browser"] = QJsonObject{{"activeFile", "shared.nxs"},
                                        {"files", QJsonArray{scan("./shared.nxs", 17), scan("b.nxs", 4)}}};
        old["samples"] = QJsonArray{powder, crystal};
        old["comparison"] = QJsonObject{{"groups", QJsonValue::Null}};
        const auto source = QJsonDocument(old).toJson();
        FileCommit::writeBytes(path, source);
        auto loaded = Book::open(path);
        QCOMPARE(contents(path), source);
        QVERIFY(loaded.comparison.isEmpty());
        const auto browser = loaded.workspace.value("browser").toObject();
        const auto files = browser.value("files").toArray();
        QCOMPARE(files.size(), 3);
        QCOMPARE(files.at(0).toObject()["path"].toString(), temp.filePath("a.nxs"));
        QCOMPARE(files.at(1).toObject(), scan(temp.filePath("shared.nxs"), 17));
        QCOMPARE(files.at(2).toObject()["path"].toString(), temp.filePath("b.nxs"));
        QCOMPARE(browser.value("activeFile").toString(), temp.filePath("shared.nxs"));
        for (const auto &sample : std::as_const(loaded.samples))
            QVERIFY(!sample.state.contains("browser"));
        loaded.saveProject(path);
        QCOMPARE(Book::open(path).workspace.value("browser").toObject(), browser);
        // Older builds could also append new per-sample imports to a project
        // that already had a project-level list.
        auto mixed = json(path);
        crystal["browser"] = QJsonObject{{"activeFile", "extra.nxs"},
                                        {"files", QJsonArray{scan("shared.nxs", 42), scan("extra.nxs", 8)}}};
        mixed["samples"] = QJsonArray{mixed["samples"].toArray().first(), crystal};
        FileCommit::writeBytes(path, QJsonDocument(mixed).toJson());
        const auto upgraded = Book::open(path);
        const auto combined = upgraded.workspace.value("browser").toObject();
        auto expected = files;
        expected.append(scan(temp.filePath("extra.nxs"), 8));
        QCOMPARE(combined.value("files").toArray(), expected);
        QCOMPARE(combined.value("activeFile"), browser.value("activeFile"));
        QVERIFY(!upgraded.samples.last().state.contains("browser"));
        auto bad = json(path);
        auto workspace = bad["workspace"].toObject();
        workspace["browser"] = QJsonObject{{"files", QJsonArray{QJsonObject{{"path", ""}}}}};
        bad["workspace"] = workspace;
        FileCommit::writeBytes(path, QJsonDocument(bad).toJson());
        QVERIFY_EXCEPTION_THROWN(Book::open(path), std::exception);
    }

    void projectConflictsAndFailures() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const auto file = temp.filePath("a.xri");
        Book project;
        project.startProject("a");
        project.samples = {Sample::create("one")};
        project.saveProject(file);
        auto stale = Book::open(file);
        project.samples.first().name = "edited";
        project.saveProject(file);
        const auto before = contents(file);
        bool ran = false;
        QVERIFY_EXCEPTION_THROWN(stale.saveProject(file, [&](Sample &, const QString &) { ran = true; }), std::exception);
        QVERIFY(!ran);
        const Book::Prepare unavailable = [](Sample &, const QString &) { throw std::runtime_error("no space"); };
        QVERIFY_EXCEPTION_THROWN(project.saveProject(file, unavailable),
                                 std::exception);
        QCOMPARE(contents(file), before);
        const auto failed = temp.filePath("retry.xri");
        QVERIFY_EXCEPTION_THROWN(project.saveProject(failed, unavailable), std::exception);
        QVERIFY(!QFileInfo::exists(failed) && !QFileInfo::exists(Book::suggestedRoot(failed)));
        Book retry = project;
        retry.saveProject(failed);
        QVERIFY(Book::open(failed).isProject());
        const auto log = QDir(project.root).filePath("project.log");
        FileCommit::writeBytes(log, "unrelated file");
        project.saveProject(file);
        QCOMPARE(contents(log), QByteArray("unrelated file"));
        QVERIFY(!project.logWarning.isEmpty());
        const auto original = json(file);
        auto invalid = original;
        auto entry = invalid["samples"].toArray().first().toObject();
        entry["folder"] = "../elsewhere";
        invalid["samples"] = QJsonArray{entry};
        FileCommit::writeBytes(file, QJsonDocument(invalid).toJson());
        QVERIFY_EXCEPTION_THROWN(Book::open(file), std::exception);
        invalid = original;
        invalid["workspace"] = QJsonObject{{"directory","../a.data"},{"active_sample_id", entry["id"]}};
        FileCommit::writeBytes(file, QJsonDocument(invalid).toJson());
        QVERIFY_EXCEPTION_THROWN(Book::open(file), std::exception);
    }

    void sampleAndWorkspace() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const QDir dir(temp.path());
        const auto single = dir.filePath("碳.sample.json");
        const auto manifest = dir.filePath("XRI.workspace.json");
        const auto file = dir.filePath("beamline/carbon.nxs");
        Book book;
        book.samples.append(measured("石墨", file));
        const auto id = book.samples.first().id;
        book.comparison = QJsonObject{{"path", file}, {"label", "carbon"}};
        book.comparisonDirectory = QFileInfo(file).absolutePath();
        book.browsing = true;
        book.comparing = true;
        book.saveSingle(single);
        auto saved = Book::open(single);
        QVERIFY(!saved.isWorkspace() && saved.comparing);
        QCOMPARE(saved.samples.first().outputFolder(), dir.filePath("碳"));
        QCOMPARE(saved.samples.first().state, book.samples.first().state);
        QCOMPARE(saved.comparison, book.comparison);
        QCOMPARE(saved.comparisonDirectory, book.comparisonDirectory);
        QVERIFY(saved.browsing);
        QCOMPARE(json(single)["browser"].toObject()["activeFile"].toString(), "beamline/carbon.nxs");
        QCOMPARE(json(single)["comparison"].toObject()["path"].toString(), "beamline/carbon.nxs");
        saved.samples[0].name = "石墨 A";
        saved.saveSingle(single);
        const auto original = contents(single);
        saved.samples.append(measured("金刚石", dir.filePath("beamline/diamond.nxs")));
        saved.active = 1;
        saved.saveWorkspace(manifest);
        QCOMPARE(contents(single), original);
        const auto index = json(manifest);
        QCOMPARE(index.value("samples").toArray().size(), 2);
        QVERIFY(!index.contains("files"));
        QCOMPARE(index.value("active_sample_id").toString(), saved.samples.last().id);
        QCOMPARE(index.value("root").toString(), ".");
        QCOMPARE(index["samples"].toArray().first().toObject()["path"].toString(),
                 QStringLiteral("samples/石墨_A.sample.json"));
        saved = Book::open(manifest);
        QCOMPARE(saved.samples.first().id, id);
        QCOMPARE(saved.samples.last().name, QStringLiteral("金刚石"));
        QCOMPARE(saved.active, 1);
        QCOMPARE(saved.comparison, book.comparison);
        QVERIFY(!json(saved.samples.first().path).contains("comparison"));
        QVERIFY(!json(saved.samples.last().path).contains("comparison"));
        const auto copy = dir.filePath("copy.sample.json");
        const auto target = saved.samples.last().path;
        saved.saveSingle(copy);
        QCOMPARE(saved.samples.last().path, target);
        QCOMPARE(Book::open(copy).samples.first().id, saved.samples.last().id);
        QVERIFY(!json(copy).contains("comparison"));
        QVERIFY(!json(copy).contains("comparison_directory"));
        QVERIFY(!json(copy).contains("browse_samples"));
        saved.saveWorkspace(manifest);
        QCOMPARE(QDir(dir.filePath("samples")).entryList({"*.sample.json"}, QDir::Files).size(), 2);
    }

    void moveFolder() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const auto before = temp.filePath("original"), after = temp.filePath("moved");
        Book book;
        book.samples = {measured("A", before + "/data/scan.nxs"), measured("B", temp.filePath("other.nxs"))};
        book.comparison =
            QJsonObject{{"path", before + "/data/trace.tsv"}, {"absolute_path", before + "/data/trace.tsv"}};
        book.comparisonDirectory = before + "/data";
        book.browsing = true;
        book.saveWorkspace(before + "/test.workspace.json");
        QVERIFY(QDir().rename(before, after));
        const auto moved = Book::open(after + "/test.workspace.json");
        QCOMPARE(moved.root, after);
        const auto path = after + "/data/scan.nxs";
        QCOMPARE(moved.samples.first().state, measured("A", path).state);
        QCOMPARE(moved.samples.last().state, book.samples.last().state);
        QCOMPARE(moved.comparison.value("path").toString(), after + "/data/trace.tsv");
        QCOMPARE(moved.comparisonDirectory, after + "/data");
        QVERIFY(moved.browsing);
        QCOMPARE(moved.comparison.value("absolute_path").toString(), after + "/data/trace.tsv");
        QVERIFY(!contents(moved.samples.first().path).contains(before.toUtf8()));
    }

    void namesAndConflicts() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        Book book;
        const auto manifest = temp.filePath("safe.workspace.json");
        book.samples = {Sample::create("a+b"), Sample::create("a/b"), Sample::create("CON")};
        book.saveWorkspace(manifest);
        QCOMPARE(book.samples.at(0).path, temp.filePath("samples/a_b.sample.json"));
        QCOMPARE(book.samples.at(1).path, temp.filePath("samples/a_b_2.sample.json"));
        QCOMPARE(book.samples.at(2).path, temp.filePath("samples/_CON.sample.json"));
        auto copy = book;
        copy.samples[1].name = "A+B";
        QVERIFY_EXCEPTION_THROWN(copy.saveWorkspace(manifest), std::exception);
        const auto old = contents(book.samples.first().path);
        const auto index = contents(manifest);
        book.samples[0].name = "Edited";
        {
            QLockFile lock(book.samples.last().path + ".lock");
            QVERIFY(lock.tryLock(0));
            QVERIFY_EXCEPTION_THROWN(book.saveWorkspace(manifest), std::exception);
            QCOMPARE(contents(book.samples.first().path), old);
        }
        const auto other = book.samples.last().path;
        FileCommit::writeBytes(other, "changed elsewhere");
        QVERIFY_EXCEPTION_THROWN(book.saveWorkspace(manifest), std::exception);
        QCOMPARE(contents(other), QByteArray("changed elsewhere"));
        QCOMPARE(contents(book.samples.first().path), old);
        QCOMPARE(contents(manifest), index);
        QVERIFY_EXCEPTION_THROWN(Book::open(manifest), std::exception);
        const auto unrelated = temp.filePath("raw.json");
        FileCommit::writeBytes(unrelated, "source");
        QVERIFY_EXCEPTION_THROWN(book.saveSingle(unrelated), std::exception);
        QCOMPARE(contents(unrelated), QByteArray("source"));
    }

    void rejectDamagedState() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const auto target = temp.filePath("scan.sample.json");
        Book book;
        book.samples.append(Sample::create("scan"));
        book.saveSingle(target);
        const auto valid = json(target);
        for (const auto &key : {"comparison", "comparison_directory", "roi"}) {
            auto broken = valid;
            broken[key] = QJsonArray{false};
            FileCommit::writeBytes(target, QJsonDocument(broken).toJson());
            QVERIFY_EXCEPTION_THROWN(Book::open(target), std::exception);
        }
        const auto taken = temp.filePath("taken");
        FileCommit::writeBytes(taken, "data");
        QVERIFY_EXCEPTION_THROWN(book.saveSingle(taken + ".sample.json"), std::exception);
        QCOMPARE(contents(taken), QByteArray("data"));
        QVERIFY(!QFileInfo::exists(taken + ".sample.json"));
    }

    void legacyAndInvalidReferences() {
        FileCommit::ScratchDirectory temp;
        QVERIFY(temp.isValid());
        const auto legacy = temp.filePath("old.workspace.json");
        const auto manifest = temp.filePath("new.workspace.json");
        auto data = ConfigDoc::envelope(ConfigDoc::Type::Workspace,
                                        {{"root", "."},
                                         {"files", QJsonArray{QJsonObject{{"path", "data.nxs"}}}},
                                         {"activeFile", "data.nxs"}});
        data["version"] = 1;
        const auto original = QJsonDocument(data).toJson();
        FileCommit::writeBytes(legacy, original);
        auto book = Book::open(legacy);
        QVERIFY(book.legacy && book.path.isEmpty());
        QCOMPARE(book.samples.first().state["browser"].toObject()["activeFile"].toString(),
                 temp.filePath("data.nxs"));
        QVERIFY_EXCEPTION_THROWN(book.saveWorkspace(legacy), std::exception);
        book.saveWorkspace(manifest);
        QVERIFY(!book.legacy);
        QCOMPARE(contents(legacy), original);
        const auto root = json(manifest);
        auto changed = root;
        auto entry = root["samples"].toArray().first().toObject();
        entry["id"] = "unrelated";
        changed["samples"] = QJsonArray{entry};
        FileCommit::writeBytes(manifest, QJsonDocument(changed).toJson());
        QVERIFY_EXCEPTION_THROWN(Book::open(manifest), std::exception);
        entry["id"] = book.samples.first().id;
        entry["path"] = "../other.sample.json";
        changed["samples"] = QJsonArray{entry};
        FileCommit::writeBytes(manifest, QJsonDocument(changed).toJson());
        QVERIFY_EXCEPTION_THROWN(Book::open(manifest), std::exception);
        changed = root;
        changed["active_sample_id"] = "missing";
        FileCommit::writeBytes(manifest, QJsonDocument(changed).toJson());
        QVERIFY_EXCEPTION_THROWN(Book::open(manifest), std::exception);
    }
};

QTEST_GUILESS_MAIN(SampleStoreTests)
#include "SampleStoreTests.moc"
