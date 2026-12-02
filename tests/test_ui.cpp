// Offscreen smoke test: drives the real window (with real audio if a device exists).
// Set IMPROV_SCREENSHOT_DIR to save screenshots of each state.
#include <QtTest>

#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QSpinBox>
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

    void friendlyControls()
    {
        QSettings().clear();
        MainWindow w;
        w.resize(1280, 860);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));

        // First launch shows the help (non-modal).
        QTRY_VERIFY_WITH_TIMEOUT(w.findChild<QDialog*>() && w.findChild<QDialog*>()->isVisible(), 2000);
        w.findChild<QDialog*>()->close();
        w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&w));

        // Mode buttons drive the mode.
        auto* mode = w.findChild<QComboBox*>("mode");
        auto* buttons = w.findChild<QButtonGroup*>();
        QVERIFY(mode && buttons);
        buttons->button(int(Mode::RandomChord))->click();
        QCOMPARE(mode->currentIndex(), int(Mode::RandomChord));
        mode->setCurrentIndex(int(Mode::FixedChord));
        QVERIFY(buttons->button(int(Mode::FixedChord))->isChecked());

        // Every preset applies and plays.
        QComboBox* presets = nullptr;
        for (auto* c : w.findChildren<QComboBox*>())
            if (c->itemText(0).startsWith("Choose a preset"))
                presets = c;
        QVERIFY(presets);
        auto* bpm = w.findChild<QSpinBox*>("bpm");
        auto* chord = w.findChild<QLabel*>("chordLabel");
        for (int i = 1; i < presets->count(); ++i) {
            presets->setCurrentIndex(i);
            emit presets->activated(i);
            QCOMPARE(presets->currentIndex(), 0);
            QVERIFY(mode->currentIndex() != int(Mode::DealersChoice));
        }
        // Last preset is the gap trainer on a turnaround at 100.
        QCOMPARE(bpm->value(), 100);
        QCOMPARE(mode->currentIndex(), int(Mode::FixedProgression));
        QTest::keyClick(&w, Qt::Key_Space);
        QTRY_COMPARE_WITH_TIMEOUT(chord->text(), QString("Cmaj7"), 5000);
        shot(w, "preset");
        QTest::keyClick(&w, Qt::Key_Space);

        // Tap tempo: taps 500 ms apart -> 120 BPM.
        for (int i = 0; i < 4; ++i) {
            QTest::keyClick(&w, Qt::Key_T);
            if (i < 3)
                QTest::qWait(500);
        }
        QVERIFY2(qAbs(bpm->value() - 120) <= 3, qPrintable(QString::number(bpm->value())));
    }

    void cleanupTestCase() { QSettings().clear(); }
};

QTEST_MAIN(TestUi)
#include "test_ui.moc"
