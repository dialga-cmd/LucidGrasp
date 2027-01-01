#include "selftest.h"

#include "app/donation_prompt.h"
#include "app/key_entry_server.h"
#include "app/providers.h"
#include "app/secret_store.h"
#include "app/surface_scan.h"
#include "app/update_checker.h"
#include "core/cv_matcher.h"
#include "core/features.h"
#include "core/index.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QDataStream>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <QRectF>
#include <QSet>
#include <QSettings>

namespace {

QImage sceneA()
{
    QImage img(320, 240, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, 320, 240);
    g.setColorAt(0, QColor(10, 40, 120));
    g.setColorAt(1, QColor(40, 180, 220));
    p.fillRect(img.rect(), g);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(220, 40, 40));
    p.drawEllipse(QPoint(120, 100), 70, 55);
    p.setBrush(QColor(240, 200, 30));
    p.drawRect(200, 150, 80, 60);
    p.end();
    return img;
}

QImage sceneB()
{
    QImage img(320, 240, QImage::Format_RGB32);
    QPainter p(&img);
    p.fillRect(img.rect(), QColor(20, 90, 30));
    p.setPen(Qt::NoPen);
    for (int x = 0; x < 320; x += 40)
        p.fillRect(x, 0, 20, 240, QColor(230, 240, 220));
    p.setBrush(QColor(250, 250, 250));
    p.drawEllipse(QPoint(160, 120), 50, 50);
    p.end();
    return img;
}

QImage sceneC()
{
    QImage img(320, 240, QImage::Format_RGB32);
    QPainter p(&img);
    p.fillRect(img.rect(), QColor(70, 25, 90));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(240, 140, 40));
    p.drawEllipse(QPoint(170, 110), 90, 70);
    p.setBrush(QColor(30, 180, 170));
    p.drawRect(10, 170, 90, 55);
    p.end();
    return img;
}

QImage hueShift(const QImage& in, int delta)
{
    QImage img = in.convertToFormat(QImage::Format_RGB888);
    for (int y = 0; y < img.height(); ++y) {
        uchar* line = img.scanLine(y);
        for (int x = 0; x < img.width(); ++x) {
            QColor c(line[x * 3], line[x * 3 + 1], line[x * 3 + 2]);
            if (c.hue() >= 0) {
                const QColor s = QColor::fromHsv(
                    (c.hue() + delta) % 360, c.saturation(), c.value());
                line[x * 3] = uchar(s.red());
                line[x * 3 + 1] = uchar(s.green());
                line[x * 3 + 2] = uchar(s.blue());
            }
        }
    }
    return img;
}

QImage texturedScene()
{
    QImage img(320, 240, QImage::Format_RGB32);
    QPainter p(&img);
    p.fillRect(img.rect(), QColor(60, 70, 90));

    quint32 seed = 0x9E3779B9u;
    const auto next = [&seed] {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed;
    };
    for (int by = 0; by < 240; by += 4)
        for (int bx = 0; bx < 320; bx += 4) {
            const int v = int(next() % 200) + 20;
            p.fillRect(bx, by, 4, 4, QColor(v, (v * 3) % 256, (v * 7) % 256));
        }

    p.setPen(QPen(QColor(250, 250, 250), 3));
    p.drawLine(0, 200, 320, 40);
    p.drawLine(0, 60, 320, 190);
    p.setPen(QPen(QColor(20, 20, 20), 5));
    p.drawEllipse(QRectF(90, 70, 140, 110));
    p.end();
    return img;
}

QImage exposureShift(const QImage& in, double gain, double bias)
{
    QImage img = in.convertToFormat(QImage::Format_RGB888);
    for (int y = 0; y < img.height(); ++y) {
        uchar* line = img.scanLine(y);
        for (int x = 0; x < img.width(); ++x)
            for (int c = 0; c < 3; ++c) {
                const int v = int(qRound(double(line[x * 3 + c]) * gain + bias));
                line[x * 3 + c] = uchar(qBound(0, v, 255));
            }
    }
    return img;
}

int rankOf(const std::vector<core::SearchResult>& results,
           const QString& fileName)
{
    for (size_t i = 0; i < results.size(); ++i) {
        if (results[i].relPath.endsWith(fileName) || results[i].relPath == fileName)
            return int(i);
    }
    return -1;
}

void printResults(const std::vector<core::SearchResult>& results)
{
    for (size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        std::printf("  %2zu  %6.3f  %s  %s\n", i + 1, r.score,
                    r.exact ? "EXACT" : "     ",
                    qPrintable(r.relPath));
    }
}

}

int runSelfTest()
{
    int failures = 0;

    const QString base = QDir::tempPath() +
                         QStringLiteral("/lucidgrasp_selftest_") +
                         QString::number(QCoreApplication::applicationPid());
    QDir(base).removeRecursively();
    QDir(base).mkpath(QStringLiteral("."));
    const QString lib = base + QStringLiteral("/library");
    const QString qdir = base + QStringLiteral("/query");
    QDir().mkpath(lib);
    QDir().mkpath(qdir);

    const QImage a = sceneA();
    const QString original = lib + QStringLiteral("/original.png");
    a.save(original, "PNG");

    QFile::copy(original, lib + QStringLiteral("/copy.png"));

    a.scaled(a.size() / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .save(lib + QStringLiteral("/resized.png"), "PNG");
    a.save(lib + QStringLiteral("/recompressed.jpg"), "JPG", 70);
    hueShift(a, 50).save(lib + QStringLiteral("/hueshift.png"), "PNG");

    sceneB().save(lib + QStringLiteral("/sceneB.png"), "PNG");
    sceneC().save(lib + QStringLiteral("/sceneC.png"), "PNG");

    core::ImageIndex index;
    if (!index.build(lib)) {
        std::printf("FAIL: could not build index\n");
        return 1;
    }
    std::printf("Indexed %zu images (%d skipped)\n\n",
                size_t(index.size()), index.errorCount());

    const QString qExact = qdir + QStringLiteral("/exact_query.png");
    QFile::copy(original, qExact);

    std::vector<core::SearchResult> r1;
    if (!index.searchFile(qExact, 0.0, r1)) {
        std::printf("FAIL: exact query unreadable\n");
        ++failures;
    } else {
        std::printf("Case 1 — byte-identical query:\n");
        printResults(r1);

        const int exactCount = [&] {
            int n = 0;
            for (const auto& r : r1)
                if (r.exact)
                    ++n;
            return n;
        }();

        if (r1.size() < 2 || !r1[0].exact || !r1[1].exact) {
            std::printf("FAIL: expected 2 EXACT results at ranks 1-2\n\n");
            ++failures;
        } else if (exactCount != 2) {
            std::printf("FAIL: expected exactly 2 EXACT results, got %d\n\n",
                        exactCount);
            ++failures;
        } else if (r1[0].score < 0.9 || r1[1].score < 0.9) {
            std::printf("FAIL: exact copies scored %.3f/%.3f; a keypoint-free "
                        "pair should reach ~1.0, not the ORB-silent ceiling\n\n",
                        r1[0].score, r1[1].score);
            ++failures;
        } else {
            std::printf("PASS: original.png and copy.png both EXACT at top, "
                        "%.0f%% on a keypoint-free scene\n\n",
                        r1[0].score * 100.0);
        }
    }

    const QString qSim = qdir + QStringLiteral("/similar_query.png");
    a.scaled(a.size() * 6 / 10, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .save(qSim, "PNG");

    std::vector<core::SearchResult> r2;
    if (!index.searchFile(qSim, 0.0, r2)) {
        std::printf("FAIL: similar query unreadable\n");
        ++failures;
    } else {
        std::printf("Case 2 — 60%% rescale query:\n");
        printResults(r2);

        const int rankOrig = rankOf(r2, QStringLiteral("original.png"));
        const int rankCopy = rankOf(r2, QStringLiteral("copy.png"));
        const int rankResized = rankOf(r2, QStringLiteral("resized.png"));
        const int rankRejpg = rankOf(r2, QStringLiteral("recompressed.jpg"));
        const int rankHue = rankOf(r2, QStringLiteral("hueshift.png"));
        const int rankB = rankOf(r2, QStringLiteral("sceneB.png"));
        const int rankC = rankOf(r2, QStringLiteral("sceneC.png"));

        const int bestGood = std::min(
            std::min(rankOrig, rankCopy),
            std::min(rankResized, rankRejpg));

        if (bestGood < 0 || rankB < 0 || rankC < 0) {
            std::printf("FAIL: missing expected results\n\n");
            ++failures;
        } else if (bestGood != 0) {
            std::printf("FAIL: expected a true variant at rank 1, got rank %d\n\n",
                        bestGood + 1);
            ++failures;
        } else if (bestGood >= rankB || bestGood >= rankC) {
            std::printf("FAIL: distractors outranked true variants\n\n");
            ++failures;
        } else if (rankHue < 0 || rankHue > rankB || rankHue > rankC) {
            std::printf("FAIL: hueshift should rank above distractors "
                        "(hue=%d B=%d C=%d)\n\n",
                        rankHue, rankB, rankC);
            ++failures;
        } else {
            std::printf("PASS: variants on top, hueshift mid, "
                        "distractors last\n\n");
        }
        for (const auto& r : r2) {
            if (r.exact) {
                std::printf("FAIL: no EXACT expected for rescaled query\n\n");
                ++failures;
                break;
            }
        }
    }

    const QString idxPath = base + QStringLiteral("/index.bin");
    core::ImageIndex reloaded;
    if (!index.save(idxPath) || !reloaded.load(idxPath)
        || reloaded.size() != index.size()) {
        std::printf("FAIL: index save/load round-trip\n");
        ++failures;
    } else {
        std::printf("PASS: index save/load round-trip (%zu entries)\n",
                    size_t(reloaded.size()));
    }

    const QString tlib = base + QStringLiteral("/textured_library");
    QDir().mkpath(tlib);

    const QImage tex = texturedScene();
    tex.save(tlib + QStringLiteral("/original.png"), "PNG");
    QFile::copy(tlib + QStringLiteral("/original.png"),
                tlib + QStringLiteral("/copy.png"));
    exposureShift(tex, 0.75, 40.0)
        .save(tlib + QStringLiteral("/graded.png"), "PNG");
    sceneA().save(tlib + QStringLiteral("/distractA.png"), "PNG");
    sceneB().save(tlib + QStringLiteral("/distractB.png"), "PNG");
    sceneC().save(tlib + QStringLiteral("/distractC.png"), "PNG");

    core::ImageIndex tindex;
    QString qTex;
    if (!tindex.build(tlib)) {
        std::printf("FAIL: could not build textured index\n");
        ++failures;
    } else {
        qTex = qdir + QStringLiteral("/textured_query.png");
        QFile::copy(tlib + QStringLiteral("/original.png"), qTex);

        std::vector<core::SearchResult> r4;
        if (!tindex.searchFile(qTex, 0.0, r4)) {
            std::printf("FAIL: textured query unreadable\n\n");
            ++failures;
        } else {
            std::printf("Case 4 — textured corpus (ORB live):\n");
            printResults(r4);

            if (r4.size() < 2 || r4[0].score < 0.99 || r4[1].score < 0.99) {
                std::printf("FAIL: exact copies scored %.3f/%.3f, expected ~1.0 "
                            "(ORB likely not contributing)\n\n",
                            r4.empty() ? 0.0 : r4[0].score,
                            r4.size() < 2 ? 0.0 : r4[1].score);
                ++failures;
            } else {
                std::printf("PASS: exact copies at %.3f, ORB path is live\n",
                            r4[0].score);
            }

            const int rankGraded = rankOf(r4, QStringLiteral("graded.png"));
            const int rankA = rankOf(r4, QStringLiteral("distractA.png"));
            const int rankB = rankOf(r4, QStringLiteral("distractB.png"));
            const int rankC = rankOf(r4, QStringLiteral("distractC.png"));
            if (rankGraded < 0 || rankA < 0 || rankB < 0 || rankC < 0) {
                std::printf("FAIL: missing expected textured results\n\n");
                ++failures;
            } else if (rankGraded > std::min({rankA, rankB, rankC})) {
                std::printf("FAIL: graded edit ranked below a distractor "
                            "(graded=%d A=%d B=%d C=%d)\n\n",
                            rankGraded, rankA, rankB, rankC);
                ++failures;
            } else {
                std::printf("PASS: graded edit outranks all distractors\n\n");
            }
        }
    }

    {
        const uint64_t hp0 = core::computePHash(tex);
        const uint64_t hpBright = core::computePHash(exposureShift(tex, 1.35, -30.0));
        const uint64_t hpDark = core::computePHash(exposureShift(tex, 0.70, 25.0));
        const double simBright = core::hammingSimilarity(hp0, hpBright);
        const double simDark = core::hammingSimilarity(hp0, hpDark);

        std::printf("Case 5 — pHash under exposure change:\n"
                    "  brighter similarity %.3f, darker similarity %.3f\n",
                    simBright, simDark);

        if (simBright < 0.90 || simDark < 0.90) {
            std::printf("FAIL: pHash unstable under exposure change; a graded "
                        "photo would fall out of the shortlist\n\n");
            ++failures;
        } else {
            std::printf("PASS: pHash holds across exposure changes\n\n");
        }
    }

    {
        struct VersionCase {
            const char *candidate;
            const char *current;
            bool newer;
        };
        const VersionCase cases[] = {
            {"v1.2.0", "1.1.0", true},
            {"1.2.0", "1.1.0", true},
            {"v1.1.1", "1.1.0", true},
            {"v2.0.0", "1.99.99", true},
            {"v1.2", "1.1.9", true},
            {"v2", "1.99.99", true},
            {"v1.1.0", "1.1.0", false},
            {"v1.1.0", "v1.1.0", false},
            {"v1.0.9", "1.1.0", false},
            {"v0.9.9", "1.0.0", false},
            {"v1.2.0", "1.2.0-rc1", true},
            {"v1.2.0-rc1", "1.2.0", false},
            {"v1.2.0+build7", "1.2.0", false},
            {"v1.2.0-rc1", "1.2.0-rc2", false},
            {"", "1.1.0", false},
            {"v1.1.0", "", false},
            {"nightly", "1.1.0", false},
            {"v1.2.x", "1.1.0", false},
            {"v1.2.3.4", "1.1.0", false},
            {"v1.2.", "1.1.0", false},
            {"v2024.01.15", "1.1.0", false},
            {"v99999999999999999999", "1.1.0", false},
        };

        std::printf("Case 6 — update version comparison:\n");
        int caseFailures = 0;
        for (const auto &c : cases) {
            const bool got = app::isNewerVersion(QString::fromLatin1(c.candidate),
                                                QString::fromLatin1(c.current));
            if (got != c.newer) {
                std::printf("  FAIL: \"%s\" vs \"%s\" -> %s, expected %s\n",
                            c.candidate, c.current, got ? "newer" : "not newer",
                            c.newer ? "newer" : "not newer");
                ++caseFailures;
            }
        }
        if (caseFailures) {
            std::printf("FAIL: %d version comparison(s) wrong\n\n", caseFailures);
            ++failures;
        } else {
            std::printf("PASS: %zu comparisons correct, all malformed tags silent\n\n",
                        sizeof(cases) / sizeof(cases[0]));
        }

        if (app::normaliseVersion(QStringLiteral("v1.2.0")) !=
                QStringLiteral("1.2.0") ||
            app::normaliseVersion(QStringLiteral("  V1.2.0 ")) !=
                QStringLiteral("1.2.0")) {
            std::printf("FAIL: tag normalisation is wrong\n\n");
            ++failures;
        }
    }

    {
        const QByteArray good =
            R"({"tag_name":"v1.2.0","name":"1.2.0",)"
            R"("html_url":"https://github.com/dialga-cmd/LucidGrasp/releases/tag/v1.2.0",)"
            R"("body":"  Faster indexing.  ","draft":false,"prerelease":false})";

        app::ReleaseInfo info;
        if (!app::parseLatestRelease(good, &info)) {
            std::printf("Case 7 — release payload parsing:\n");
            std::printf("FAIL: a valid payload was rejected\n\n");
            ++failures;
        } else {
            const bool ok = info.tag == QStringLiteral("v1.2.0") &&
                            info.url.startsWith(QLatin1String("https://")) &&
                            info.notes == QStringLiteral("Faster indexing.");
            if (!ok) {
                std::printf("Case 7 — release payload parsing:\n");
                std::printf("FAIL: payload fields wrong (tag \"%s\", notes \"%s\")\n\n",
                            qPrintable(info.tag), qPrintable(info.notes));
                ++failures;
            } else {
                std::printf("Case 7 — release payload parsing:\n");
                std::printf("PASS: valid payload read\n");
            }
        }

        const QByteArray bad[] = {
            QByteArrayLiteral(""),
            QByteArrayLiteral("{"),
            QByteArrayLiteral("[]"),
            QByteArrayLiteral("not json at all"),
            QByteArrayLiteral("<html><body>503</body></html>"),
            R"({"html_url":"https://example.com","body":"x"})",
            R"({"tag_name":"","html_url":"https://example.com"})",
            R"({"tag_name":"v1.2.0"})",
            R"({"tag_name":"v1.2.0","html_url":"https://x/","draft":true})",
            R"({"tag_name":"v1.2.0","html_url":"https://x/","prerelease":true})",
            R"({"tag_name":"v1.2.0","html_url":"file:///etc/passwd"})",
            R"({"tag_name":"v1.2.0","html_url":"https://evil.example/dialga-cmd/LucidGrasp/releases/tag/v1.2.0"})",
            R"({"tag_name":"v1.2.0","html_url":"https://github.com.evil.example/dialga-cmd/LucidGrasp/releases/tag/v1.2.0"})",
            R"({"tag_name":"v1.2.0","html_url":"https://user@github.com/dialga-cmd/LucidGrasp/releases/tag/v1.2.0"})",
            R"({"tag_name":"v1.2.0","html_url":"https://github.com/dialga-cmd/LucidGrasp/releases/../../evil"})",
        };

        int rejected = 0;
        for (const QByteArray &payload : bad) {
            app::ReleaseInfo untouched;
            untouched.tag = QStringLiteral("sentinel");
            if (!app::parseLatestRelease(payload, &untouched) &&
                untouched.tag == QStringLiteral("sentinel"))
                ++rejected;
        }
        if (rejected != int(sizeof(bad) / sizeof(bad[0]))) {
            std::printf("FAIL: %d of %zu malformed payloads were not cleanly refused\n\n",
                        int(sizeof(bad) / sizeof(bad[0])) - rejected,
                        sizeof(bad) / sizeof(bad[0]));
            ++failures;
        } else {
            std::printf("PASS: %zu malformed payloads refused, out untouched\n\n",
                        sizeof(bad) / sizeof(bad[0]));
        }
    }

    {
        const QString scratch = base + QStringLiteral("/settings");
        QDir().mkpath(scratch);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, scratch);
        QSettings::setDefaultFormat(QSettings::IniFormat);

        std::printf("Case 8 — update preferences:\n");
        int caseFailures = 0;
        auto require = [&caseFailures](bool cond, const char *what) {
            if (!cond) {
                std::printf("  FAIL: %s\n", what);
                ++caseFailures;
            }
        };

        app::UpdateSettings s;
        require(!s.isDisabled(), "checks should be on by default");

        s.setDisabled(true);
        require(s.isDisabled(), "opt-out did not persist");
        s.setDisabled(false);
        require(!s.isDisabled(), "re-enabling did not persist");

        s.setIgnoredVersion(QStringLiteral("v1.2.0"));
        require(s.ignoredVersion() == QStringLiteral("1.2.0"),
                "the muted version was not normalised");
        s.setIgnoredVersion(QStringLiteral("1.3.0"));
        require(s.ignoredVersion() == QStringLiteral("1.3.0"),
                "muting a second version overwrote nothing it should have");

        if (caseFailures) {
            std::printf("FAIL: %d preference check(s) wrong\n\n", caseFailures);
            ++failures;
        } else {
            std::printf("PASS: opt-out and mute hold\n\n");
        }
    }

    if (!tindex.empty() && !qTex.isEmpty()) {
        std::vector<core::SearchResult> r9;
        if (!tindex.searchFile(qTex, 0.5, r9)) {
            std::printf("FAIL: default-threshold query unreadable\n\n");
            ++failures;
        } else {
            std::printf("Case 9 — default threshold (50%%):\n");
            printResults(r9);

            const int rankOrig = rankOf(r9, QStringLiteral("original.png"));
            const int rankGraded = rankOf(r9, QStringLiteral("graded.png"));
            const int dA = rankOf(r9, QStringLiteral("distractA.png"));
            const int dB = rankOf(r9, QStringLiteral("distractB.png"));
            const int dC = rankOf(r9, QStringLiteral("distractC.png"));
            const bool distractorAbove =
                (dA >= 0 && rankGraded > dA) || (dB >= 0 && rankGraded > dB) ||
                (dC >= 0 && rankGraded > dC);

            if (rankOrig < 0 || rankGraded < 0) {
                std::printf("FAIL: original/graded edit did not clear the "
                            "default 50%% threshold\n\n");
                ++failures;
            } else if (distractorAbove) {
                std::printf("FAIL: graded edit clears the default threshold "
                            "but ranks below a distractor\n\n");
                ++failures;
            } else {
                std::printf("PASS: original and graded edit clear the default "
                            "50%% threshold\n\n");
            }
        }
    }

    std::printf("Case 10 — index entries removed on delete:\n");
    {
        const QString libdir = base + QStringLiteral("/deletelib");
        QDir().mkpath(libdir);

        for (const char *name : {"alpha.png", "beta.png", "gamma.png"}) {
            QImage img(24, 24, QImage::Format_RGB32);
            img.fill(Qt::white);
            img.save(QString(libdir) + '/' + name, "PNG");
        }

        core::ImageIndex victim;
        std::printf("PASS: built a 3-image library\n");
        if (!victim.build(libdir) || victim.size() != 3) {
            std::printf("FAIL: could not build the test library (%zu entries)\n\n",
                        size_t(victim.size()));
            ++failures;
        } else {
            const bool removed = victim.removeEntry(QStringLiteral("beta.png"));
            const size_t after = victim.size();
            if (!removed) {
                std::printf("FAIL: removeEntry did not find an indexed file\n\n");
                ++failures;
            } else if (after != 2) {
                std::printf("FAIL: expected 2 entries left, got %zu\n\n",
                            size_t(after));
                ++failures;
            } else {
                std::printf("PASS: one entry removed, two left\n");
            }

            if (victim.removeEntry(QStringLiteral("beta.png"))) {
                std::printf("FAIL: removing the same entry twice claimed "
                            "success\n\n");
                ++failures;
            } else {
                std::printf("PASS: second removal of the same entry refused\n");
            }

            if (victim.removeEntry(libdir + QStringLiteral("/gamma.png"))) {
                std::printf("FAIL: an absolute path matched a relative key\n\n");
                ++failures;
            } else if (victim.size() != 2) {
                std::printf("FAIL: a failed removal still changed the size\n\n");
                ++failures;
            } else {
                std::printf("PASS: absolute path and unknown key both refused\n");
            }

            const QString survivor = libdir + QStringLiteral("/alpha.png");
            std::vector<core::SearchResult> found;
            if (!victim.searchFile(survivor, 0.0, found) || found.empty() ||
                found.front().relPath != QStringLiteral("alpha.png")) {
                std::printf("FAIL: survivors are not searchable after a "
                            "removal\n\n");
                ++failures;
            } else {
                std::printf("PASS: surviving entries still searchable\n\n");
            }
        }
    }

    std::printf("Case 11 — damaged caches refused, saves are atomic:\n");
    {
        const QString good = base + QStringLiteral("/index.bin");
        QFile src(good);
        if (!src.open(QIODevice::ReadOnly)) {
            std::printf("FAIL: could not read the round-tripped index\n\n");
            ++failures;
        } else {
            const QByteArray bytes = src.readAll();
            src.close();

            const QString cut = base + QStringLiteral("/truncated.bin");
            QFile out(cut);
            if (out.open(QIODevice::WriteOnly)) {
                out.write(bytes.left(bytes.size() / 2));
                out.close();
            }
            core::ImageIndex damaged;
            if (damaged.load(cut) || !damaged.empty()) {
                std::printf("FAIL: a truncated cache was accepted (%zu entries)\n",
                            size_t(damaged.size()));
                ++failures;
            } else {
                std::printf("PASS: truncated cache refused, index left empty\n");
            }

            const QString junk = base + QStringLiteral("/junk.bin");
            QFile out2(junk);
            if (out2.open(QIODevice::WriteOnly)) {
                out2.write(QByteArray(4096, '\x5a'));
                out2.close();
            }
            core::ImageIndex junkIndex;
            if (junkIndex.load(junk) || !junkIndex.empty()) {
                std::printf("FAIL: a cache with no valid header was accepted\n");
                ++failures;
            } else {
                std::printf("PASS: headerless cache refused\n");
            }
        }

        const QString adir = base + QStringLiteral("/atomic");
        QDir().mkpath(adir);
        const QString apath = adir + QStringLiteral("/cache.bin");

        core::ImageIndex first;
        if (!first.build(lib) || first.empty()) {
            std::printf("FAIL: could not build an index for the atomicity case\n\n");
            ++failures;
        } else {
            if (!first.save(apath)) {
                std::printf("FAIL: first atomic save reported failure\n\n");
                ++failures;
            } else {
                core::ImageIndex second;
                if (!second.build(tlib)) {
                    std::printf("FAIL: could not build the second index\n\n");
                    ++failures;
                } else if (!second.save(apath)) {
                    std::printf("FAIL: second atomic save reported failure\n\n");
                    ++failures;
                } else {
                    core::ImageIndex reloaded;
                    const bool replaced =
                        reloaded.load(apath)
                        && reloaded.size() == second.size()
                        && reloaded.root() == second.root();
                    if (!replaced) {
                        std::printf("FAIL: the second save did not cleanly "
                                    "replace the first\n\n");
                        ++failures;
                    } else {
                        std::printf("PASS: second save cleanly replaced the "
                                    "first (%zu entries)\n",
                                    size_t(reloaded.size()));
                    }
                }
            }

            const QStringList left =
                QDir(adir).entryList(QDir::Files | QDir::Hidden | QDir::System);
            if (left.size() != 1) {
                std::printf("FAIL: save left %d files behind (%s); expected "
                            "only the cache\n\n",
                            int(left.size()), qPrintable(left.join(", ")));
                ++failures;
            } else {
                std::printf("PASS: no temp file left behind\n");
            }

            core::ImageIndex keep;
            const bool keptBefore = keep.load(apath) && !keep.empty();
            const bool badSave =
                keep.save(base + QStringLiteral("/no_such_dir/cache.bin"));
            core::ImageIndex after;
            const bool keptAfter = after.load(apath) && !after.empty();
            if (badSave) {
                std::printf("FAIL: a save into a missing directory reported "
                            "success\n\n");
                ++failures;
            } else if (keptBefore != keptAfter || !keptAfter) {
                std::printf("FAIL: a failed save damaged the existing cache\n\n");
                ++failures;
            } else {
                std::printf("PASS: failed save left the existing cache intact\n\n");
            }
        }
    }

    // --- Case 12: surface-scan key storage and request parsing -------------
    {
        std::printf("Case 12 — provider keys and loopback request parsing:\n");
        int caseFailures = 0;
        auto require = [&caseFailures](bool cond, const char* what) {
            if (!cond) {
                std::printf("  FAIL: %s\n", what);
                ++caseFailures;
            }
        };

        const QString keyPath =
            base + QStringLiteral("/secrets/providers.ini");
        app::SecretStore store(keyPath);
        store.setKeychainEnabled(false);  // never touch a real keyring in tests

        require(!store.load(QStringLiteral("serpapi")).found(),
                "a fresh store should hold nothing");
        require(store.save(QStringLiteral("serpapi"),
                           QStringLiteral("abcdefgh12345678")),
                "saving a key should succeed");
        const app::StoredSecret loaded = store.load(QStringLiteral("serpapi"));
        require(loaded.found()
                    && loaded.value == QStringLiteral("abcdefgh12345678"),
                "the saved key should round-trip");
        require(loaded.backend == app::SecretBackend::Settings,
                "with the keychain off the key should come from the file");
        require(app::SecretStore::mask(loaded.value)
                    == QStringLiteral("••••••••5678"),
                "the mask should show only the tail");
        require(app::SecretStore::mask(loaded.value) != loaded.value,
                "the mask must never equal the key");

        // Environment wins over the file, and is read-only.
        const QByteArray envName =
            app::SecretStore::environmentVariable(QStringLiteral("serpapi"))
                .toUtf8();
        qputenv(envName.constData(), QByteArrayLiteral("from-environment"));
        const app::StoredSecret overridden = store.load(QStringLiteral("serpapi"));
        require(overridden.backend == app::SecretBackend::Environment
                    && overridden.value == QStringLiteral("from-environment"),
                "an environment variable should take precedence");
        require(store.remove(QStringLiteral("serpapi")),
                "remove should report success");
        require(store.load(QStringLiteral("serpapi")).backend
                    == app::SecretBackend::Environment,
                "an environment override cannot be removed");
        qunsetenv(envName.constData());
        require(!store.load(QStringLiteral("serpapi")).found(),
                "removing should clear the stored key");

        // The cache must never outlive a write. save() refreshes it rather than
        // invalidating it (invalidating would put a keychain round trip back on
        // the GUI thread), so a stale hit here would mean the page showing a
        // key the user had just changed.
        //
        // The warm-up is started first, so the reads below race a worker thread
        // filling the same cache. That interleaving is the point: a cache primed
        // off-thread is only safe if both sides actually agree on the mutex.
        store.preloadAsync();
        store.save(QStringLiteral("trace_moe"), QStringLiteral("first-value"));
        require(store.load(QStringLiteral("trace_moe")).value
                    == QStringLiteral("first-value"),
                "a saved key should be readable straight back");
        store.save(QStringLiteral("trace_moe"), QStringLiteral("second-value"));
        require(store.load(QStringLiteral("trace_moe")).value
                    == QStringLiteral("second-value"),
                "re-saving must not be masked by a stale cache entry");
        store.remove(QStringLiteral("trace_moe"));
        require(!store.load(QStringLiteral("trace_moe")).found(),
                "a removed key must not survive in the cache");

        // Nor may an environment override, which outranks the file: set it
        // after the store has already cached the file's value.
        store.save(QStringLiteral("scraperapi"), QStringLiteral("file-value"));
        require(store.load(QStringLiteral("scraperapi")).value
                    == QStringLiteral("file-value"),
                "the file value should be cached");
        const QByteArray late =
            app::SecretStore::environmentVariable(QStringLiteral("scraperapi"))
                .toUtf8();
        qputenv(late.constData(), QByteArrayLiteral("env-value"));
        require(store.load(QStringLiteral("scraperapi")).value
                    == QStringLiteral("env-value"),
                "a later environment override must beat a cached file value");
        qunsetenv(late.constData());
        store.remove(QStringLiteral("scraperapi"));

#if defined(Q_OS_UNIX)
        store.save(QStringLiteral("zenserp"),
                   QStringLiteral("another-secret-value"));
        const QFile::Permissions perms = QFile::permissions(keyPath);
        require(!(perms & QFileDevice::ReadGroup)
                    && !(perms & QFileDevice::ReadOther)
                    && !(perms & QFileDevice::WriteGroup)
                    && !(perms & QFileDevice::WriteOther),
                "the secrets file should be owner-only");
#endif

        // Provider registry: unique ids, and the count the plan documents.
        const QVector<app::Provider>& all = app::providers();
        QSet<QString> ids;
        bool everyFielded = true;
        for (const app::Provider& p : all) {
            ids.insert(p.id);
            if (p.id.isEmpty() || p.name.isEmpty() || p.category.isEmpty()
                || p.validator.isEmpty())
                everyFielded = false;
        }
        require(all.size() == 8,
                "the registry should hold the 8 kept providers");
        require(ids.size() == all.size(), "provider ids should be unique");
        require(everyFielded,
                "every provider needs an id, name, category and validator");
        const app::Provider* trace = app::providerById(QStringLiteral("trace_moe"));
        require(trace != nullptr && !trace->needsKey,
                "trace.moe needs no key");
        require(app::providerById(QStringLiteral("nope")) == nullptr,
                "an unknown provider id should resolve to null");

        // Request parsing, host check and token comparison.
        app::KeyEntryServer::Request req;
        QString perr;
        const QByteArray raw =
            "POST /api/validate?token=abc HTTP/1.1\r\n"
            "Host: 127.0.0.1:45000\r\n"
            "Content-Length: 7\r\n"
            "X-LucidGrasp-Token: abc\r\n"
            "\r\n"
            "{\"a\":1}";
        require(app::KeyEntryServer::parseRequest(raw, &req, &perr),
                "a well-formed request should parse");
        require(req.method == QByteArrayLiteral("POST")
                    && req.path == QByteArrayLiteral("/api/validate")
                    && req.query == QByteArrayLiteral("token=abc")
                    && req.body == QByteArrayLiteral("{\"a\":1}"),
                "method, path, query and body should split correctly");
        require(req.headers.value("host")
                    == QByteArrayLiteral("127.0.0.1:45000"),
                "headers should be lower-cased and trimmed");
        app::KeyEntryServer::Request bad;
        QString badError;
        require(!app::KeyEntryServer::parseRequest(QByteArrayLiteral("nonsense"),
                                                   &bad, &badError),
                "a request without a header terminator should be refused");

        require(app::KeyEntryServer::constantTimeEquals(
                    QByteArrayLiteral("abc"), QByteArrayLiteral("abc")),
                "equal tokens should compare equal");
        require(!app::KeyEntryServer::constantTimeEquals(
                    QByteArrayLiteral("abc"), QByteArrayLiteral("abd")),
                "different tokens should not compare equal");
        require(!app::KeyEntryServer::constantTimeEquals(
                    QByteArrayLiteral("abc"), QByteArrayLiteral("abcd")),
                "different-length tokens should not compare equal");

        require(app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("127.0.0.1:5000"), 5000),
                "loopback v4 with our port should be allowed");
        require(app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("localhost:5000"), 5000),
                "localhost with our port should be allowed");
        require(!app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("evil.example:5000"), 5000),
                "a foreign host should be refused");
        require(!app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("127.0.0.1:6000"), 5000),
                "a mismatched port should be refused");
        require(!app::KeyEntryServer::hostIsLoopback(QByteArray(), 5000),
                "an empty host should be refused");
        require(!app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("127.0.0.1:notaport"), 5000),
                "a non-numeric loopback port should be refused");
        require(!app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("[::1]:notaport"), 5000),
                "a non-numeric IPv6 loopback port should be refused");
        require(app::KeyEntryServer::hostIsLoopback(
                    QByteArrayLiteral("[::1]:5000"), 5000),
                "IPv6 loopback with our port should be allowed");

        if (caseFailures) {
            std::printf("FAIL: %d surface-scan check(s) wrong\n\n", caseFailures);
            ++failures;
        } else {
            std::printf("PASS: keys round-trip, masks hide the value, "
                        "requests parse\n\n");
        }
    }

    std::printf("Case 13 — high-severity regression checks:\n");
    {
        int caseFailures = 0;
        auto require = [&caseFailures](bool cond, const char* what) {
            if (!cond) {
                std::printf("  FAIL: %s\n", what);
                ++caseFailures;
            }
        };

        // H1: a cache must never allocate an unbounded count or resolve
        // relative paths outside its own root.
        const auto writeCache = [](const QString& path, const QString& root,
                                   quint32 count, const QString* rel) {
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly))
                return false;
            QDataStream out(&f);
            out.setVersion(QDataStream::Qt_6_2);
            out << quint32(0x494D5349u) << quint32(2) << root << qint32(0)
                << count;
            if (rel) {
                out << *rel << quint64(0) << quint64(0) << quint64(0)
                    << qint64(1) << qint64(0);
                out.writeRawData(QByteArray(core::kHistBins, '\0').constData(),
                                 core::kHistBins);
            }
            f.close();
            return out.status() == QDataStream::Ok;
        };

        const QString huge = base + QStringLiteral("/huge_count.bin");
        const QString escape = base + QStringLiteral("/escape.bin");
        const QString absolute = base + QStringLiteral("/absolute.bin");
        const QString safe = base + QStringLiteral("/safe_rel.bin");
        const QString tlibRoot = core::resolveRoot(tlib);
        const QString parentRel = QStringLiteral("../library/original.png");
        const QString absRel = QStringLiteral("/etc/passwd");
        const QString okRel = QStringLiteral("nonexistent.png");
        require(writeCache(huge, tlibRoot, 100000, nullptr)
                    && writeCache(escape, tlibRoot, 1, &parentRel)
                    && writeCache(absolute, tlibRoot, 1, &absRel)
                    && writeCache(safe, tlibRoot, 1, &okRel),
                "could not write synthetic cache fixtures");

        core::ImageIndex bad;
        require(!bad.load(huge) && bad.empty(),
                "a huge declared count must be refused");
        require(!bad.load(escape) && bad.empty(),
                "a parent-directory relPath must be refused");
        require(!bad.load(absolute) && bad.empty(),
                "an absolute relPath must be refused");
        core::ImageIndex safeIndex;
        require(safeIndex.load(safe) && safeIndex.size() == 1
                    && safeIndex.root() == tlibRoot,
                "a safe relative cache entry must still load");

#ifdef Q_OS_UNIX
        // H1 (symlink escape): indexing, cache loading, search, and Trash must
        // never resolve a symlink that points outside the chosen library.
        const QString outside = base + QStringLiteral("/outside");
        QDir().mkpath(outside);
        const QString secret = outside + QStringLiteral("/secret.png");
        require(QFile::copy(tlib + QStringLiteral("/original.png"), secret),
                "could not create outside fixture");
        const QString linkDir = tlib + QStringLiteral("/link_out");
        const QString insideLink = tlib + QStringLiteral("/inside_link.png");
        QFile::remove(linkDir);
        QFile::remove(insideLink);
        require(QFile::link(outside, linkDir) &&
                    QFile::link(tlib + QStringLiteral("/original.png"), insideLink),
                "could not create symlink fixtures");

        const QString symlinkEscape = base + QStringLiteral("/symlink_escape.bin");
        const QString symRel = QStringLiteral("link_out/secret.png");
        require(writeCache(symlinkEscape, tlibRoot, 1, &symRel),
                "could not write symlink cache fixture");
        require(!bad.load(symlinkEscape) && bad.empty(),
                "a cache entry escaping via symlink must be refused");
        require(!core::isPathWithinRoot(tlib, linkDir + QStringLiteral("/secret.png")),
                "isPathWithinRoot must reject symlink escapes");
        require(core::isPathWithinRoot(tlib, insideLink),
                "isPathWithinRoot must accept symlinks inside the library");

        core::ImageIndex symIndex;
        std::vector<core::SearchResult> symResults;
        require(symIndex.build(tlib) &&
                    symIndex.searchFile(tlib + QStringLiteral("/original.png"),
                                        0.0, symResults),
                "could not build and search a library with symlinks");
        bool escaped = false;
        bool benignFound = false;
        for (const auto& r : symResults) {
            if (r.relPath.startsWith(QStringLiteral("link_out/")) ||
                !core::isPathWithinRoot(tlib, r.absPath))
                escaped = true;
            if (r.relPath == QLatin1String("inside_link.png"))
                benignFound = true;
        }
        require(!escaped, "an outside symlink must never be indexed or searched");
        require(benignFound, "a symlink resolving inside the library must work");
#endif

        // H2: when ORB descriptors exist on only one side, SSIM+hist must be
        // renormalized instead of capping a near-identical pair at 0.65.
        QImage smooth(256, 256, QImage::Format_RGB32);
        smooth.fill(QColor(120, 140, 160));
        QImage dotted = smooth;
        {
            QPainter p(&dotted);
            p.fillRect(120, 120, 3, 3, Qt::black);
        }
        core::CvMatcher matcher;
        const core::CvMatcher::Prepared ps = matcher.prepare(smooth);
        const core::CvMatcher::Prepared pd = matcher.prepare(dotted);
        require(ps.keypoints.empty() != pd.keypoints.empty(),
                "the one-sided ORB fixture needs keypoints on exactly one side");
        const double oneSided = matcher.match(ps, pd);
        require(oneSided > 0.85,
                "one-sided ORB must not cap a near-identical pair at 0.65");

        // H3: background preload must not overwrite a concurrent save/remove.
        {
            app::SecretStore racer(base + QStringLiteral("/secrets/race.ini"));
            racer.setKeychainEnabled(false);
            std::atomic<bool> done{false};
            racer.preloadAsync([&done] { done.store(true); });
            bool writesOk = true;
            for (int i = 0; i < 20; ++i) {
                const QString value = QStringLiteral("value-%1").arg(i);
                if (!racer.save(QStringLiteral("serpapi"), value) ||
                    racer.load(QStringLiteral("serpapi")).value != value)
                    writesOk = false;
            }
            require(writesOk, "saves during preload must be readable straight back");
            require(racer.remove(QStringLiteral("serpapi")),
                    "removing during preload should succeed");
            for (int i = 0; i < 100 && !done.load(); ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            require(done.load(), "preload should finish");
            require(!racer.cached(QStringLiteral("serpapi")).found(),
                    "preload must not resurrect a removed key");
        }

        // H4: SauceNAO probe must never accept an error HTTP status.
        const app::Provider* sauce =
            app::providerById(QStringLiteral("saucenao"));
        require(sauce != nullptr, "SauceNAO should be in the registry");
        if (sauce) {
            bool ok = true;
            QString msg;
            auto judge = [&](int status, const QByteArray& body,
                             const QString& netError) {
                ok = false;
                msg.clear();
                app::KeyEntryServer::judgeProbe(*sauce, status, body, netError,
                                                true, &ok, &msg);
                return ok;
            };
            require(!judge(500, R"({"header":{"status":0}})", ""),
                    "HTTP 500 with JSON must not validate a SauceNAO key");
            require(!judge(403, R"({"header":{"status":0}})", ""),
                    "HTTP 403 with JSON must not validate a SauceNAO key");
            require(!judge(0, "", "connection failed"),
                    "network errors must not validate a SauceNAO key");
            require(judge(200, R"({"header":{"status":-2}})", ""),
                    "SauceNAO rate-limit status should still be accepted");
            require(!judge(200, R"({"header":{"status":-1,"message":"bad"}})", ""),
                    "a negative SauceNAO header status must be rejected");
        }

        // H5: multipart filename cannot inject MIME headers or break quoting.
        require(app::SurfaceScan::sanitizeMultipartFilename(
                    QStringLiteral("/tmp/a\r\nX-Injected: yes\".png"))
                    == QStringLiteral("a__X-Injected: yes_.png"),
                "CR, LF and quotes must be stripped from multipart filenames");
        require(app::SurfaceScan::sanitizeMultipartFilename(
                    QStringLiteral("/tmp/escape\\\".png"))
                    == QStringLiteral("escape__.png"),
                "trailing backslashes and quotes must not break MIME quoting");
        require(app::SurfaceScan::sanitizeMultipartFilename(QStringLiteral("/tmp/"))
                    == QStringLiteral("upload.png"),
                "an empty filename must fall back to upload.png");

        // A deleted library root must invalidate the cache rather than leave a
        // stale index that points at a directory which no longer exists.
        {
            const QString gone = base + QStringLiteral("/gone_library");
            QDir().mkpath(gone);
            core::ImageIndex goneIndex;
            require(goneIndex.build(gone) && goneIndex.save(gone + QStringLiteral("/cache.bin")),
                    "could not save cache for the deleted-root check");
            require(QDir(gone).removeRecursively(), "could not remove library root");
            core::ImageIndex reloaded;
            require(!reloaded.load(gone + QStringLiteral("/cache.bin")) &&
                        reloaded.empty(),
                    "a cache whose root has been deleted must be refused");
        }

        if (caseFailures) {
            std::printf("FAIL: %d regression check(s) wrong\n\n", caseFailures);
            ++failures;
        } else {
            std::printf("PASS: cache validation, one-sided ORB, key races, "
                        "probes and multipart names\n\n");
        }
    }

    std::printf("Case 14 — surface exact identity and received order:\n");
    {
        int caseFailures = 0;
        auto require = [&caseFailures](bool cond, const char* what) {
            if (!cond) {
                std::printf("  FAIL: %s\n", what);
                ++caseFailures;
            }
        };

        // Byte hash must agree with the file hash used by local indexing.
        const QString probe = base + QStringLiteral("/surface_probe.bin");
        const QByteArray bytes("exact-image-bytes\0with-binary", 29);
        {
            QFile f(probe);
            require(f.open(QIODevice::WriteOnly)
                        && f.write(bytes) == bytes.size(),
                    "could not write the identity fixture");
        }
        const uint64_t queryHash = core::fileHash(probe);
        require(queryHash != 0 && core::byteHash(bytes) == queryHash,
                "byteHash and fileHash must use the same hash function");
        require(core::isExactMatch(queryHash, queryHash),
                "identical hashes are an exact match");
        require(!core::isExactMatch(0, 0),
                "a zero hash is never an exact match");
        require(app::SurfaceScan::verifyExact(queryHash, bytes),
                "identical downloaded bytes verify as exact");
        QByteArray modified = bytes;
        modified[0] = 'X';
        require(!app::SurfaceScan::verifyExact(queryHash, modified),
                "a single differing byte is not exact");
        require(!app::SurfaceScan::verifyExact(queryHash, QByteArray()),
                "empty downloaded bytes are not exact");

        // Exact hits float to the top; every other row keeps received order.
        auto hit = [](const QString& tag, bool exact) {
            app::SurfaceResult r;
            r.url = tag;
            r.exact = exact;
            return r;
        };
        std::vector<app::SurfaceResult> ordered = {
            hit(QStringLiteral("first"), false),
            hit(QStringLiteral("exact-A"), true),
            hit(QStringLiteral("second"), false),
            hit(QStringLiteral("error-row"), false),
            hit(QStringLiteral("exact-B"), true),
            hit(QStringLiteral("third"), false),
        };
        app::SurfaceScan::orderResults(ordered);
        const QStringList got = {
            ordered[0].url, ordered[1].url, ordered[2].url,
            ordered[3].url, ordered[4].url, ordered[5].url,
        };
        const QStringList expected = {
            QStringLiteral("exact-A"), QStringLiteral("exact-B"),
            QStringLiteral("first"), QStringLiteral("second"),
            QStringLiteral("error-row"), QStringLiteral("third"),
        };
        require(got == expected,
                "exact hits first, all other rows in received order");

        if (caseFailures) {
            std::printf("FAIL: %d surface exact check(s) wrong\n\n",
                        caseFailures);
            ++failures;
        } else {
            std::printf("PASS: shared byte identity and exact-first "
                        "received order\n\n");
        }
    }

    std::printf("Case 15 — voluntary donation reminder:\n");
    {
        int caseFailures = 0;
        auto require = [&caseFailures](bool cond, const char* what) {
            if (!cond) {
                std::printf("  FAIL: %s\n", what);
                ++caseFailures;
            }
        };

        const qint64 day = 24LL * 60 * 60 * 1000;
        const qint64 start = 1700000000000LL;
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("LucidGraspSelfTest"),
                           QStringLiteral("DonationPrompt"));
        app::resetDonationPrompt(settings);

        auto state = app::recordLaunch(settings, start);
        require(state.launches == 1 && state.firstSeenMs == start,
                "first launch records the start timestamp");
        require(!app::shouldShowDonationNag(state, start + 10 * day),
                "a fresh install does not nag immediately");

        for (int i = 0; i < 2; ++i)
            state = app::recordLaunch(settings, start + (i + 2) * day);
        require(state.launches == 3
                    && !app::shouldShowDonationNag(state, start + 6 * day),
                "no nag before the seven-day grace period");
        require(app::shouldShowDonationNag(state, start + 8 * day),
                "the nag is due after the grace period and three launches");

        app::recordNagShown(settings, start + 8 * day);
        state = app::loadDonationState(settings);
        require(!app::shouldShowDonationNag(state, start + 20 * day),
                "the 30-day cooldown suppresses repeats");
        require(app::shouldShowDonationNag(state, start + 39 * day),
                "the nag returns after the cooldown");

        // A clock rollback before the first-seen timestamp must not lock out
        // the reminder or trust future timestamps.
        state = app::recordLaunch(settings, start - 2 * day);
        require(state.firstSeenMs == start - 2 * day && state.lastNagMs == 0,
                "a clock rollback resets future timestamps");
        require(!app::shouldShowDonationNag(state, start - 2 * day),
                "clock rollback does not trigger a nag immediately");

        app::setDonationOptedOut(settings, true);
        state = app::loadDonationState(settings);
        require(state.optedOut
                    && !app::shouldShowDonationNag(state, start + 90 * day),
                "opting out permanently silences the reminder");
        app::resetDonationPrompt(settings);
        require(!app::loadDonationState(settings).optedOut
                    && app::loadDonationState(settings).launches == 0,
                "--reset-donation-nag clears the opt-out");
        require(app::donationUrl() == QStringLiteral("https://ko-fi.com/realdialga"),
                "the donation link matches FUNDING.yml");

        if (caseFailures) {
            std::printf("FAIL: %d donation check(s) wrong\n\n", caseFailures);
            ++failures;
        } else {
            std::printf("PASS: grace period, cooldown, opt-out and clock "
                        "rollback\n\n");
        }
    }

    if (failures == 0)
        std::printf("\nAll self-tests passed.\n");
    else
        std::printf("\n%d self-test failure(s).\n", failures);
    return failures;
}
