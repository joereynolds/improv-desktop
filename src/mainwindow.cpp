#include "mainwindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QStyleFactory>
#include <QTimer>
#include <QVBoxLayout>

#include "audioengine.h"
#include "beatwidget.h"
#include "progressions.h"
#include "theory.h"

namespace {

const char* const kConstraintCards[] = {
    "Use only three notes for a whole chorus. Make them sing.",
    "Start every phrase on beat 2 (or on the second group in odd meters).",
    "Chord tones only: no passing notes at all.",
    "Land on the 3rd of every new chord, right on the change.",
    "Quarter notes only. Make the time feel great.",
    "Leave at least a full bar of rest between phrases.",
    "Stay inside one octave for the whole chorus.",
    "Pick one short rhythmic motif and develop it: displace, extend, fragment.",
    "Two-bar question, two-bar answer.",
    "Approach every chord tone chromatically from below.",
    "Enclosures: surround each target with the notes a step above and below.",
    "Upper register only.",
    "Lowest register only.",
    "Triplets only.",
    "No phrase longer than five notes.",
    "Sing what you play (or sing it first, then play it).",
    "Pentatonic only: listen for where it fits and where it rubs.",
    "Big dynamics: alternate very soft and very loud phrases.",
    "Start every phrase on an offbeat (the 'and').",
    "Use repeated notes as a rhythmic device.",
    "Quote a melody you know, then develop it.",
    "Descending lines only.",
    "Wide intervals only: 6ths and bigger.",
    "Guide tones only (3rds and 7ths), as long notes with smooth voice leading.",
    "Phrase like a different instrument: a horn, a drummer, a singer.",
    "Eyes closed. Lock in with the bass.",
    "Play behind the beat for a chorus, then on top of it.",
    "Use only the notes of the current chord's suggested scale, but avoid the root.",
    "Play one idea, then answer it a step higher.",
    "Half-time feel: phrase as if the tempo were half as fast.",
    "Long tones: every note at least two beats.",
    "Each phrase must end on a chord tone that isn't the root.",
};

QSlider* makeSlider(int value, const QString& name)
{
    auto* s = new QSlider(Qt::Horizontal);
    s->setRange(0, 100);
    s->setValue(value);
    s->setObjectName(name);
    return s;
}

QSpinBox* makeSpin(int min, int max, int value, const QString& name, const QString& suffix = {})
{
    auto* s = new QSpinBox;
    s->setRange(min, max);
    s->setValue(value);
    s->setObjectName(name);
    s->setSuffix(suffix);
    return s;
}

bool isGuideLabel(const QString& label)
{
    return label.endsWith('3') || label.endsWith('7');
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), rng_(QRandomGenerator::global()->generate())
{
    setWindowTitle("Improv Toolkit");
    applyDarkTheme();

    engine_ = new AudioEngine(this);

    auto* splitter = new QSplitter;
    auto* scroll = new QScrollArea;
    scroll->setWidget(buildControls());
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumWidth(360);
    splitter->addWidget(scroll);
    splitter->addWidget(buildDisplay());
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({380, 820});
    setCentralWidget(splitter);

    statusBar()->showMessage(engine_->statusText());
    connect(engine_, &AudioEngine::beat, this, &MainWindow::onBeat);
    connect(engine_, &AudioEngine::chordChanged, this, &MainWindow::onChordChanged);
    connect(engine_, &AudioEngine::tempoChanged, this, &MainWindow::onTempo);

    uiTimer_ = new QTimer(this);
    uiTimer_->setInterval(250);
    connect(uiTimer_, &QTimer::timeout, this, &MainWindow::onUiTick);
    uiTimer_->start();

    auto addShortcut = [this](const QKeySequence& seq, auto fn) {
        auto* sc = new QShortcut(seq, this);
        sc->setContext(Qt::ApplicationShortcut);
        connect(sc, &QShortcut::activated, this, fn);
    };
    addShortcut(QKeySequence(Qt::Key_Space), &MainWindow::togglePlay);
    addShortcut(QKeySequence(Qt::Key_D), &MainWindow::deal);
    addShortcut(QKeySequence(Qt::Key_C), &MainWindow::drawCard);
    addShortcut(QKeySequence(Qt::Key_Equal), [this] { bpmSpin_->stepBy(2); });
    addShortcut(QKeySequence(Qt::Key_Plus), [this] { bpmSpin_->stepBy(2); });
    addShortcut(QKeySequence(Qt::Key_Minus), [this] { bpmSpin_->stepBy(-2); });

    loadSettings();
    connectControls();
    updateVisibility();
    validateCustom();
    beatWidget_->reset(numSpin_->value(), defaultGrouping(numSpin_->value(), unitCombo_->currentData().toInt()));
    tempoLabel_->setText(QString("♩ = %1").arg(bpmSpin_->value()));
    drawCard();
    resize(1240, 820);
}

MainWindow::~MainWindow() = default;

void MainWindow::closeEvent(QCloseEvent* e)
{
    saveSettings();
    e->accept();
}

void MainWindow::applyDarkTheme()
{
    qApp->setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    const QColor base(0x1e, 0x20, 0x24), window(0x26, 0x29, 0x2e), text(0xe6, 0xe6, 0xe6);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, window);
    p.setColor(QPalette::ToolTipBase, base);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, QColor(0x32, 0x36, 0x3c));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Highlight, QColor(0x4c, 0x9a, 0xe8));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Mid, QColor(0x48, 0x4d, 0x55));
    p.setColor(QPalette::PlaceholderText, QColor(0x88, 0x8c, 0x92));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x70, 0x70, 0x70));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x70, 0x70, 0x70));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x70, 0x70, 0x70));
    qApp->setPalette(p);
}

// ---------------------------------------------------------------- controls

QWidget* MainWindow::buildControls()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);

    auto* modeBox = new QGroupBox("Practice mode");
    auto* modeLayout = new QVBoxLayout(modeBox);
    modeCombo_ = new QComboBox;
    modeCombo_->setObjectName("mode");
    for (Mode m : {Mode::FixedChord, Mode::CycledChord, Mode::FixedProgression, Mode::CycledProgression,
                   Mode::RandomChord, Mode::DealersChoice})
        modeCombo_->addItem(modeName(m), int(m));
    modeCombo_->setCurrentIndex(int(Mode::FixedProgression));
    modeHelp_ = new QLabel;
    modeHelp_->setWordWrap(true);
    modeHelp_->setStyleSheet("color: #9aa0a8;");
    modeLayout->addWidget(modeCombo_);
    modeLayout->addWidget(modeHelp_);
    v->addWidget(modeBox);

    v->addWidget(buildHarmonyGroup());
    v->addWidget(buildDealerGroup());
    v->addWidget(buildTimeGroup());
    v->addWidget(buildSoundGroup());
    v->addWidget(buildTrainerGroup());
    v->addWidget(buildDisplayGroup());
    v->addStretch();
    return w;
}

QGroupBox* MainWindow::buildHarmonyGroup()
{
    harmonyGroup_ = new QGroupBox("Harmony");
    harmonyForm_ = new QFormLayout(harmonyGroup_);

    keyCombo_ = new QComboBox;
    keyCombo_->setObjectName("key");
    for (int pc = 0; pc < 12; ++pc)
        keyCombo_->addItem(theory::noteName(pc), pc);
    harmonyForm_->addRow("Key / root", keyCombo_);

    qualityCombo_ = new QComboBox;
    qualityCombo_->setObjectName("quality");
    for (const auto& q : theory::qualities())
        qualityCombo_->addItem(QString("%1  (%2)").arg(q.displayName, q.symbol.isEmpty() ? "maj" : q.symbol));
    qualityCombo_->setCurrentIndex(theory::qualityIndex("m7"));
    harmonyForm_->addRow("Chord quality", qualityCombo_);

    progressionCombo_ = new QComboBox;
    progressionCombo_->setObjectName("progression");
    for (int i = 0; i < progressionTemplates().size(); ++i)
        progressionCombo_->addItem(progressionTemplates()[i].name, i);
    progressionCombo_->addItem("Custom…", kCustomProgression);
    harmonyForm_->addRow("Progression", progressionCombo_);

    romansLabel_ = new QLabel;
    romansLabel_->setWordWrap(true);
    romansLabel_->setStyleSheet("color: #9aa0a8;");
    harmonyForm_->addRow("", romansLabel_);

    customEdit_ = new QPlainTextEdit;
    customEdit_->setObjectName("custom");
    customEdit_->setPlaceholderText("Dm7 G7 | Cmaj7 | % |");
    customEdit_->setPlainText("Dm7 G7 | Cmaj7 | % |");
    customEdit_->setToolTip("Chord symbols. \"|\" separates bars and chords in one bar share it equally.\n"
                            "\"%\" repeats the previous bar. Without any \"|\", every chord lasts one bar.\n"
                            "Custom progressions play as written; cycled mode transposes from there.");
    customEdit_->setFixedHeight(64);
    harmonyForm_->addRow("Chords", customEdit_);
    customError_ = new QLabel;
    customError_->setWordWrap(true);
    harmonyForm_->addRow("", customError_);

    intervalCombo_ = new QComboBox;
    intervalCombo_->setObjectName("interval");
    for (int s : {5, 7, 1, 11, 2, 10, 3, 9, 4, 8, 6})
        intervalCombo_->addItem(intervalName(s), s);
    intervalCombo_->addItem("Random interval", kRandomInterval);
    harmonyForm_->addRow("Cycle by", intervalCombo_);

    barsSpin_ = makeSpin(1, 16, 2, "barsPerChord", " bar(s)");
    harmonyForm_->addRow("Chord length", barsSpin_);

    randomQualities_ = new QListWidget;
    randomQualities_->setObjectName("randomQualities");
    for (int i = 0; i < theory::qualities().size(); ++i) {
        const auto& q = theory::qualities()[i];
        auto* item = new QListWidgetItem(QString("%1  (%2)").arg(q.displayName, q.symbol.isEmpty() ? "maj" : q.symbol));
        item->setData(Qt::UserRole, q.id);
        const bool common = QStringList{"maj7", "m7", "7", "m7b5"}.contains(q.id);
        item->setCheckState(common ? Qt::Checked : Qt::Unchecked);
        randomQualities_->addItem(item);
    }
    randomQualities_->setFixedHeight(150);
    harmonyForm_->addRow("Allowed qualities", randomQualities_);
    return harmonyGroup_;
}

QGroupBox* MainWindow::buildDealerGroup()
{
    dealerGroup_ = new QGroupBox("Dealer's choice");
    auto* f = new QFormLayout(dealerGroup_);
    auto* range = new QHBoxLayout;
    dealMin_ = makeSpin(40, 300, 80, "dealMin");
    dealMax_ = makeSpin(40, 300, 200, "dealMax");
    range->addWidget(dealMin_);
    range->addWidget(new QLabel("to"));
    range->addWidget(dealMax_);
    f->addRow("Tempo range (♩)", range);
    redealMinutes_ = makeSpin(0, 60, 0, "redealMinutes", " min");
    redealMinutes_->setSpecialValueText("Never");
    f->addRow("Re-deal every", redealMinutes_);
    auto* btn = new QPushButton("Deal now  (D)");
    connect(btn, &QPushButton::clicked, this, &MainWindow::deal);
    f->addRow(btn);
    return dealerGroup_;
}

QGroupBox* MainWindow::buildTimeGroup()
{
    timeGroup_ = new QGroupBox("Time");
    auto* f = new QFormLayout(timeGroup_);

    auto* bpmRow = new QHBoxLayout;
    bpmSpin_ = makeSpin(20, 400, 120, "bpm");
    bpmSlider_ = new QSlider(Qt::Horizontal);
    bpmSlider_->setRange(20, 400);
    bpmSlider_->setValue(120);
    bpmRow->addWidget(bpmSpin_);
    bpmRow->addWidget(bpmSlider_, 1);
    f->addRow("Tempo (BPM)", bpmRow);

    auto* meterRow = new QHBoxLayout;
    numSpin_ = makeSpin(1, 16, 4, "beatsPerBar");
    unitCombo_ = new QComboBox;
    unitCombo_->setObjectName("beatUnit");
    for (int u : {2, 4, 8, 16})
        unitCombo_->addItem(QString::number(u), u);
    unitCombo_->setCurrentIndex(1);
    meterRow->addWidget(numSpin_);
    meterRow->addWidget(new QLabel("/"));
    meterRow->addWidget(unitCombo_);
    meterRow->addStretch();
    f->addRow("Time signature", meterRow);

    groupingEdit_ = new QLineEdit;
    groupingEdit_->setObjectName("grouping");
    groupingEdit_->setPlaceholderText("auto (e.g. 3+2+2)");
    groupingEdit_->setToolTip("Accent grouping for the click, e.g. 2+2+3 for 7/8. Leave empty for the default.");
    f->addRow("Grouping", groupingEdit_);

    auto* swingRow = new QHBoxLayout;
    swingSlider_ = new QSlider(Qt::Horizontal);
    swingSlider_->setObjectName("swing");
    swingSlider_->setRange(50, 75);
    swingSlider_->setValue(50);
    swingLabel_ = new QLabel("Straight");
    swingLabel_->setMinimumWidth(64);
    swingRow->addWidget(swingSlider_, 1);
    swingRow->addWidget(swingLabel_);
    f->addRow("Swing", swingRow);

    countInSpin_ = makeSpin(0, 4, 1, "countIn", " bar(s)");
    countInSpin_->setSpecialValueText("None");
    f->addRow("Count-in", countInSpin_);
    return timeGroup_;
}

QGroupBox* MainWindow::buildSoundGroup()
{
    auto* g = new QGroupBox("Sound");
    auto* f = new QFormLayout(g);
    masterSlider_ = makeSlider(80, "master");
    chordsSlider_ = makeSlider(70, "chordsVol");
    bassSlider_ = makeSlider(70, "bassVol");
    clickSlider_ = makeSlider(60, "clickVol");
    f->addRow("Master", masterSlider_);
    f->addRow("Chords", chordsSlider_);
    f->addRow("Bass", bassSlider_);
    f->addRow("Click", clickSlider_);

    compCombo_ = new QComboBox;
    compCombo_->setObjectName("comp");
    compCombo_->addItems({"Sustained", "Quarter notes", "Charleston", "Random comping", "Off"});
    f->addRow("Comping", compCombo_);
    bassCombo_ = new QComboBox;
    bassCombo_->setObjectName("bassStyle");
    bassCombo_->addItems({"Root", "Root & 5th", "Walking", "Off"});
    f->addRow("Bass line", bassCombo_);
    return g;
}

QGroupBox* MainWindow::buildTrainerGroup()
{
    auto* g = new QGroupBox("Trainers");
    auto* f = new QFormLayout(g);

    trainerCheck_ = new QCheckBox("Tempo ramp");
    trainerCheck_->setObjectName("trainer");
    trainerCheck_->setToolTip("Raise the tempo gradually while you play.");
    auto* tr = new QHBoxLayout;
    trainerStep_ = makeSpin(1, 40, 4, "trainerStep", " BPM");
    trainerStep_->setPrefix("+");
    trainerEvery_ = makeSpin(1, 64, 8, "trainerEvery", " bars");
    trainerEvery_->setPrefix("every ");
    tr->addWidget(trainerStep_);
    tr->addWidget(trainerEvery_);
    f->addRow(trainerCheck_, tr);
    trainerMax_ = makeSpin(40, 400, 240, "trainerMax", " BPM");
    trainerMax_->setPrefix("up to ");
    f->addRow("", trainerMax_);

    gapCheck_ = new QCheckBox("Gap trainer");
    gapCheck_->setObjectName("gap");
    gapCheck_->setToolTip("Mutes everything for a few bars. Keep playing and see if you land back in time.");
    auto* gr = new QHBoxLayout;
    gapPlay_ = makeSpin(1, 16, 3, "gapPlay", " on");
    gapMute_ = makeSpin(1, 16, 1, "gapMute", " off");
    gr->addWidget(gapPlay_);
    gr->addWidget(gapMute_);
    f->addRow(gapCheck_, gr);

    targetCheck_ = new QCheckBox("Show a target note for each chord");
    targetCheck_->setObjectName("targets");
    targetCheck_->setChecked(true);
    f->addRow(targetCheck_);

    sessionMinutes_ = makeSpin(0, 180, 0, "sessionMinutes", " min");
    sessionMinutes_->setSpecialValueText("No limit");
    f->addRow("Stop after", sessionMinutes_);
    return g;
}

QGroupBox* MainWindow::buildDisplayGroup()
{
    auto* g = new QGroupBox("Display");
    auto* f = new QFormLayout(g);
    transposeCombo_ = new QComboBox;
    transposeCombo_->setObjectName("transpose");
    transposeCombo_->addItem("Concert pitch (C)", 0);
    transposeCombo_->addItem("B♭ instrument (trumpet, tenor, clarinet)", 2);
    transposeCombo_->addItem("E♭ instrument (alto, baritone)", 9);
    transposeCombo_->addItem("F instrument (horn)", 7);
    transposeCombo_->setToolTip("Chord names and notes are shown in written pitch for your instrument.\n"
                                "Audio is always concert pitch.");
    f->addRow("Show chords for", transposeCombo_);
    sharpsCheck_ = new QCheckBox("Spell with sharps");
    sharpsCheck_->setObjectName("sharps");
    f->addRow(sharpsCheck_);
    return g;
}

// ---------------------------------------------------------------- display

QWidget* MainWindow::buildDisplay()
{
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(24, 16, 24, 16);
    v->setSpacing(10);

    dealLabel_ = new QLabel;
    dealLabel_->setWordWrap(true);
    dealLabel_->setAlignment(Qt::AlignCenter);
    dealLabel_->setStyleSheet("background: #2f3540; border-radius: 6px; padding: 8px; color: #f2a63a; font-weight: bold;");
    v->addWidget(dealLabel_);

    contextLabel_ = new QLabel(" ");
    contextLabel_->setAlignment(Qt::AlignCenter);
    contextLabel_->setStyleSheet("color: #9aa0a8; font-size: 15px;");
    v->addWidget(contextLabel_);

    progressionLabel_ = new QLabel;
    progressionLabel_->setObjectName("progressionLabel");
    progressionLabel_->setAlignment(Qt::AlignCenter);
    progressionLabel_->setTextFormat(Qt::RichText);
    progressionLabel_->setWordWrap(true);
    progressionLabel_->setStyleSheet("background: #22252a; border-radius: 8px; padding: 10px; font-size: 20px; color: #8a9099;");
    progressionLabel_->hide();
    v->addWidget(progressionLabel_);

    chordLabel_ = new QLabel("Ready");
    chordLabel_->setObjectName("chordLabel");
    chordLabel_->setAlignment(Qt::AlignCenter);
    chordLabel_->setStyleSheet("font-size: 96px; font-weight: bold;");
    chordLabel_->setMinimumHeight(130);
    v->addWidget(chordLabel_);

    nextLabel_ = new QLabel(" ");
    nextLabel_->setObjectName("nextLabel");
    nextLabel_->setAlignment(Qt::AlignCenter);
    nextLabel_->setTextFormat(Qt::RichText);
    nextLabel_->setStyleSheet("font-size: 22px; color: #b8bec6;");
    v->addWidget(nextLabel_);

    beatWidget_ = new BeatWidget;
    v->addWidget(beatWidget_);
    barLabel_ = new QLabel(" ");
    barLabel_->setAlignment(Qt::AlignCenter);
    barLabel_->setStyleSheet("color: #9aa0a8;");
    v->addWidget(barLabel_);

    auto* info = new QFrame;
    info->setStyleSheet("QFrame { background: #22252a; border-radius: 8px; } QLabel { background: transparent; }");
    auto* iv = new QVBoxLayout(info);
    tonesLabel_ = new QLabel(" ");
    tonesLabel_->setTextFormat(Qt::RichText);
    tonesLabel_->setStyleSheet("font-size: 17px;");
    scalesLabel_ = new QLabel(" ");
    scalesLabel_->setTextFormat(Qt::RichText);
    scalesLabel_->setWordWrap(true);
    scalesLabel_->setStyleSheet("font-size: 15px;");
    targetLabel_ = new QLabel(" ");
    targetLabel_->setTextFormat(Qt::RichText);
    targetLabel_->setStyleSheet("font-size: 17px;");
    iv->addWidget(tonesLabel_);
    iv->addWidget(scalesLabel_);
    iv->addWidget(targetLabel_);
    v->addWidget(info);
    v->addStretch(1);

    auto* card = new QFrame;
    card->setStyleSheet("QFrame { background: #2a2f37; border-left: 4px solid #d93b9b; border-radius: 4px; }"
                        "QLabel { background: transparent; border: none; }");
    auto* ch = new QHBoxLayout(card);
    auto* cardTitle = new QLabel("<b>Constraint</b>");
    cardLabel_ = new QLabel;
    cardLabel_->setWordWrap(true);
    cardLabel_->setStyleSheet("font-size: 15px;");
    auto* cardBtn = new QPushButton("New card  (C)");
    cardBtn->setFocusPolicy(Qt::NoFocus);
    connect(cardBtn, &QPushButton::clicked, this, &MainWindow::drawCard);
    ch->addWidget(cardTitle);
    ch->addWidget(cardLabel_, 1);
    ch->addWidget(cardBtn);
    v->addWidget(card);

    auto* transport = new QHBoxLayout;
    playButton_ = new QPushButton("▶  Play  (Space)");
    playButton_->setFocusPolicy(Qt::NoFocus);
    playButton_->setMinimumHeight(44);
    playButton_->setStyleSheet("font-size: 16px; font-weight: bold;");
    connect(playButton_, &QPushButton::clicked, this, &MainWindow::togglePlay);
    dealButton_ = new QPushButton("🂠  Deal again  (D)");
    dealButton_->setFocusPolicy(Qt::NoFocus);
    dealButton_->setMinimumHeight(44);
    connect(dealButton_, &QPushButton::clicked, this, &MainWindow::deal);
    tempoLabel_ = new QLabel;
    tempoLabel_->setStyleSheet("font-size: 18px; font-weight: bold;");
    elapsedLabel_ = new QLabel("00:00");
    elapsedLabel_->setStyleSheet("font-size: 18px; color: #9aa0a8;");
    transport->addWidget(playButton_, 2);
    transport->addWidget(dealButton_, 1);
    transport->addSpacing(16);
    transport->addWidget(tempoLabel_);
    transport->addSpacing(16);
    transport->addWidget(elapsedLabel_);
    v->addLayout(transport);
    return w;
}

void MainWindow::connectControls()
{
    connect(modeCombo_, &QComboBox::currentIndexChanged, this, [this] {
        updateVisibility();
        if (currentMode() == Mode::DealersChoice && !hasDeal_)
            deal();
        else
            onPracticeChanged();
        onTimingChanged();
    });
    for (QComboBox* c : {keyCombo_, qualityCombo_, progressionCombo_, intervalCombo_})
        connect(c, &QComboBox::currentIndexChanged, this, [this] {
            updateVisibility();
            onPracticeChanged();
        });
    connect(barsSpin_, &QSpinBox::valueChanged, this, &MainWindow::onPracticeChanged);
    connect(randomQualities_, &QListWidget::itemChanged, this, &MainWindow::onPracticeChanged);
    auto* customDebounce = new QTimer(this);
    customDebounce->setSingleShot(true);
    customDebounce->setInterval(400);
    connect(customEdit_, &QPlainTextEdit::textChanged, customDebounce, qOverload<>(&QTimer::start));
    connect(customDebounce, &QTimer::timeout, this, [this] {
        validateCustom();
        onPracticeChanged();
    });

    connect(bpmSpin_, &QSpinBox::valueChanged, bpmSlider_, &QSlider::setValue);
    connect(bpmSlider_, &QSlider::valueChanged, bpmSpin_, &QSpinBox::setValue);
    connect(bpmSpin_, &QSpinBox::valueChanged, this, &MainWindow::onTimingChanged);
    connect(numSpin_, &QSpinBox::valueChanged, this, [this] {
        onTimingChanged();
        onPracticeChanged(); // chord lengths depend on bar length
    });
    connect(unitCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::onTimingChanged);
    connect(groupingEdit_, &QLineEdit::textChanged, this, &MainWindow::onTimingChanged);
    connect(swingSlider_, &QSlider::valueChanged, this, &MainWindow::onTimingChanged);
    connect(countInSpin_, &QSpinBox::valueChanged, this, &MainWindow::onTimingChanged);

    for (QSlider* s : {masterSlider_, chordsSlider_, bassSlider_, clickSlider_})
        connect(s, &QSlider::valueChanged, this, &MainWindow::onMixChanged);
    connect(compCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::onMixChanged);
    connect(bassCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::onMixChanged);
    connect(gapCheck_, &QCheckBox::toggled, this, &MainWindow::onMixChanged);
    connect(gapPlay_, &QSpinBox::valueChanged, this, &MainWindow::onMixChanged);
    connect(gapMute_, &QSpinBox::valueChanged, this, &MainWindow::onMixChanged);

    connect(trainerCheck_, &QCheckBox::toggled, this, &MainWindow::onTrainerChanged);
    for (QSpinBox* s : {trainerStep_, trainerEvery_, trainerMax_})
        connect(s, &QSpinBox::valueChanged, this, &MainWindow::onTrainerChanged);

    connect(targetCheck_, &QCheckBox::toggled, this, &MainWindow::refreshChordDisplay);
    connect(transposeCombo_, &QComboBox::currentIndexChanged, this, [this] {
        refreshChordDisplay();
        if (hasDeal_)
            dealLabel_->setText(describeDeal(dealt_, transpose(), sharps()));
    });
    connect(sharpsCheck_, &QCheckBox::toggled, this, [this] {
        for (int pc = 0; pc < 12; ++pc)
            keyCombo_->setItemText(pc, theory::noteName(pc, sharps()));
        refreshChordDisplay();
        if (hasDeal_)
            dealLabel_->setText(describeDeal(dealt_, transpose(), sharps()));
    });
}

// ---------------------------------------------------------------- settings plumbing

Mode MainWindow::currentMode() const
{
    return Mode(modeCombo_->currentData().toInt());
}

int MainWindow::transpose() const { return transposeCombo_->currentData().toInt(); }
bool MainWindow::sharps() const { return sharpsCheck_->isChecked(); }

PracticeSettings MainWindow::practiceFromUi() const
{
    PracticeSettings p;
    p.mode = currentMode();
    p.key = keyCombo_->currentData().toInt();
    p.quality = qualityCombo_->currentIndex();
    p.progression = progressionCombo_->currentData().toInt();
    p.customProgression = customEdit_->toPlainText();
    p.cycleInterval = intervalCombo_->currentData().toInt();
    p.barsPerChord = barsSpin_->value();
    for (int i = 0; i < randomQualities_->count(); ++i) {
        auto* item = randomQualities_->item(i);
        if (item->checkState() == Qt::Checked)
            p.randomQualities.push_back(theory::qualityIndex(item->data(Qt::UserRole).toString()));
    }
    return p;
}

TimingSettings MainWindow::timingFromUi() const
{
    TimingSettings t;
    t.bpm = bpmSpin_->value();
    t.beatsPerBar = numSpin_->value();
    t.beatUnit = unitCombo_->currentData().toInt();
    t.grouping = parseGrouping(groupingEdit_->text(), t.beatsPerBar);
    t.swing = swingSlider_->value() / 100.0;
    t.countInBars = countInSpin_->value();
    return t;
}

MixSettings MainWindow::mixFromUi() const
{
    MixSettings m;
    m.master = masterSlider_->value() / 100.0f;
    m.chords = chordsSlider_->value() / 100.0f;
    m.bass = bassSlider_->value() / 100.0f;
    m.click = clickSlider_->value() / 100.0f;
    m.comp = CompStyle(compCombo_->currentIndex());
    m.bassStyle = BassStyle(bassCombo_->currentIndex());
    m.gapEnabled = gapCheck_->isChecked();
    m.gapPlayBars = gapPlay_->value();
    m.gapMuteBars = gapMute_->value();
    return m;
}

TrainerSettings MainWindow::trainerFromUi() const
{
    TrainerSettings t;
    t.enabled = trainerCheck_->isChecked();
    t.step = trainerStep_->value();
    t.everyBars = trainerEvery_->value();
    t.maxBpm = trainerMax_->value();
    return t;
}

PracticeSettings MainWindow::effectivePractice() const
{
    if (currentMode() == Mode::DealersChoice && hasDeal_)
        return dealt_.practice;
    return practiceFromUi();
}

TimingSettings MainWindow::effectiveTiming() const
{
    TimingSettings t = timingFromUi();
    if (currentMode() == Mode::DealersChoice && hasDeal_) {
        t.bpm = liveBpm_ > 0 ? liveBpm_ : dealt_.bpm;
        t.beatsPerBar = dealt_.beatsPerBar;
        t.beatUnit = dealt_.beatUnit;
        t.grouping = dealt_.grouping;
    }
    return t;
}

void MainWindow::updateVisibility()
{
    const Mode m = currentMode();
    const bool chordMode = m == Mode::FixedChord || m == Mode::CycledChord;
    const bool progMode = m == Mode::FixedProgression || m == Mode::CycledProgression;
    const bool custom = progressionCombo_->currentData().toInt() == kCustomProgression;
    const bool dealer = m == Mode::DealersChoice;

    harmonyGroup_->setVisible(!dealer);
    dealerGroup_->setVisible(dealer);
    harmonyForm_->setRowVisible(keyCombo_, chordMode || (progMode && !custom));
    harmonyForm_->setRowVisible(qualityCombo_, chordMode);
    harmonyForm_->setRowVisible(progressionCombo_, progMode);
    harmonyForm_->setRowVisible(romansLabel_, progMode && !custom);
    harmonyForm_->setRowVisible(customEdit_, progMode && custom);
    harmonyForm_->setRowVisible(customError_, progMode && custom);
    harmonyForm_->setRowVisible(intervalCombo_, m == Mode::CycledChord || m == Mode::CycledProgression);
    harmonyForm_->setRowVisible(barsSpin_, chordMode || m == Mode::RandomChord);
    harmonyForm_->setRowVisible(randomQualities_, m == Mode::RandomChord);
    dealLabel_->setVisible(dealer && hasDeal_);
    dealButton_->setVisible(dealer);

    // In dealer's choice the dealer picks tempo and meter.
    for (QWidget* w : std::initializer_list<QWidget*>{bpmSpin_, bpmSlider_, numSpin_, unitCombo_, groupingEdit_})
        w->setEnabled(!dealer);

    if (!custom) {
        const auto& t = progressionTemplates().value(progressionCombo_->currentData().toInt());
        QStringList parts;
        double pos = 0.0;
        for (int i = 0; i < t.steps.size(); ++i) {
            pos += t.steps[i].bars;
            const bool barEnd = std::abs(pos - std::round(pos)) < 1e-6;
            parts << romanNumeral(t.steps[i].offset, t.steps[i].quality) + (barEnd && i + 1 < t.steps.size() ? "  |" : "");
        }
        romansLabel_->setText(parts.join("  "));
    }

    static const char* help[] = {
        "One chord that never changes. Explore it deeply.",
        "One chord quality whose root moves by a fixed interval.",
        "A progression that loops in one key.",
        "A progression that moves to a new key after each pass.",
        "Completely random chords from the qualities you allow.",
        "The dealer picks a mode, progression, key, meter and tempo for you.",
    };
    modeHelp_->setText(help[int(m)]);
}

void MainWindow::validateCustom()
{
    ParseResult r = parseProgression(customEdit_->toPlainText());
    if (r.error.isEmpty()) {
        double bars = 0;
        for (const auto& s : r.steps)
            bars += s.bars;
        customError_->setStyleSheet("color: #7fbf7f;");
        customError_->setText(QString("✓ %1 chords, %2 bars").arg(r.steps.size()).arg(bars));
    } else {
        customError_->setStyleSheet("color: #e05a47;");
        customError_->setText(r.error);
    }
}

void MainWindow::onPracticeChanged()
{
    if (loading_ || !playing_)
        return;
    engine_->synth()->setPractice(effectivePractice());
    statusBar()->showMessage("Harmony changes take effect at the next chord.", 2500);
}

void MainWindow::onTimingChanged()
{
    const int v = swingSlider_->value();
    swingLabel_->setText(v <= 50 ? "Straight" : QString("%1%").arg(v));
    const int bpb = numSpin_->value();
    if (!groupingEdit_->text().trimmed().isEmpty() && parseGrouping(groupingEdit_->text(), bpb).isEmpty())
        groupingEdit_->setStyleSheet("color: #e05a47;");
    else
        groupingEdit_->setStyleSheet("");
    if (loading_)
        return;
    if (currentMode() != Mode::DealersChoice)
        liveBpm_ = bpmSpin_->value();
    tempoLabel_->setText(QString("♩ = %1").arg(int(effectiveTiming().bpm)));
    engine_->synth()->setTiming(effectiveTiming());
    if (!playing_) {
        TimingSettings t = effectiveTiming();
        beatWidget_->reset(t.beatsPerBar, t.grouping.isEmpty() ? defaultGrouping(t.beatsPerBar, t.beatUnit) : t.grouping);
    }
}

void MainWindow::onMixChanged()
{
    if (!loading_)
        engine_->synth()->setMix(mixFromUi());
}

void MainWindow::onTrainerChanged()
{
    if (!loading_)
        engine_->synth()->setTrainer(trainerFromUi());
}

// ---------------------------------------------------------------- transport

void MainWindow::togglePlay()
{
    if (playing_)
        stopPlayback();
    else
        startPlayback();
}

void MainWindow::startPlayback()
{
    if (currentMode() == Mode::DealersChoice && !hasDeal_)
        deal();
    liveBpm_ = currentMode() == Mode::DealersChoice ? dealt_.bpm : bpmSpin_->value();
    playing_ = true;
    hasChord_ = false;
    upcoming_.clear();
    engine_->synth()->startPlayback(effectivePractice(), effectiveTiming(), mixFromUi(), trainerFromUi());
    sessionClock_.start();
    if (!dealClock_.isValid())
        dealClock_.start();
    playButton_->setText("■  Stop  (Space)");
    chordLabel_->setText("…");
    tempoLabel_->setText(QString("♩ = %1").arg(int(liveBpm_)));
}

void MainWindow::stopPlayback(const QString& reason)
{
    engine_->synth()->stopPlayback();
    playing_ = false;
    playButton_->setText("▶  Play  (Space)");
    const TimingSettings t = effectiveTiming();
    beatWidget_->reset(t.beatsPerBar, t.grouping.isEmpty() ? defaultGrouping(t.beatsPerBar, t.beatUnit) : t.grouping);
    barLabel_->setText(" ");
    if (!reason.isEmpty())
        statusBar()->showMessage(reason, 8000);
    // Trainer may have changed the tempo: reflect it so the next run continues from there.
    if (currentMode() != Mode::DealersChoice && liveBpm_ > 0 && int(liveBpm_) != bpmSpin_->value()) {
        bpmSpin_->setValue(int(liveBpm_));
    }
}

void MainWindow::deal()
{
    if (currentMode() != Mode::DealersChoice) {
        const QSignalBlocker block(modeCombo_);
        modeCombo_->setCurrentIndex(int(Mode::DealersChoice));
    }
    dealt_ = dealSession(rng_, dealMin_->value(), dealMax_->value());
    hasDeal_ = true;
    liveBpm_ = dealt_.bpm;
    dealClock_.restart();
    dealLabel_->setText(describeDeal(dealt_, transpose(), sharps()));
    updateVisibility();
    drawCard();
    tempoLabel_->setText(QString("♩ = %1").arg(dealt_.bpm));
    if (playing_) {
        // Restart so the new meter and tempo begin cleanly with a count-in.
        stopPlayback();
        startPlayback();
    } else {
        const TimingSettings t = effectiveTiming();
        beatWidget_->reset(t.beatsPerBar, t.grouping);
    }
}

void MainWindow::drawCard()
{
    const int n = int(std::size(kConstraintCards));
    cardLabel_->setText(QString::fromUtf8(kConstraintCards[rng_.bounded(n)]));
}

void MainWindow::onUiTick()
{
    if (!playing_)
        return;
    const qint64 secs = sessionClock_.elapsed() / 1000;
    elapsedLabel_->setText(QString("%1:%2").arg(secs / 60, 2, 10, QChar('0')).arg(secs % 60, 2, 10, QChar('0')));
    if (sessionMinutes_->value() > 0 && secs >= sessionMinutes_->value() * 60) {
        stopPlayback(QString("Session complete: %1 minutes. Nice work.").arg(sessionMinutes_->value()));
        return;
    }
    if (currentMode() == Mode::DealersChoice && redealMinutes_->value() > 0 &&
        dealClock_.elapsed() >= qint64(redealMinutes_->value()) * 60000) {
        deal();
    }
}

// ---------------------------------------------------------------- engine events

void MainWindow::onBeat(const EngineEvent& ev)
{
    if (!playing_)
        return;
    beatWidget_->setBeat(ev.beatsPerBar, ev.grouping, ev.beat, ev.countIn, ev.muted);
    beatsPerBar_ = ev.beatsPerBar;
    if (!ev.countIn) {
        ++beatsIntoChord_;
        updateNextLabel();
    }
    if (ev.countIn)
        barLabel_->setText(QString("Count-in  %1").arg(ev.beat + 1));
    else
        barLabel_->setText(ev.muted ? QString("Bar %1  ·  silent, keep going").arg(ev.bar + 1)
                                    : QString("Bar %1").arg(ev.bar + 1));
}

void MainWindow::onChordChanged(const EngineEvent& ev)
{
    if (!playing_)
        return;
    previewOnly_ = ev.preview;
    hasChord_ = !ev.preview;
    if (!ev.preview)
        current_ = ev.current;
    upcoming_ = ev.upcoming;
    beatsIntoChord_ = 0; // the chord change arrives just before its first beat
    if (!ev.generatorError.isEmpty())
        statusBar()->showMessage("Custom progression: " + ev.generatorError + " (playing a ii–V–I instead)", 5000);
    pickTarget();
    refreshChordDisplay();
}

void MainWindow::onTempo(double bpm)
{
    liveBpm_ = bpm;
    tempoLabel_->setText(QString("♩ = %1").arg(int(bpm)));
    statusBar()->showMessage(QString("Tempo up: %1 BPM").arg(int(bpm)), 2000);
}

void MainWindow::pickTarget()
{
    targetIndex_ = -1;
    if (!hasChord_)
        return;
    const QStringList labels = theory::qualities()[current_.chord.quality].degreeLabels;
    // Weighted towards guide tones; never the root.
    QVector<int> pool;
    for (int i = 1; i < labels.size(); ++i) {
        const int w = isGuideLabel(labels[i]) ? 3 : 1;
        for (int k = 0; k < w; ++k)
            pool.push_back(i);
    }
    if (!pool.isEmpty())
        targetIndex_ = pool[rng_.bounded(int(pool.size()))];
}

void MainWindow::updateNextLabel()
{
    // Progressions show what's coming in the progression strip, so they never get a "Next" line.
    // Elsewhere the next chord is only revealed during the last bar of the current one (or the count-in),
    // so you have to react rather than read ahead.
    const bool inProgression = !upcoming_.isEmpty() && !upcoming_.first().progression.isEmpty();
    const bool finalBar = previewOnly_ || (hasChord_ && beatsIntoChord_ > current_.beats - beatsPerBar_);
    if (upcoming_.isEmpty() || inProgression || !finalBar) {
        nextLabel_->setText(" ");
        return;
    }
    const QString name = theory::chordName(upcoming_.first().chord, transpose(), sharps()).toHtmlEscaped();
    nextLabel_->setText(QString("%1 <b style='color:#e6e6e6'>%2</b>").arg(previewOnly_ ? "First:" : "Next:", name));
}

void MainWindow::refreshChordDisplay()
{
    const int tr = transpose();
    const bool sh = sharps();

    updateNextLabel();

    if (!hasChord_) {
        chordLabel_->setText(playing_ ? "…" : "Ready");
        tonesLabel_->setText(" ");
        scalesLabel_->setText(" ");
        targetLabel_->setText(" ");
        contextLabel_->setText(playing_ ? "Count-in" : " ");
        progressionLabel_->hide();
        return;
    }

    const auto& q = theory::qualities()[current_.chord.quality];
    chordLabel_->setText(theory::chordName(current_.chord, tr, sh));

    QStringList ctx;
    if (current_.hasKey)
        ctx << QString("Key of %1").arg(theory::noteName(current_.keyRoot + tr, sh));
    ctx << current_.context;
    contextLabel_->setText(ctx.join("  ·  "));

    QStringList tones;
    for (int i = 0; i < q.intervals.size(); ++i) {
        const QString n = theory::spellChordTone(current_.chord.root + tr, q.intervals[i], q.degreeLabels[i], sh);
        tones << QString("<b>%1</b> <span style='color:#9aa0a8'>%2</span>").arg(n, q.degreeLabels[i]);
    }
    tonesLabel_->setText("Chord tones: &nbsp;" + tones.join(" &nbsp; "));

    QStringList scales;
    for (const auto& s : q.scales)
        scales << QString("%1 %2").arg(theory::noteName(current_.chord.root + tr, sh), s.name).toHtmlEscaped();
    scalesLabel_->setText("Scales: &nbsp;<b>" + scales.value(0) + "</b>" +
                          (scales.size() > 1 ? " &nbsp;·&nbsp; " + QStringList(scales.mid(1)).join(" &nbsp;·&nbsp; ") : ""));

    // Progression strip: Roman numerals (or chord names for custom progressions) with bar lines,
    // current chord highlighted.
    if (!current_.progression.isEmpty() && current_.step >= 0) {
        QStringList cells;
        double pos = 0.0;
        for (int i = 0; i < current_.progression.size(); ++i) {
            const ProgressionStep& s = current_.progression[i];
            QString text = current_.hasKey
                               ? romanNumeral(s.offset, s.quality)
                               : theory::chordName({theory::mod12(s.offset + current_.keyRoot), s.quality}, tr, sh);
            text = text.toHtmlEscaped();
            if (i == current_.step)
                text = QString("<span style='color:#ffffff; background:#4c9ae8; font-weight:bold;'>&nbsp;%1&nbsp;</span>").arg(text);
            const double end = pos + s.bars;
            // A bar line wherever this chord ends on a bar boundary.
            const bool barEnd = std::abs(end - std::round(end)) < 1e-6;
            cells << text + (barEnd && i + 1 < current_.progression.size() ? " &nbsp;<span style='color:#555b63'>|</span>" : "");
            pos = end;
        }
        progressionLabel_->setText(QString("<span style='font-size:13px; color:#9aa0a8'>%1</span><br>%2")
                                       .arg(current_.progressionName.toHtmlEscaped(), cells.join(" &nbsp;")));
        progressionLabel_->show();
    } else {
        progressionLabel_->hide();
    }

    if (targetCheck_->isChecked() && targetIndex_ > 0 && targetIndex_ < q.intervals.size()) {
        targetLabel_->setText(QString("Target: land on the <b style='color:#d93b9b'>%1</b> (%2) &nbsp;"
                                      "<span style='color:#9aa0a8'>on the change</span>")
                                  .arg(q.degreeLabels[targetIndex_], theory::spellChordTone(current_.chord.root + tr, q.intervals[targetIndex_], q.degreeLabels[targetIndex_], sh)));
    } else {
        targetLabel_->setText(" ");
    }
}

// ---------------------------------------------------------------- persistence

void MainWindow::loadSettings()
{
    loading_ = true;
    QSettings s;
    for (QWidget* w : findChildren<QWidget*>()) {
        const QString name = w->objectName();
        if (name.isEmpty() || name.startsWith("qt_") || !s.contains(name))
            continue;
        const QVariant v = s.value(name);
        const QSignalBlocker block(w);
        if (auto* c = qobject_cast<QComboBox*>(w)) {
            const int i = v.toInt();
            if (i >= 0 && i < c->count())
                c->setCurrentIndex(i);
        } else if (auto* sp = qobject_cast<QSpinBox*>(w)) {
            sp->setValue(v.toInt());
        } else if (auto* sl = qobject_cast<QSlider*>(w)) {
            sl->setValue(v.toInt());
        } else if (auto* cb = qobject_cast<QCheckBox*>(w)) {
            cb->setChecked(v.toBool());
        } else if (auto* le = qobject_cast<QLineEdit*>(w)) {
            le->setText(v.toString());
        } else if (auto* pe = qobject_cast<QPlainTextEdit*>(w)) {
            pe->setPlainText(v.toString());
        } else if (auto* lw = qobject_cast<QListWidget*>(w)) {
            const QStringList ids = v.toStringList();
            for (int i = 0; i < lw->count(); ++i)
                lw->item(i)->setCheckState(ids.contains(lw->item(i)->data(Qt::UserRole).toString()) ? Qt::Checked
                                                                                                      : Qt::Unchecked);
        }
    }
    bpmSlider_->setValue(bpmSpin_->value());
    for (int pc = 0; pc < 12; ++pc)
        keyCombo_->setItemText(pc, theory::noteName(pc, sharps()));
    if (s.contains("geometry"))
        restoreGeometry(s.value("geometry").toByteArray());
    loading_ = false;
    onTimingChanged();
    onMixChanged();
    onTrainerChanged();
}

void MainWindow::saveSettings() const
{
    QSettings s;
    for (QWidget* w : findChildren<QWidget*>()) {
        const QString name = w->objectName();
        if (name.isEmpty() || name.startsWith("qt_"))
            continue;
        if (auto* c = qobject_cast<QComboBox*>(w)) {
            s.setValue(name, c->currentIndex());
        } else if (auto* sp = qobject_cast<QSpinBox*>(w)) {
            s.setValue(name, sp->value());
        } else if (auto* sl = qobject_cast<QSlider*>(w)) {
            s.setValue(name, sl->value());
        } else if (auto* cb = qobject_cast<QCheckBox*>(w)) {
            s.setValue(name, cb->isChecked());
        } else if (auto* le = qobject_cast<QLineEdit*>(w)) {
            s.setValue(name, le->text());
        } else if (auto* pe = qobject_cast<QPlainTextEdit*>(w)) {
            s.setValue(name, pe->toPlainText());
        } else if (auto* lw = qobject_cast<QListWidget*>(w)) {
            QStringList ids;
            for (int i = 0; i < lw->count(); ++i)
                if (lw->item(i)->checkState() == Qt::Checked)
                    ids << lw->item(i)->data(Qt::UserRole).toString();
            s.setValue(name, ids);
        }
    }
    s.setValue("geometry", saveGeometry());
}
