// Offscreen tests for the lead-sheet window: plays, writes the chart, runs a routine, keeps settings.
// Set IMPROV_SCREENSHOT_DIR to save screenshots.
#include <algorithm>

#include <QtTest>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QAbstractSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QTabWidget>
#include <QTimer>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QScopeGuard>
#include <QSpinBox>

#include "designs/designs.h"
#include "designs/routine.h"
#include "designs/session.h"
#include "generator.h"
#include "progressions.h"
#include "scales.h"
#include "theory.h"
#include "setlist.h"

class TestLeadSheet : public QObject {
    Q_OBJECT
private:
    void shot(QWidget* w, const QString& name)
    {
        const QString dir = qEnvironmentVariable("IMPROV_SCREENSHOT_DIR");
        if (!dir.isEmpty())
            w->grab().save(dir + "/" + name + ".png");
    }

    static QDialog* settingsDialog(QWidget* w)
    {
        for (auto* d : w->findChildren<QDialog*>())
            if (d->isVisible() && d->findChild<QTabWidget*>())
                return d;
        return nullptr;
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
        QTRY_VERIFY((dlg = settingsDialog(w.get())));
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

    // Scales: pick one in the tune picker, and the page shows the scale and a pattern over its chord.
    void scalePractice()
    {
        QSettings().clear();
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1300, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        auto* s = w->findChild<Session*>();
        auto* picker = w->findChild<QFrame*>("tunePicker");
        auto* box = picker->findChild<QLineEdit*>("tuneSearch");

        QTest::keyClick(w.get(), Qt::Key_Slash);
        QTRY_VERIFY(picker->isVisible());
        picker->findChild<QPushButton*>("tab-Scales")->click();
        shot(picker, "scales-picker");
        QTest::keyClicks(box, "dorian");
        auto* list = picker->findChild<QListWidget*>("tuneList");
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->text() == "Dorian")
                list->setCurrentRow(i);
        QCOMPARE(list->currentItem()->text(), QString("Dorian"));
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(s->practice.scale, scales::indexOf("dorian"));
        QCOMPARE(s->practice.mode, Mode::FixedChord);
        QCOMPARE(w->findChild<QPushButton*>("tune")->text(), QString("Dorian"));
        auto* pattern = w->findChild<QComboBox*>("scalePattern");
        QTRY_VERIFY(pattern->isVisible());
        s->practice.key = 2; // D Dorian
        s->timing.countInBars = 0;
        s->timing.bpm = 200;
        s->start();
        QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 5000);
        // The drone lasts one pass of the pattern (15 notes in eighths: 2 bars) plus 4 bars to improvise.
        QCOMPARE(s->current().chord.root, 2);
        QCOMPARE(s->current().chord.quality, theory::qualityIndex("m6"));
        QCOMPARE(s->current().beats, 24);
        QCOMPARE(s->materialName(), QString("Dorian scale"));
        QTest::qWait(500);
        shot(w.get(), "scales-dorian");

        // In 3rds, round the keys by 4ths: D, then G.
        pattern->setCurrentIndex(scales::patternIndex("thirds"));
        emit pattern->activated(pattern->currentIndex());
        w->findChild<QCheckBox*>("roundTheKeys")->click();
        QCOMPARE(s->practice.mode, Mode::CycledChord);
        QTRY_COMPARE_WITH_TIMEOUT(s->current().beats, 32, 8000); // 26 notes: 4 bars, then 4 to improvise
        QTRY_VERIFY_WITH_TIMEOUT(s->current().chord.root != 2, 15000);
        QTest::qWait(300);
        shot(w.get(), "scales-thirds-round");

        // After the pattern: bars to improvise in.
        QTRY_VERIFY_WITH_TIMEOUT(s->beatsIntoChord() > 18, 10000);
        shot(w.get(), "scales-improvise");

        // Bass clef (Settings → Display).
        s->bassClef = true;
        emit s->chordChanged();
        QTest::qWait(50);
        shot(w.get(), "scales-bass-clef");
        s->bassClef = false;

        // Triplets: wider bars, two to a line.
        auto* rhythm = w->findChild<QComboBox*>("scaleRhythm");
        rhythm->setCurrentIndex(2);
        emit rhythm->activated(2);
        QCOMPARE(s->practice.scaleNotesPerBeat, 3);
        QTest::qWait(300);
        shot(w.get(), "scales-triplets");
        s->stop();

        // Choosing anything else leaves scale practice; the chord exercise keeps your own settings.
        QTest::keyClick(w.get(), Qt::Key_Slash);
        QTRY_VERIFY(picker->isVisible());
        box->clear();
        QTest::keyClicks(box, "vamp on one");
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(s->practice.mode, Mode::FixedChord);
        QCOMPARE(s->practice.scale, -1);
        QTRY_VERIFY(!pattern->isVisible());
    }

    // Roman numerals are off by default (work them out yourself); the toolbar box turns them on, and it's remembered.
    void numerals()
    {
        QSettings().clear();
        {
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            w->resize(1300, 900);
            w->show();
            QVERIFY(QTest::qWaitForWindowExposed(w.get()));
            auto* box = w->findChild<QCheckBox*>("numerals");
            QVERIFY(box);
            QVERIFY(!box->isChecked());
            shot(w.get(), "numerals-off");
            box->click();
            QVERIFY(box->isChecked());
            QTest::qWait(50);
            shot(w.get(), "numerals-on");
            w->close();
        }
        QScopedPointer<QMainWindow> w2(designs::createLeadSheetWindow());
        QVERIFY(w2->findChild<QCheckBox*>("numerals")->isChecked());
        QSettings().clear();
    }

    // The tempo ramp is a toolbar box; the default bass is root & fifth, and old saved walking bass moves over once.
    void tempoRampAndDefaultBass()
    {
        QSettings().clear();
        {
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            auto* s = w->findChild<Session*>();
            QCOMPARE(s->mix.bassStyle, BassStyle::RootFifth);
            auto* ramp = w->findChild<QCheckBox*>("tempoRamp");
            QVERIFY(ramp);
            QVERIFY(!ramp->isChecked());
            ramp->click();
            QVERIFY(s->trainer.enabled);
            w->close();
        }
        {
            QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
            QVERIFY(w->findChild<QCheckBox*>("tempoRamp")->isChecked());
            QVERIFY(w->findChild<Session*>()->trainer.enabled);
        }
        QSettings().clear();
        {
            QSettings st;
            st.setValue("leadsheet/bassStyle", int(BassStyle::Walking));
        }
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        QCOMPARE(w->findChild<Session*>()->mix.bassStyle, BassStyle::RootFifth);
        QSettings().clear();
    }

    // Setlist: add songs from the picker, reorder them, then practise it: each song in turn for N choruses.
    void setlist()
    {
        QSettings().clear();
        QFile::remove(setlistPath());
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1300, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        auto* s = w->findChild<Session*>();
        auto* picker = w->findChild<QFrame*>("tunePicker");
        auto* box = picker->findChild<QLineEdit*>("tuneSearch");
        auto* list = picker->findChild<QListWidget*>("tuneList");

        // Ctrl+Enter adds the selected song; search for each.
        QTest::keyClick(w.get(), Qt::Key_Slash);
        QTRY_VERIFY(picker->isVisible());
        for (const char* title : {"inner urge", "blue bossa"}) {
            box->clear();
            QTest::keyClicks(box, title);
            QTest::keyClick(box, Qt::Key_Return, Qt::ControlModifier);
        }
        QVERIFY(picker->isVisible()); // adding doesn't close it
        QCOMPARE(loadSetlist().songs, (QStringList{"inner-urge", "blue-bossa"}));

        // A click on the mark adds one too.
        box->clear();
        QTest::keyClicks(box, "autumn leaves");
        QListWidgetItem* row = list->currentItem();
        QCOMPARE(row->text(), QString("Autumn Leaves"));
        const QRect r = list->visualItemRect(row);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, QPoint(list->viewport()->width() - 20, r.center().y()));
        QCOMPARE(loadSetlist().songs.size(), 3);
        QCOMPARE(list->currentItem()->data(Qt::UserRole + 4).toString(), QString("✓"));

        // The Setlist tab lists them in order; Ctrl+Up moves Blue Bossa to the top.
        box->clear();
        picker->findChild<QPushButton*>("tab-Setlist")->click();
        QCOMPARE(list->count(), 3);
        QCOMPARE(list->item(0)->text(), QString("Inner Urge"));
        list->setCurrentRow(1);
        QTest::keyClick(box, Qt::Key_Up, Qt::ControlModifier);
        QCOMPARE(loadSetlist().songs, (QStringList{"blue-bossa", "inner-urge", "autumn-leaves"}));
        auto* choruses = picker->findChild<QSpinBox*>("setlistChoruses");
        QVERIFY(choruses->isVisible());
        choruses->setValue(1);
        shot(picker, "setlist-tab");

        // Practise: Blue Bossa first, then on to Inner Urge after one chorus.
        const int bpmBefore = s->timing.bpm;
        picker->findChild<QPushButton*>("practiseSetlist")->click();
        QVERIFY(!picker->isVisible());
        QTRY_VERIFY(s->isPlaying());
        QCOMPARE(s->practice.song, QString("blue-bossa"));
        auto* banner = w->findChild<QLabel*>("bannerTitle");
        QVERIFY(banner->text().contains("Setlist 1 of 3"));
        s->timing.bpm = 400; // hurry it along
        s->apply();
        QTest::qWait(300);
        shot(w.get(), "setlist-playing");
        QTRY_COMPARE_WITH_TIMEOUT(s->practice.song, QString("inner-urge"), 30000);
        QVERIFY(banner->text().contains("Setlist 2 of 3"));

        // Skip, then End: your own settings come back.
        w->findChild<QPushButton*>("bannerSkip")->click();
        QCOMPARE(s->practice.song, QString("autumn-leaves"));
        w->findChild<QPushButton*>("bannerEnd")->click();
        QVERIFY(!s->isPlaying());
        QCOMPARE(s->timing.bpm, bpmBefore);
        QVERIFY(banner->text().startsWith("Setlist"));
    }

    // Random changes: what's coming is pencilled in ahead, and the page scrolls to follow the music.
    void randomChangesLookAhead()
    {
        QSettings().clear();
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1100, 600); // short window, so the page has to scroll
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        auto* s = w->findChild<Session*>();
        QCOMPARE(s->lookAhead, 3); // default
        s->practice.mode = Mode::RandomChord;
        s->practice.barsPerChord = 1;
        s->timing.beatsPerBar = 2;
        s->timing.countInBars = 0;
        s->timing.bpm = 400;
        s->start();
        QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 6000);
        QCOMPARE(s->visibleUpcoming(), 3);
        QTest::qWait(400);
        shot(w.get(), "random-lookahead");

        // After a couple of dozen bars the page has scrolled down with the music.
        auto* scroll = w->findChild<QScrollArea*>();
        QTRY_VERIFY_WITH_TIMEOUT(scroll->verticalScrollBar()->value() > 0, 15000);
        shot(w.get(), "random-scrolled");

        // Sight-reading: nothing ahead until the last bar of a chord.
        s->lookAhead = 0;
        QVERIFY(s->visibleUpcoming() <= 1);
        s->stop();

        // The choice is in Settings → Harmony and is remembered.
        w->findChild<QPushButton*>("settingsButton")->click();
        QDialog* dlg = nullptr;
        QTRY_VERIFY((dlg = settingsDialog(w.get())));
        auto* ahead = dlg->findChild<QComboBox*>("lookAhead");
        QVERIFY(ahead);
        ahead->setCurrentIndex(0); // next chord
        emit ahead->activated(0);
        QCOMPARE(s->lookAhead, 1);
        dlg->close();
        w->close();
        QScopedPointer<QMainWindow> w2(designs::createLeadSheetWindow());
        QCOMPARE(w2->findChild<Session*>()->lookAhead, 1);
    }

    // The dark theme: a toolbar toggle, a Settings choice, remembered between launches, and every screen
    // restyled live.
    void darkTheme()
    {
        QSettings().clear();
        auto isDark = [] { return qApp->palette().color(QPalette::Base).lightness() < 80; };
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1300, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        QVERIFY(!isDark());
        auto* toggle = w->findChild<QPushButton*>("themeButton");
        QVERIFY(toggle->text() == "☾");
        toggle->click();
        QVERIFY(isDark());
        QVERIFY(toggle->text() == "☀");
        QCOMPARE(QSettings().value("leadsheet/theme").toInt(), 1);

        auto* s = w->findChild<Session*>();
        s->start();
        QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 6000);
        QTest::qWait(1200);
        shot(w.get(), "dark-playing");
        s->stop();

        // Tune picker.
        w->findChild<QPushButton*>("tune")->click();
        auto* picker = w->findChild<QFrame*>("tunePicker");
        QTRY_VERIFY(picker->isVisible());
        QTest::qWait(100);
        shot(picker, "dark-picker");
        QTest::keyClick(picker->findChild<QLineEdit*>("tuneSearch"), Qt::Key_Escape);

        // Routine dialog.
        QTimer::singleShot(300, this, [this] {
            for (auto* top : QApplication::topLevelWidgets())
                if (auto* len = top->findChild<QSpinBox*>("routineLength"); len && len->isVisible()) {
                    shot(len->window(), "dark-routine");
                    len->window()->close();
                    return;
                }
        });
        w->findChild<QPushButton*>("routineButton")->click();

        // Practice log.
        for (auto* b : w->findChildren<QPushButton*>())
            if (b->text() == "Practice log")
                b->click();
        QTest::qWait(200);
        for (auto* top : QApplication::topLevelWidgets())
            if (top->isVisible() && top != w.get() && top->windowTitle().contains("log", Qt::CaseInsensitive)) {
                shot(top, "dark-log");
                top->close();
            }

        // Settings: every tab, then back to light from the Display tab.
        w->findChild<QPushButton*>("settingsButton")->click();
        QDialog* dlg = nullptr;
        QTRY_VERIFY((dlg = settingsDialog(w.get())));
        auto* tabs = dlg->findChild<QTabWidget*>();
        for (int i = 0; i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            QTest::qWait(50);
            shot(dlg, QString("dark-settings-%1").arg(i));
        }
        auto* theme = dlg->findChild<QComboBox*>("themeCombo");
        QCOMPARE(theme->currentIndex(), 1);
        theme->setCurrentIndex(0);
        emit theme->activated(0);
        QVERIFY(!isDark());
        QVERIFY(toggle->text() == "☾");
        dlg->close();

        // Remembered: a new window starts dark.
        toggle->click();
        w->close();
        QScopedPointer<QMainWindow> w2(designs::createLeadSheetWindow());
        QVERIFY(isDark());
        w2->findChild<QPushButton*>("themeButton")->click(); // leave the other tests in light
        QVERIFY(!isDark());
    }

    // The tune picker: tabs, search across categories, keyboard, and nothing-found.
    void tunePicker()
    {
        QSettings().clear();
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1300, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        auto* s = w->findChild<Session*>();
        auto* picker = w->findChild<QFrame*>("tunePicker");
        auto* box = picker->findChild<QLineEdit*>("tuneSearch");
        auto* list = picker->findChild<QListWidget*>("tuneList");

        // "/" opens it on the tab of what's loaded (a progression), with it selected.
        QTest::keyClick(w.get(), Qt::Key_Slash);
        QTRY_VERIFY(picker->isVisible());
        QCOMPARE(list->currentItem()->text(), QString("Major ii–V–I"));
        QTest::qWait(100);
        shot(picker, "tune-picker-progressions");

        // Back-tab past the setlist to the songs.
        QTest::keyClick(box, Qt::Key_Backtab);
        QTest::keyClick(box, Qt::Key_Backtab);
        QCOMPARE(list->item(0)->text(), QString("500 Miles High"));
        shot(picker, "tune-picker-songs");

        // Searching covers every category, under headings.
        QTest::keyClicks(box, "blue");
        QStringList shown;
        for (int i = 0; i < list->count(); ++i)
            shown << list->item(i)->text();
        QVERIFY(shown.contains("Blue Bossa"));
        QVERIFY(shown.contains("12-bar jazz blues"));
        QVERIFY(shown.contains("Progressions"));
        shot(picker, "tune-picker-search");

        // Down arrow skips headings; Enter picks.
        box->clear();
        QTest::keyClicks(box, "random");
        QTest::keyClick(box, Qt::Key_Return);
        QCOMPARE(s->practice.mode, Mode::RandomChord);
        QVERIFY(w->findChild<QPushButton*>("tune")->text().startsWith("Random changes"));

        QTest::keyClick(w.get(), Qt::Key_K, Qt::ControlModifier);
        QTRY_VERIFY(picker->isVisible());
        QTest::keyClicks(box, "zzzz");
        QCOMPARE(list->count(), 1);
        QVERIFY(!(list->item(0)->flags() & Qt::ItemIsSelectable));
        QTest::keyClick(box, Qt::Key_Return); // nothing to pick: stays open
        QVERIFY(picker->isVisible());
        QTest::keyClick(box, Qt::Key_Escape);
        QTRY_VERIFY(!picker->isVisible());
        QCOMPARE(s->practice.mode, Mode::RandomChord);
    }

    // Songs from songs/ appear in the Tune menu and load with their own key, tempo, meter and feel.
    // A song with a melody: the "melody" box shows it on a staff under the chords and plays it, in any key.
    void melody()
    {
        QSettings().clear();
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1300, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        auto* s = w->findChild<Session*>();
        auto* tune = w->findChild<QPushButton*>("tune");
        auto* box = w->findChild<QCheckBox*>("melody");
        QVERIFY(box);
        tune->click();
        auto* picker = w->findChild<QFrame*>("tunePicker");
        QTRY_VERIFY(picker->isVisible());
        QTest::keyClicks(picker->findChild<QLineEdit*>("tuneSearch"), "birth of the");
        QTest::keyClick(picker->findChild<QLineEdit*>("tuneSearch"), Qt::Key_Return);
        QCOMPARE(s->practice.song, QString("birth-of-the-blues"));
        QTRY_VERIFY(box->isVisible());
        QVERIFY(box->isChecked()); // on by default
        QVERIFY(s->mix.playMelody);
        QTest::qWait(100);
        shot(w.get(), "melody-birth-of-the-blues");

        // It plays: the first chord carries the first bar's notes, at concert pitch (E4 F4 G4 G4 in C).
        s->timing.countInBars = 0;
        s->timing.bpm = 200;
        s->start();
        QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 6000);
        QVERIFY(!s->current().melody.isEmpty());
        QCOMPARE(s->current().melody.first().midi, 64);
        QTest::qWait(400);
        shot(w.get(), "melody-playing");
        s->stop();

        // In another key (E♭ for a B♭ player reads F), the melody moves with the chords.
        s->practice.key = 3;
        s->transpose = 2;
        emit s->chordChanged();
        QTest::qWait(100);
        shot(w.get(), "melody-bb-instrument");
        s->transpose = 0;

        // Off: no staff, and nothing played.
        box->click();
        QVERIFY(!s->mix.playMelody);
        QTest::qWait(100);
        shot(w.get(), "melody-off");

        // A song without a melody hides the box.
        tune->click();
        QTRY_VERIFY(picker->isVisible());
        QTest::keyClicks(picker->findChild<QLineEdit*>("tuneSearch"), "autumn le");
        QTest::keyClick(picker->findChild<QLineEdit*>("tuneSearch"), Qt::Key_Return);
        QTRY_VERIFY(!box->isVisible());

        // The choice is remembered.
        w->close();
        QSettings st;
        QCOMPARE(st.value("leadsheet/showMelody", true).toBool(), false);
    }

    void songs()
    {
        QSettings().clear();
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->resize(1300, 900);
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        auto* s = w->findChild<Session*>();
        auto* tune = w->findChild<QPushButton*>("tune");
        QVERIFY(tune);
        // Like a person: open the picker, type part of the name, press Enter.
        auto pick = [&](const QString& search) {
            tune->click();
            auto* picker = w->findChild<QFrame*>("tunePicker");
            QTRY_VERIFY(picker->isVisible());
            auto* box = picker->findChild<QLineEdit*>("tuneSearch");
            QTest::keyClicks(box, search);
            QTest::keyClick(box, Qt::Key_Return);
            QVERIFY(!picker->isVisible());
        };

        pick("autumn le");
        QCOMPARE(s->practice.progression, kSongProgression);
        QCOMPARE(s->practice.song, QString("autumn-leaves"));
        QCOMPARE(s->practice.key, 7);
        QCOMPARE(s->timing.bpm, 132.0);
        QTest::qWait(100);
        QVERIFY(tune->text().startsWith("Autumn Leaves"));
        shot(w.get(), "song-autumn-leaves");
        s->start();
        QTRY_VERIFY_WITH_TIMEOUT(s->hasChord(), 6000);
        QCOMPARE(s->name(s->current().chord), QString("Am7"));
        QTest::qWait(1500);
        shot(w.get(), "song-playing");
        s->stop();

        pick("take f");
        QCOMPARE(s->timing.beatsPerBar, 5);
        QCOMPARE(s->timing.grouping, (QVector<int>{3, 2}));
        QTest::qWait(100);
        shot(w.get(), "song-take-five");

        pick("kern"); // composers are searchable too
        QTest::qWait(100);
        shot(w.get(), "song-all-the-things");

        // The song survives a restart.
        w->close();
        QScopedPointer<QMainWindow> w2(designs::createLeadSheetWindow());
        auto* s2 = w2->findChild<Session*>();
        QCOMPARE(s2->practice.progression, kSongProgression);
        QCOMPARE(s2->practice.song, QString("all-the-things-you-are"));
        QVERIFY(w2->findChild<QPushButton*>("tune")->text().startsWith("All the Things You Are"));
    }

    // Every length from 5 minutes to 2 hours adds up exactly, with more exercises for longer routines.
    void routineLengths()
    {
        QRandomGenerator rng(7);
        const PracticeSummary sum{};
        for (int len = designs::kMinRoutineMinutes; len <= designs::kMaxRoutineMinutes; ++len) {
            const auto plan = designs::buildRoutine(sum, rng, len);
            int total = 0;
            for (const auto& e : plan) {
                QVERIFY(e.minutes >= 1);
                total += e.minutes;
            }
            QCOMPARE(total, len);
            QVERIFY(plan.size() >= 2 && plan.size() <= 12);
            QVERIFY(plan[0].guideTones);
            QCOMPARE(plan[1].practice.mode, Mode::CycledProgression);
        }
        QCOMPARE(designs::buildRoutine(sum, rng, 5).size(), 2);
        QCOMPARE(designs::buildRoutine(sum, rng, 15).size(), 3);
        QCOMPARE(designs::buildRoutine(sum, rng, 120).size(), 12);
        // From 15 minutes there's a scale slot: the scale practised least this week.
        QVERIFY(designs::buildRoutine(sum, rng, 15)[2].practice.scale >= 0);
        QCOMPARE(designs::buildRoutine(sum, rng, 5)[1].practice.scale, -1);
        {
            PracticeSummary busy;
            for (const auto& sc : scales::all())
                busy.weekMaterialSeconds[sc.name + " scale"] = 600;
            busy.weekMaterialSeconds.remove("Lydian scale");
            QCOMPARE(designs::buildRoutine(busy, rng, 30)[2].practice.scale, scales::indexOf("lydian"));
        }
        // The catalogue for "Add exercise": one of each, 5 minutes apiece, every title different.
        {
            const auto cat = designs::exerciseCatalog(sum, rng);
            QVERIFY(cat.size() >= 10);
            QSet<QString> titles, ids;
            for (const auto& e : cat) {
                QCOMPARE(e.minutes, 5);
                QVERIFY(!e.focus.isEmpty());
                QVERIFY(!designs::describeExercise(e, [](int pc) { return QString::number(pc); }).isEmpty());
                titles.insert(e.title);
                ids.insert(e.id);
            }
            QCOMPARE(titles.size(), cat.size());
            QCOMPARE(ids.size(), cat.size());
            // Exhaustive: every scale, and round the keys with every progression and form.
            for (const auto& sc : scales::all())
                QVERIFY2(ids.contains("scales:" + sc.id), qPrintable(sc.name));
            for (const auto& t : progressionTemplates())
                QVERIFY2(ids.contains("round-the-keys:" + t.name), qPrintable(t.name));
            // A scale's pattern can be changed, and its title follows.
            auto dorian = *std::find_if(cat.begin(), cat.end(), [](const auto& e) { return e.id == "scales:dorian"; });
            designs::setScalePattern(dorian, 1);
            QCOMPARE(dorian.practice.scalePattern, 1);
            QCOMPARE(dorian.title, "Scales: Dorian, " + scales::patterns()[1].name.toLower());
            // Every exercise a routine uses is one the picker offers.
            for (const auto& e : designs::buildRoutine(sum, rng, 120))
                QVERIFY(ids.contains(e.id));
        }
        // − / + snap to multiples of 5 minutes.
        QCOMPARE(designs::stepMinutes(7, true), 10);
        QCOMPARE(designs::stepMinutes(10, true), 15);
        QCOMPARE(designs::stepMinutes(7, false), 5);
        QCOMPARE(designs::stepMinutes(10, false), 5);
        QCOMPARE(designs::stepMinutes(5, false), 5);
        QCOMPARE(designs::stepMinutes(3, false), 3);
        QCOMPARE(designs::stepMinutes(3, true), 5);
        QCOMPARE(designs::stepMinutes(designs::kMaxRoutineMinutes, true), designs::kMaxRoutineMinutes);
        QCOMPARE(designs::formatMinutes(90), QString("1 h 30 min"));
        QCOMPARE(designs::formatMinutes(120), QString("2 h"));

        // The dialog's length box rebuilds the plan and is remembered.
        QSettings().clear();
        QScopedPointer<QMainWindow> w(designs::createLeadSheetWindow());
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w.get()));
        QTimer::singleShot(300, this, [this] {
            for (auto* top : QApplication::topLevelWidgets()) {
                auto* len = top->findChild<QSpinBox*>("routineLength");
                if (!len || !len->isVisible())
                    continue;
                const auto close = qScopeGuard([len] { len->window()->close(); }); // even if a check fails
                QCOMPARE(len->value(), 15);
                len->setValue(60);
                auto* start = len->window()->findChild<QPushButton*>("startRoutine");
                QCOMPARE(start->text(), QString("Start  (1 h)"));
                QTest::qWait(100);
                QCOMPARE(len->window()->findChildren<QLabel*>().size() >= 10 + 3, true);
                shot(len->window(), "routine-60");

                // − / + step each exercise to the next multiple of 5 minutes; the total follows.
                auto* dlg = len->window();
                auto minutesOf = [dlg](int row) {
                    return dlg->findChild<QLabel*>(QString("routineMinutes%1").arg(row))->text().split(' ').first().toInt();
                };
                auto totalMinutes = [&] {
                    int t = 0;
                    for (int r = 0; dlg->findChild<QLabel*>(QString("routineMinutes%1").arg(r)); ++r)
                        t += minutesOf(r);
                    return t;
                };
                const int m0 = minutesOf(0);
                dlg->findChild<QPushButton*>("routineMore0")->click();
                QCOMPARE(minutesOf(0), designs::stepMinutes(m0, true));
                QCOMPARE(minutesOf(0) % 5, 0);
                dlg->findChild<QPushButton*>("routineMore0")->click();
                QCOMPARE(minutesOf(0), designs::stepMinutes(m0, true) + 5);
                QCOMPARE(start->text(), QString("Start  (%1)").arg(designs::formatMinutes(totalMinutes())));
                for (int k = 0; k < 30; ++k) // never below 5 minutes
                    dlg->findChild<QPushButton*>("routineLess1")->click();
                QCOMPARE(minutesOf(1), 5);
                QCOMPARE(start->text(), QString("Start  (%1)").arg(designs::formatMinutes(totalMinutes())));
                shot(dlg, "routine-adjusted");

                // × takes an exercise out; the total follows and the rows renumber.
                const int rows = dlg->findChildren<QFrame*>("routineRow").size();
                const QString before = start->text();
                const QString second = dlg->findChild<QLabel*>("routineMinutes1")->text();
                dlg->findChild<QPushButton*>("routineRemove0")->click();
                QCOMPARE(dlg->findChildren<QFrame*>("routineRow").size(), rows - 1);
                QCOMPARE(dlg->findChild<QLabel*>("routineMinutes0")->text(), second);
                QVERIFY(start->text() != before);
                QVERIFY(!dlg->findChild<QPushButton*>(QString("routineRemove%1").arg(rows - 1)));

                // ＋ opens the picker: search, filter by focus, pick. The pick goes on the end, 5 minutes to start with.
                QTimer::singleShot(200, dlg, [this] {
                    for (auto* top : QApplication::topLevelWidgets()) {
                        if (top->objectName() != "exercisePicker" || !top->isVisible())
                            continue;
                        auto* search = top->findChild<QLineEdit*>("exerciseSearch");
                        auto visible = [top] {
                            int n = 0;
                            for (auto* c : top->findChildren<QFrame*>(QRegularExpression("^exerciseChoice\\d+$")))
                                n += c->isVisibleTo(top);
                            return n;
                        };
                        const int all = visible();
                        QVERIFY(all >= 10);
                        // Every card says what you'll hear.
                        QVERIFY(top->findChild<QLabel*>("exerciseDetails")->text().contains("BPM"));
                        top->findChild<QPushButton*>("exerciseFocusTime")->click();
                        QVERIFY(visible() > 0 && visible() < all);
                        shot(top, "routine-picker-time");
                        top->findChild<QPushButton*>("exerciseFocusAll")->click();
                        search->setText("7/8");
                        QCOMPARE(visible(), 1);
                        search->setText("no such exercise at all");
                        QCOMPARE(visible(), 0);
                        QVERIFY(!top->findChild<QPushButton*>("exercisePick")->isEnabled());
                        search->setText("dealer");
                        QCOMPARE(visible(), 1);
                        QTest::keyClick(search, Qt::Key_Return);
                        return;
                    }
                    QFAIL("no exercise picker");
                });
                dlg->findChild<QPushButton*>("routineAdd")->click();
                QCOMPARE(dlg->findChildren<QFrame*>("routineRow").size(), rows);
                QCOMPARE(dlg->findChild<QLabel*>(QString("routineMinutes%1").arg(rows - 1))->text(), QString("5 min"));
                QTest::qWait(100);
                shot(dlg, "routine-edited");

                // ⇄ swaps an exercise for another and keeps its time.
                const QString keep = dlg->findChild<QLabel*>("routineMinutes0")->text();
                QTimer::singleShot(200, dlg, [this] {
                    for (auto* top : QApplication::topLevelWidgets()) {
                        if (top->objectName() != "exercisePicker" || !top->isVisible())
                            continue;
                        shot(top, "routine-picker-change");
                        bool current = false; // the exercise being changed is offered as it is, marked
                        for (auto* l : top->findChildren<QLabel*>())
                            current = current || l->text().contains("(current)");
                        QVERIFY(current);
                        top->findChild<QLineEdit*>("exerciseSearch")->setText("waltz");
                        top->findChild<QPushButton*>("exercisePick")->click();
                        return;
                    }
                    QFAIL("no exercise picker");
                });
                dlg->findChild<QPushButton*>("routineChange0")->click();
                QCOMPARE(dlg->findChildren<QFrame*>("routineRow").size(), rows);
                QCOMPARE(dlg->findChild<QLabel*>("routineMinutes0")->text(), keep);
                bool waltz = false;
                for (auto* l : dlg->findChildren<QLabel*>())
                    waltz = waltz || l->text().contains("Waltz: turnaround in 3/4");
                QVERIFY(waltz);

                // Cancel leaves the plan alone.
                const QString total = start->text();
                QTimer::singleShot(200, dlg, [this] {
                    for (auto* top : QApplication::topLevelWidgets())
                        if (top->objectName() == "exercisePicker" && top->isVisible())
                            static_cast<QDialog*>(top)->reject();
                });
                dlg->findChild<QPushButton*>("routineChange1")->click();
                QCOMPARE(start->text(), total);

                // Every scale is offered, each with a choice of pattern.
                QTimer::singleShot(200, dlg, [this] {
                    for (auto* top : QApplication::topLevelWidgets()) {
                        if (top->objectName() != "exercisePicker" || !top->isVisible())
                            continue;
                        auto visible = [top] {
                            QVector<QFrame*> v;
                            for (auto* c : top->findChildren<QFrame*>(QRegularExpression("^exerciseChoice\\d+$")))
                                if (c->isVisibleTo(top))
                                    v << c;
                            return v;
                        };
                        auto* pattern = top->findChild<QComboBox*>("exercisePattern");
                        top->findChild<QPushButton*>("exerciseFocusScales")->click();
                        QCOMPARE(visible().size(), int(scales::all().size()));
                        QVERIFY(pattern->isVisibleTo(top));
                        top->findChild<QLineEdit*>("exerciseSearch")->setText("Scales: Dorian,");
                        QCOMPARE(visible().size(), 1);
                        pattern->setCurrentIndex(1);
                        QTest::qWait(100);
                        shot(top, "routine-picker-scales");
                        top->findChild<QPushButton*>("exercisePick")->click();
                        return;
                    }
                    QFAIL("no exercise picker");
                });
                dlg->findChild<QPushButton*>("routineAdd")->click();
                {
                    bool dorian = false;
                    for (auto* l : dlg->findChildren<QLabel*>())
                        dorian = dorian || l->text().contains("Scales: Dorian, " + scales::patterns()[1].name.toLower());
                    QVERIFY(dorian);
                }

                // Down to one exercise, which can't be removed.
                while (dlg->findChildren<QFrame*>("routineRow").size() > 1)
                    dlg->findChild<QPushButton*>("routineRemove0")->click();
                QVERIFY(!dlg->findChild<QPushButton*>("routineRemove0")->isEnabled());
                QVERIFY(start->text().startsWith("Start  (5 min)"));
                return;
            }
        });
        w->findChild<QPushButton*>("routineButton")->click();
        QCOMPARE(QSettings().value("leadsheet/routineMinutes").toInt(), 60);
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
            QTRY_VERIFY((dlg = settingsDialog(w.get())));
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
