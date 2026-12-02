// Offscreen tests for the lead-sheet window: plays, writes the chart, runs a routine, keeps settings.
// Set IMPROV_SCREENSHOT_DIR to save screenshots.
#include <QtTest>
#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QAbstractSpinBox>
#include <QListWidget>
#include <QTabWidget>
#include <QLineEdit>
#include <QPushButton>

#include "designs/designs.h"
#include "designs/session.h"

class TestLeadSheet : public QObject {
    Q_OBJECT
private:
    void shot(QWidget* w, const QString& name)
    {
        const QString dir = qEnvironmentVariable("IMPROV_SCREENSHOT_DIR");
        if (!dir.isEmpty())
            w->grab().save(dir + "/" + name + ".png");
    }

    void run(QMainWindow* w, const QString& tag)
    {
        QScopedPointer<QMainWindow> guard(w);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
        QTest::qWait(300);
        shot(w, tag + "-idle");
        auto* s = w->findChild<Session*>();
        QVERIFY(s);
        if (auto* b = w->findChild<QPushButton*>("startRoutine"))
            b->click(); // designs with their own start flow
        else
            s->start();
        QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 6000);
        QTest::qWait(2600);
        shot(w, tag + "-playing");
        s->stop();
        QTest::qWait(100);
        QVERIFY(!s->isPlaying());
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName("improv-toolkit-test");
        QCoreApplication::setApplicationName("leadsheet-test");
        QSettings().clear();
    }
    void leadSheet() { run(designs::createLeadSheetWindow(), "leadsheet"); }

    void extraStates()
    {
        {   // Lead sheet writing the chart as it goes (random chords).
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            w->show();
            QVERIFY(QTest::qWaitForWindowExposed(w.get()));
            auto* s = w->findChild<Session*>();
            s->practice.mode = Mode::RandomChord;
            s->practice.barsPerChord = 1;
            s->timing.bpm = 240;
            s->start();
            QTest::qWait(6000);
            shot(w.get(), "leadsheet-journal");
            s->stop();
        }
        {   // Lead sheet: an open drop-down (selection colours).
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            w->show();
            QVERIFY(QTest::qWaitForWindowExposed(w.get()));
            auto* combo = w->findChildren<QComboBox*>().first();
            combo->showPopup();
            QTest::qWait(300);
            if (auto* view = combo->view()) {
                view->setCurrentIndex(view->model()->index(2, 0));
                QTest::qWait(100);
                shot(view->window(), "leadsheet-popup");
            }
            combo->hidePopup();
        }
    }

    void settingsStates()
    {
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        w->findChild<QPushButton*>("settingsButton")->click();
        QDialog* dlg = nullptr;
        QTRY_VERIFY((dlg = w->findChild<QDialog*>()) && dlg->isVisible());
        auto* tabs = dlg->findChild<QTabWidget*>();
        QVERIFY(tabs);
        for (int t = 0; t < tabs->count(); ++t) {
            tabs->setCurrentIndex(t);
            QTest::qWait(100);
            // Focus and select inside every input on the tab, one at a time.
            int n = 0;
            for (QWidget* c : tabs->currentWidget()->findChildren<QWidget*>()) {
                if (!c->isVisible() || c->focusPolicy() == Qt::NoFocus)
                    continue;
                c->setFocus();
                if (auto* sp = qobject_cast<QAbstractSpinBox*>(c))
                    sp->selectAll();
                if (auto* le = qobject_cast<QLineEdit*>(c))
                    le->selectAll();
                if (auto* lw = qobject_cast<QListWidget*>(c))
                    lw->setCurrentRow(1);
                QTest::qWait(50);
                shot(dlg, QString("settings-%1-focus%2").arg(t).arg(n++));
                if (auto* cb = qobject_cast<QComboBox*>(c)) {
                    cb->showPopup();
                    QTest::qWait(150);
                    cb->view()->setCurrentIndex(cb->model()->index(std::min(1, cb->count() - 1), 0));
                    QTest::qWait(50);
                    shot(cb->view()->window(), QString("settings-%1-popup%2").arg(t).arg(n));
                    cb->hidePopup();
                }
            }
        }
    }

    void leadSheetRoutineAndSettings()
    {
        QSettings().clear();
        {
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            w->show();
            QVERIFY(QTest::qWaitForWindowExposed(w.get()));
            auto* s = w->findChild<Session*>();
            s->timing.bpm = 133; // the user's own setting, to be restored after the routine

            // Start today's routine from its dialog.
            QTimer::singleShot(300, [] {
                for (auto* top : QApplication::topLevelWidgets())
                    if (auto* b = top->findChild<QPushButton*>("startRoutine"); b && top->isVisible())
                        b->click();
            });
            w->findChild<QPushButton*>("routineButton")->click();
            QVERIFY(s->isPlaying());
            QCOMPARE(s->practice.mode, Mode::FixedProgression); // guide-tone warm-up
            QVERIFY(s->trainer.playGuideTones);
            QCOMPARE(s->timing.bpm, 90.0);
            QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 6000);
            QTest::qWait(1500);
            shot(w.get(), "leadsheet-routine");

            // Skip through all three exercises: settings come back afterwards.
            auto skip = [&] {
                for (auto* b : w->findChildren<QPushButton*>())
                    if (b->text().startsWith("Skip") && b->isVisible()) {
                        b->click();
                        return true;
                    }
                return false;
            };
            QVERIFY(skip());
            QCOMPARE(s->practice.mode, Mode::CycledProgression);
            QVERIFY(s->trainer.enabled);
            QVERIFY(skip());
            QVERIFY(skip());
            QVERIFY(!s->isPlaying());
            QCOMPARE(s->timing.bpm, 133.0);
            QVERIFY(!s->trainer.playGuideTones);
            shot(w.get(), "leadsheet-routine-done");

            // Settings dialog.
            w->findChild<QPushButton*>("settingsButton")->click();
            QDialog* dlg = nullptr;
            QTRY_VERIFY((dlg = w->findChild<QDialog*>()) && dlg->isVisible());
            QTest::qWait(200);
            shot(dlg, "leadsheet-settings");
            s->mix.drums = 0.25f;
            s->timing.countInBars = 2;
            w->close();
        }
        {
            // Settings persist.
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            auto* s = w->findChild<Session*>();
            QCOMPARE(s->timing.bpm, 133.0);
            QCOMPARE(s->timing.countInBars, 2);
            QCOMPARE(s->mix.drums, 0.25f);
        }
    }
};

QTEST_MAIN(TestLeadSheet)
#include "test_leadsheet.moc"
