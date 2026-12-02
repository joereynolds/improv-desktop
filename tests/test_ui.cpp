// Offscreen smoke test: drives the real window (with real audio if a device exists).
// Set IMPROV_SCREENSHOT_DIR to save screenshots of each state.
#include <QtTest>

#include <QComboBox>
#include <QLabel>
#include <QPushButton>

#include "mainwindow.h"

class TestUi : public QObject {
    Q_OBJECT
private:
    void shot(QWidget& w, const QString& name)
    {
        const QString dir = qEnvironmentVariable("IMPROV_SCREENSHOT_DIR");
        if (!dir.isEmpty())
            w.grab().save(dir + "/" + name + ".png");
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("improv-toolkit-test");
        QCoreApplication::setApplicationName("ui-test");
        QSettings().clear();
    }

    void playsThroughEveryMode()
    {
        MainWindow w;
        w.resize(1280, 860);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto* chord = w.findChild<QLabel*>("chordLabel");
        auto* mode = w.findChild<QComboBox*>("mode");
        QVERIFY(chord && mode);
        QCOMPARE(chord->text(), QString("Ready"));

        QTest::keyClick(&w, Qt::Key_Space);
        // Count-in (1 bar at 120) then the first chord of a ii–V–I in C.
        QTRY_COMPARE_WITH_TIMEOUT(chord->text(), QString("Dm7"), 5000);
        shot(w, "progression");

        for (int m = 0; m < mode->count(); ++m) {
            mode->setCurrentIndex(m);
            QTest::qWait(2500);
            QVERIFY(!chord->text().isEmpty());
            shot(w, QString("mode%1").arg(m));
        }

        // Dealer's choice re-deal while playing.
        QTest::keyClick(&w, Qt::Key_D);
        QTest::qWait(1500);
        shot(w, "dealer");

        QTest::keyClick(&w, Qt::Key_Space);
        QTest::qWait(200);
        QVERIFY(w.findChild<QPushButton*>() != nullptr);
    }

    void cleanupTestCase() { QSettings().clear(); }
};

QTEST_MAIN(TestUi)
#include "test_ui.moc"
