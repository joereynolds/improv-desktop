#pragma once

#include <QElapsedTimer>
#include <QMainWindow>
#include <QRandomGenerator>

#include "generator.h"
#include "practicelog.h"
#include "synth.h"

class AudioEngine;
class BeatWidget;
class HistoryDialog;
class KeyCoverageWidget;
class RhythmWidget;
class QFrame;
class QScrollArea;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDialog;
class QFormLayout;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    QWidget* buildControls();
    QWidget* buildDisplay();
    QGroupBox* buildHarmonyGroup();
    QGroupBox* buildTimeGroup();
    QGroupBox* buildSoundGroup();
    QGroupBox* buildTrainerGroup();
    QGroupBox* buildDisplayGroup();
    QGroupBox* buildDealerGroup();
    void connectControls();
    void applyDarkTheme();

    Mode currentMode() const;
    PracticeSettings practiceFromUi() const;
    TimingSettings timingFromUi() const;
    MixSettings mixFromUi() const;
    TrainerSettings trainerFromUi() const;
    PracticeSettings effectivePractice() const;
    TimingSettings effectiveTiming() const;

    void updateVisibility();
    void onPracticeChanged();
    void onTimingChanged();
    void onMixChanged();
    void onTrainerChanged();
    void validateCustom();

    void togglePlay();
    void startPlayback();
    void stopPlayback(const QString& reason = {});
    void deal();
    void drawCard();
    void applyPreset(int index);
    void tapTempo();
    void showHelp();
    void showHistory();
    void toggleFullscreen();
    void newRhythm();
    void logSession();
    void updateKeyCoverage();
    QString progressionStripHtml() const;

    // Saved custom progressions
    void loadSavedProgressions();
    void storeSavedProgressions() const;
    void rebuildProgressionCombo(int selectData);
    void onProgressionSelected();
    void saveProgressionAs();
    void updateSavedProgression();
    void deleteSavedProgression();
    int savedIndex() const; // -1 unless a saved progression is selected

    void onBeat(const EngineEvent& ev);
    void onChordChanged(const EngineEvent& ev);
    void onTempo(double bpm);
    void onUiTick();
    void refreshChordDisplay();
    void updateNextLabel();
    void pickTarget();

    int transpose() const;
    bool sharps() const;

    void loadSettings();
    void saveSettings() const;

    AudioEngine* engine_ = nullptr;
    QRandomGenerator rng_;

    // Mode + harmony
    QComboBox* modeCombo_ = nullptr;       // hidden; holds the mode for persistence, driven by modeButtons_
    QButtonGroup* modeButtons_ = nullptr;
    QComboBox* presetCombo_ = nullptr;
    QPushButton* tapButton_ = nullptr;
    QVector<qint64> tapTimes_;
    QElapsedTimer tapClock_;
    QDialog* helpDialog_ = nullptr;
    QFormLayout* harmonyForm_ = nullptr;
    QComboBox* keyCombo_ = nullptr;
    QComboBox* qualityCombo_ = nullptr;
    QComboBox* progressionCombo_ = nullptr;
    QLabel* romansLabel_ = nullptr;
    QPlainTextEdit* customEdit_ = nullptr;
    QLabel* customError_ = nullptr;
    QPushButton* saveProgButton_ = nullptr;
    QPushButton* updateProgButton_ = nullptr;
    QPushButton* deleteProgButton_ = nullptr;
    QVector<QPair<QString, QString>> savedProgs_; // name, chords
    QString customScratch_;                    // text of the unsaved "Custom…" entry
    int lastProgData_ = 0;
    QComboBox* intervalCombo_ = nullptr;
    QSpinBox* barsSpin_ = nullptr;
    QListWidget* randomQualities_ = nullptr;
    QGroupBox* harmonyGroup_ = nullptr;

    // Time
    QGroupBox* timeGroup_ = nullptr;
    QSpinBox* bpmSpin_ = nullptr;
    QSlider* bpmSlider_ = nullptr;
    QSpinBox* numSpin_ = nullptr;
    QComboBox* unitCombo_ = nullptr;
    QLineEdit* groupingEdit_ = nullptr;
    QSlider* swingSlider_ = nullptr;
    QLabel* swingLabel_ = nullptr;
    QSpinBox* countInSpin_ = nullptr;

    // Sound
    QSlider* masterSlider_ = nullptr;
    QSlider* chordsSlider_ = nullptr;
    QSlider* bassSlider_ = nullptr;
    QSlider* clickSlider_ = nullptr;
    QComboBox* compCombo_ = nullptr;
    QComboBox* bassCombo_ = nullptr;
    QComboBox* drumCombo_ = nullptr;
    QSlider* drumsSlider_ = nullptr;
    QSlider* melodySlider_ = nullptr;

    // Trainers
    QCheckBox* trainerCheck_ = nullptr;
    QSpinBox* trainerStep_ = nullptr;
    QSpinBox* trainerEvery_ = nullptr;
    QSpinBox* trainerMax_ = nullptr;
    QCheckBox* gapCheck_ = nullptr;
    QSpinBox* gapPlay_ = nullptr;
    QSpinBox* gapMute_ = nullptr;
    QCheckBox* targetCheck_ = nullptr;
    QSpinBox* sessionMinutes_ = nullptr;
    QCheckBox* callCheck_ = nullptr;
    QSpinBox* callBars_ = nullptr;
    QComboBox* guideCombo_ = nullptr; // 0 off, 1 show, 2 show & play
    QCheckBox* rhythmCheck_ = nullptr;
    QSpinBox* rhythmEvery_ = nullptr;

    // Display options
    QComboBox* transposeCombo_ = nullptr;
    QCheckBox* sharpsCheck_ = nullptr;

    // Dealer
    QGroupBox* dealerGroup_ = nullptr;
    QSpinBox* dealMin_ = nullptr;
    QSpinBox* dealMax_ = nullptr;
    QSpinBox* redealMinutes_ = nullptr;

    // Display panel
    QLabel* dealLabel_ = nullptr;
    QLabel* contextLabel_ = nullptr;
    QLabel* progressionLabel_ = nullptr;
    QLabel* chordLabel_ = nullptr;
    QLabel* nextLabel_ = nullptr;
    BeatWidget* beatWidget_ = nullptr;
    QLabel* barLabel_ = nullptr;
    QLabel* tonesLabel_ = nullptr;
    QLabel* scalesLabel_ = nullptr;
    QLabel* targetLabel_ = nullptr;
    QLabel* guideLabel_ = nullptr;
    QLabel* callLabel_ = nullptr;
    KeyCoverageWidget* keyCoverage_ = nullptr;
    QLabel* keyCoverageLabel_ = nullptr;
    QFrame* rhythmFrame_ = nullptr;
    QFrame* infoFrame_ = nullptr;
    QFrame* cardFrame_ = nullptr;
    RhythmWidget* rhythmWidget_ = nullptr;
    QScrollArea* sidebar_ = nullptr;
    QLabel* cardLabel_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* dealButton_ = nullptr;
    QLabel* tempoLabel_ = nullptr;
    QLabel* elapsedLabel_ = nullptr;

    // State
    bool playing_ = false;
    bool hasDeal_ = false;
    DealtSession dealt_;
    QElapsedTimer sessionClock_;
    QElapsedTimer dealClock_;
    QTimer* uiTimer_ = nullptr;
    bool hasChord_ = false;
    bool previewOnly_ = false;
    ChordEvent current_;
    QVector<ChordEvent> upcoming_;
    int targetIndex_ = -1; // index into the chord's intervals
    int beatsIntoChord_ = 0; // beats of the current chord heard so far
    int beatsPerBar_ = 4;
    double liveBpm_ = 0.0;
    GuideTone currentGuide_;
    int barsSinceRhythm_ = 0;
    bool wasMaximized_ = false;
    // Practice log
    PracticeLog log_;
    HistoryDialog* historyDialog_ = nullptr;
    int sessionStartBpm_ = 0;
    QVector<bool> keysTouched_ = QVector<bool>(12, false);
    QVector<bool> keysDone_ = QVector<bool>(12, false);
    int currentKey_ = -1;
    bool loading_ = false;
};
