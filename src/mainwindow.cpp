#include "mainwindow.h"

#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QTextBrowser>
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

struct ModeInfo {
    Mode mode;
    const char* blurb;
    const char* tooltip;
};
// Order matches the Mode enum.
const ModeInfo kModeInfo[] = {
    {Mode::FixedChord, "One chord. Go deep.",
     "A single chord that never changes. Great for learning a scale or sound inside out."},
    {Mode::CycledChord, "One chord, moving keys",
     "The same type of chord, moving to a new root every few bars, e.g. round the circle of 4ths."},
    {Mode::FixedProgression, "Loop a progression",
     "A chord progression (ii–V–I, blues, rhythm changes…) repeating in one key."},
    {Mode::CycledProgression, "Progression, all keys",
     "A progression that moves to a new key after each time through. Builds fluency in every key."},
    {Mode::RandomChord, "Anything can happen",
     "Random chords from the types you allow. Trains quick reactions and your ears."},
    {Mode::DealersChoice, "Surprise me",
     "The app picks the mode, progression, key, time signature and tempo, often in odd meters like 5/8 or 7/8."},
};

struct PresetInfo {
    const char* name;
    const char* description;
};
// Applied in MainWindow::applyPreset(); order matters.
const PresetInfo kPresets[] = {
    {"Beginner: slow ii–V–I in C", "A gentle start: the most common jazz progression at 80 BPM with held chords."},
    {"ii–V–I through all 12 keys", "Swung ii–V–Is moving round the circle of 4ths with walking bass."},
    {"Jazz blues in F", "The 12-bar jazz blues, swung, with Charleston comping and walking bass."},
    {"Modal vamp (D Dorian)", "One minor chord for as long as you like. Focus on sound and phrasing."},
    {"Odd-meter workout (7/8)", "A Dorian vamp in 7/8 grouped 2+2+3, to get the feel into your body."},
    {"Random chord reflexes", "Random major 7, minor 7, dominant 7 and half-diminished chords every 2 bars."},
    {"Tempo builder", "ii–V–Is from 80 BPM, getting 4 BPM faster every 8 bars."},
    {"Internal time (gap trainer)", "The band drops out for 2 bars out of every 4. Keep the time going yourself."},
};

const char* const kHelpHtml = R"(
<h2>Welcome to Improv Toolkit</h2>
<p>A practice partner for improvising on any instrument. It plays chords, bass and a click,
shows you what's happening, and gives you things to aim for.</p>

<h3>Getting started</h3>
<ol>
<li>Pick a <b>Quick start</b> preset, or choose a <b>practice mode</b>.</li>
<li>Press <b>Play</b> (or <b>Space</b>). There's a one-bar count-in.</li>
<li>Improvise! Watch the big chord name, aim for the <b>target note</b>, and try the <b>constraint card</b>.</li>
</ol>

<h3>Practice modes</h3>
<ul>
<li><b>Fixed chord</b>: one chord that never changes.</li>
<li><b>Cycled chord</b>: one chord type whose root moves by an interval you choose.</li>
<li><b>Fixed progression</b>: a progression looping in one key. Pick one or type your own (e.g. <code>Dm7 G7 | Cmaj7 |</code>).</li>
<li><b>Cycled progression</b>: the progression moves to a new key every time round.</li>
<li><b>Random chords</b>: random chords from the types you tick.</li>
<li><b>Dealer's choice</b>: everything is chosen for you. Press <b>D</b> to deal again.</li>
</ul>

<h3>The main screen</h3>
<ul>
<li><b>Progression strip</b>: the whole progression in Roman numerals (ii = 2nd chord of the key, V = 5th…), with the current chord highlighted.</li>
<li><b>Next</b>: in non-progression modes, the next chord appears during the last bar so you can get ready.</li>
<li><b>Beat dots</b>: where you are in the bar. Bigger dots are accents. Orange means count-in, hollow means the gap trainer has gone silent.</li>
<li><b>Chord tones</b>: the notes of the chord and their numbers. <b>Scales</b>: scales that fit, best first.</li>
<li><b>Target</b>: a chord tone to land on right as the chord arrives.</li>
</ul>

<h3>Trainers</h3>
<ul>
<li><b>Tempo ramp</b>: speeds up gradually as you play.</li>
<li><b>Gap trainer</b>: the music drops out for a few bars. Keep playing and see if you're still in time when it comes back.</li>
<li><b>Stop after</b>: a practice timer.</li>
</ul>

<h3>A few terms</h3>
<ul>
<li><b>Comping</b>: how the chords are played behind you.</li>
<li><b>Guide tones</b>: the 3rd and 7th of a chord. They define its sound, so they make great targets.</li>
<li><b>Swing</b>: delaying the off-beat eighth notes to get the jazz lilt.</li>
<li><b>Grouping</b>: how beats in odd meters are bunched, e.g. 7/8 as 2+2+3.</li>
<li><b>Transposing instruments</b>: under <i>Display</i>, show chords in your written key (B♭, E♭ or F instruments).</li>
</ul>

<h3>Keyboard shortcuts</h3>
<table cellpadding="3">
<tr><td><b>Space</b></td><td>Play / stop</td></tr>
<tr><td><b>D</b></td><td>Dealer's choice: deal a new setup</td></tr>
<tr><td><b>C</b></td><td>New constraint card</td></tr>
<tr><td><b>T</b></td><td>Tap tempo</td></tr>
<tr><td><b>+ / −</b></td><td>Tempo up / down</td></tr>
<tr><td><b>F1</b></td><td>This help</td></tr>
</table>
<p>Hover over any control for a short explanation. Your settings are remembered between sessions.</p>
)";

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
    scroll->setMinimumWidth(410);
    splitter->addWidget(scroll);
    splitter->addWidget(buildDisplay());
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({430, 850});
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
    addShortcut(QKeySequence(Qt::Key_T), &MainWindow::tapTempo);
    addShortcut(QKeySequence(Qt::Key_F1), &MainWindow::showHelp);

    loadSettings();
    connectControls();
    updateVisibility();
    validateCustom();
    beatWidget_->reset(numSpin_->value(), defaultGrouping(numSpin_->value(), unitCombo_->currentData().toInt()));
    tempoLabel_->setText(QString("♩ = %1").arg(bpmSpin_->value()));
    drawCard();
    resize(1280, 840);

    // Show the help once, on the very first launch.
    QSettings settings;
    if (!settings.value("seenHelp", false).toBool()) {
        settings.setValue("seenHelp", true);
        QTimer::singleShot(300, this, &MainWindow::showHelp);
    }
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

    auto* quickBox = new QGroupBox("Quick start");
    auto* quickLayout = new QVBoxLayout(quickBox);
    presetCombo_ = new QComboBox;
    presetCombo_->addItem("Choose a preset…");
    for (const auto& p : kPresets) {
        presetCombo_->addItem(QString::fromUtf8(p.name));
        presetCombo_->setItemData(presetCombo_->count() - 1, QString::fromUtf8(p.description), Qt::ToolTipRole);
    }
    presetCombo_->setToolTip("Ready-made practice setups. Choosing one sets the controls below; tweak from there.");
    quickLayout->addWidget(presetCombo_);
    v->addWidget(quickBox);

    auto* modeBox = new QGroupBox("Practice mode");
    auto* modeGrid = new QGridLayout(modeBox);
    modeGrid->setSpacing(6);
    // The (hidden) combo box holds the selected mode so settings persistence stays generic;
    // the buttons are the visible control.
    modeCombo_ = new QComboBox(modeBox);
    modeCombo_->setObjectName("mode");
    modeCombo_->hide();
    modeButtons_ = new QButtonGroup(this);
    modeButtons_->setExclusive(true);
    for (int i = 0; i < int(std::size(kModeInfo)); ++i) {
        const auto& info = kModeInfo[i];
        modeCombo_->addItem(modeName(info.mode), int(info.mode));
        auto* b = new QPushButton(QString("%1\n%2").arg(modeName(info.mode), QString::fromUtf8(info.blurb)));
        b->setCheckable(true);
        b->setFocusPolicy(Qt::NoFocus);
        b->setToolTip(QString::fromUtf8(info.tooltip));
        b->setMinimumHeight(54);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setStyleSheet("QPushButton { text-align: left; padding: 6px 10px; border-radius: 6px;"
                         "  background: #32363c; border: 1px solid #40454d; }"
                         "QPushButton:hover { border-color: #4c9ae8; }"
                         "QPushButton:checked { background: #4c9ae8; color: white; border-color: #6fb0f0; }");
        modeButtons_->addButton(b, int(info.mode));
        modeGrid->addWidget(b, i / 2, i % 2);
    }
    modeCombo_->setCurrentIndex(int(Mode::FixedProgression));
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
    keyCombo_->setToolTip("The key of the progression, or the root of the chord.");
    harmonyForm_->addRow("Key / root", keyCombo_);

    qualityCombo_ = new QComboBox;
    qualityCombo_->setObjectName("quality");
    for (const auto& q : theory::qualities())
        qualityCombo_->addItem(QString("%1  (%2)").arg(q.displayName, q.symbol.isEmpty() ? "maj" : q.symbol));
    qualityCombo_->setCurrentIndex(theory::qualityIndex("m7"));
    qualityCombo_->setToolTip("The type of chord: major 7, minor 7, dominant 7 and so on.\nEach comes with suggested scales on the main screen.");
    harmonyForm_->addRow("Chord quality", qualityCombo_);

    progressionCombo_ = new QComboBox;
    progressionCombo_->setObjectName("progression");
    for (int i = 0; i < progressionTemplates().size(); ++i)
        progressionCombo_->addItem(progressionTemplates()[i].name, i);
    progressionCombo_->addItem("Custom…", kCustomProgression);
    for (int i = 0; i < progressionTemplates().size(); ++i)
        progressionCombo_->setItemData(i, progressionTemplates()[i].romans, Qt::ToolTipRole);
    progressionCombo_->setItemData(progressionCombo_->count() - 1, "Type your own chords.", Qt::ToolTipRole);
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
    intervalCombo_->setToolTip("How far the key (or chord) moves each time round.\nUp a 4th (the circle of 4ths) is the classic way to get through all 12 keys.");
    harmonyForm_->addRow("Cycle by", intervalCombo_);

    barsSpin_ = makeSpin(1, 16, 2, "barsPerChord", " bar(s)");
    barsSpin_->setToolTip("How long each chord lasts before the next one.");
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
    randomQualities_->setToolTip("Tick the chord types random mode may use. Start with a few and add more as you get comfortable.");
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
    dealMin_->setToolTip("Slowest tempo the dealer may pick (in quarter notes).");
    dealMax_->setToolTip("Fastest tempo the dealer may pick (in quarter notes).");
    f->addRow("Tempo range (♩)", range);
    redealMinutes_ = makeSpin(0, 60, 0, "redealMinutes", " min");
    redealMinutes_->setSpecialValueText("Never");
    redealMinutes_->setToolTip("Automatically deal a new setup every few minutes while you play.");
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
    tapButton_ = new QPushButton("Tap");
    tapButton_->setFocusPolicy(Qt::NoFocus);
    tapButton_->setToolTip("Click in time (or press T) a few times to set the tempo.");
    tapButton_->setFixedWidth(48);
    connect(tapButton_, &QPushButton::clicked, this, &MainWindow::tapTempo);
    bpmRow->addWidget(bpmSpin_);
    bpmRow->addWidget(bpmSlider_, 1);
    bpmRow->addWidget(tapButton_);
    bpmSpin_->setToolTip("Beats per minute. In x/8 time this counts eighth notes. Shortcut: + / −");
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
    numSpin_->setToolTip("Beats in each bar (the top number of the time signature).");
    unitCombo_->setToolTip("Which note gets the beat (the bottom number): 4 = quarter notes, 8 = eighth notes.");
    f->addRow("Time signature", meterRow);

    groupingEdit_ = new QLineEdit;
    groupingEdit_->setObjectName("grouping");
    groupingEdit_->setPlaceholderText("auto (e.g. 3+2+2)");
    groupingEdit_->setToolTip("How the beats in a bar are grouped, which sets where the click accents fall.\n"
                              "For 7/8, \"2+2+3\" and \"3+2+2\" feel very different. Leave empty for a sensible default.");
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
    swingSlider_->setToolTip("How much the off-beat eighth notes are delayed.\n"
                             "Straight = even eighths (rock, Latin, pop). About 60–67% = typical jazz swing.");
    f->addRow("Swing", swingRow);

    countInSpin_ = makeSpin(0, 4, 1, "countIn", " bar(s)");
    countInSpin_->setSpecialValueText("None");
    countInSpin_->setToolTip("Clicks before the music starts, so you can come in on time.");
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
    auto addVolume = [f](const QString& label, QSlider* slider) {
        auto* row = new QHBoxLayout;
        auto* value = new QLabel;
        value->setMinimumWidth(40);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        auto show = [slider, value] { value->setText(slider->value() == 0 ? "Off" : QString("%1%").arg(slider->value())); };
        QObject::connect(slider, &QSlider::valueChanged, value, show);
        show();
        row->addWidget(slider, 1);
        row->addWidget(value);
        f->addRow(label, row);
    };
    addVolume("Master", masterSlider_);
    addVolume("Chords", chordsSlider_);
    addVolume("Bass", bassSlider_);
    addVolume("Click", clickSlider_);
    clickSlider_->setToolTip("Metronome volume. The count-in is always audible, even at zero.");

    compCombo_ = new QComboBox;
    compCombo_->setObjectName("comp");
    compCombo_->addItems({"Sustained", "Quarter notes", "Charleston", "Random comping", "Off"});
    const char* compTips[] = {
        "Holds each chord: the calmest backing, easiest for hearing the harmony.",
        "Plays the chord on every beat, like a strumming guitar.",
        "The classic jazz rhythm: on beat 1 and the \"and\" of 2.",
        "Unpredictable jazz-style hits, like a real pianist reacting to you.",
        "No chords. Just bass and click, so you have to hear the harmony yourself.",
    };
    for (int i = 0; i < compCombo_->count(); ++i)
        compCombo_->setItemData(i, QString::fromUtf8(compTips[i]), Qt::ToolTipRole);
    compCombo_->setToolTip("\"Comping\" = how the chords are played behind you (from \"accompanying\").");
    f->addRow("Comping", compCombo_);
    bassCombo_ = new QComboBox;
    bassCombo_->setObjectName("bassStyle");
    bassCombo_->addItems({"Root", "Root & 5th", "Walking", "Off"});
    const char* bassTips[] = {
        "Plays the root of each chord once per bar.",
        "Alternates between the root and the 5th, following the beat grouping in odd meters.",
        "A walking jazz bass line: a note every beat, leading into each new chord by a half step.",
        "No bass.",
    };
    for (int i = 0; i < bassCombo_->count(); ++i)
        bassCombo_->setItemData(i, QString::fromUtf8(bassTips[i]), Qt::ToolTipRole);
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
    trainerStep_->setToolTip("How much faster each step gets.");
    trainerEvery_->setToolTip("How often the tempo goes up.");
    trainerMax_->setToolTip("The tempo stops rising here.");
    f->addRow("", trainerMax_);

    gapCheck_ = new QCheckBox("Gap trainer");
    gapCheck_->setObjectName("gap");
    gapCheck_->setToolTip("Mutes everything for a few bars. Keep playing and see if you land back in time.");
    auto* gr = new QHBoxLayout;
    gapPlay_ = makeSpin(1, 16, 3, "gapPlay", " on");
    gapMute_ = makeSpin(1, 16, 1, "gapMute", " off");
    gr->addWidget(gapPlay_);
    gr->addWidget(gapMute_);
    gapPlay_->setToolTip("Bars with music.");
    gapMute_->setToolTip("Bars of silence. Keep playing through them!");
    f->addRow(gapCheck_, gr);

    targetCheck_ = new QCheckBox("Show a target note for each chord");
    targetCheck_->setObjectName("targets");
    targetCheck_->setChecked(true);
    targetCheck_->setToolTip("Suggests a note to land on as each new chord arrives, usually the 3rd or 7th.\nThe 3rd and 7th are the \"guide tones\": they define the sound of a chord most clearly.");
    f->addRow(targetCheck_);

    sessionMinutes_ = makeSpin(0, 180, 0, "sessionMinutes", " min");
    sessionMinutes_->setSpecialValueText("No limit");
    sessionMinutes_->setToolTip("Stops playback automatically after this long. Handy for timed practice.");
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
    sharpsCheck_->setToolTip("Show black-key notes as sharps (C♯, F♯) instead of flats (D♭, G♭).");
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
    auto* helpButton = new QPushButton("?  Help");
    helpButton->setFocusPolicy(Qt::NoFocus);
    helpButton->setMinimumHeight(44);
    helpButton->setToolTip("How everything works, and keyboard shortcuts (F1)");
    connect(helpButton, &QPushButton::clicked, this, &MainWindow::showHelp);
    transport->addWidget(helpButton);
    transport->addSpacing(16);
    transport->addWidget(tempoLabel_);
    transport->addSpacing(16);
    transport->addWidget(elapsedLabel_);
    v->addLayout(transport);
    return w;
}

void MainWindow::connectControls()
{
    connect(modeButtons_, &QButtonGroup::idClicked, modeCombo_, &QComboBox::setCurrentIndex);
    connect(presetCombo_, &QComboBox::activated, this, [this](int index) {
        if (index > 0)
            applyPreset(index - 1);
        const QSignalBlocker block(presetCombo_);
        presetCombo_->setCurrentIndex(0);
    });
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
    for (QWidget* w : std::initializer_list<QWidget*>{bpmSpin_, bpmSlider_, tapButton_, numSpin_, unitCombo_, groupingEdit_})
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

    if (auto* b = modeButtons_->button(int(m)))
        b->setChecked(true);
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

void MainWindow::applyPreset(int index)
{
    if (index < 0 || index >= int(std::size(kPresets)))
        return;

    auto setMode = [this](Mode m) { modeCombo_->setCurrentIndex(int(m)); };
    auto setProgression = [this](const QString& name) {
        const int i = progressionCombo_->findText(name);
        if (i >= 0)
            progressionCombo_->setCurrentIndex(i);
    };
    auto setInterval = [this](int semitones) { intervalCombo_->setCurrentIndex(intervalCombo_->findData(semitones)); };
    auto setMeter = [this](int beats, int unit, const QString& grouping) {
        numSpin_->setValue(beats);
        unitCombo_->setCurrentIndex(unitCombo_->findData(unit));
        groupingEdit_->setText(grouping);
    };
    auto setBacking = [this](CompStyle comp, BassStyle bass, int swingPercent) {
        compCombo_->setCurrentIndex(int(comp));
        bassCombo_->setCurrentIndex(int(bass));
        swingSlider_->setValue(swingPercent);
    };

    // Every preset starts from the same neutral trainer settings so leftovers don't surprise anyone.
    trainerCheck_->setChecked(false);
    gapCheck_->setChecked(false);
    countInSpin_->setValue(qMax(1, countInSpin_->value()));
    setMeter(4, 4, "");

    switch (index) {
    case 0: // Beginner ii–V–I
        setMode(Mode::FixedProgression);
        setProgression("Major ii–V–I");
        keyCombo_->setCurrentIndex(0);
        bpmSpin_->setValue(80);
        setBacking(CompStyle::Sustain, BassStyle::Root, 50);
        targetCheck_->setChecked(true);
        break;
    case 1: // ii–V–I all keys
        setMode(Mode::CycledProgression);
        setProgression("Major ii–V–I");
        keyCombo_->setCurrentIndex(0);
        setInterval(5);
        bpmSpin_->setValue(120);
        setBacking(CompStyle::Charleston, BassStyle::Walking, 62);
        break;
    case 2: // Jazz blues in F
        setMode(Mode::FixedProgression);
        setProgression("12-bar jazz blues");
        keyCombo_->setCurrentIndex(5);
        bpmSpin_->setValue(140);
        setBacking(CompStyle::Charleston, BassStyle::Walking, 62);
        break;
    case 3: // Modal vamp
        setMode(Mode::FixedChord);
        keyCombo_->setCurrentIndex(2);
        qualityCombo_->setCurrentIndex(theory::qualityIndex("m7"));
        barsSpin_->setValue(4);
        bpmSpin_->setValue(100);
        setBacking(CompStyle::Sustain, BassStyle::RootFifth, 50);
        break;
    case 4: // Odd meter 7/8
        setMode(Mode::FixedProgression);
        setProgression("Dorian vamp");
        keyCombo_->setCurrentIndex(2);
        setMeter(7, 8, "2+2+3");
        bpmSpin_->setValue(220);
        setBacking(CompStyle::Quarters, BassStyle::RootFifth, 50);
        break;
    case 5: { // Random chord reflexes
        setMode(Mode::RandomChord);
        barsSpin_->setValue(2);
        const QStringList ids{"maj7", "m7", "7", "m7b5"};
        {
            const QSignalBlocker block(randomQualities_); // one update instead of one per item
            for (int i = 0; i < randomQualities_->count(); ++i) {
                auto* item = randomQualities_->item(i);
                item->setCheckState(ids.contains(item->data(Qt::UserRole).toString()) ? Qt::Checked : Qt::Unchecked);
            }
        }
        onPracticeChanged();
        bpmSpin_->setValue(100);
        setBacking(CompStyle::Sustain, BassStyle::Root, 50);
        break;
    }
    case 6: // Tempo builder
        setMode(Mode::CycledProgression);
        setProgression("Major ii–V–I");
        keyCombo_->setCurrentIndex(0);
        setInterval(5);
        bpmSpin_->setValue(80);
        setBacking(CompStyle::Charleston, BassStyle::Walking, 62);
        trainerStep_->setValue(4);
        trainerEvery_->setValue(8);
        trainerMax_->setValue(200);
        trainerCheck_->setChecked(true);
        break;
    case 7: // Gap trainer
        setMode(Mode::FixedProgression);
        setProgression("Turnaround I–vi–ii–V");
        keyCombo_->setCurrentIndex(0);
        bpmSpin_->setValue(100);
        setBacking(CompStyle::Charleston, BassStyle::Walking, 60);
        gapPlay_->setValue(2);
        gapMute_->setValue(2);
        gapCheck_->setChecked(true);
        break;
    }
    statusBar()->showMessage(QString("Preset loaded: %1. Press Space to play.").arg(QString::fromUtf8(kPresets[index].name)), 5000);
}

void MainWindow::tapTempo()
{
    if (currentMode() == Mode::DealersChoice)
        return; // the dealer owns the tempo
    if (!tapClock_.isValid())
        tapClock_.start();
    const qint64 now = tapClock_.elapsed();
    if (!tapTimes_.isEmpty() && now - tapTimes_.last() > 2000)
        tapTimes_.clear(); // a long pause starts a new measurement
    tapTimes_.push_back(now);
    while (tapTimes_.size() > 6)
        tapTimes_.removeFirst();
    if (tapTimes_.size() < 2) {
        statusBar()->showMessage("Keep tapping…", 1500);
        return;
    }
    const double avgMs = double(tapTimes_.last() - tapTimes_.first()) / (tapTimes_.size() - 1);
    if (avgMs > 0)
        bpmSpin_->setValue(int(std::lround(60000.0 / avgMs)));
}

void MainWindow::showHelp()
{
    if (!helpDialog_) {
        helpDialog_ = new QDialog(this);
        helpDialog_->setWindowTitle("Improv Toolkit: Help");
        auto* layout = new QVBoxLayout(helpDialog_);
        auto* browser = new QTextBrowser;
        browser->setHtml(QString::fromUtf8(kHelpHtml));
        browser->setOpenExternalLinks(false);
        layout->addWidget(browser);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, helpDialog_, &QDialog::close);
        layout->addWidget(buttons);
        helpDialog_->resize(680, 720);
    }
    helpDialog_->show(); // non-modal: you can keep it open while practising
    helpDialog_->raise();
    helpDialog_->activateWindow();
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
