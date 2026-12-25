/* SPDX-License-Identifier: Apache-2.0 */
/* The Chart tab: see chart_tab.h. */
#include "ui/chart_tab.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QInputDialog>
#include <QProgressDialog>
#include <QThread>
#include <QThreadPool>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTime>
#include <QDoubleValidator>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMetaMethod>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "ui/chart_widget.h"
#include "ui/elided_combo.h"
#include "ui/elided_label.h"
#include "ui/event_log.h"
#include "ui/math_line_dialog.h"
#include "ui/recording_window.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace {

constexpr int PERF_LOG_MS = 500; /* the timing aid: a line this often (EVRE_PERF_LOG) */
/* the plot's least height in the Android proof's Chart only (ui_helpers.h): a phone in landscape is 412 px high */
constexpr int CHART_ONLY_MIN_H = 180;

/* the shortest Window that can be typed; shorter views are only reached with the wheel */
constexpr double MIN_TYPED_WINDOW = 1e-5; /* 10 us: a fast line's single records */
/* the measurements while the cursors move: at most this often (ChartTab::measureSoon) */
constexpr int MEASURE_FOLLOW_MS = 100;

/* a measurement as the table shows it: a few significant digits, "—" for none */
QString measureText(double value) {
	if (!std::isfinite(value)) return QStringLiteral("—");
	const double size = std::fabs(value);
	if (size == 0) return QStringLiteral("0");
	if (size >= 1e6 || size < 1e-3) return QString::number(value, 'g', 5);
	return QString::number(value, 'f', size >= 1000 ? 1 : size >= 100 ? 2 : size >= 1 ? 3 : 4);
}

/* the unit of the area under a line of `unit` over seconds, and over hours */
QString areaUnit(const QString &unit, bool hours) {
	if (unit == QLatin1String("W")) return hours ? QStringLiteral("Wh") : QStringLiteral("J");
	if (unit == QLatin1String("A")) return hours ? QStringLiteral("Ah") : QStringLiteral("A·s");
	if (unit == QLatin1String("mA")) return hours ? QStringLiteral("mAh") : QStringLiteral("mA·s");
	if (unit.isEmpty()) return hours ? QStringLiteral("h") : QStringLiteral("s"); /* a plain number times a time: a time */
	return unit + (hours ? QStringLiteral("·h") : QStringLiteral("·s"));
}

/* a fast channel as a formula over it reads it: its name, type and scale */
QString channelText(const StreamChannel &channel) {
	return QStringLiteral("%1 %2 x %3 + %4").arg(channel.name, typeName(channel.type),
			QString::number(channel.scale, 'g', 17), QString::number(channel.offset, 'g', 17));
}

/* the measurement columns' keys, as saved (chart/measureColumns: the hidden ones), in ChartTab::MeasureColumn order */
const char *const MEASURE_KEYS[ChartTab::MEASURE_COLUMNS] = { "line", "atA", "atB", "diff", "min", "max", "mean", "rms",
	"std", "p2p", "area", "areaHours", "total" };

/* this computer's memory, MB; 0: not known */
qint64 physicalMemoryMB() {
#ifdef Q_OS_WIN
	MEMORYSTATUSEX status;
	status.dwLength = sizeof(status);
	return GlobalMemoryStatusEx(&status) ? qint64(status.ullTotalPhys / (1024 * 1024)) : 0;
#else
	const long pages = sysconf(_SC_PHYS_PAGES), pageSize = sysconf(_SC_PAGE_SIZE);
	return pages > 0 && pageSize > 0 ? qint64(pages) * pageSize / (1024 * 1024) : 0;
#endif
}

/* the memory free now, MB (what can be taken without paging others' to disk); -1: not known */
qint64 availableMemoryMB() {
#ifdef Q_OS_WIN
	MEMORYSTATUSEX status;
	status.dwLength = sizeof(status);
	return GlobalMemoryStatusEx(&status) ? qint64(status.ullAvailPhys / (1024 * 1024)) : -1;
#else
	QFile file(QStringLiteral("/proc/meminfo"));
	if (!file.open(QIODevice::ReadOnly)) return -1;
	for (QByteArray line = file.readLine(); !line.isEmpty(); line = file.readLine())
		if (line.startsWith("MemAvailable:")) { /* "MemAvailable:   12345678 kB" */
			bool ok = false;
			const qint64 kilobytes = line.mid(13).trimmed().split(' ').value(0).toLongLong(&ok);
			return ok ? kilobytes / 1024 : -1;
		}
	return -1;
#endif
}

/* "512 MB", "2.1 GB": one piece ("MB 512" in Arabic without it) */
QString megabytesText(qint64 megabytes) {
	return ltrPiece(megabytes < 1024 ? QStringLiteral("%1 MB").arg(std::max<qint64>(megabytes, 0))
					 : QStringLiteral("%1 GB").arg(megabytes / 1024.0, 0, 'f', 1));
}

/* the most the chart's samples may take: three quarters of this computer's memory (16 GB when not known) */
int maxRamMB() {
	const qint64 physical = physicalMemoryMB();
	return int(std::clamp<qint64>(physical > 0 ? physical * 3 / 4 : 16384, ChartView::MIN_RAM_MB, 1 << 20));
}

/* 2048 -> "2 GB", 1536 -> "1536 MB": one piece (ltrPiece), so the RAM list does not read "MB 1536" in Arabic */
QString ramText(int megabytes) {
	return ltrPiece(megabytes % 1024 == 0 ? QStringLiteral("%1 GB").arg(megabytes / 1024)
										  : QStringLiteral("%1 MB").arg(megabytes));
}

/* "3000", "3000 MB", "3 GB", "1.5 GB" -> MB; 0: not a size (ltrPiece's isolates passed over) */
int parseRam(const QString &text) {
	static const QRegularExpression size(QStringLiteral("^\\s*([0-9]+(?:\\.[0-9]+)?)\\s*(mb|gb|m|g)?\\s*$"),
			QRegularExpression::CaseInsensitiveOption);
	QString plain = text;
	plain.remove(QChar(0x2066)).remove(QChar(0x2069));
	const QRegularExpressionMatch m = size.match(plain);
	if (!m.hasMatch()) return 0;
	const double value = m.captured(1).toDouble();
	const bool gigabytes = m.captured(2).startsWith(QLatin1Char('g'), Qt::CaseInsensitive);
	return int(std::llround(gigabytes ? value * 1024 : value));
}

/* A length box's text as the Studio sets it, its current item the preset of that text (or none). An editable box left
 * with a text that names an item other than its current one emits activated by itself (Qt's own, at the focus out):
 * a window changed past the box (a span shown) was put back to the box's old length when a menu took the focus */
void showLength(QComboBox *box, const QString &text) {
	const QSignalBlocker quiet(box);
	box->setCurrentIndex(box->findText(text));
	box->setEditText(text);
}

/* a box for Window or Memory: the presets, or any length typed */
QComboBox *lengthBox(const QList<double> &presets) {
	auto *box = new QComboBox;
	box->setEditable(true);
	box->setInsertPolicy(QComboBox::NoInsert);
	for (double seconds : presets) box->addItem(secondsText(seconds), seconds);
	box->setMinimumWidth(96);
	return box;
}

/* The trigger's row: one line while the room holds all its controls and some of the state, else two lines (the line,
 * edge, level, Find level and mode on the first; the hold-off, position, Arm / Force, Off and the state on the
 * second), so no control is hidden or squeezed and the main window's narrowest stays 1280 px in every language and
 * with every font (a single line asked 1332 px on Linux's fonts, 1367 in Arabic). Both parts are nested layouts of
 * this one widget, so the controls keep one parent whichever line they are on */
class TriggerRow : public QWidget {
public:
	/* the least room the state is given beside the controls before the row takes two lines */
	static constexpr int STATE_ROOM = 160;

	TriggerRow() {
		auto *lines = new QVBoxLayout(this);
		lines->setContentsMargins(0, 0, 0, 0);
		lines->setSpacing(6);
		first_ = new QHBoxLayout;
		second_ = new QHBoxLayout;
		early_ = new QHBoxLayout;
		tail_ = new QHBoxLayout;
		for (QHBoxLayout *line : { first_, second_, early_, tail_ }) {
			line->setContentsMargins(0, 0, 0, 0);
			line->setSpacing(6);
		}
		lines->addLayout(first_);
		lines->addLayout(second_); /* empty on one line: no room taken, no spacing */
		first_->addLayout(early_);
		first_->insertLayout(1, tail_, 1);
		first_->addStretch(); /* two lines: the first ends where its controls do */
	}
	QHBoxLayout *early() const { return early_; }
	QHBoxLayout *tail() const { return tail_; }
	/* as narrow as the wider of the two lines: the window may be that narrow, and the row then takes two */
	QSize minimumSizeHint() const override {
		QSize size = QWidget::minimumSizeHint();
		size.setWidth(std::max(early_->minimumSize().width(), tail_->minimumSize().width()));
		return size;
	}

protected:
	/* a control shown or hidden (Arm / Force by the mode) changes what one line needs */
	bool event(QEvent *event) override {
		if (event->type() == QEvent::LayoutRequest) arrange();
		return QWidget::event(event);
	}
	void resizeEvent(QResizeEvent *event) override {
		arrange();
		QWidget::resizeEvent(event);
	}

private:
	void arrange() {
		/* the tail's hidden controls counted as shown, so Force / Arm coming and going with the mode's state never moves
		 * the row between one line and two (the chart's height would jump with it) */
		int oneLine = early_->sizeHint().width() + first_->spacing() + tail_->sizeHint().width() + STATE_ROOM;
		for (int i = 0; i < tail_->count(); i++)
			if (QWidget *control = tail_->itemAt(i)->widget(); control && control->isHidden())
				oneLine += std::max(control->sizeHint().width(), control->minimumWidth()) + tail_->spacing();
		const bool two = width() < oneLine;
		if (two == two_) return;
		two_ = two;
		(two ? first_ : second_)->removeItem(tail_);
		tail_->setParent(nullptr); /* a layout is added to another only without a parent */
		if (two) second_->addLayout(tail_, 1);
		else first_->insertLayout(1, tail_, 1);
	}

	QHBoxLayout *first_, *second_, *early_, *tail_;
	bool two_ = false;
};

/* The handle between the chart and the measurements: the style sheet's handles are transparent, and an empty gap was
 * not seen as something to drag. A line across with a grip in its middle; under the mouse a highlight, the grip in the
 * accent colour (the resize cursor is the splitter's own) */
class MeasureSplitHandle : public QSplitterHandle {
public:
	MeasureSplitHandle(Qt::Orientation orientation, QSplitter *parent) : QSplitterHandle(orientation, parent) {
		setAttribute(Qt::WA_Hover);
	}
	bool lit() const { return lit_; }

protected:
	bool event(QEvent *event) override {
		if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
			lit_ = event->type() == QEvent::Enter;
			update();
		}
		return QSplitterHandle::event(event);
	}
	void paintEvent(QPaintEvent *) override {
		const ThemeColors &c = Theme::colors();
		QPainter p(this);
		p.setRenderHint(QPainter::Antialiasing);
		const QRectF area = rect();
		if (lit_) {
			QColor glow = c.accent;
			glow.setAlpha(48);
			p.fillRect(area, glow);
		}
		const double y = area.center().y();
		p.fillRect(QRectF(area.left(), y - 0.5, area.width(), 1), c.border);
		p.setPen(Qt::NoPen);
		p.setBrush(lit_ ? c.accent : c.muted);
		p.drawRoundedRect(QRectF(area.center().x() - GRIP_W / 2, y - 1.5, GRIP_W, 3), 1.5, 1.5);
	}

private:
	static constexpr double GRIP_W = 36;
	bool lit_ = false;
};

class MeasureSplitter : public QSplitter {
public:
	using QSplitter::QSplitter;

protected:
	QSplitterHandle *createHandle() override { return new MeasureSplitHandle(orientation(), this); }
};

/* The Android proof's Chart only (ui_helpers.h), a throwaway: the rows of controls over the chart in a strip that
 * scrolls sideways, as tall as they are, so the plot takes a phone's width (the rows need about 1400 px). The strip
 * follows the rows' height when the trigger's row comes and goes */
class SidewaysRows : public QScrollArea {
public:
	SidewaysRows() {
		setFrameShape(QFrame::NoFrame);
		setWidgetResizable(true);
		setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	}
	QSize sizeHint() const override {
		const QSize rows = widget() ? widget()->sizeHint() : QSize();
		return { rows.width(), rows.height() + horizontalScrollBar()->sizeHint().height() };
	}
	QSize minimumSizeHint() const override { return { 0, sizeHint().height() }; }

protected:
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (watched == widget() && event->type() == QEvent::LayoutRequest) updateGeometry();
		return QScrollArea::eventFilter(watched, event);
	}
};

/* the layout the rows go into, in the strip, under the tab's own */
QVBoxLayout *sidewaysRows(QVBoxLayout *layout) {
	auto *strip = new SidewaysRows;
	auto *inside = new QWidget;
	auto *rows = new QVBoxLayout(inside);
	rows->setContentsMargins(0, 0, 0, 0);
	rows->setSpacing(layout->spacing());
	strip->setWidget(inside);
	inside->installEventFilter(strip);
	layout->addWidget(strip);
	return rows;
}

} // namespace

ChartTab::ChartTab(std::function<double()> clock, QWidget *parent, const QString &settingsGroup)
	: QWidget(parent), group_(settingsGroup), clock_(clock) {
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 12, 0, 0);
	layout->setSpacing(8);
	/* two rows over the chart: the axes, then what to do */
	QVBoxLayout *rows = chartOnly() ? sidewaysRows(layout) : layout;
	rows->addLayout(buildAxesRow());
	rows->addLayout(noteRow_);
	rows->addLayout(buildActionsRow());
	rows->addWidget(buildTriggerRow());

	chart_ = new ChartWidget;
	if (chartOnly()) chart_->setMinimumHeight(CHART_ONLY_MIN_H);
	/* the chart reads the clock at every frame; its zero, in wall-clock time, for the labels */
	const qint64 epoch = QDateTime::currentMSecsSinceEpoch() - qint64(std::llround(clock() * 1000.0));
	chart_->setClock(std::move(clock), epoch);

	/* the measurements under the chart: the splitter between them moves, its place kept under the tab's own settings
	 * (the Chart tab's and a recording's window's apart) */
	auto *split = new MeasureSplitter(Qt::Vertical);
	split->setObjectName(QStringLiteral("chartSplit"));
	split->addWidget(chart_);
	split->addWidget(buildMeasurements());
	split->setStretchFactor(0, 4);
	split->setStretchFactor(1, 1);
	split->setChildrenCollapsible(false);
	split->setHandleWidth(9);
	split->setSizes({ 600, 170 });
	split->handle(1)->setToolTip(tr("Drag: the room of the chart and of the measurements under it (kept)"));
	const QByteArray splitAt = QSettings().value(settingKey("measureSplit")).toByteArray();
	if (!splitAt.isEmpty()) split->restoreState(splitAt);
	connect(split, &QSplitter::splitterMoved, this,
			[this, split] { QSettings().setValue(settingKey("measureSplit"), split->saveState()); });
	layout->addWidget(split, 1);

	connectControls();
	restoreSettings();
	mathLines_.load(settingKey("math")); /* compiled and drawn once the map's registers come (setRegisters) */

	/* the free memory: a cheap reading, often enough for the chart to let its oldest go before the computer pages */
	freeWatch_.setInterval(FREE_WATCH_MS);
	connect(&freeWatch_, &QTimer::timeout, this, &ChartTab::watchFreeMemory);
	freeWatch_.start();
	bool testFree = false;
	const int testFreeMB = qEnvironmentVariableIntValue("EVRE_TEST_FREE_MB", &testFree);
	if (testFree) setTestFreeMemory(testFreeMB);
	else watchFreeMemory();

	perfLogPath_ = qEnvironmentVariable("EVRE_PERF_LOG");
	if (!perfLogPath_.isEmpty()) {
		auto *perfTimer = new QTimer(this);
		perfTimer->setInterval(PERF_LOG_MS);
		connect(perfTimer, &QTimer::timeout, this, &ChartTab::writePerfLine);
		perfTimer->start();
		perfClock_.start();
	}
}

/* One line of the timing aid: frames a second, the paint's average and longest, its stages a frame on average (ms),
 * the binnings (a held view whose lines are reused bins none), the measurements' time and count, polls a second, the
 * fast lines' records a second, and the columns of fast lines binned a frame (a live view keeps the columns it
 * shares with the frame before) */
void ChartTab::writePerfLine() {
	const ChartView::PerfStats p = chart_->view()->takePerfStats();
	const double seconds = std::max(1e-3, perfClock_.restart() / 1000.0);
	const double frames = std::max(1, p.frames);
	const QString line = QStringLiteral("%1 %2 fps %3 paint %4 max %5 ms | bin %6 lines %7 segments %8 present %9 "
			"marks %10 strip %11 legend %12 grid %21 ms | binned %13/%14 | measure %15 ms x %16 threads %17 ms | polls %18/s "
			"fast %19/s columns %20 | math %22 ms\n")
			.arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")), group_)
			.arg(p.frames / seconds, 0, 'f', 1).arg(p.paintSum / frames, 0, 'f', 2).arg(p.paintMax, 0, 'f', 2)
			.arg(p.bin / frames, 0, 'f', 2).arg(p.lines / frames, 0, 'f', 2).arg(p.segments / frames, 0, 'f', 2)
			.arg(p.present / frames, 0, 'f', 2).arg(p.marks / frames, 0, 'f', 2).arg(p.strip / frames, 0, 'f', 2)
			.arg(p.legend / frames, 0, 'f', 2).arg(p.binnings).arg(p.frames).arg(measureMs_, 0, 'f', 2)
			.arg(measuresTimed_).arg(measureThreadMs_, 0, 'f', 2).arg(double(pollsSince_) / seconds, 0, 'f', 0)
			.arg(double(fastSince_) / seconds, 0, 'f', 0).arg(double(p.fastColumns) / frames, 0, 'f', 1)
			.arg(p.grid / frames, 0, 'f', 2).arg(fastMathMs_, 0, 'f', 2);
	fastSince_ = 0;
	fastMathMs_ = 0;
	measureThreadMs_ = 0;
	measureMs_ = 0;
	measuresTimed_ = 0;
	pollsSince_ = 0;
	QFile file(perfLogPath_);
	if (file.open(QIODevice::Append | QIODevice::Text)) file.write(line.toUtf8());
}

ChartTab::~ChartTab() {
	if (!job_) return;
	job_->cancel = true; /* the thread holds the job, not this tab: let it end before the tab goes */
	while (!job_->done.load()) QThread::msleep(5);
}

ChartView *ChartTab::view() const { return chart_->view(); }

/* ----------------------------------------------------------------- building */

QHBoxLayout *ChartTab::buildAxesRow() {
	/* the view (Window) and what is kept (Memory) */
	window_ = lengthBox({ 1.0, 5.0, 10.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1800.0, 3600.0 });
	window_->setObjectName(QStringLiteral("chartWindowBox"));
	window_->setToolTip(tr("View: the time shown. Pick one or type any length: 45, 2.5 s, 500 ms, 3 min, 1 h.\n"
			"Mouse wheel on the chart: zoom it (around the mouse when held)."));
	memory_ = lengthBox({ 10.0, 30.0, 60.0, 120.0, 300.0, 600.0, 1800.0, 3600.0, 7200.0 });
	memory_->setObjectName(QStringLiteral("chartMemoryBox"));
	memory_->setToolTip(tr("Memory depth: how much is kept, as on an oscilloscope. The view shows part of it;\n"
			"drag the chart or the memory strip under it to look back, Live to follow now again."));

	/* Y: Auto or Manual */
	yMode_ = new QComboBox;
	widePopup(yMode_);
	yMode_->setObjectName(QStringLiteral("yMode"));
	yMode_->addItem(tr("Auto"));
	yMode_->addItem(tr("Manual"));
	yMode_->addItem(tr("Log"));
	yModeTip_ = tr("Auto: follows what is shown (grows at once, shrinks gently).\n"
			"Manual: the min and max typed here. Ctrl + wheel on the chart zooms Y, a double-click goes back to "
			"Auto.\nLog: a logarithmic scale, a line at each decade: Auto spans the positive values shown (9 decades at "
			"most), or the min and max typed (both above 0); values of 0 or less sit on the bottom edge. Log and "
			"Normalise exclude each other.");
	yMode_->setToolTip(yModeTip_);
	/* Lanes: the lane the Y range row applies to, chosen here as well as by a click on the chart (hidden without) */
	yLane_ = new ElidedComboBox;
	yLane_->setMinimumContentsLength(3); /* "ms" whole in the smallest window */
	yLane_->setObjectName(QStringLiteral("yLane"));
	yLane_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	yLane_->setToolTip(tr("The lane these Y settings apply to · or click a lane's values on the chart"));
	yLane_->hide();
	yMin_ = new QLineEdit;
	yMax_ = new QLineEdit;
	yMin_->setObjectName(QStringLiteral("yMin"));
	yMax_->setObjectName(QStringLiteral("yMax"));
	for (QLineEdit *field : { yMin_, yMax_ }) {
		auto *validator = new QDoubleValidator(field);
		validator->setLocale(QLocale::c());
		field->setValidator(validator);
		field->setFixedWidth(76); /* six digits; narrower keeps the tab's row inside a 1280-wide window */
		field->setAlignment(Qt::AlignRight);
	}
	yMin_->setToolTip(tr("Y range: the bottom of the chart (typing it sets Manual)"));
	yMax_->setToolTip(tr("Y range: the top of the chart (typing it sets Manual)"));
	yMin_->setPlaceholderText(tr("min"));
	yMax_->setPlaceholderText(tr("max"));

	/* it takes the room the row leaves, elided there (refreshStatus): its text changes twice a second
	 * and must not change the tab's minimum width */
	chartInfo_ = mutedLabel(QString());
	chartInfo_->setObjectName(QStringLiteral("chartInfo"));
	chartInfo_->setToolTip(infoTip());
	chartInfo_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	chartInfo_->setMinimumWidth(chartInfo_->fontMetrics().horizontalAdvance(QStringLiteral("64/64")) + 2); /* the count, from the start */
	chartInfo_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	/* at once with a new width, not at the next tick: a recording's window has none, and its text stayed cut mid-word */
	onResized(chartInfo_, [this] { if (shown_) chartInfo_->setText(infoText(chartInfo_->contentsRect().width())); });

	ram_ = new QComboBox;
	ram_->setObjectName(QStringLiteral("chartRam"));
	ram_->setEditable(true);
	ram_->setInsertPolicy(QComboBox::NoInsert);
	for (int megabytes : { 512, 1024, 2048, 4096, 8192, 16384 })
		if (megabytes <= maxRamMB()) ram_->addItem(ramText(megabytes), megabytes);
	ram_->setMinimumWidth(88); /* "1536 MB" */
	/* it takes the room the row leaves (refreshStatus elides it there), or a line of its own under the row when that
	 * room cannot hold its widest text (arrangeRamNote): its text changes and must not move the row */
	ramNeed_ = new QLabel;
	ramNeed_->setObjectName(QStringLiteral("ramNeed"));
	ramNeed_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	ramNeed_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	ramNeedTip_ = (tr("The memory the chart's samples need to keep the Memory set, at the rates the lines come "
			"now.\nMore than RAM: the oldest go sooner, and the memory strip says \"RAM budget reached\" in orange. A "
			"recording's file keeps every sample, whatever the chart keeps.\nLess memory free than the RAM set: the "
			"chart keeps within what is free, and this says \"only ... free\" in orange.") + QLatin1Char('\n')
			+ tr("Fast lines with Older samples, summaries: the whole Memory is kept while their summaries fit, and this "
					"says how much keeps its samples whole: \"keeps 100 min · 79 s in full\"."));
	ramNeed_->setToolTip(ramNeedTip_);
	/* the RAM box's tooltip: once the chart is made, with the free memory (watchFreeMemory) */
	older_ = new QComboBox;
	older_->setObjectName(QStringLiteral("chartOlder"));
	older_->addItem(tr("summaries"), true);
	older_->addItem(tr("kept"), false);
	older_->setToolTip(tr("A fast line's samples older than its share of the RAM holds whole.\nSummaries (the default): "
			"the newest stay whole, the older only as the lowest and highest of each 256 (1/128 of the room), so the "
			"Memory is kept far longer: 100 min of two channels at 1 MS/s in 512 MB, with samples for the newest 79 s. "
			"Zoomed in they are drawn as bars; their mean, RMS, area, histogram and spectrum need samples.\nKept: every "
			"sample whole, the oldest go when the RAM is full.\nA recording's file keeps every sample either way."));
	widePopup(older_);
	olderLabel_ = mutedLabel(tr("Older samples"));
	olderLabel_->setToolTip(older_->toolTip());
	olderLabel_->hide(); /* with fast streams only (setFastStreams) */
	older_->hide();

	/* the first row: what is shown and kept (Window, Memory, RAM and what the lines need), the Y range */
	auto *row = new QHBoxLayout;
	row->setSpacing(6);
	row->addWidget(mutedLabel(tr("Window")));
	row->addWidget(window_);
	row->addSpacing(6);
	memoryLabel_ = mutedLabel(tr("Memory"));
	row->addWidget(memoryLabel_);
	row->addWidget(memory_);
	row->addSpacing(6);
	ramLabel_ = mutedLabel(tr("RAM"));
	row->addWidget(ramLabel_);
	row->addWidget(ram_);
	row->addSpacing(6);
	row->addWidget(olderLabel_);
	row->addWidget(older_);
	row->addSpacing(6);
	row->addWidget(ramNeed_, 1);
	row->addSpacing(4); /* the note before it stretches: 12 took the row past a 1280-wide window with Linux's font */
	yRangeLabel_ = mutedLabel(tr("Y range"));
	row->addWidget(yRangeLabel_);
	row->addWidget(yLane_);
	row->addWidget(yMode_);
	row->addSpacing(4);
	row->addWidget(mutedLabel(tr("min")));
	row->addWidget(yMin_);
	row->addWidget(mutedLabel(tr("max")));
	row->addWidget(yMax_);
	axesRow_ = row;
	ramNoteAt_ = row->indexOf(ramNeed_);
	noteRow_ = new QHBoxLayout; /* empty while the note is on the first row: no room taken, no spacing */
	noteRow_->setSpacing(0);
	return row;
}

QHBoxLayout *ChartTab::buildActionsRow() {
	holdButton_ = new QPushButton(tr("Hold"));
	holdButton_->setObjectName(QStringLiteral("hold"));
	holdButton_->setProperty("live", true);
	holdButton_->setIconSize(QSize(14, 14));
	holdButton_->setIcon(mediaIcon(MediaIcon::Pause, Theme::colors().text));
	{
		/* as wide as the longest of its labels (Run and Stop while the trigger is on), whatever the state */
		QSize most;
		for (const QString &label : { tr("Live"), tr("Run"), tr("Stop"), tr("Hold") }) {
			holdButton_->setText(label);
			most = most.expandedTo(holdButton_->sizeHint());
		}
		holdButton_->setFixedSize(most.width() + 8, most.height());
	}
	holdButton_->setToolTip(tr("Hold the view where it is (the memory keeps filling). Live: follow now again.\n"
			"Dragging the chart holds it too."));
	cursorsButton_ = new QPushButton(tr("Cursors"));
	cursorsButton_->setObjectName(QStringLiteral("cursors"));
	cursorsButton_->setCheckable(true);
	cursorsButton_->setToolTip(tr("On: a click on the chart places cursor A, then B; drag them.\n"
			"The measurements under the chart then cover A → B instead of the view.\n"
			"With the grid in divisions (windows under 1 s) the cursors keep their place on the grid while the wave "
			"moves under them;\nShift while dragging snaps them to a tenth of a division."));
	clearCursorsButton_ = new QPushButton(tr("Clear cursors"));
	clearCursorsButton_->setToolTip(tr("Remove cursors A and B: the measurements cover the view again"));
	measureButton_ = new QPushButton(tr("Measure"));
	measureButton_->setObjectName(QStringLiteral("measure"));
	measureButton_->setCheckable(true);
	measureButton_->setToolTip(tr("Show the measurements under the chart: at A / B, min, max, mean, RMS and the area "
			"under\neach line (W -> J / Wh, A -> Ah), over the cursors or the view. Off: nothing is computed."));
	mathButton_ = new QPushButton(tr("ƒ  Math"));
	mathButton_->setObjectName(QStringLiteral("math"));
	mathButton_->setToolTip(tr("Math lines: a formula over registers, e.g. SUPPLY_V * SUPPLY_I (power), drawn and "
			"measured like the others"));
	setButtonMenu(mathButton_, new QMenu(mathButton_));
	clearButton_ = new QPushButton(tr("Clear"));
	clearButton_->setObjectName(QStringLiteral("chartClear"));
	clearButton_->setToolTip(tr("Empty the lines and the memory (they go on from now)"));
	removeAllButton_ = new QPushButton(tr("Remove all"));
	removeAllButton_->setToolTip(tr("Take every register off the chart (untick every Plot)"));
	/* how the lines are drawn, in one menu: Normalise, Smooth, Hover values and who draws them. Ticks and an
	 * adapter's full name in the row would widen it past a 1280-wide window; what is on shows in the chart, the info
	 * line (delay, GPU or CPU) and the button's tooltip */
	displayButton_ = new QPushButton(tr("Display"));
	displayButton_->setObjectName(QStringLiteral("chartDisplay"));
	auto *displayMenu = new QMenu(displayButton_);
	displayMenu->setToolTipsVisible(true);
	normalize_ = displayMenu->addAction(tr("Normalise"));
	normalize_->setObjectName(QStringLiteral("chartNormalise"));
	normalize_->setCheckable(true);
	normalize_->setToolTip(tr("Scale every series to its own range, to compare shapes of different units"));
	smooth_ = displayMenu->addAction(tr("Smooth"));
	smooth_->setObjectName(QStringLiteral("chartSmooth"));
	smooth_->setCheckable(true);
	smooth_->setToolTip(tr("Delay the picture a few ms, as measured from how late samples arrive,\n"
			"so the line always reaches the right edge and scrolls without steps."));
	lanes_ = displayMenu->addAction(tr("Lanes"));
	lanes_->setObjectName(QStringLiteral("chartLanes"));
	lanes_->setCheckable(true);
	lanes_->setToolTip(tr("A plot per unit, stacked, each with its own Y range (right-click its values: Auto, Manual, "
			"Log); one time axis, the cursors and notes across them. Each at least 80 px high: they scroll when they "
			"do not fit, and ▾ folds a lane."));
	/* with Lanes on: every lane folded or opened at once (a way back when all are folded) */
	foldAll_ = displayMenu->addAction(tr("Fold all lanes"));
	foldAll_->setObjectName(QStringLiteral("chartFoldAll"));
	openAll_ = displayMenu->addAction(tr("Open all lanes"));
	openAll_->setObjectName(QStringLiteral("chartOpenAll"));
	/* every lane back to Auto at once: a lane's range set long ago is easy to miss among many */
	allAuto_ = displayMenu->addAction(tr("All lanes: Auto"));
	allAuto_->setObjectName(QStringLiteral("chartAllLanesAuto"));
	allAuto_->setToolTip(tr("Every lane's Y range back to Auto (linear): the lanes tagged Manual or Log"));
	foldAll_->setVisible(false); /* until Lanes is on (showLaneActions) */
	openAll_->setVisible(false);
	allAuto_->setVisible(false);
	connect(displayMenu, &QMenu::aboutToShow, this, &ChartTab::showLaneActions);
	trigger_ = displayMenu->addAction(tr("Trigger"));
	trigger_->setObjectName(QStringLiteral("chartTrigger"));
	trigger_->setCheckable(true);
	trigger_->setToolTip(tr("Hold the chart when a line crosses a level, as an oscilloscope: the crossing at 50 % of the "
			"window (or where its mark is set).") + QLatin1Char('\n')
			+ tr("Auto: holds on each crossing; when none comes for a window's length after the hold-off, it runs live "
			"until the next. Normal: holds on each crossing and stays held until the next one, however long. Single: "
			"holds on the first crossing and stops; Arm for another.")
			+ QLatin1Char('\n') + tr("While it is on, Hold / Live is Run / Stop. A line's chip (click or right-click): Trigger "
			"on this line. Off: the row's Off, this entry or the chip's entry unticked."));
	/* the trigger's instant across the plot while it holds on a crossing (ChartView::setTriggerInstant) */
	triggerInstant_ = displayMenu->addAction(tr("Trigger line"));
	triggerInstant_->setObjectName(QStringLiteral("chartTriggerLine"));
	triggerInstant_->setCheckable(true);
	triggerInstant_->setToolTip(tr("While the chart holds on a crossing, a faint dashed line runs down from the T above the "
			"plot to the time axis, across every lane: the trigger's instant on every wave. Off: the T alone."));
	/* a live view under 100 ms with the trigger off locks on its busiest line by itself (ChartView::setShortLock) */
	shortLock_ = displayMenu->addAction(tr("Lock short windows"));
	shortLock_->setObjectName(QStringLiteral("chartShortLock"));
	shortLock_->setCheckable(true);
	shortLock_->setToolTip(tr("Below a 100 ms window, a live chart with the trigger off holds on each rising crossing of "
			"the busiest line's middle (a fast line first, else the one with the most samples in the window), so a wave "
			"stands still instead of blurring (\"Auto (short window)\"; \"Auto · free running\" while it does not cross). "
			"Your own trigger takes over when it is on; Hold ends it."));
	hoverValues_ = displayMenu->addAction(tr("Hover values"));
	hoverValues_->setObjectName(QStringLiteral("chartHoverValues"));
	hoverValues_->setCheckable(true);
	hoverValues_->setToolTip(tr("The box of every line's value beside the mouse over the chart.\n"
			"Off: the crosshair's line and its dots only (the box covers the cursors' tags)."));
	/* a bin per device pixel: on a high-DPI screen a noisy line's every swing, at the scale's times the cost */
	fineDetail_ = displayMenu->addAction(tr("Fine detail"));
	fineDetail_->setObjectName(QStringLiteral("chartFineDetail"));
	fineDetail_->setCheckable(true);
	fineDetail_->setToolTip(tr("On a scaled screen (125 % and up), a line is drawn to the screen's own pixels: a fast or "
			"noisy line shows every swing, on the screen and in Copy picture and Save picture alike.\n"
			"It costs more drawing time: turn it off when a busy chart (many lines, fast streams) runs slow. At 100 % it "
			"changes nothing."));
	/* the time grid: clock times (moving with the data), a scope's fixed divisions, or each where it reads best */
	displayMenu->addSeparator();
	auto *gridTitle = new QWidgetAction(displayMenu);
	auto *gridLabel = new QLabel(tr("Time grid"));
	gridLabel->setObjectName(QStringLiteral("menuTitle"));
	gridTitle->setDefaultWidget(gridLabel);
	displayMenu->addAction(gridTitle);
	timeGridChoices_ = new QActionGroup(displayMenu);
	auto addGrid = [&](const QString &text, const QString &tip, ChartView::TimeGrid grid, const char *name) {
		QAction *action = displayMenu->addAction(text);
		action->setObjectName(QLatin1String(name));
		action->setCheckable(true);
		action->setData(int(grid));
		action->setToolTip(tip);
		timeGridChoices_->addAction(action);
	};
	addGrid(tr("Auto (divisions below 1 s)"), tr("Divisions below a 1 s window, clock times from there"),
			ChartView::TimeGrid::Auto, "chartTimeGridAuto");
	addGrid(tr("Clock times"), tr("Lines and labels at clock times (14:03:12.345): they move with the data"),
			ChartView::TimeGrid::Clock, "chartTimeGridClock");
	addGrid(tr("Divisions"), tr("10 fixed divisions across the view, as an oscilloscope's: the grid stands still, only the "
			"data moves. Labels count from the right edge (-8 ms ... 0), or from T while the trigger holds the view; "
			"\"1 ms/div\" and the clock time at 0 at the axis's right end"), ChartView::TimeGrid::Divisions,
			"chartTimeGridDivisions");
	/* who draws the lines: the adapters found, by name (none without Direct3D). Under a title of its own: a
	 * section's text is not drawn by the style (only its line), and "CPU" alone says little */
	displayMenu->addSeparator();
	auto *drawingTitle = new QWidgetAction(displayMenu);
	auto *drawingLabel = new QLabel(tr("Drawing"));
	drawingLabel->setObjectName(QStringLiteral("menuTitle"));
	drawingTitle->setDefaultWidget(drawingLabel);
	displayMenu->addAction(drawingTitle);
	drawingChoices_ = new QActionGroup(displayMenu);
	auto addChoice = [&](const QString &text, ChartView::Drawing drawing) {
		QAction *action = displayMenu->addAction(text);
		action->setCheckable(true);
		action->setData(int(drawing));
		drawingChoices_->addAction(action);
	};
	addChoice(tr("Auto (a dedicated GPU if there is one, else the CPU)"), ChartView::Drawing::Auto);
	for (const GpuLines::Adapter &adapter : GpuLines::adapters())
		addChoice(adapter.dedicated ? tr("Dedicated GPU: %1").arg(noMnemonic(adapter.name))
						: tr("Internal GPU: %1").arg(noMnemonic(adapter.name)),
				adapter.dedicated ? ChartView::Drawing::Dedicated : ChartView::Drawing::Internal);
	addChoice(tr("CPU"), ChartView::Drawing::Cpu);
	setButtonMenu(displayButton_, displayMenu);
	fileButton_ = makeFileButton("chartFile");
	auto *row = new QHBoxLayout;
	row->setSpacing(6);
	row->addWidget(holdButton_);
	row->addWidget(measureButton_);
	row->addWidget(cursorsButton_);
	row->addWidget(clearCursorsButton_);
	row->addSpacing(4); /* the groups 16 px apart, their buttons 6: more took the window past 1280 with a wide font */
	row->addWidget(mathButton_);
	row->addSpacing(4);
	row->addWidget(displayButton_);
	row->addWidget(fileButton_);
	row->addSpacing(4);
	row->addWidget(chartInfo_, 1); /* the room the buttons leave */
	row->addSpacing(4);
	row->addWidget(clearButton_);
	row->addWidget(removeAllButton_);
	return row;
}

QWidget *ChartTab::buildMeasurements() {
	measurePanel_ = new QWidget;
	auto *layout = new QVBoxLayout(measurePanel_);
	layout->setContentsMargins(0, 4, 0, 0);
	layout->setSpacing(4);
	measureInfo_ = mutedLabel(QString());
	measureInfo_->setObjectName(QStringLiteral("measureInfo"));
	measureInfo_->setWordWrap(true);
	layout->addWidget(measureInfo_);
	measures_ = new QTableWidget(0, MEASURE_COLUMNS);
	measures_->setObjectName(QStringLiteral("measures"));
	measures_->setItemDelegate(ltrCells(measures_)); /* names, numbers and units: "-3.000 V" in Arabic too */
	measures_->setHorizontalHeaderLabels({ tr("Line"), tr("at A"), tr("at B"), tr("B − A"), tr("Min"), tr("Max"),
			tr("Mean"), tr("RMS"), tr("Std dev"), tr("Peak-peak"), tr("Area ∫ dt"), tr("Area / 3600"), tr("Since Clear") });
	measures_->horizontalHeaderItem(ColMean)->setToolTip(tr("The mean over the range, time-weighted: each value counts "
			"for as long as it held"));
	measures_->horizontalHeaderItem(ColRms)->setToolTip(tr("The root mean square over the range, time-weighted as the "
			"mean: √(mean of value²)"));
	measures_->horizontalHeaderItem(ColStd)->setToolTip(tr("The standard deviation over the range, time-weighted as the "
			"mean: √(mean of (value − mean)²). The ripple on a line, whatever its level."));
	measures_->horizontalHeaderItem(ColP2p)->setToolTip(tr("Peak to peak: Max − Min over the range"));
	measures_->horizontalHeaderItem(ColArea)->setToolTip(
			tr("The area under the line over the range: value × seconds (W → J, A → A·s)"));
	measures_->horizontalHeaderItem(ColAreaHours)->setToolTip(tr("The same in hours: W → Wh, A → Ah"));
	measures_->horizontalHeaderItem(ColTotal)->setToolTip(tr("The area under the line since the chart's Clear, in hours "
			"(W → Wh, A → Ah), from every sample as it came: what the memory let go is still in it. A gap of more "
			"than 1 s between two samples is not bridged."));
	/* a right-click on the header: a tick per column, the choice kept */
	measureColumns_ = new QMenu(measures_);
	measureColumns_->setObjectName(QStringLiteral("measureColumns"));
	for (int column = ColAtA; column < MEASURE_COLUMNS; column++) {
		QAction *shown = measureColumns_->addAction(measures_->horizontalHeaderItem(column)->text());
		shown->setCheckable(true);
		shown->setData(column);
		connect(shown, &QAction::toggled, this, [this, column](bool on) {
			measures_->setColumnHidden(column, !on);
			QStringList hidden;
			for (int c = ColAtA; c < MEASURE_COLUMNS; c++)
				if (measures_->isColumnHidden(c)) hidden << QLatin1String(MEASURE_KEYS[c]);
			QSettings().setValue(settingKey("measureColumns"), hidden);
		});
	}
	measures_->horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(measures_->horizontalHeader(), &QWidget::customContextMenuRequested, this, [this](const QPoint &at) {
		measureColumns_->popup(measures_->horizontalHeader()->mapToGlobal(at));
	});
	measures_->verticalHeader()->hide();
	measures_->verticalHeader()->setDefaultSectionSize(26);
	measures_->setEditTriggers(QAbstractItemView::NoEditTriggers);
	measures_->setSelectionMode(QAbstractItemView::ContiguousSelection);
	clearSelectionOnEmpty(measures_); /* Qt clears the cells on a click below the rows, but keeps the current one */
	keepCurrentInView(measures_);
	measures_->setShowGrid(false);
	measures_->setAlternatingRowColors(true);
	measures_->setWordWrap(false);
	/* fitted to the contents by updateMeasures, once per update: a column left to fit itself is measured again at
	 * every cell changed (98 lines took the window's whole thread) */
	measures_->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
	measures_->horizontalHeader()->setStretchLastSection(false);
	layout->addWidget(measures_, 1);
	return measurePanel_;
}

void ChartTab::connectControls() {
	ChartView *view = chart_->view();

	/* the axes: typed or picked here, or changed on the chart with the mouse */
	/* a box left without typing in it (only clicked in, or the focus taken by a menu) applies nothing: its text, set
	 * when the view last changed through it, put back a window changed since (zoomed in a recording's window, shown
	 * over a span), and the Memory's clipped it to the memory */
	connect(window_, &QComboBox::activated, this, [this] { applyWindowText(); });
	connect(window_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
		if (window_->lineEdit()->isModified()) applyWindowText();
	});
	connect(memory_, &QComboBox::activated, this, [this] { applyMemoryText(); });
	connect(memory_->lineEdit(), &QLineEdit::editingFinished, this, [this] {
		if (memory_->lineEdit()->isModified()) applyMemoryText();
	});
	connect(ram_, &QComboBox::activated, this, [this] { applyRamText(); });
	connect(older_, &QComboBox::activated, this, [this] {
		const bool summaries = older_->currentData().toBool();
		QSettings().setValue(settingKey("fastOlder"), summaries ? QStringLiteral("summaries") : QStringLiteral("kept"));
		chart_->view()->setFastSummaries(summaries && !recording_);
		refreshStatus();
	});
	connect(drawingChoices_, &QActionGroup::triggered, this, [this](QAction *action) {
		QSettings().setValue(settingKey("drawing"), action->data().toInt());
		applyDrawing(action->data().toInt());
	});
	connect(timeGridChoices_, &QActionGroup::triggered, this, [this](QAction *action) {
		QSettings().setValue(settingKey("timeGrid"), action->data().toInt());
		chart_->view()->setTimeGrid(ChartView::TimeGrid(action->data().toInt()));
	});
	connect(view, &ChartView::drawingFailed, this, [this](const QString &why) {
		/* a card that fails while the settings are restored fails before the window listens: told then, in
		 * logDrawing */
		if (isSignalConnected(QMetaMethod::fromSignal(&ChartTab::logged)))
			emit logged(LogLevel::Warning, tr("chart: the GPU does not draw (%1): the CPU does").arg(why));
		else
			drawingFailure_ = why;
		showDisplayState();
	});
	connect(view, &ChartView::drawingChanged, this, [this] { /* a card opened (or failed to) a moment after the choice */
		showDisplayState();
		logDrawing();
	});
	connect(ram_->lineEdit(), &QLineEdit::editingFinished, this, &ChartTab::applyRamText);
	connect(chart_, &ChartWidget::windowChangedByUser, this, [this](double seconds) {
		showLength(window_, secondsText(seconds));
		QSettings().setValue(settingKey("window"), seconds);
	});
	connect(view, &ChartView::memoryChanged, this, [this](double seconds) {
		showLength(memory_, secondsText(seconds));
		QSettings().setValue(settingKey("memory"), seconds);
	});
	connect(yMode_, &QComboBox::activated, this, [this](int mode) {
		ChartView *view = chart_->view();
		const int lane = lanes_->isChecked() ? view->currentLane() : -1;
		if (lane >= 0) { /* Lanes: the current lane's range, as its menu sets it */
			const double lo = view->laneYLo(lane), hi = view->laneYHi(lane);
			if (mode == YLog) normalize_->setChecked(false); /* Log and Normalise exclude each other */
			view->setLaneYLog(lane, mode == YLog);
			if (mode == YAuto) view->setLaneYAuto(lane);
			else if (mode == YManual) view->setLaneYManual(lane, lo, hi); /* from what is shown now */
			showYRange(false);
			return;
		}
		if (mode == YLog) {
			normalize_->setChecked(false); /* Log and Normalise exclude each other */
			chart_->setYLog(true);         /* a Manual range kept when it is above 0, else Auto */
		} else {
			chart_->setYLog(false);
			if (mode == YAuto) chart_->setYAuto();
			else chart_->setYManual(chart_->yLo(), chart_->yHi()); /* from what is shown now */
		}
		showYRange();
	});
	for (QLineEdit *field : { yMin_, yMax_ })
		connect(field, &QLineEdit::editingFinished, this, &ChartTab::applyYFields);
	connect(chart_, &ChartWidget::yChangedByUser, this, [this] { showYRange(); });
	/* a held view's frame: Auto's boxes show its range at once (a recording's window opened showed "0" and "1", the
	 * range before its first frame, until the status's next turn) */
	connect(view, &ChartView::yRangesShown, this, [this] {
		if (lanes_->isChecked() || chart_->yAuto()) showYRange(false);
	});
	connect(normalize_, &QAction::toggled, this, [this](bool on) {
		if (on && chart_->yLog()) { /* Log and Normalise exclude each other: the scale linear, its range kept */
			chart_->setYLog(false);
			showYRange();
		}
		if (on) /* the lanes' Log too */
			for (int lane = 0; lane < chart_->view()->laneCount(); lane++) chart_->view()->setLaneYLog(lane, false);
		chart_->setNormalized(on);
		showYControls();
		showDisplayState();
	});
	connect(lanes_, &QAction::toggled, this, [this](bool on) {
		chart_->view()->setLanes(on);
		QSettings().setValue(settingKey("lanes"), on);
		showLaneActions();
		showYControls();
		showYRange(false); /* the current lane's range, or the plot's again */
		showDisplayState();
	});
	connect(view, &ChartView::laneMenuRequested, this, &ChartTab::showLaneMenu);
	connect(view, &ChartView::lineMenuRequested, this, &ChartTab::showLineMenu);
	connect(trigger_, &QAction::toggled, this, [this](bool on) {
		triggerRow_->setVisible(on);
		if (on) {
			fillTriggerLines();
			applyTrigger();
		} else {
			chart_->view()->stopTrigger();
		}
		showTriggerState();
		showDisplayState();
	});
	connect(view, &ChartView::triggered, this, &ChartTab::showTriggerState);
	connect(view, &ChartView::triggerRunChanged, this, &ChartTab::showTriggerState);
	connect(view, &ChartView::fastTriggerChanged, this, [this] {
		int stream = -1;
		const fast::TriggerWatch watch = chart_->view()->fastTriggerWatch(stream);
		if (stream < MathLines::FAST_STREAM) {
			mathScanStream_ = -1;
			mathScan_.set(fast::TriggerWatch());
			emit fastTriggerChanged(stream, watch);
			return;
		}
		/* a fast math line: its records are made here, so its crossings are looked for here, the first paired with its
		 * newest record (as the engine pairs a stream's waiting blocks with the window's newest) */
		mathScanStream_ = stream;
		mathScan_.set(watch);
		const fast::Store *store = chart_->view()->fastStore(stream);
		QByteArray newest;
		if (store && store->size() > 0) {
			const float value = float(store->value(0, store->size() - 1));
			newest = QByteArray(reinterpret_cast<const char *>(&value), sizeof value);
		}
		mathScan_.pairWith(fastMathDef(stream - MathLines::FAST_STREAM), newest);
		emit fastTriggerChanged(-1, fast::TriggerWatch());
	});
	connect(view, &ChartView::triggerPositionChanged, this, [this](double fraction) { /* its mark dragged */
		const QSignalBlocker quiet(triggerPosition_);
		triggerPosition_->setValue(int(std::lround(fraction * 100)));
		QSettings().setValue(settingKey("triggerPosition"), fraction);
	});
	connect(view, &ChartView::triggerSettingsChanged, this, [this] { /* dragged, or the edge clicked on the chart */
		showLineSettings();
		saveTriggerSettings();
	});
	connect(view, &ChartView::laneYChanged, this, [this] {
		QSettings().setValue(settingKey("laneY"), chart_->view()->laneScales());
		showYRange(false);
		showLaneActions(); /* All lanes: Auto enabled while a lane is not */
	});
	connect(yLane_, &QComboBox::activated, view, &ChartView::setCurrentLane); /* as a click on its value labels */
	connect(view, &ChartView::currentLaneChanged, this, [this] { /* the toolbar's Y range: that lane's at once */
		showYControls();
		showYRange(false);
	});
	connect(view, &ChartView::laneFoldsChanged, this, [this] {
		QSettings().setValue(settingKey("lanesFolded"), chart_->view()->foldedLanes());
		showLaneActions();
		showYControls(); /* the lane list marks the folded */
	});
	connect(view, &ChartView::laneHeightsChanged, this, [this] {
		QSettings().setValue(settingKey("laneHeights"), chart_->view()->laneHeights());
	});
	connect(foldAll_, &QAction::triggered, this, [view] { view->setAllLanesFolded(true); });
	connect(openAll_, &QAction::triggered, this, [view] { view->setAllLanesFolded(false); });
	connect(allAuto_, &QAction::triggered, this, [view] { view->setAllLanesYAuto(); });
	connect(smooth_, &QAction::toggled, this, [this](bool on) {
		chart_->setSmooth(on);
		QSettings().setValue(settingKey("smooth"), on);
		showDisplayState();
	});
	connect(shortLock_, &QAction::toggled, this, [this](bool on) {
		chart_->view()->setShortLock(on);
		QSettings().setValue(settingKey("autoShortWindows"), on);
	});
	connect(triggerInstant_, &QAction::toggled, this, [this](bool on) {
		chart_->view()->setTriggerInstant(on);
		QSettings().setValue(settingKey("triggerInstantLine"), on);
	});
	connect(fineDetail_, &QAction::toggled, this, [this](bool on) {
		chart_->view()->setFineDetail(on);
		QSettings().setValue(settingKey("fineDetail"), on);
		showDisplayState();
	});
	connect(hoverValues_, &QAction::toggled, this, [this](bool on) {
		chart_->view()->setHoverValues(on);
		QSettings().setValue(settingKey("hoverValues"), on);
		showDisplayState();
	});

	/* Hold and Live, Run and Stop while the trigger is on: the same button, the same size; only its text and colour
	 * change. A Hold that the next crossing undid was no Hold: with the trigger on, Stop disarms it */
	connect(holdButton_, &QPushButton::clicked, this, [this] {
		ChartView *view = chart_->view();
		if (!view->triggerOn()) chart_->setLive(!chart_->live());
		else if (view->triggerRunning()) view->stopRun();
		else view->runTrigger();
	});
	connect(view, &ChartView::liveChanged, this, &ChartTab::showHoldButton);

	/* the measurements are optional: off by default, remembered. The cursors are for
	 * measuring: ticking them shows the measurements, hiding those takes the cursors away. */
	connect(measureButton_, &QPushButton::toggled, this, [this](bool on) {
		measurePanel_->setVisible(on);
		QSettings().setValue(settingKey("measure"), on);
		if (on) updateMeasures();
		else if (cursorsButton_->isChecked()) cursorsButton_->setChecked(false);
	});
	connect(cursorsButton_, &QPushButton::toggled, view, &ChartView::setCursorMode);
	connect(cursorsButton_, &QPushButton::toggled, this, [this, view](bool on) {
		if (on && !measureButton_->isChecked()) measureButton_->setChecked(true);
		if (!on) view->clearCursors(); /* off: A and B go too, as Clear cursors */
	});
	connect(clearCursorsButton_, &QPushButton::clicked, view, &ChartView::clearCursors);
	connect(view, &ChartView::cursorsChanged, this, [this] {
		if (measureButton_->isChecked()) measureSoon();
	});
	measureFollow_.setSingleShot(true);
	measureFollow_.setInterval(MEASURE_FOLLOW_MS);
	connect(&measureFollow_, &QTimer::timeout, this, [this] {
		if (!measurePending_) return;
		measurePending_ = false;
		if (measureButton_->isChecked()) measureSoon();
	});
	measureTimer_.setInterval(250);
	connect(&measureTimer_, &QTimer::timeout, this, [this] {
		if (shown_ && measureButton_->isChecked()) measureTick();
	});
	measureTimer_.start();

	/* the right-click and the notes */
	connect(view, &ChartView::menuRequested, this, &ChartTab::showChartMenu);
	connect(view, &ChartView::noteEditRequested, this, &ChartTab::editNote);
	connect(view, &ChartView::notesChanged, this, &ChartTab::notesChanged);
	exportTimer_.setInterval(50);
	connect(&exportTimer_, &QTimer::timeout, this, [this] {
		if (!job_) return;
		if (exportProgress_) exportProgress_->setValue(job_->permille.load());
		if (job_->done.load()) exportDone();
	});

	/* the lines */
	connect(clearButton_, &QPushButton::clicked, chart_, &ChartWidget::clearData);
	connect(removeAllButton_, &QPushButton::clicked, this, &ChartTab::unplotAllRequested);
}

void ChartTab::restoreSettings() {
	QSettings settings;
	chart_->setMemory(settings.value(settingKey("memory"), 60.0).toDouble());
	showLength(memory_, secondsText(chart_->memory()));
	applyDrawing(settings.value(settingKey("drawing"), int(ChartView::Drawing::Auto)).toInt());
	const int ram = settings.value(settingKey("ramMB"), ChartView::DEFAULT_RAM_MB).toInt();
	chart_->view()->setRamBudget(std::clamp(ram, int(ChartView::MIN_RAM_MB), maxRamMB()));
	showLength(ram_, ramText(chart_->view()->ramBudget()));
	{
		const bool summaries = settings.value(settingKey("fastOlder")).toString() != QLatin1String("kept");
		older_->setCurrentIndex(summaries ? 0 : 1);
		chart_->view()->setFastSummaries(summaries && !recording_);
	}
	chart_->setWindow(settings.value(settingKey("window"), 30.0).toDouble());
	showLength(window_, secondsText(chart_->window()));
	smooth_->setChecked(settings.value(settingKey("smooth"), true).toBool());
	chart_->setSmooth(smooth_->isChecked());
	chart_->view()->setLaneScales(settings.value(settingKey("laneY")).toStringList());
	chart_->view()->setFoldedLanes(settings.value(settingKey("lanesFolded")).toStringList());
	chart_->view()->setLaneHeights(settings.value(settingKey("laneHeights")).toStringList());
	/* each line's trigger level and edge; saved before they were kept per line: the one level of the line saved */
	QStringList triggerLevels = settings.value(settingKey("triggerLevels")).toStringList();
	const QString oldLine = settings.value(settingKey("triggerLine")).toString();
	if (!settings.contains(settingKey("triggerLevels")) && !oldLine.isEmpty() && settings.contains(settingKey("triggerLevel")))
		triggerLevels << QStringLiteral("%1\t%2\t%3").arg(oldLine,
				QString::number(settings.value(settingKey("triggerLevel")).toDouble(), 'g', QLocale::FloatingPointShortest))
				.arg(settings.value(settingKey("triggerEdge"), 0).toInt());
	chart_->view()->setTriggerSettingsTexts(triggerLevels);
	chart_->view()->setTriggerHoldoff(settings.value(settingKey("triggerHoldoff"), -1.0).toDouble());
	showHoldoff();
	chart_->view()->setTriggerPosition(settings.value(settingKey("triggerPosition"), ChartView::TRIGGER_AT).toDouble());
	{
		const QSignalBlocker quiet(triggerPosition_);
		triggerPosition_->setValue(int(std::lround(chart_->view()->triggerPosition() * 100)));
	}
	lanes_->setChecked(settings.value(settingKey("lanes"), false).toBool());
	hoverValues_->setChecked(settings.value(settingKey("hoverValues"), true).toBool());
	chart_->view()->setHoverValues(hoverValues_->isChecked());
	fineDetail_->setChecked(settings.value(settingKey("fineDetail"), true).toBool());
	chart_->view()->setFineDetail(fineDetail_->isChecked());
	triggerInstant_->setChecked(settings.value(settingKey("triggerInstantLine"), true).toBool());
	chart_->view()->setTriggerInstant(triggerInstant_->isChecked());
	shortLock_->setChecked(settings.value(settingKey("autoShortWindows"), true).toBool());
	chart_->view()->setShortLock(shortLock_->isChecked());
	{
		const int grid = std::clamp(settings.value(settingKey("timeGrid"), int(ChartView::TimeGrid::Auto)).toInt(),
				int(ChartView::TimeGrid::Auto), int(ChartView::TimeGrid::Divisions));
		for (QAction *action : timeGridChoices_->actions()) action->setChecked(action->data().toInt() == grid);
		chart_->view()->setTimeGrid(ChartView::TimeGrid(grid));
	}
	chart_->setYLog(settings.value(settingKey("yLog"), false).toBool());
	if (!settings.value(settingKey("yAuto"), true).toBool()) {
		chart_->setYManual(settings.value(settingKey("yMin"), 0.0).toDouble(),
				settings.value(settingKey("yMax"), 1.0).toDouble());
	}
	showYRange();
	showMeasureColumns();
	/* last: measured at once (the button's toggle), over the view restored above */
	measureButton_->setChecked(settings.value(settingKey("measure"), false).toBool());
	measurePanel_->setVisible(measureButton_->isChecked());
}

/* ----------------------------------------------------- what the window asks */

void ChartTab::setRecording(qint64 epochMs, double t0, double t1, int ramMB, int columns) {
	recording_ = true;
	recordingSpan_ = t1 - t0;
	chart_->view()->setRecording(true);
	chart_->setClock(clock_, epochMs);
	/* nothing comes after the file: no Live, no memory to set, nothing to clear */
	for (QWidget *w : std::initializer_list<QWidget *>{ holdButton_, memoryLabel_, memory_, ramLabel_, ram_, olderLabel_,
				older_, ramNeed_, clearButton_, removeAllButton_, fileButton_ /* its own beside Lines */ })
		w->hide();
	chart_->view()->setFastSummaries(false); /* its file is mapped whole: every record kept */
	/* the room the memory's need took: the row's groups stay packed (else every box and label shared it, "min" far
	 * from its box, as if it were the list's) */
	arrangeRamNote(); /* back on the first row, where its place is */
	axesRow_->insertStretch(axesRow_->indexOf(ramNeed_), 1);
	{
		const QSignalBlocker quiet(smooth_);
		smooth_->setChecked(false);
	}
	smooth_->setVisible(false); /* always off: nothing comes late to a file */
	chart_->setSmooth(false);
	/* no Clear to count from: the totals are the whole file's (the same sums, from its first sample) */
	measures_->horizontalHeaderItem(ColTotal)->setText(tr("Whole file"));
	measures_->horizontalHeaderItem(ColTotal)->setToolTip(tr("The area under the line over the whole file, in hours "
			"(W → Wh, A → Ah), whatever part is in view. A gap of more than 1 s between two samples is not bridged."));
	for (QAction *column : measureColumns_->actions())
		if (column->data().toInt() == ColTotal) column->setText(tr("Whole file"));
	trigger_->setVisible(false); /* nothing comes after the file to cross a level */
	triggerInstant_->setVisible(false); /* no crossing to hold on */
	chart_->view()->setRamBudget(ramMB);
	chart_->setMemory(std::max(1.0, t1 - t0));
	registerLimit_ = columns;
}

void ChartTab::setRegisters(const QVector<RegDef> &registers) {
	registers_ = registers;
	rebuildMath();
}

void ChartTab::plotRegister(const RegDef &def, bool on) {
	if (!on) {
		chart_->removeSeries(int(regKey(def)));
		return;
	}
	const QVector<QColor> &palette = Theme::colors().series;
	chart_->addSeries(int(regKey(def)), def.name, def.unit, palette[nextColor_++ % palette.size()]);
}

void ChartTab::plotField(const RegDef &def, const BitField &field) {
	const QString name = def.name + QLatin1Char('.') + field.name;
	const QVector<MathLine> &lines = mathLines_.lines();
	for (int i = 0; i < lines.size(); i++) {
		if (lines[i].name != name) continue;
		if (!lines[i].active() && !roomForLine()) return;
		mathLines_.setOn(i, true);
		rebuildMath();
		return;
	}
	if (!roomForLine()) return;
	MathLine line;
	line.name = name;
	line.formula = QStringLiteral("bits(%1, %2, %3)").arg(def.name).arg(field.lsb).arg(field.width);
	mathLines_.add(line);
	rebuildMath();
	emit logged(LogLevel::Info, tr("math line %1 = %2").arg(line.name, line.formula));
}

void ChartTab::setFastStreams(const QVector<StreamDef> &streams) {
	ChartView *view = chart_->view();
	/* a stream changed or gone: its lines go (the window ticks them again) */
	for (int i = 0; i < fastStreams_.size(); i++) {
		if (i < streams.size() && ChartView::sameStream(streams[i], fastStreams_[i])) continue;
		for (int c = 0; c < fastStreams_[i].channels.size(); c++) view->removeSeries(ChartView::fastKey(i, c));
		if (i >= streams.size()) view->removeFastStream(i);
	}
	const QStringList channelsBefore = fastChannelNames();
	fastStreams_ = streams;
	olderLabel_->setVisible(!streams.isEmpty() && !recording_); /* Older samples: of fast lines only */
	older_->setVisible(!streams.isEmpty() && !recording_);
	arrangeRamNote(); /* Older samples takes room from the note, and its texts are longer */
	for (int i = 0; i < streams.size(); i++) view->setFastStream(i, streams[i]);
	if (fastChannelNames() != channelsBefore) rebuildMath(); /* a formula over a channel compiles now, or no longer */
	applyFastFed();
}

void ChartTab::setFastFed(int stream, bool fed) {
	if (fed != fastUnfed_.contains(stream)) return;
	if (fed) fastUnfed_.remove(stream);
	else fastUnfed_.insert(stream);
	applyFastFed();
}

/* A stream's lines and the fast math lines computed from it stop together: the math line's records are the stream's */
void ChartTab::applyFastFed() {
	ChartView *view = chart_->view();
	for (int i = 0; i < fastStreams_.size(); i++)
		view->setFastStopped(i, !recording_ && fastUnfed_.contains(i), fastStreams_[i].name);
	const QVector<MathLine> &lines = mathLines_.lines();
	for (int i = 0; i < MathLines::MAX_DRAWN; i++) {
		const int stream = i < lines.size() && lines[i].fast() ? lines[i].stream : -1;
		const bool stopped = !recording_ && stream >= 0 && stream < fastStreams_.size() && fastUnfed_.contains(stream);
		view->setFastStopped(MathLines::fastStream(i), stopped, stopped ? fastStreams_[stream].name : QString());
	}
}

QStringList ChartTab::fastChannelNames() const {
	QStringList names;
	for (const StreamDef &stream : fastStreams_)
		for (const StreamChannel &channel : stream.channels)
			names << stream.name + QLatin1Char('.') + channelText(channel);
	return names;
}

void ChartTab::plotFastChannel(int stream, int channel, bool on) {
	if (stream < 0 || stream >= fastStreams_.size() || channel < 0 || channel >= fastStreams_[stream].channels.size()) return;
	const int key = ChartView::fastKey(stream, channel);
	if (!on) {
		chart_->removeSeries(key);
		return;
	}
	if (fastPlotted(stream, channel)) return;
	const StreamChannel &c = fastStreams_[stream].channels[channel];
	const QVector<QColor> &palette = Theme::colors().series;
	chart_->addSeries(key, fastStreams_[stream].name + QLatin1Char('.') + c.name, c.unit, palette[nextColor_++ % palette.size()]);
}

bool ChartTab::fastPlotted(int stream, int channel) const {
	const int key = ChartView::fastKey(stream, channel);
	for (const ChartView::Info &line : chart_->view()->lines())
		if (line.key == key) return true;
	return false;
}

int ChartTab::fastLines() const {
	int n = 0;
	for (const ChartView::Info &line : chart_->view()->lines()) n += ChartView::isFastKey(line.key) && !isFastMathKey(line.key);
	return n;
}

int ChartTab::mathLinesShown() const {
	int n = 0;
	for (const ChartView::Info &line : chart_->view()->lines())
		n += isFastMathKey(line.key) || (!ChartView::isFastKey(line.key) && line.key >= MathLines::FIRST_CHART_KEY);
	return n;
}

int ChartTab::lineCount() const { return int(chart_->view()->lines().size()); }

QString ChartTab::lineCapText() {
	return tr("At most %1 lines on the chart, registers, math and fast lines together: untick one first")
			.arg(RegisterModel::MAX_PLOTTED);
}

bool ChartTab::roomForLine() {
	if (lineCount() < RegisterModel::MAX_PLOTTED) return true;
	emit statusMessage(lineCapText(), 6000);
	return false;
}

void ChartTab::appendFast(int stream, quint64 first, int count, const QByteArray &records, bool newStart, quint64 lost,
		bool marked, quint64 markRecord, double markTime, double markPeriod, const QVector<fast::Crossing> &crossings) {
	ChartView *view = chart_->view();
	const qint64 at = view->appendFast(stream, first, count, records, newStart, lost);
	if (marked) view->markFast(stream, markRecord, markTime, markPeriod);
	if (!crossings.isEmpty()) view->fastCrossings(stream, at, crossings); /* their times from the mark */
	fastSince_ += quint64(std::max(0, count));
	if (newStart || !streamStarts_.contains(stream)) streamStarts_[stream]++;
	if (marked) streamMarks_[stream] = { markRecord, markTime, markPeriod };
	if (mathLines_.activeCount() > 0) appendFastMath(stream, first, count, records, newStart, lost, marked);
}

/* Each fast math line over this stream: its values for the block's records, at their numbers (so at their times), into
 * its store; a record whose result is no number is left out (the line breaks there, as over lost records). A line
 * whose registers have not all been polled yet has nothing to hold: the block is not computed for it */
void ChartTab::appendFastMath(int stream, quint64 first, int count, const QByteArray &records, bool newStart,
		quint64 lost, bool marked) {
	if (stream < 0 || stream >= fastStreams_.size() || count <= 0) return;
	const StreamDef &def = fastStreams_[stream];
	if (records.size() < qsizetype(count) * def.recordSize()) return;
	ChartView *view = chart_->view();
	const QVector<MathLine> &lines = mathLines_.lines();
	QElapsedTimer timed;
	timed.start();
	QVector<float> values;
	for (int i = 0; i < lines.size() && i < MathLines::MAX_DRAWN; i++) {
		const MathLine &line = lines[i];
		const int chartStream = MathLines::fastStream(i);
		const fast::Store *store = view->fastStore(chartStream);
		if (!line.active() || line.stream != stream || !store) continue;
		QVarLengthArray<double, 16> held(line.inputs.size());
		bool known = true;
		for (int k = 0; k < line.inputs.size() && known; k++) {
			if (line.channels[k] >= 0) continue;
			const auto it = held_.constFind(line.inputs[k]);
			known = it != held_.constEnd() && !it->isEmpty();
			if (known) held[k] = it->constLast().y();
		}
		if (!known) continue;
		FastMathState &state = fastMath_[i];
		if (state.store != store) state = { store, 0 };
		/* its first records, or the first of a start it has not seen: a start of its own, laid on the stream's mark */
		const bool newEpoch = state.start != streamStarts_.value(stream);
		state.start = streamStarts_.value(stream);
		values.resize(count);
		line.evaluateRecords(def, records.constData(), count, held.data(), values.data());
		const fast::Store::Mark mark = streamMarks_.value(stream);
		const StreamDef mathDef = mathScanStream_ == chartStream ? fastMathDef(i) : StreamDef();
		bool firstRun = true;
		for (int k = 0; k < count;) {
			if (std::isnan(values[k])) {
				k++;
				continue;
			}
			int end = k;
			while (end < count && !std::isnan(values[end])) end++;
			const QByteArray run(reinterpret_cast<const char *>(values.constData() + k), qsizetype(end - k) * 4);
			const bool start = firstRun && (newStart || newEpoch);
			const quint64 runLost = k == 0 ? lost : 0;
			const qint64 at = view->appendFast(chartStream, first + quint64(k), end - k, run, start, runLost);
			if (firstRun && (newEpoch || marked) && streamMarks_.contains(stream))
				view->markFast(chartStream, mark.record, mark.time, mark.period);
			firstRun = false;
			if (!mathDef.channels.isEmpty() && at >= 0) {
				fast::BlockTaken taken;
				taken.first = first + quint64(k);
				taken.count = end - k;
				taken.newStart = start;
				taken.lost = k == 0 ? lost : 1; /* after a record left out: not paired across it */
				QVector<fast::Crossing> crossings;
				mathScan_.scan(mathDef, taken, run.constData(), { mark.record, mark.time }, mark.period, crossings);
				if (!crossings.isEmpty()) view->fastCrossings(chartStream, at, crossings);
			}
			k = end;
		}
	}
	const qint64 ns = timed.nsecsElapsed();
	fastMathNs_ += ns;
	fastMathMs_ += double(ns) / 1e6;
}

StreamDef ChartTab::fastMathDef(int line) const {
	StreamDef def;
	if (line < 0 || line >= mathLines_.lines().size()) return def;
	const MathLine &math = mathLines_.lines()[line];
	const StreamDef source = math.stream >= 0 && math.stream < fastStreams_.size() ? fastStreams_[math.stream] : StreamDef();
	/* named for what it is computed from: another formula, name or stream, or a channel in another scale, is another
	 * store (its records start afresh) */
	def.name = QStringLiteral("%1\t%2\t%3\t%4").arg(math.name, math.unit, math.formula, source.name);
	for (const StreamChannel &used : source.channels) def.name += QLatin1Char('\t') + channelText(used);
	def.rate = source.rate;
	StreamChannel channel;
	channel.name = math.name;
	channel.type = RegType::F32;
	channel.unit = math.unit;
	def.channels = { channel };
	def.size = fast::HEADER + 4;
	return def;
}

bool ChartTab::addMathLine(const MathLine &line) {
	if (!roomForLine()) return false;
	mathLines_.add(line);
	rebuildMath();
	return true;
}

void ChartTab::removeMathLine(int line) {
	if (line < 0 || line >= mathLines_.lines().size()) return;
	mathLines_.remove(line);
	rebuildMath();
}

void ChartTab::fillFastMath() {
	ChartView *view = chart_->view();
	const QVector<MathLine> &lines = mathLines_.lines();
	QElapsedTimer timed;
	timed.start();
	for (int i = 0; i < lines.size() && i < MathLines::MAX_DRAWN; i++) {
		const MathLine &line = lines[i];
		const fast::Store *source = line.fast() ? view->fastStore(line.stream) : nullptr;
		if (!line.active() || !source || !view->fastStore(MathLines::fastStream(i))) continue;
		/* each register's samples, and the one at or before the record now (records come in time order) */
		QVector<const QVector<QPointF> *> samples(line.inputs.size(), nullptr);
		QVector<qsizetype> at(line.inputs.size(), 0);
		bool known = true;
		for (int k = 0; k < line.inputs.size(); k++) {
			if (line.channels[k] >= 0) continue;
			const auto it = held_.constFind(line.inputs[k]);
			known = known && it != held_.constEnd() && !it->isEmpty();
			if (known) samples[k] = &*it;
		}
		if (!known) continue;
		QVarLengthArray<double, 16> values(line.inputs.size());
		auto store = std::make_shared<fast::Store>(fastMathDef(i));
		store->fillFrom(*source, [&](qsizetype r, char *record) {
			const double t = source->timeAt(r);
			for (int k = 0; k < line.inputs.size(); k++) {
				if (line.channels[k] >= 0) {
					values[k] = source->value(line.channels[k], r);
					continue;
				}
				const QVector<QPointF> &points = *samples[k];
				while (at[k] + 1 < points.size() && points[at[k] + 1].x() <= t) at[k]++;
				values[k] = points[at[k]].y();
			}
			const float value = float(line.expr.eval(values.data()));
			std::memcpy(record, &value, sizeof value);
			return std::isfinite(value);
		});
		view->setFastStore(MathLines::fastStream(i), store);
		fastMath_[i] = { store.get(), streamStarts_.value(line.stream) };
	}
	held_.clear(); /* the next feed brings them again */
	fastMathNs_ += timed.nsecsElapsed();
}

void ChartTab::clearLines() {
	chart_->clearSeries();
	nextColor_ = 0;
}

QVector<RegKey> ChartTab::mathRegisters() const { return mathLines_.registersRead(); }

void ChartTab::frame(const MathLines::Samples &samples) {
	/* every poll's samples, not one per frame */
	qsizetype polls = 0; /* the timing aid: a poll brings one sample of each register */
	for (auto it = samples.begin(); it != samples.end(); ++it) {
		for (const QPointF &point : it.value()) chart_->append(int(it.key()), point.x(), point.y());
		polls = std::max(polls, it.value().size());
	}
	pollsSince_ += polls;
	/* the registers a fast math line reads, held for its records: the last polled value (a recording: every sample) */
	for (const MathLine &line : mathLines_.lines()) {
		if (!line.active() || !line.fast()) continue;
		for (int k = 0; k < line.inputs.size(); k++) {
			const auto it = samples.constFind(line.inputs[k]);
			if (line.channels[k] >= 0 || it == samples.constEnd() || it->isEmpty()) continue;
			QVector<QPointF> &kept = held_[line.inputs[k]];
			if (recording_) kept += *it;
			else kept = { it->constLast() };
		}
	}
	if (!mathLines_.isEmpty())
		mathLines_.evaluate(samples, [this](int key, double time, double value) { chart_->append(key, time, value); });
	chart_->frame();
}

void ChartTab::setValuesPerSecond(int perSecond) { chart_->setValuesPerSecond(perSecond); }

void ChartTab::setPollInterval(double ms) { chart_->view()->setTotalGap(2 * ms / 1000); }

/* shown: the measurements at once, with the lines plotted meanwhile (the timer only runs them while shown) */
void ChartTab::setShown(bool shown) {
	shown_ = shown;
	if (shown_ && measureButton_->isChecked()) updateMeasures();
}

QString ChartTab::infoText(int width) const {
	int registers = 0, math = 0, fast = 0;
	for (const ChartView::Info &line : chart_->view()->lines())
		(isFastMathKey(line.key) ? math : ChartView::isFastKey(line.key) ? fast
				: line.key >= MathLines::FIRST_CHART_KEY ? math : registers)++;
	/* the parts in their places, and the order they go in when the line is narrow: a part cut in the middle ("32/64
	 * plotted · 60 fp…") said less than the parts left whole */
	enum Part { Count, Plotted, Math, Fast, Fps, PaintTime, Delay, Drawer, PARTS };
	QString parts[PARTS];
	/* every line of every kind against what the chart may hold now: the registers' limit is what the rate and the
	 * other lines leave of the one cap */
	parts[Count] = QStringLiteral("%1/%2").arg(registers + math + fast).arg(registerLimit_ + math + fast);
	parts[Plotted] = tr(" plotted");
	if (math > 0) parts[Math] = tr(" · %1 math").arg(math);
	if (fast > 0) parts[Fast] = tr(" · %1 fast").arg(fast);
	/* a held view paints only what changes: no frame in the last second is not "0 fps", nothing is drawn. A
	 * recording's window has frames only on a change: a rate says nothing there */
	const double fps = chart_->fps();
	if (!recording_) parts[Fps] = fps > 0 ? tr(" · %1 fps").arg(fps, 0, 'f', 0) : tr(" · idle");
	parts[PaintTime] = tr(" · %1 ms").arg(chart_->paintMs(), 0, 'f', 1);
	if (smooth_->isChecked()) parts[Delay] = tr(" · delay %1 ms").arg(chart_->delayMs(), 0, 'f', 0);
	parts[Drawer] = chart_->view()->drawsOnGpu() ? tr(" · GPU") : tr(" · CPU");
	const auto joined = [&parts] {
		QString text;
		for (const QString &part : parts) text += part;
		return text;
	};
	if (width < 0) return joined();
	const QFontMetrics metrics = chartInfo_->fontMetrics();
	for (const Part drop : { PaintTime, Plotted, Delay, Fps, Drawer, Math, Fast }) { /* the count stays (refreshStatus) */
		if (metrics.horizontalAdvance(joined()) <= width) break;
		parts[drop].clear();
	}
	return joined();
}

QString ChartTab::infoTip() const {
	if (recording_)
		return tr("Plotted: the lines on the chart, registers, math and fast lines together / as many as it may hold (the "
				"file's columns, 64 lines at most); the math and fast lines among them; the time to draw the chart once; "
				"and who draws the lines (GPU or CPU). A recording's chart is drawn only when something in it changes, so "
				"no frame rate is given. When the line is narrow, the time to draw and the word \"plotted\" go first.");
	return tr("Plotted: the lines on the chart, registers, math and fast lines together / as many as it may hold: 64 "
			"lines at most, and the registers as many as the rate the samples come allows (64,000 samples a second: 64 up "
			"to 1000 Hz, 32 at 2000 Hz, 16 at 4000 Hz); the math and fast lines among them; frames drawn in the last second "
			"(idle: none, nothing changed: a held view is drawn only when something in it does), time to draw one, the "
			"smoothing delay; and who draws the lines (GPU or CPU). When the line is narrow, the time to "
			"draw, the word \"plotted\" and the delay go first.");
}

/* ---------------------------------------------------------------- the trigger */

QWidget *ChartTab::buildTriggerRow() {
	auto *rowWidget = new TriggerRow;
	triggerRow_ = rowWidget;
	triggerRow_->setObjectName(QStringLiteral("triggerRow"));
	triggerLine_ = new ElidedComboBox;
	triggerLine_->setObjectName(QStringLiteral("triggerLine"));
	triggerLine_->setToolTip(tr("The line watched: a register, a math line or a fast line on the chart"));
	/* shown while no line in the list is chosen (the one watched gone from the chart, or no line plotted) */
	triggerLine_->setPlaceholderText(tr("choose a line"));
	triggerLine_->setMinimumWidth(140);
	triggerLine_->setIconSize(QSize(10, 10)); /* each line's colour dot, as on its chip */
	triggerEdge_ = new QComboBox;
	triggerEdge_->setObjectName(QStringLiteral("triggerEdge"));
	triggerEdge_->addItem(tr("Rising"), int(ChartView::TriggerEdge::Rising));
	triggerEdge_->addItem(tr("Falling"), int(ChartView::TriggerEdge::Falling));
	triggerEdge_->addItem(tr("Either"), int(ChartView::TriggerEdge::Either));
	triggerEdge_->setToolTip(tr("Rising: from below the level to it or above; Falling: the other way; Either: both"));
	triggerLevel_ = new QLineEdit;
	triggerLevel_->setObjectName(QStringLiteral("triggerLevel"));
	auto *validator = new QDoubleValidator(triggerLevel_);
	validator->setLocale(QLocale::c());
	triggerLevel_->setValidator(validator);
	/* as wide as a level of six digits with its sign and exponent ("-0.000123457", "-1.23457e+06"): 90 px cut them */
	triggerLevel_->ensurePolished();
	int levelRoom = 0;
	for (const double widest : { -0.000888888, -8.88888e+88 })
		levelRoom = std::max(levelRoom, triggerLevel_->fontMetrics().horizontalAdvance(ChartView::levelText(widest)));
	const int levelFrame = triggerLevel_->style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, triggerLevel_);
	triggerLevel_->setFixedWidth(std::max(90, levelRoom + 2 * levelFrame + 4 + 6)); /* 2 px of QLineEdit's own a side */
	triggerLevel_->setAlignment(Qt::AlignRight);
	triggerLevel_->setToolTip(tr("The level, in the line's unit: a dashed line on the chart that can be dragged"));
	triggerMode_ = new QComboBox;
	triggerMode_->setObjectName(QStringLiteral("triggerMode"));
	triggerMode_->addItem(tr("Auto"), int(ChartView::TriggerMode::Auto));
	triggerMode_->addItem(tr("Normal"), int(ChartView::TriggerMode::Normal));
	triggerMode_->addItem(tr("Single"), int(ChartView::TriggerMode::Single));
	triggerMode_->setToolTip(tr("Auto: holds on each crossing; when none comes for a window's length after the hold-off, "
			"it runs live until the next. Normal: holds on each crossing and stays held until the next one, however long. "
			"Single: holds on the first crossing and stops; Arm for another."));
	/* the hold-off: the window's length by default (a picture per window), or a time typed */
	triggerHoldoff_ = new QComboBox;
	triggerHoldoff_->setObjectName(QStringLiteral("triggerHoldoff"));
	triggerHoldoff_->setEditable(true);
	triggerHoldoff_->setInsertPolicy(QComboBox::NoInsert);
	triggerHoldoff_->addItem(tr("window"), -1.0);
	for (double seconds : { 0.0, 0.001, 0.01, 0.1, 1.0 })
		triggerHoldoff_->addItem(seconds > 0 ? secondsText(seconds) : ltrPiece(QStringLiteral("0 s")), seconds);
	triggerHoldoff_->setMinimumWidth(90);
	triggerHoldoff_->setToolTip(tr("Hold-off: after a crossing, no other counts for this long (0 to 10 s); window: the "
			"window's length, one picture a window. Armed again when it has passed and the view is full"));
	triggerPosition_ = new QSpinBox;
	triggerPosition_->setObjectName(QStringLiteral("triggerPosition"));
	triggerPosition_->setRange(0, int(std::lround(ChartView::TRIGGER_AT_MAX * 100)));
	triggerPosition_->setSuffix(QStringLiteral(" %"));
	triggerPosition_->setToolTip(tr("Where the crossing sits in the window, from its left (0 to 90 %): the mark under the "
			"chart, which can be dragged"));
	triggerArm_ = new QPushButton(tr("Arm"));
	triggerArm_->setObjectName(QStringLiteral("triggerArm"));
	triggerArm_->setToolTip(tr("Wait for one more crossing"));
	{
		/* Arm or Force (showTriggerState), plain or primary: as wide as the widest, so the row keeps its length */
		QSize most;
		for (const bool primary : { false, true }) {
			triggerArm_->setProperty("primary", primary);
			repolish(triggerArm_);
			for (const QString &label : { tr("Arm"), tr("Force") }) {
				triggerArm_->setText(label);
				most = most.expandedTo(triggerArm_->sizeHint());
			}
		}
		triggerArm_->setProperty("primary", false);
		repolish(triggerArm_);
		triggerArm_->setText(tr("Arm"));
		triggerArm_->setFixedWidth(most.width());
	}
	triggerArm_->setVisible(false); /* Single, and Force while Normal waits (showTriggerState) */
	/* the level halfway in what the line shows: the same rule as a line watched for the first time (midRange) */
	triggerFind_ = new QPushButton(tr("Find level"));
	triggerFind_->setObjectName(QStringLiteral("triggerFindLevel"));
	triggerFind_->setToolTip(tr("Set the level halfway between the line's lowest and highest in view"));
	triggerState_ = new ElidedLabel;
	triggerState_->setObjectName(QStringLiteral("triggerState"));
	triggerUnit_ = new QLabel;
	triggerUnit_->setObjectName(QStringLiteral("triggerUnit"));
	/* the place's label named, apart from the hold-off's box: "hold-off [window] at [20 %]" read as one phrase */
	auto *positionLabel = mutedLabel(tr("position"));
	positionLabel->setToolTip(tr("Where the crossing sits in the window; or drag the T ▼ flag above the chart"));
	/* what is watched and how on the first part, when and the buttons with the state after (TriggerRow: two lines
	 * when one does not fit) */
	QHBoxLayout *row = rowWidget->early();
	row->addWidget(mutedLabel(tr("Trigger")));
	row->addWidget(triggerLine_);
	row->addWidget(triggerEdge_);
	row->addWidget(mutedLabel(tr("level")));
	row->addWidget(triggerLevel_);
	row->addWidget(triggerUnit_);
	row->addWidget(triggerFind_);
	row->addWidget(triggerMode_);
	row = rowWidget->tail();
	row->addWidget(mutedLabel(tr("hold-off")));
	row->addWidget(triggerHoldoff_);
	row->addSpacing(6);
	row->addWidget(positionLabel);
	row->addWidget(triggerPosition_);
	row->addWidget(triggerArm_);
	/* the row can end what it shows: Off unticks Display -> Trigger, so the menu, the chip's entry and the row agree.
	 * Beside the other buttons, not at the row's far end where the state's room pushed it (the owner: too far away) */
	triggerOff_ = new QPushButton(tr("Off"));
	triggerOff_->setObjectName(QStringLiteral("triggerOff"));
	triggerOff_->setToolTip(tr("Turn the trigger off (as Display → Trigger)"));
	triggerOff_->setCursor(Qt::PointingHandCursor);
	row->addWidget(triggerOff_);
	row->addSpacing(8);
	row->addWidget(triggerState_, 1);
	triggerRow_->hide();

	const QSettings settings;
	triggerMode_->setCurrentIndex(std::max(0, triggerMode_->findData(settings.value(settingKey("triggerMode"), 1).toInt())));
	/* another line: its own level and edge in the boxes, then armed on it */
	connect(triggerLine_, &QComboBox::activated, this, [this] {
		showLineSettings();
		applyTrigger();
	});
	for (QComboBox *box : { triggerEdge_, triggerMode_ })
		connect(box, &QComboBox::activated, this, &ChartTab::applyTrigger);
	connect(triggerHoldoff_, &QComboBox::activated, this, &ChartTab::applyHoldoffText);
	connect(triggerHoldoff_->lineEdit(), &QLineEdit::editingFinished, this, &ChartTab::applyHoldoffText);
	connect(triggerPosition_, &QSpinBox::valueChanged, this, [this](int percent) {
		if (std::lround(chart_->view()->triggerPosition() * 100) == percent) return; /* the mark dragged: shown here */
		chart_->view()->setTriggerPosition(percent / 100.0);
		QSettings().setValue(settingKey("triggerPosition"), percent / 100.0);
	});
	connect(triggerLevel_, &QLineEdit::editingFinished, this, [this] {
		bool ok = false;
		const double level = QLocale::c().toDouble(triggerLevel_->text().trimmed(), &ok);
		const int key = triggerLine_->currentData().toInt();
		if (!ok || triggerLine_->currentIndex() < 0) {
			showLineSettings();
			return;
		}
		ChartView *view = chart_->view();
		if (view->triggerOn() && view->triggerKey() == key) {
			/* the six digits of the level as it is, nothing typed: it keeps the rest of its digits (applyTrigger) */
			if (triggerLevel_->text().trimmed() == ChartView::levelText(view->triggerSettings(key).level)) return;
			view->setTriggerLevel(level);
		} else {
			view->setTriggerSettings(key, { level, ChartView::TriggerEdge(triggerEdge_->currentData().toInt()) });
		}
		saveTriggerSettings();
	});
	connect(triggerArm_, &QPushButton::clicked, this, [this] {
		if (triggerArm_->property("force").toBool()) chart_->view()->forceTrigger();
		else chart_->view()->armTrigger();
		showTriggerState();
	});
	connect(triggerFind_, &QPushButton::clicked, this, [this] {
		if (triggerLine_->currentIndex() < 0) return;
		const int key = triggerLine_->currentData().toInt();
		ChartView *view = chart_->view();
		const double level = view->midRange(key);
		if (view->triggerOn() && view->triggerKey() == key) view->setTriggerLevel(level);
		else view->setTriggerSettings(key, { level, ChartView::TriggerEdge(triggerEdge_->currentData().toInt()) });
		showLineSettings();
		saveTriggerSettings();
	});
	connect(triggerOff_, &QPushButton::clicked, this, [this] { trigger_->setChecked(false); });
	return triggerRow_;
}

void ChartTab::fillTriggerLines() {
	const QString chosen = triggerLine_->currentText().isEmpty()
			? QSettings().value(settingKey("triggerLine")).toString() : triggerLine_->currentText();
	const QSignalBlocker quiet(triggerLine_);
	triggerLine_->clear();
	triggerKeys_.clear();
	for (const ChartView::Info &line : chart_->view()->lines()) {
		triggerLine_->addItem(stateDot(line.color, triggerLine_->devicePixelRatioF()), noMnemonic(line.name), line.key);
		triggerKeys_ << line.key;
	}
	/* the line chosen gone (removed from the chart): none, never another line in its place (the chart would hold on a
	 * line nobody chose, and the one saved would be overwritten). The closed box shows only what its list holds: the gone
	 * name there read as chosen while the open list did not hold it, so "choose a line", and the tooltip says which line
	 * it waits for (chosen again when it is back) */
	const int index = triggerLine_->findText(noMnemonic(chosen));
	triggerLine_->setCurrentIndex(index >= 0 ? index : chosen.isEmpty() ? 0 : -1);
	showLineSettings();
	if (triggerLine_->currentIndex() < 0)
		triggerLine_->setToolTip(chosen.isEmpty() ? tr("The line watched: a register, a math line or a fast line on the chart")
				: tr("%1 is not on the chart: plot it again, or choose another line").arg(ltrPiece(noMnemonic(chosen))));
}

/* the boxes show the line chosen's own level and edge (kept by its name; a line never set: its mid-range) */
void ChartTab::showLineSettings() {
	/* "choose a line" muted, a prompt, not read as a line of that name; a line chosen in the text's colour */
	const bool prompt = triggerLine_->currentIndex() < 0;
	if (triggerLine_->property("prompt").toBool() != prompt) {
		triggerLine_->setProperty("prompt", prompt);
		repolish(triggerLine_);
	}
	if (prompt) { /* no line chosen: no level or unit of a line the box does not hold */
		triggerLevel_->clear();
		triggerUnit_->clear();
		triggerUnit_->hide();
		return;
	}
	/* a line chosen: the usual tooltip again (fillTriggerLines names the gone one while none is) */
	triggerLine_->setToolTip(tr("The line watched: a register, a math line or a fast line on the chart"));
	const ChartView::TriggerSettings settings = chart_->view()->triggerSettings(triggerLine_->currentData().toInt());
	triggerLevel_->setText(ChartView::levelText(settings.level));
	/* the unit beside the box: the level is in it, as the tag on the chart writes it */
	QString unit;
	for (const ChartView::Info &line : chart_->view()->lines())
		if (line.key == triggerLine_->currentData().toInt()) unit = line.unit;
	triggerUnit_->setText(unit);
	triggerUnit_->setVisible(!unit.isEmpty());
	triggerEdge_->setCurrentIndex(std::max(0, triggerEdge_->findData(int(settings.edge))));
}

/* the hold-off picked or typed: "window", or a time ("50 ms", "0"), 0 to 10 s */
void ChartTab::applyHoldoffText() {
	const int preset = triggerHoldoff_->findText(triggerHoldoff_->currentText());
	double seconds = preset >= 0 ? triggerHoldoff_->itemData(preset).toDouble() : parseSeconds(triggerHoldoff_->currentText());
	if (preset < 0 && seconds < 0) { /* not a time: back to what is in effect */
		showHoldoff();
		return;
	}
	if (seconds >= 0) seconds = std::min(seconds, ChartView::MAX_HOLDOFF);
	chart_->view()->setTriggerHoldoff(seconds);
	QSettings().setValue(settingKey("triggerHoldoff"), chart_->view()->triggerHoldoff());
	showHoldoff();
}

void ChartTab::showHoldoff() {
	const double seconds = chart_->view()->triggerHoldoff();
	triggerHoldoff_->setEditText(seconds < 0 ? triggerHoldoff_->itemText(0) : seconds > 0 ? secondsText(seconds)
			: ltrPiece(QStringLiteral("0 s")));
}

void ChartTab::saveTriggerSettings() {
	QSettings().setValue(settingKey("triggerLevels"), chart_->view()->triggerSettingsTexts());
}

void ChartTab::triggerOnLine(int key) {
	if (!trigger_->isVisible()) return; /* a recording: nothing comes after the file */
	fillTriggerLines();
	const int index = triggerLine_->findData(key);
	if (index < 0) return;
	triggerLine_->setCurrentIndex(index);
	showLineSettings();
	if (trigger_->isChecked()) applyTrigger();
	else trigger_->setChecked(true); /* the row shown, armed on the line (its toggle) */
}

void ChartTab::applyTrigger() {
	if (!trigger_->isChecked()) return;
	bool ok = false;
	const double level = QLocale::c().toDouble(triggerLevel_->text().trimmed(), &ok);
	if (triggerLine_->currentIndex() < 0) {
		if (chart_->view()->triggerOn()) chart_->view()->stopTrigger();
	} else {
		/* the box shows the line's level to 6 digits: it is written back only when it says another (typed), so a level
		 * dragged to 0.1234567 stays as it is through a change of the mode or an Arm */
		const int key = triggerLine_->currentData().toInt();
		const double kept = chart_->view()->triggerSettings(key).level;
		const bool typed = ok && triggerLevel_->text().trimmed() != ChartView::levelText(kept);
		chart_->view()->setTrigger(key, typed ? level : kept, ChartView::TriggerEdge(triggerEdge_->currentData().toInt()),
				ChartView::TriggerMode(triggerMode_->currentData().toInt()));
		QSettings settings;
		settings.setValue(settingKey("triggerLine"), chart_->view()->lines().value(triggerLine_->currentIndex()).name);
		settings.setValue(settingKey("triggerMode"), triggerMode_->currentData().toInt());
		saveTriggerSettings();
	}
	showTriggerState();
}

/* The same state as the chart's corner (ChartView::triggerPhase), in its words, changing only when it does: no
 * crossing's time and no number while crossings keep coming (a time rewritten at each, then a rate of them changing
 * its digits, made the text dance; neither reference scope shows a rate). Single's crossing is one: its time stays */
QString ChartTab::triggerState() const {
	const ChartView *view = chart_->view();
	if (!view->triggerOn()) return trigger_->isChecked() ? tr("no line to watch") : QString();
	switch (view->triggerPhase()) {
	case ChartView::TriggerPhase::Off: return QString();
	case ChartView::TriggerPhase::Stopped: return tr("Stopped · Run to arm");
	case ChartView::TriggerPhase::FreeRunning: return tr("Auto · free running");
	case ChartView::TriggerPhase::Waiting: /* a level the line does not reach says so: it would wait for ever */
		if (!view->triggerStoppedName().isEmpty()) return view->triggerStateText(); /* "Normal · waiting (ADC stopped)" */
		return view->triggerLevelBeyondLine() > 0 ? tr("waiting: level above the line's range")
				: view->triggerLevelBeyondLine() < 0 ? tr("waiting: level below the line's range")
				/* Normal back to waiting after a capture: when it was, a fixed time (a counter would run all the
				 * while, which the state's rule forbids); it changes with the state alone */
				: view->triggerMode() == ChartView::TriggerMode::Normal && std::isfinite(view->triggeredAt())
				? tr("Normal · waiting, last at %1", "the time of the last crossing held").arg(QDateTime::fromMSecsSinceEpoch(
						view->epochMs() + qint64(std::llround(view->triggeredAt() * 1000))).toString(QStringLiteral("HH:mm:ss")))
				: tr("waiting for a crossing");
	case ChartView::TriggerPhase::Triggered: return view->triggerStateText(); /* "Normal · triggered", as the corner */
	case ChartView::TriggerPhase::Done: {
		const qint64 ms = view->epochMs() + qint64(std::llround(view->triggeredAt() * 1000));
		return tr("Single · complete at %1").arg(QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("HH:mm:ss.zzz")));
	}
	}
	return QString();
}

void ChartTab::showTriggerState() {
	const QString text = triggerState();
	if (triggerState_->fullText() != text) triggerState_->setFullText(text);
	/* Arm only where it does something: Single, the primary button while Single holds its crossing. While Normal or
	 * Single waits it is Force (a scope's Force Trigger), one button for both, so the row keeps its length */
	const ChartView::TriggerPhase phase = chart_->view()->triggerPhase();
	const bool single = triggerMode_->currentData().toInt() == int(ChartView::TriggerMode::Single);
	const bool force = phase == ChartView::TriggerPhase::Waiting
			&& triggerMode_->currentData().toInt() != int(ChartView::TriggerMode::Auto);
	triggerArm_->setVisible(single || force);
	if (triggerArm_->property("force").toBool() != force) {
		triggerArm_->setProperty("force", force);
		triggerArm_->setText(force ? tr("Force") : tr("Arm"));
		triggerArm_->setToolTip(force ? tr("Hold the view now, as if the line crossed") : tr("Wait for one more crossing"));
	}
	const bool primary = phase == ChartView::TriggerPhase::Done;
	if (triggerArm_->property("primary").toBool() != primary) {
		triggerArm_->setProperty("primary", primary);
		repolish(triggerArm_);
	}
	showHoldButton();
}

void ChartTab::showHoldButton() {
	const ChartView *view = chart_->view();
	const bool trigger = view->triggerOn();
	const bool running = trigger ? view->triggerRunning() : chart_->live();
	const QString text = trigger ? (running ? tr("Stop") : tr("Run")) : running ? tr("Hold") : tr("Live");
	/* stopped by the user: in the warn colour, as the state corner's "Stopped · Run to arm" (one state, one colour) */
	const bool stopped = trigger && view->triggerPhase() == ChartView::TriggerPhase::Stopped;
	if (holdButton_->text() == text && holdButton_->property("live").toBool() == running
			&& holdButton_->property("stopped").toBool() == stopped)
		return;
	holdButton_->setText(text);
	/* the icons: the same size, drawn (the font's pause and play glyphs are not) */
	holdButton_->setIcon(running ? mediaIcon(MediaIcon::Pause, Theme::colors().text)
			: mediaIcon(MediaIcon::Play, stopped ? Theme::colors().warn : QColor(Qt::white)));
	holdButton_->setProperty("stopped", stopped);
	holdButton_->setToolTip(trigger ? tr("The trigger is on. Stop: no crossing counts, the picture and its T stay. Run: "
			"armed again in its mode, from now.\nDragging the chart stops it too.")
			: tr("Hold the view where it is (the memory keeps filling). Live: follow now again.\n"
				"Dragging the chart holds it too."));
	holdButton_->setProperty("live", running);
	repolish(holdButton_);
}

void ChartTab::refreshStatus() {
	/* narrow: whole parts go (infoText), the count stays longest; all of it in the tooltip */
	const QString info = shown_ ? infoText(chartInfo_->contentsRect().width()) : QString();
	/* room for the count at least: at the narrowest window the buttons took the whole row and the line was empty */
	const int least = shown_ ? chartInfo_->fontMetrics().horizontalAdvance(infoText(0)) + 2 + chartInfo_->width()
			- chartInfo_->contentsRect().width() : chartInfo_->minimumWidth();
	if (chartInfo_->minimumWidth() != least) {
		chartInfo_->setMinimumWidth(least);
		/* cut now: the room at once, not at the next pass. Only then: it paints the chart once, also a held one */
		if (chartInfo_->width() < least && layout()) layout()->activate();
	}
	chartInfo_->setText(info);
	const QString tip = (shown_ ? infoText() + QStringLiteral("\n\n") : QString()) + infoTip();
	if (chartInfo_->toolTip() != tip) chartInfo_->setToolTip(tip);
	if (lanes_->isChecked()) showYControls(); /* the current lane's unit: its lines may have gone */
	if (lanes_->isChecked() || chart_->yAuto()) showYRange(false); /* Auto (a lane's too) follows what is shown */
	if (trigger_->isChecked()) { /* the lines may have changed; the state moves on (Normal armed again) */
		QVector<int> keys;
		for (const ChartView::Info &line : chart_->view()->lines()) keys << line.key;
		if (keys != triggerKeys_) { /* the line watched gone: the trigger stops ("no line to watch"); back: armed again */
			fillTriggerLines();
			const int wanted = triggerLine_->currentIndex() >= 0 ? triggerLine_->currentData().toInt() : -1;
			if (chart_->view()->triggerKey() != wanted) applyTrigger();
		}
		showTriggerState();
	}
	bool over = false;
	double kept = -1, samples = -1;
	if (!chart_->view()->fastTiers(kept, samples)) kept = samples = -1;
	QString full;
	const QString need = shown_ ? ramNeedText(chart_->view()->bytesNeeded(), chart_->view()->ramBudget(),
			chart_->memory(), over, chart_->view()->ramLimit(), freeMB_, kept, samples, &full) : QString();
	ramNeed_->setText(ramNeed_->fontMetrics().elidedText(need, Qt::ElideRight, ramNeed_->contentsRect().width()));
	const QString needTip = full.isEmpty() ? ramNeedTip_ : full + QStringLiteral("\n\n") + ramNeedTip_;
	if (ramNeed_->toolTip() != needTip) ramNeed_->setToolTip(needTip);
	if (ramNeed_->property("warn").toBool() != over) {
		ramNeed_->setProperty("warn", over);
		ramNeed_->style()->unpolish(ramNeed_);
		ramNeed_->style()->polish(ramNeed_);
	}
}

QString ChartTab::ramNeedText(qint64 bytesNeeded, int ramMB, double memorySeconds, bool &over, int limitMB,
		qint64 freeMB, double tieredKept, double tieredSamples, QString *full) {
	over = false;
	if (full) full->clear();
	if (bytesNeeded <= 0) return {};
	constexpr double MB = 1024.0 * 1024.0;
	const double megabytes = double(bytesNeeded) / MB;
	/* one piece: "MB 122" in Arabic without it */
	const QString size = ltrPiece(megabytes < 1024
					? QStringLiteral("%1 MB").arg(std::max(1.0, std::round(megabytes)), 0, 'f', 0)
					: QStringLiteral("%1 GB").arg(megabytes / 1024, 0, 'f', 1));
	/* in whole minutes from 2 min, else whole seconds */
	const auto keptText = [](double kept) {
		return secondsText(kept >= 120 ? std::round(kept / 60) * 60 : std::round(kept));
	};
	const bool tiers = tieredSamples >= 0; /* fast lines' older samples as summaries: the tiers say what is kept */
	/* the row's room at the main window's narrowest holds the short text whole; the sentence goes in the tooltip */
	const auto said = [full](const QString &text, const QString &sentence) {
		if (full) *full = sentence.isEmpty() ? text : sentence;
		return text;
	};
	if (limitMB > 0 && limitMB < ramMB) { /* the free memory, not the RAM set, limits what is kept: said first */
		over = true;
		if (tiers)
			return said(tr("only %1 free: keeps %2 · %3 in full").arg(megabytesText(freeMB), keptText(tieredKept),
								keptText(tieredSamples)),
					tr("only %1 free: keeps about %2, the newest %3 with every sample and the rest as summaries")
							.arg(megabytesText(freeMB), keptText(tieredKept), keptText(tieredSamples)));
		return said(tr("only %1 free: keeps about %2").arg(megabytesText(freeMB),
				keptText(memorySeconds * std::min(1.0, limitMB / megabytes))), {});
	}
	over = megabytes > ramMB;
	if (!over) return said(tr("needs %1").arg(size), {});
	if (tiers)
		return said(tr("keeps %1 · %2 in full").arg(keptText(tieredKept), keptText(tieredSamples)),
				tr("needs %1 for every sample; keeps %2, the newest %3 with every sample and the rest as summaries")
						.arg(size, keptText(tieredKept), keptText(tieredSamples)));
	return said(tr("needs %1, keeps %2").arg(size, keptText(memorySeconds * ramMB / megabytes)), {});
}

void ChartTab::resizeEvent(QResizeEvent *event) {
	arrangeRamNote();
	QWidget::resizeEvent(event);
}

/* The note beside RAM stays on the first row while the room the row's controls leave holds the widest text it can
 * show; else it takes a line of its own under the row (the main window's narrowest left it 24 px, with Older samples
 * shown), so it is never cut. Decided by the width and Older samples alone, not by the text shown: the chart's height
 * does not move when the note's numbers change. Older samples goes down with it: on the first row it held the window
 * wider than 1280 px. A recording has no note: it stays in its place there */
void ChartTab::arrangeRamNote() {
	const int older = olderLabel_->sizeHint().width() + older_->sizeHint().width() + 2 * axesRow_->spacing();
	const bool below = !recording_ && width() < axesRow_->sizeHint().width() + (olderBelow_ ? older : 0) + ramNoteRoom();
	const bool olderDown = below && !older_->isHidden();
	if (olderDown != olderBelow_) {
		olderBelow_ = olderDown;
		QHBoxLayout *from = olderDown ? axesRow_ : noteRow_;
		if (olderDown) olderAt_ = axesRow_->indexOf(olderLabel_);
		from->removeWidget(olderLabel_);
		from->removeWidget(older_);
		if (olderDown) {
			noteRow_->insertWidget(0, olderLabel_);
			noteRow_->insertSpacing(1, axesRow_->spacing());
			noteRow_->insertWidget(2, older_);
			noteRow_->insertSpacing(3, 2 * axesRow_->spacing());
		} else {
			while (noteRow_->count() > 0 && !noteRow_->itemAt(0)->widget()) delete noteRow_->takeAt(0);
			axesRow_->insertWidget(olderAt_, olderLabel_);
			axesRow_->insertWidget(olderAt_ + 1, older_);
		}
		ramNoteAt_ += olderDown ? -2 : 2; /* its place, after them */
	}
	if (below == ramNoteBelow_) return;
	ramNoteBelow_ = below;
	if (below) {
		axesRow_->removeWidget(ramNeed_);
		axesRow_->insertStretch(ramNoteAt_, 1); /* the row's groups as they were */
		noteRow_->addWidget(ramNeed_, 1);
	} else {
		noteRow_->removeWidget(ramNeed_);
		delete axesRow_->takeAt(ramNoteAt_);
		axesRow_->insertWidget(ramNoteAt_, ramNeed_, 1);
	}
}

/* the widest of the note's texts, with long numbers ("100.0 GB", "100 min"), in this language and font; those of
 * summaries only with Older samples shown */
int ChartTab::ramNoteRoom() const {
	constexpr qint64 GB = qint64(1024) * 1024 * 1024;
	const QFontMetrics metrics = ramNeed_->fontMetrics();
	bool over = false;
	int most = 0;
	const bool tiers = !older_->isHidden();
	for (const QString &text : { ramNeedText(qint64(100) * GB, 512, 1200000, over),
				 ramNeedText(qint64(100) * GB, 2048, 1200000, over, 1024, 2150),
				 tiers ? ramNeedText(qint64(100) * GB, 512, 6000, over, 0, -1, 6000, 100) : QString(),
				 tiers ? ramNeedText(qint64(100) * GB, 2048, 6000, over, 1024, 2150, 6000, 100) : QString() })
		most = std::max(most, metrics.horizontalAdvance(text));
	return most + 12;
}

qint64 ChartTab::ramReserveMB() {
	return std::max<qint64>(1024, physicalMemoryMB() / 10);
}

int ChartTab::effectiveRamMB(int chosenMB, qint64 heldMB, qint64 freeMB) {
	if (freeMB < 0) return chosenMB;
	return int(std::clamp<qint64>(heldMB + freeMB - ramReserveMB(), RAM_FLOOR_MB, std::max(chosenMB, RAM_FLOOR_MB)));
}

/* The free memory against the RAM set. What the chart holds counts as its own (what its trims let go and is not freed
 * yet too: else every reading before the frees would lower the limit again). The free memory moves all the time: a
 * new limit only for a step worth a trim (a twentieth, 64 MB at least), or on and off, so the lines are not trimmed
 * a little at every reading */
void ChartTab::watchFreeMemory() {
	ChartView *view = chart_->view();
	constexpr qint64 MiB = 1024 * 1024;
	const qint64 held = view->bytesHeld() + view->bytesReleasing();
	freeMB_ = testFreeMB_ >= 0 ? std::max<qint64>(0, testFreeMB_ + (testHeldAt_ - held) / MiB) : availableMemoryMB();
	const int effective = effectiveRamMB(view->ramBudget(), held / MiB, freeMB_);
	const int limit = effective < view->ramBudget() ? effective : 0, now = view->ramLimit();
	if ((limit == 0) != (now == 0) || std::abs(limit - now) >= std::max(64, now / 20)) view->setRamLimit(limit);
	const QString tip = ramTip();
	if (ram_->toolTip() != tip) ram_->setToolTip(tip);
}

void ChartTab::setTestFreeMemory(qint64 megabytes) {
	testFreeMB_ = megabytes;
	testHeldAt_ = chart_->view()->bytesHeld() + chart_->view()->bytesReleasing();
	watchFreeMemory();
}

QString ChartTab::ramTip() const {
	QString tip = tr("The most memory the chart's samples take, all the lines together (2 GB by default). Pick one "
			"or type any size: 3000, 3000 MB, 3 GB.\nWith many fast lines the Memory holds less than asked, and the "
			"memory strip says \"RAM budget reached\": the chart lets the oldest go, a recording's file keeps every "
			"sample. At most three quarters of this computer's memory (%1 GB).")
			.arg(maxRamMB() / 1024.0, 0, 'f', 1);
	if (freeMB_ < 0) return tip;
	const ChartView *view = chart_->view();
	tip += QStringLiteral("\n\n");
	if (view->ramLimit() > 0)
		tip += tr("Free now: %1, so the chart keeps within %2 of the %3 set: its oldest go before the computer pages "
				"to disk (which slows everything).").arg(megabytesText(freeMB_), megabytesText(view->ramInUse()),
				megabytesText(view->ramBudget()));
	else
		tip += tr("Free now: %1. With less free than the RAM set, the chart keeps within what is free.")
				.arg(megabytesText(freeMB_));
	return tip;
}

void ChartTab::themeChanged() {
	chart_->update();
	showYRange(false); /* the Auto boxes' grey */
	/* the pause icon is drawn in the theme's text colour, a stopped trigger's Run in its warn colour */
	if (holdButton_->property("live").toBool()) holdButton_->setIcon(mediaIcon(MediaIcon::Pause, Theme::colors().text));
	else if (holdButton_->property("stopped").toBool()) holdButton_->setIcon(mediaIcon(MediaIcon::Play, Theme::colors().warn));
}

/* ----------------------------------------------------------------- the axes */

void ChartTab::applyWindowText() {
	const int preset = window_->findText(window_->currentText());
	double seconds = preset >= 0 ? window_->itemData(preset).toDouble() : parseSeconds(window_->currentText());
	if (!(seconds > 0)) {
		showLength(window_, secondsText(chart_->window())); /* not a length: back to what is shown */
		return;
	}
	seconds = std::clamp(seconds, MIN_TYPED_WINDOW, ChartView::MAX_SPAN);
	chart_->setWindow(seconds);
	showLength(window_, secondsText(seconds));
	QSettings().setValue(settingKey("window"), seconds);
}

QString ChartTab::yFieldText(double value, bool manual) {
	/* Auto: four digits, but the whole part always (17420, not 1.742e+04, which the six-digit field cut to ".742e+04") */
	const int whole = std::abs(value) >= 1 ? int(std::floor(std::log10(std::abs(value)))) + 1 : 1;
	return QString::number(value, 'g', manual ? 6 : std::clamp(whole, 4, 6));
}

/* as yFieldText, but with fewer digits when that does not fit the box: a number cut at its left edge ("3001e+06" of
 * 2.53001e+06) reads as another number */
QString ChartTab::yFieldShown(const QLineEdit *field, double value, bool manual) {
	QString text = yFieldText(value, manual);
	const QMargins margins = field->textMargins();
	const int frame = field->style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, field);
	const int room = field->width() - 2 * frame - 4 - margins.left() - margins.right(); /* 2 px of QLineEdit's own a side */
	const QFontMetrics metrics = field->fontMetrics();
	for (int digits = 5; digits >= 1 && metrics.horizontalAdvance(text) > room; digits--) {
		text = QString::number(value, 'g', digits);
		text.replace(QLatin1String("e+0"), QLatin1String("e")).replace(QLatin1String("e-0"), QLatin1String("e-"))
				.replace(QLatin1String("e+"), QLatin1String("e")); /* 2.53e6: the box's validator and the C locale read it */
	}
	return text;
}

void ChartTab::applyDrawing(int choice) {
	const auto drawing = ChartView::Drawing(std::clamp(choice, int(ChartView::Drawing::Auto), int(ChartView::Drawing::Cpu)));
	ChartView *view = chart_->view();
	view->setDrawing(drawing);
	/* the choice ticked in the menu (the first of its kind); who draws now in the button's tooltip */
	bool ticked = false;
	for (QAction *action : drawingChoices_->actions()) {
		const bool it = !ticked && action->data().toInt() == int(drawing);
		action->setChecked(it);
		ticked = ticked || it;
	}
	/* the card saved is no longer there: the CPU draws, and says so */
	if (!ticked) drawingChoices_->actions().last()->setChecked(true);
	showDisplayState();
	logDrawing();
}

QString ChartTab::displayState() const {
	const QString onOff[] = { tr("off"), tr("on") };
	return tr("Normalise %1 · Lanes %2 · Smooth %3 · Trigger %4 · Hover values %5 · Fine detail %6 · drawn by the %7")
			.arg(onOff[normalize_->isChecked()], onOff[lanes_->isChecked()], onOff[smooth_->isChecked()],
					onOff[trigger_->isChecked()], onOff[hoverValues_->isChecked()], onOff[fineDetail_->isChecked()],
					chart_->view()->drawingName());
}

void ChartTab::showDisplayState() {
	displayButton_->setToolTip(tr("Display: how the lines are drawn. Now: %1.\nDrawing: Auto takes a dedicated "
			"graphics card when there is one, else the CPU (the processor's graphics draws slower than the CPU on a large "
			"screen). A card draws many fast lines at the display's rate; if it fails, the CPU takes over and the Log "
			"says why.").arg(displayState()));
}

void ChartTab::logDrawing() {
	if (!drawingFailure_.isEmpty())
		emit logged(LogLevel::Warning, tr("chart: the GPU does not draw (%1): the CPU does").arg(drawingFailure_));
	drawingFailure_.clear();
	if (chart_->view()->openingGpu()) return; /* said once the card is ready (drawingChanged) */
	emit logged(LogLevel::Info, tr("chart: the lines drawn by the %1").arg(chart_->view()->drawingName()));
}

/* a size within MIN_RAM_MB .. maxRamMB(); anything else: back to what is set */
void ChartTab::applyRamText() {
	const int preset = ram_->findText(ram_->currentText());
	const int typed = preset >= 0 ? ram_->itemData(preset).toInt() : parseRam(ram_->currentText());
	if (typed > 0) {
		chart_->view()->setRamBudget(std::clamp(typed, int(ChartView::MIN_RAM_MB), maxRamMB()));
		QSettings().setValue(settingKey("ramMB"), chart_->view()->ramBudget());
		watchFreeMemory(); /* the limit against the new RAM at once */
	}
	showLength(ram_, ramText(chart_->view()->ramBudget()));
}

void ChartTab::applyMemoryText() {
	const int preset = memory_->findText(memory_->currentText());
	const double seconds = preset >= 0 ? memory_->itemData(preset).toDouble() : parseSeconds(memory_->currentText());
	if (!(seconds > 0)) {
		showLength(memory_, secondsText(chart_->memory()));
		return;
	}
	chart_->setMemory(seconds);
	showLength(memory_, secondsText(chart_->memory()));
	showLength(window_, secondsText(chart_->window())); /* the view fits in the memory */
	QSettings().setValue(settingKey("memory"), chart_->memory());
}

void ChartTab::showYRange(bool save, bool typed) {
	/* Lanes: the current lane's range (saved with the lanes' ranges, chart/laneY); without, the plot's */
	const ChartView *view = chart_->view();
	const int lane = lanes_->isChecked() ? view->currentLane() : -1;
	const bool manual = lane >= 0 ? !view->laneYAuto(lane) : !chart_->yAuto();
	const bool log = lane >= 0 ? view->laneYLog(lane) : chart_->yLog();
	const int mode = log ? YLog : manual ? YManual : YAuto;
	if (yMode_->currentIndex() != mode) yMode_->setCurrentIndex(mode);
	/* a box being typed in keeps its text, unless the typing was just taken: then it shows what was made of it (a min
	 * above the max swapped, 12 and 12 as 12 and 13, a refused Log min), or leaving it applied the old text again */
	if (typed || !yMin_->hasFocus()) yMin_->setText(yFieldShown(yMin_, lane >= 0 ? view->laneYLo(lane) : chart_->yLo(), manual));
	if (typed || !yMax_->hasFocus()) yMax_->setText(yFieldShown(yMax_, lane >= 0 ? view->laneYHi(lane) : chart_->yHi(), manual));
	/* Auto: the fields in grey, they only show what the chart does */
	const QString look = manual ? QString() : QStringLiteral("color:%1").arg(Theme::colors().muted.name());
	if (yMin_->styleSheet() != look) {
		yMin_->setStyleSheet(look);
		yMax_->setStyleSheet(look);
	}
	if (!save || lane >= 0) return;
	QSettings settings;
	settings.setValue(settingKey("yAuto"), !manual);
	settings.setValue(settingKey("yLog"), chart_->yLog());
	if (manual) {
		settings.setValue(settingKey("yMin"), chart_->yLo());
		settings.setValue(settingKey("yMax"), chart_->yHi());
	}
}

void ChartTab::applyYFields() {
	bool lowOk = false, highOk = false;
	double low = QLocale::c().toDouble(yMin_->text().trimmed(), &lowOk);
	double high = QLocale::c().toDouble(yMax_->text().trimmed(), &highOk);
	if (!lowOk || !highOk) {
		showYRange(true, true);
		return;
	}
	ChartView *view = chart_->view();
	const int lane = lanes_->isChecked() ? view->currentLane() : -1;
	if (lane >= 0) { /* Lanes: the current lane's range */
		const bool laneManual = !view->laneYAuto(lane);
		if (yMin_->text().trimmed() == yFieldShown(yMin_, view->laneYLo(lane), laneManual)
				&& yMax_->text().trimmed() == yFieldShown(yMax_, view->laneYHi(lane), laneManual))
			return; /* no change */
		if (low > high) std::swap(low, high);
		if (high - low < 1e-12) high = view->laneYLog(lane) ? low * 10 : low + 1;
		view->setLaneYManual(lane, low, high); /* refused on the Log scale at 0 or below: the fields back */
		showYRange(false, true);
		return;
	}
	const bool manual = !chart_->yAuto();
	if (yMin_->text().trimmed() == yFieldShown(yMin_, chart_->yLo(), manual)
			&& yMax_->text().trimmed() == yFieldShown(yMax_, chart_->yHi(), manual))
		return; /* no change */
	if (low > high) std::swap(low, high);
	if (high - low < 1e-12) high = chart_->yLog() ? low * 10 : low + 1;
	chart_->setYManual(low, high); /* refused on the Log scale at 0 or below: the fields back to the range shown */
	showYRange(true, true);
}

/* --------------------------------------------------------- the measurements */

/* At once, then not again before MEASURE_FOLLOW_MS: a cursor dragged moves at every mouse move, and 64 lines over
 * minutes of samples measured at each held the chart near 17 frames a second. The last place is always measured.
 * While a cursor is dragged only A, B and B - A follow it: the rest over A..B (every sample between them, and the
 * columns fitted) comes once it is let go (cursorsChanged at the release), and meanwhile at the timer's pace; all of
 * it at every step held the chart near 51 frames a second with 64 lines */
void ChartTab::measureSoon() {
	if (measureFollow_.isActive()) {
		measurePending_ = true;
		return;
	}
	updateMeasures(chart_->view()->draggingCursor());
	measureFollow_.start();
}

/* A, B and B - A at once (a cursor dragged: cheap); all of it on the chart's threads, the table filled when it is in,
 * the window thread not waiting for it (64 lines over 5 min of 1000 Hz held it 35 ms) */
void ChartTab::updateMeasures(bool cursorsOnly) {
	ChartView *view = chart_->view();
	const QVector<ChartView::Info> lines = view->lines();
	QVector<int> lineKeys;
	for (const ChartView::Info &line : lines) lineKeys << line.key;
	if (lineKeys != measuredKeys_ || measures_->rowCount() != lines.size()) cursorsOnly = false; /* other lines: all */
	measureUpdates_++;
	if (!cursorsOnly) measureFullUpdates_++;
	QElapsedTimer timed;
	timed.start();
	const QString info = measuredRangeText();
	if (measureInfo_->text() != info) { /* written only when it changes: a new text lays the panel out again */
		measureInfo_->setText(info);
		measureInfoChanges_++;
	}
	if (cursorsOnly) {
		fillMeasures(lines, view->stats(lineKeys, true), true, timed);
		return;
	}
	lastMeasureKey_ = measureKeyNow(lineKeys);
	measureMs_ += timed.nsecsElapsed() / 1e6;
	view->measureAsync(lineKeys, [this, lines, lineKeys](const QVector<ChartView::Stats> &stats, double threadMs) {
		measureThreadMs_ += threadMs;
		QElapsedTimer filling;
		filling.start();
		QVector<int> now;
		for (const ChartView::Info &line : chart_->view()->lines()) now << line.key;
		if (now != lineKeys) { /* lines came or went meanwhile: measured again */
			updateMeasures();
			return;
		}
		fillMeasures(lines, stats, false, filling);
		measureFills_++;
	});
}

/* the measurements' key: the view's (ChartView::measureKey) and the columns shown */
QVector<double> ChartTab::measureKeyNow(const QVector<int> &keys) const {
	QVector<double> key = chart_->view()->measureKey(keys);
	for (int column = 0; column < measures_->columnCount(); column++) key << (measures_->isColumnHidden(column) ? 1 : 0);
	return key;
}

/* Every MEASURE_MS: all of it again only when what it depends on changed (a held view still, or with samples coming
 * after it, measures nothing); the totals since Clear follow each time, running sums, cheap. Not while a cursor is
 * dragged: A, B and B - A follow it, and all of it comes when it is let go. */
void ChartTab::measureTick() {
	ChartView *view = chart_->view();
	if (view->draggingCursor()) return;
	const QVector<ChartView::Info> lines = view->lines();
	QVector<int> keys;
	for (const ChartView::Info &line : lines) keys << line.key;
	if (keys != measuredKeys_ || measures_->rowCount() != lines.size() || measureKeyNow(keys) != lastMeasureKey_) {
		updateMeasures();
		return;
	}
	/* the line over the table too: its "totals since 14:03:12 (1 h 12 min)" goes on with the clock (it stood still on a
	 * held view, the full measurements not run again) */
	const QString info = measuredRangeText();
	if (measureInfo_->text() != info) {
		measureInfo_->setText(info);
		measureInfoChanges_++;
	}
	const QString none = QStringLiteral("—");
	for (int row = 0; row < lines.size(); row++) {
		const double total = view->total(lines[row].key);
		const QString text = std::isfinite(total)
				? measureText(total / 3600.0) + QStringLiteral(" ") + areaUnit(lines[row].unit, true) : none;
		QTableWidgetItem *item = measures_->item(row, ColTotal);
		if (item && item->text() != text) item->setText(text);
	}
}

void ChartTab::fillMeasures(const QVector<ChartView::Info> &lines, const QVector<ChartView::Stats> &stats,
		bool cursorsOnly, const QElapsedTimer &timed) {
	QVector<int> lineKeys;
	for (const ChartView::Info &line : lines) lineKeys << line.key;
	/* the cells written with the table's updates off: one repaint when they are all in, not one per cell */
	measures_->setUpdatesEnabled(false);
	const QString none = QStringLiteral("—");
	const QString needsSamples = tr("Needs samples: in this range the fast line keeps only summaries, the lowest and "
			"highest of each 256 samples (Older samples, beside RAM): its min, max and p2p are theirs");
	measures_->setRowCount(int(lines.size()));
	for (int row = 0; row < lines.size(); row++) {
		const ChartView::Info &line = lines[row];
		const ChartView::Stats &s = stats[row];
		const QString unit = line.unit.isEmpty() ? QString() : QStringLiteral(" ") + line.unit;
		const QStringList cells = {
			line.name,
			std::isfinite(s.atA) ? measureText(s.atA) + unit : none,
			std::isfinite(s.atB) ? measureText(s.atB) + unit : none,
			std::isfinite(s.atA) && std::isfinite(s.atB) ? measureText(s.atB - s.atA) + unit : none,
			s.ok ? measureText(s.min) + unit : none,
			s.ok ? measureText(s.max) + unit : none,
			s.ok && std::isfinite(s.mean) ? measureText(s.mean) + unit : none, /* NaN: over summaries only */
			s.ok && std::isfinite(s.rms) ? measureText(s.rms) + unit : none,
			s.ok && std::isfinite(s.std) ? measureText(s.std) + unit : none,
			s.ok ? measureText(s.p2p) + unit : none,
			s.ok && std::isfinite(s.integral)
					? measureText(s.integral) + QStringLiteral(" ") + areaUnit(line.unit, false) : none,
			s.ok && std::isfinite(s.integral)
					? measureText(s.integral / 3600.0) + QStringLiteral(" ") + areaUnit(line.unit, true) : none,
			std::isfinite(s.total) ? measureText(s.total / 3600.0) + QStringLiteral(" ") + areaUnit(line.unit, true) : none,
		};
		for (int column = 0; column < cells.size(); column++) {
			if (cursorsOnly && (column < ColAtA || column > ColDiff)) continue; /* A, B, B - A */
			QTableWidgetItem *item = measures_->item(row, column);
			if (!item) {
				item = new QTableWidgetItem;
				item->setTextAlignment(column == 0 ? (Qt::AlignLeft | Qt::AlignVCenter)
						: (Qt::AlignRight | Qt::AlignVCenter));
				measures_->setItem(row, column, item);
			}
			if (item->text() != cells[column]) item->setText(cells[column]);
			if (column == 0 && item->foreground().color() != line.color) item->setForeground(line.color);
			const bool samplesOnly = column == ColAtA || column == ColAtB || column == ColDiff || column == ColMean
					|| column == ColRms || column == ColStd || column == ColArea || column == ColAreaHours;
			const QString tip = s.summaries && samplesOnly && cells[column] == none ? needsSamples : QString();
			if (item->toolTip() != tip) item->setToolTip(tip);
		}
	}
	/* the table shown again (one repaint), and the time the update took for the timing aid */
	const auto done = [&] {
		measures_->setUpdatesEnabled(true);
		measureMs_ += timed.nsecsElapsed() / 1e6;
		measuresTimed_++;
	};
	if (cursorsOnly) { /* the columns fitted when all of it is measured */
		done();
		return;
	}
	/* the columns fit their contents, measured once; they only grow while the lines are the same, so the table does
	 * not jump as the values change */
	const bool sameLines = lineKeys == measuredKeys_;
	measuredKeys_ = lineKeys;
	QHeaderView *header = measures_->horizontalHeader();
	const QAbstractItemView *table = measures_; /* QTableView keeps its sizeHintForColumn protected */
	for (int column = 0; column < measures_->columnCount(); column++) {
		if (measures_->isColumnHidden(column)) continue;
		const int fit = std::max(table->sizeHintForColumn(column), header->sectionSizeHint(column));
		if (fit != header->sectionSize(column) && (!sameLines || fit > header->sectionSize(column)))
			header->resizeSection(column, fit);
	}
	done(); /* the cells and the columns in one repaint */
}

/* over what the measurements run: the cursors, or the view (with a hint on placing the cursors); then since when the
 * totals run, by the clock and how long */
QString ChartTab::measuredRangeText() const {
	const ChartView *view = chart_->view();
	double t0, t1;
	bool cursors;
	view->range(t0, t1, cursors);
	QString text;
	if (cursors) {
		text = tr("Measured between the cursors: A → B = %1 s").arg(measureText(std::fabs(view->cursorB() - view->cursorA())));
		/* held on a trigger's crossing: each cursor from T as well (U-7, as a scope's cursors read); on the grid where
		 * each sits, from T or from the right edge (U-19: the same text while the wave moves under them) */
		QString a = view->cursorPlaceText(0), b = view->cursorPlaceText(1);
		if (a.isEmpty() || b.isEmpty()) {
			a = view->fromTText(view->cursorA());
			b = view->fromTText(view->cursorB());
		}
		if (!a.isEmpty()) text += tr(" · A: %1 · B: %2", "the cursors' times from the trigger's crossing").arg(a, b);
	} else {
		const QString hint = cursorsButton_->isChecked()
				? tr(" (place cursor %1 on the chart)")
						.arg(std::isfinite(view->cursorA()) ? QStringLiteral("B") : QStringLiteral("A"))
				: tr(" (Cursors: measure between two points)");
		text = tr("Measured over the view: %1 s%2").arg(measureText(t1 - t0), hint);
	}
	const double since = view->totalsSince();
	if (std::isfinite(since) && !measures_->isColumnHidden(ColTotal) && recording_) /* no Clear: the whole file */
		text += tr(" · totals over the file (%1)").arg(durationText(recordingSpan_));
	else if (std::isfinite(since) && !measures_->isColumnHidden(ColTotal)) {
		const QDateTime at = QDateTime::fromMSecsSinceEpoch(view->epochMs() + qint64(std::llround(since * 1000)));
		text += tr(" · totals since %1 (%2)").arg(at.toString(QStringLiteral("HH:mm:ss")),
				durationText(std::max(0.0, view->timeNow() - since)));
	}
	return text;
}

void ChartTab::showMeasureColumns() {
	const QStringList hidden = QSettings().value(settingKey("measureColumns")).toStringList();
	for (QAction *action : measureColumns_->actions()) {
		const int column = action->data().toInt();
		const QSignalBlocker quiet(action); /* not saved again column by column, the later ones not yet shown */
		action->setChecked(!hidden.contains(QLatin1String(MEASURE_KEYS[column])));
		measures_->setColumnHidden(column, !action->isChecked());
	}
}

void ChartTab::showSpan(double t0, double t1) {
	chart_->view()->showSpan(t0, t1);
	showLength(window_, secondsText(chart_->window()));
	showLength(memory_, secondsText(chart_->memory()));
}

void ChartTab::showYControls() {
	/* lanes: the current lane's range, chosen in the list beside "Y range" (every lane by its unit, in the chart's
	 * order, a folded one marked); normalised: the min and max mean nothing, the list offers Log */
	const ChartView *view = chart_->view();
	const int lane = lanes_->isChecked() ? view->currentLane() : -1;
	yMin_->setEnabled(!normalize_->isChecked());
	yMax_->setEnabled(!normalize_->isChecked());
	/* set only when they change: the info line's refresh calls this twice a second with Lanes on */
	QStringList units;
	for (int k = 0; lane >= 0 && k < view->laneCount(); k++) {
		/* a unit one piece (ltrPiece): in Arabic "°C" read "C°" */
		const QString unit = view->laneLabel(k).isEmpty() ? tr("no unit") : ltrPiece(view->laneLabel(k));
		units << (view->laneFolded(k) ? tr("%1 (folded)").arg(unit) : unit);
	}
	QStringList listed;
	for (int k = 0; k < yLane_->count(); k++) listed << yLane_->itemText(k);
	{
		const QSignalBlocker quiet(yLane_);
		if (listed != units) {
			yLane_->clear();
			yLane_->addItems(units);
		}
		if (lane >= 0 && yLane_->currentIndex() != lane) yLane_->setCurrentIndex(lane);
	}
	if (yLane_->isHidden() != (lane < 0)) yLane_->setHidden(lane < 0);
	QString tip = yModeTip_;
	if (lane >= 0)
		tip = tr("Lanes: the Y range of the current lane (%1, its unit name lit). A click on another lane's value labels "
				"chooses it; its tag (Manual, Log) or a double-click there sets it back to Auto.").arg(units.value(lane))
				+ QStringLiteral("\n\n") + yModeTip_;
	if (yMode_->toolTip() != tip) yMode_->setToolTip(tip);
}

void ChartTab::showLaneActions() {
	const ChartView *view = chart_->view();
	const bool on = lanes_->isChecked();
	const int folded = view->foldedLaneCount();
	foldAll_->setVisible(on);
	openAll_->setVisible(on);
	allAuto_->setVisible(on);
	foldAll_->setEnabled(on && folded < view->laneCount());
	openAll_->setEnabled(on && folded > 0);
	allAuto_->setEnabled(on && !view->allLanesYAuto());
}

void ChartTab::showLaneMenu(int lane, const QPoint &globalPos) {
	ChartView *view = chart_->view();
	if (laneMenu_) laneMenu_->deleteLater();
	laneMenu_ = new QMenu(this);
	laneMenu_->setObjectName(QStringLiteral("laneMenu"));
	const QString units = view->laneLabel(lane).isEmpty() ? tr("no unit") : view->laneLabel(lane);
	/* its title as a muted label, as the Display menu's: the style draws a section as a bare line, without its text */
	auto *title = new QWidgetAction(laneMenu_);
	auto *titleLabel = new QLabel(tr("Lane %1: Y range").arg(units));
	titleLabel->setObjectName(QStringLiteral("menuTitle"));
	titleLabel->setTextFormat(Qt::PlainText);
	title->setDefaultWidget(titleLabel);
	laneMenu_->addAction(title);
	QAction *autoRange = laneMenu_->addAction(tr("Auto"), this, [view, lane] { view->setLaneYAuto(lane); });
	autoRange->setCheckable(true);
	autoRange->setChecked(view->laneYAuto(lane));
	QAction *manual = laneMenu_->addAction(tr("Manual…"), this, [this, lane] { editLaneRange(lane); });
	manual->setCheckable(true);
	manual->setChecked(!view->laneYAuto(lane));
	laneMenu_->addSeparator();
	QAction *log = laneMenu_->addAction(tr("Log"), this, [this, view, lane](bool on) {
		if (on) normalize_->setChecked(false); /* Log and Normalise exclude each other */
		view->setLaneYLog(lane, on);
	});
	log->setCheckable(true);
	log->setChecked(view->laneYLog(lane));
	QAction *allAuto = laneMenu_->addAction(tr("All lanes: Auto"), this, [view] { view->setAllLanesYAuto(); });
	allAuto->setEnabled(!view->allLanesYAuto());
	laneMenu_->addSeparator();
	const bool folded = view->laneFolded(lane);
	laneMenu_->addAction(folded ? tr("Open lane") : tr("Fold lane"), this, [view, lane, folded] {
		view->setLaneFolded(lane, !folded);
	});
	laneMenu_->popup(globalPos);
}

void ChartTab::showLineMenu(int key, const QPoint &globalPos) {
	QString name;
	for (const ChartView::Info &line : chart_->view()->lines())
		if (line.key == key) name = line.name;
	if (lineMenu_) lineMenu_->deleteLater();
	lineMenu_ = new QMenu(this);
	lineMenu_->setObjectName(QStringLiteral("lineMenu"));
	lineMenu_->setToolTipsVisible(true);
	double t0, t1;
	bool cursors;
	chart_->view()->range(t0, t1, cursors);
	const QString over = cursors ? tr("between the cursors, A → B") : tr("over the view");
	QAction *histogram = lineMenu_->addAction(tr("Histogram of %1").arg(noMnemonic(name)), this,
			[this, key] { openAnalysis(AnalysisWindow::Kind::Histogram, key); });
	histogram->setToolTip(tr("How its values spread, %1").arg(over));
	QAction *spectrum = lineMenu_->addAction(tr("Spectrum of %1").arg(noMnemonic(name)), this,
			[this, key] { openAnalysis(AnalysisWindow::Kind::Spectrum, key); });
	spectrum->setToolTip(tr("Which frequencies it holds, %1").arg(over));
	bool only = false; /* a fast line kept as summaries only there: nothing to count or transform */
	if (chart_->view()->summariesIn(key, t0, t1, &only) && only)
		for (QAction *action : { histogram, spectrum }) {
			action->setEnabled(false);
			action->setToolTip(tr("Needs samples: %1 the fast line keeps only summaries, the lowest and highest of each "
					"256 samples (Older samples, beside RAM)").arg(over));
		}
	if (trigger_->isVisible()) { /* not in a recording's window */
		lineMenu_->addSeparator();
		/* ticked for the line watched: unticking it turns the trigger off (Display -> Trigger, so all three agree) */
		QAction *watch = lineMenu_->addAction(tr("Trigger on this line"));
		watch->setObjectName(QStringLiteral("triggerOnLine"));
		watch->setCheckable(true);
		watch->setChecked(trigger_->isChecked() && chart_->view()->triggerKey() == key);
		connect(watch, &QAction::triggered, this, [this, key](bool on) {
			if (on) triggerOnLine(key);
			else trigger_->setChecked(false);
		});
		watch->setToolTip(tr("Hold the chart when %1 crosses its level: the level a dashed line in its lane, to drag")
				.arg(noMnemonic(name)));
	}
	lineMenu_->popup(globalPos);
}

AnalysisWindow *ChartTab::openAnalysis(AnalysisWindow::Kind kind, int key) {
	const ChartView *view = chart_->view();
	ChartView::Info info{ key, QString(), QString(), QColor() };
	for (const ChartView::Info &line : view->lines())
		if (line.key == key) info = line;
	double t0, t1;
	bool cursors;
	view->range(t0, t1, cursors);
	QVector<double> times, values;
	/* a fast line's spectrum: its longest part without a gap (even steps; nothing measured across a gap) */
	const bool whole = view->lineSamples(key, t0, t1, times, values, kind == AnalysisWindow::Kind::Spectrum);
	QString span = (cursors ? tr("A → B, %1") : tr("the view, %1")).arg(durationText(t1 - t0));
	if (view->summariesIn(key, t0, t1) && times.size() >= 2) /* the older part kept as summaries only: said */
		span = tr("%1: its newest %2, older kept as summaries").arg(span, durationText(times.last() - times.first()));
	else if (!whole && times.size() >= 2) /* a fast line's records, not all of them: say which part */
		span = (kind == AnalysisWindow::Kind::Spectrum ? tr("%1: %2 of it without a gap") : tr("%1: its first %2"))
					   .arg(span, durationText(times.last() - times.first()));
	auto *analysis = new AnalysisWindow(kind, info.name, info.unit, info.color, span, times, values, window(),
			ChartView::isFastKey(key) && kind == AnalysisWindow::Kind::Spectrum); /* its part without a gap: even */
	analysis->show();
	return analysis;
}

void ChartTab::editLaneRange(int lane) {
	ChartView *view = chart_->view();
	QDialog dialog(window());
	dialog.setObjectName(QStringLiteral("laneRange"));
	const QString units = view->laneLabel(lane).isEmpty() ? tr("no unit") : view->laneLabel(lane);
	dialog.setWindowTitle(tr("Lane %1: Y range").arg(units));
	auto *form = new QFormLayout(&dialog);
	auto *low = new QLineEdit(yFieldText(view->laneYLo(lane), true));
	auto *high = new QLineEdit(yFieldText(view->laneYHi(lane), true));
	low->setObjectName(QStringLiteral("laneMin"));
	high->setObjectName(QStringLiteral("laneMax"));
	form->addRow(tr("min"), low);
	form->addRow(tr("max"), high);
	auto *note = mutedLabel(view->laneYLog(lane) ? tr("Log: both above 0") : QString());
	form->addRow(note);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	form->addRow(buttons);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
		bool lowOk = false, highOk = false;
		double lo = QLocale::c().toDouble(low->text().trimmed(), &lowOk), hi = QLocale::c().toDouble(high->text().trimmed(), &highOk);
		if (lo > hi) std::swap(lo, hi);
		if (lowOk && highOk && view->setLaneYManual(lane, lo, hi)) dialog.accept();
		else note->setText(view->laneYLog(lane) ? tr("Two numbers, both above 0 (Log)") : tr("Two numbers, min below max"));
	});
	noWindowAnimation(&dialog);
	dialog.exec();
}

/* -------------------------------------------------------- the right-click menu */

void ChartTab::showChartMenu(const QPoint &globalPos, double time) {
	if (chartMenu_) chartMenu_->deleteLater();
	chartMenu_ = new QMenu(this);
	chartMenu_->setObjectName(QStringLiteral("chartMenu"));
	chartMenu_->setToolTipsVisible(true);
	chartMenu_->addAction(tr("Copy picture"), this, &ChartTab::copyPicture);
	chartMenu_->addAction(tr("Save picture…"), this, &ChartTab::askSavePicture);
	QAction *exportAction = chartMenu_->addAction(tr("Export to CSV…"), this, &ChartTab::askExportCsv);
	exportAction->setToolTip(exportTip());
	exportAction->setEnabled(!job_);
	chartMenu_->addAction(tr("Add note here"), this, [this, time] { addNoteAt(time); });
	chartMenu_->addSeparator();
	chartMenu_->addAction(tr("Open recording…"), this, [this] { emit openRecordingRequested(QString()); });
	RecordingWindow::fillRecentMenu(chartMenu_->addMenu(tr("Recent recordings")),
			[this](const QString &file) { emit openRecordingRequested(file); },
			[this](const QString &text) { emit statusMessage(text, 5000); });
	chartMenu_->popup(globalPos);
}

QPushButton *ChartTab::makeFileButton(const char *name) {
	auto *button = new QPushButton(tr("File"));
	button->setObjectName(QLatin1String(name));
	button->setCursor(Qt::PointingHandCursor);
	button->setToolTip(tr("Copy picture, Save picture…, Export to CSV… (the view, or A → B with both cursors placed), "
			"Open recording… and the recent recordings: the same as the chart's right-click.\nA note: right-click the "
			"chart where it goes, Add note here."));
	auto *menu = new QMenu(button);
	menu->setToolTipsVisible(true);
	setButtonMenu(button, menu);
	/* made again at each opening: the export's tooltip and state, the recent list */
	connect(menu, &QMenu::aboutToShow, this, [this, menu] { fillFileMenu(menu); });
	return button;
}

void ChartTab::fillFileMenu(QMenu *menu) {
	menu->clear();
	for (QObject *child : menu->children()) /* the recent list's submenu of the last opening */
		if (qobject_cast<QMenu *>(child)) child->deleteLater();
	menu->addAction(tr("Copy picture"), this, &ChartTab::copyPicture)->setObjectName(QStringLiteral("fileCopyPicture"));
	menu->addAction(tr("Save picture…"), this, &ChartTab::askSavePicture)->setObjectName(QStringLiteral("fileSavePicture"));
	QAction *exportAction = menu->addAction(tr("Export to CSV…"), this, &ChartTab::askExportCsv);
	exportAction->setObjectName(QStringLiteral("fileExportCsv"));
	exportAction->setToolTip(exportTip());
	exportAction->setEnabled(!job_);
	menu->addSeparator();
	menu->addAction(tr("Open recording…"), this, [this] { emit openRecordingRequested(QString()); })
			->setObjectName(QStringLiteral("fileOpenRecording"));
	RecordingWindow::fillRecentMenu(menu->addMenu(tr("Recent recordings")),
			[this](const QString &file) { emit openRecordingRequested(file); },
			[this](const QString &text) { emit statusMessage(text, 5000); });
}

void ChartTab::askSavePicture() {
	const QString suggested = QDir::homePath() + QStringLiteral("/chart_%1.png")
			.arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
	const QString file = QFileDialog::getSaveFileName(this, tr("Save picture"), suggested, tr("PNG (*.png)"));
	if (file.isEmpty()) return;
	if (savePicture(file)) emit logged(LogLevel::Info, tr("chart picture saved to %1").arg(QDir::toNativeSeparators(file)));
	else emit logged(LogLevel::Error, tr("chart picture not saved to %1").arg(QDir::toNativeSeparators(file)));
}

void ChartTab::askExportCsv() {
	const QString suggested = QDir::homePath() + QStringLiteral("/evre_export_%1.csv")
			.arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
	const QString file = QFileDialog::getSaveFileName(this, tr("Export to CSV"), suggested, tr("CSV (*.csv)"));
	if (!file.isEmpty()) exportCsv(file);
}

QString ChartTab::exportTip() const {
	double t0, t1;
	bool cursors;
	chart_->view()->range(t0, t1, cursors);
	return cursors ? tr("The samples between the cursors, A → B, of every line on the chart")
			: tr("The samples of the view, of every line on the chart (place cursors A and B for a part of it)");
}

QImage ChartTab::picture() const { return chart_->view()->grab().toImage(); } /* grab(): drawn by the CPU */

void ChartTab::copyPicture() const { QApplication::clipboard()->setImage(picture()); }

bool ChartTab::savePicture(const QString &file) const { return picture().save(file, "PNG"); }

bool ChartTab::exportCsv(const QString &file) {
	if (job_) return false;
	const ChartView *view = chart_->view();
	double t0, t1;
	bool cursors;
	view->range(t0, t1, cursors);
	/* the samples copied here (a memory copy, quick); written out as text on a thread: that is the slow part */
	QVector<recording::Line> lines = view->samples(t0, t1);
	qint64 samples = 0;
	for (const recording::Line &line : std::as_const(lines)) samples += line.times.size();
	auto job = std::make_shared<ExportJob>();
	job->file = file;
	job_ = job;
	exportProgress_ = new QProgressDialog(tr("Exporting %1 samples to %2…").arg(samples).arg(QFileInfo(file).fileName()),
			tr("Cancel"), 0, 1000, this);
	exportProgress_->setObjectName(QStringLiteral("exportProgress"));
	exportProgress_->setWindowTitle(tr("Export to CSV"));
	exportProgress_->setWindowModality(Qt::WindowModal);
	exportProgress_->setMinimumDuration(400); /* a quick one shows nothing */
	exportProgress_->setAutoClose(false);
	exportProgress_->setAutoReset(false);
	noWindowAnimation(exportProgress_);
	connect(exportProgress_, &QProgressDialog::canceled, this, &ChartTab::cancelExport);
	const qint64 epoch = view->epochMs();
	QThreadPool::globalInstance()->start([job, lines = std::move(lines), epoch] {
		qint64 rows = 0;
		QString error;
		const bool ok = recording::write(job->file, lines, epoch, job->cancel,
				[&job](double part) { job->permille = int(part * 1000); }, rows, error);
		job->rows = rows;
		job->error = ok ? QString() : error.isEmpty() ? QStringLiteral("cancelled") : error;
		job->done = true; /* last: the rest is read once this is seen */
	});
	/* the notes of that span, kept beside it once it is written */
	exportNotes_.clear();
	for (const ChartNote &note : view->notes())
		if (note.time >= t0 && note.time <= t1) exportNotes_ << note;
	exportTimer_.start();
	return true;
}

void ChartTab::cancelExport() {
	if (job_) job_->cancel = true;
}

void ChartTab::exportDone() {
	exportTimer_.stop();
	const std::shared_ptr<ExportJob> job = std::move(job_);
	if (exportProgress_) exportProgress_->deleteLater();
	exportProgress_ = nullptr;
	const QString where = QDir::toNativeSeparators(job->file);
	QString error = job->error == QLatin1String("cancelled") ? tr("cancelled") : job->error;
	if (error.isEmpty()) {
		QString notesError;
		if (!recording::saveNotes(job->file, exportNotes_, chart_->view()->epochMs(), notesError))
			emit logged(LogLevel::Warning, tr("the notes not saved beside %1: %2").arg(where, notesError));
		RecordingWindow::remember(job->file); /* opened as a recording (Recent recordings) */
		emit logged(LogLevel::Info, tr("chart exported: %1 rows to %2").arg(job->rows).arg(where));
	} else {
		emit logged(LogLevel::Warning, tr("chart not exported to %1: %2").arg(where, error));
	}
	emit exported(job->file, job->rows, error);
}

/* ------------------------------------------------------------------ the notes */

void ChartTab::addNoteAt(double time) {
	const QDateTime at = QDateTime::fromMSecsSinceEpoch(chart_->view()->epochMs() + qint64(std::llround(time * 1000)));
	/* QInputDialog::getText's dialog, made here to have no close animation */
	QInputDialog ask(this);
	ask.setWindowTitle(tr("Add note"));
	ask.setLabelText(tr("A note at %1:").arg(at.toString(QStringLiteral("HH:mm:ss.zzz"))));
	noWindowAnimation(&ask);
	const QString text = ask.exec() == QDialog::Accepted ? ask.textValue() : QString();
	if (!text.trimmed().isEmpty()) chart_->view()->addNote(time, text.trimmed());
}

void ChartTab::editNote(int index) {
	const QVector<ChartNote> &notes = chart_->view()->notes();
	if (index < 0 || index >= notes.size()) return;
	QInputDialog ask(this); /* as Add note's */
	ask.setWindowTitle(tr("Edit note"));
	ask.setLabelText(tr("The note's text (empty: removed):"));
	ask.setTextValue(notes[index].text);
	noWindowAnimation(&ask);
	if (ask.exec() != QDialog::Accepted) return;
	const QString text = ask.textValue();
	if (text.trimmed().isEmpty()) chart_->view()->removeNote(index);
	else chart_->view()->setNoteText(index, text.trimmed());
}

/* ----------------------------------------------------------- the math lines */

void ChartTab::rebuildMath() {
	mathLines_.compile(registers_, fastStreams_);
	drawMathLines();
	rebuildMathMenu();
	emit mathRegistersChanged(); /* the registers the formulas read are sampled too */
}

void ChartTab::drawMathLines() {
	ChartView *view = chart_->view();
	const QVector<MathLine> &lines = mathLines_.lines();
	/* a fast math line drawn as it is stays as it is: its records (its store) and the trigger's watch on it go on */
	QVector<bool> kept(MathLines::MAX_DRAWN, false);
	for (int i = 0; i < lines.size() && i < MathLines::MAX_DRAWN; i++) {
		const fast::Store *store = view->fastStore(MathLines::fastStream(i));
		kept[i] = lines[i].active() && lines[i].fast() && store && store->def().name == fastMathDef(i).name
				&& fastMathDrawn(i);
	}
	/* a polled math line drawn from the same formula and registers, under the same name and unit, stays as it is too:
	 * changing one line wiped the others' samples */
	const auto drawnFrom = [](const MathLine &line) {
		QString from = line.formula;
		for (RegKey input : line.inputs) from += QLatin1Char(' ') + QString::number(input);
		return from;
	};
	QVector<bool> keptPolled(MathLines::MAX_DRAWN, false);
	const QVector<ChartView::Info> shown = view->lines();
	for (int i = 0; i < lines.size() && i < MathLines::MAX_DRAWN; i++) {
		if (!lines[i].active() || lines[i].fast() || mathDrawnFrom_.value(i) != drawnFrom(lines[i])) continue;
		for (const ChartView::Info &info : shown)
			if (info.key == MathLines::chartKey(i) && info.name == QStringLiteral("ƒ %1").arg(lines[i].name)
					&& info.unit == lines[i].unit)
				keptPolled[i] = true;
	}
	for (int i = 0; i < MathLines::MAX_DRAWN; i++) {
		if (keptPolled[i]) continue;
		chart_->removeSeries(MathLines::chartKey(i));
		mathDrawnFrom_.remove(i);
		if (kept[i]) continue;
		chart_->removeSeries(fastMathKey(i));
		view->removeFastStream(MathLines::fastStream(i));
		fastMath_.remove(i);
	}
	const QVector<QColor> &palette = Theme::colors().series;
	for (int i = 0; i < lines.size() && i < MathLines::MAX_DRAWN; i++) {
		/* one cap for every line: a line the chart has no room for is not drawn (a formula that compiles again with
		 * another map), the registers already on it stay */
		if (kept[i] || keptPolled[i] || !lines[i].active() || lineCount() >= RegisterModel::MAX_PLOTTED) continue;
		/* colours from the palette's end: the registers take them from its start */
		const QColor color = palette[palette.size() - 1 - i % palette.size()];
		const QString name = QStringLiteral("ƒ %1").arg(lines[i].name);
		if (lines[i].fast()) { /* its records in a store of their own, made as its stream's blocks come */
			view->setFastStream(MathLines::fastStream(i), fastMathDef(i));
			chart_->addSeries(fastMathKey(i), name, lines[i].unit, color);
		} else {
			chart_->addSeries(MathLines::chartKey(i), name, lines[i].unit, color);
			mathDrawnFrom_[i] = drawnFrom(lines[i]);
		}
	}
	applyFastFed(); /* a fast math line over a stopped stream: stopped with it */
}

bool ChartTab::fastMathDrawn(int line) const {
	const int key = fastMathKey(line);
	for (const ChartView::Info &info : chart_->view()->lines())
		if (info.key == key) return true;
	return false;
}

void ChartTab::rebuildMathMenu() {
	QMenu *menu = mathButton_->menu();
	menu->clear();
	menu->addAction(tr("New math line…"), this, [this] {
		if (roomForLine()) editMathLine(-1); /* refused before its formula is typed */
	});
	const QVector<MathLine> &lines = mathLines_.lines();
	if (!lines.isEmpty()) menu->addSeparator();
	for (int i = 0; i < lines.size(); i++) {
		const MathLine &line = lines[i];
		const QString title = noMnemonic(line.error.isEmpty() ? QStringLiteral("%1 = %2").arg(line.name, line.formula)
				: tr("%1 = %2  (%3)").arg(line.name, line.formula, line.error));
		QMenu *sub = menu->addMenu(title);
		QAction *shown = sub->addAction(tr("Shown"));
		shown->setCheckable(true);
		shown->setChecked(line.on);
		shown->setEnabled(line.error.isEmpty());
		connect(shown, &QAction::toggled, this, [this, i, shown](bool on) {
			if (on && !roomForLine()) {
				const QSignalBlocker blocker(shown);
				shown->setChecked(false);
				return;
			}
			mathLines_.setOn(i, on);
			rebuildMath();
		});
		sub->addAction(tr("Edit…"), this, [this, i] { editMathLine(i); });
		sub->addAction(tr("Remove"), this, [this, i] { removeMathLine(i); });
	}
	const int active = mathLines_.activeCount();
	mathButton_->setText(active ? tr("ƒ  Math (%1)").arg(active) : tr("ƒ  Math"));
}

bool ChartTab::setMathLineShown(int line, bool on) {
	if (line < 0 || line >= mathLines_.lines().size()) return false;
	if (on && !mathLines_.lines()[line].active() && !roomForLine()) return false;
	mathLines_.setOn(line, on);
	rebuildMath();
	return true;
}

void ChartTab::editMathLine(int line) {
	MathLine start; /* a new one: the power of a supply, say */
	start.name = QStringLiteral("P");
	start.unit = QStringLiteral("W");
	if (line >= 0) start = mathLines_.lines()[line];
	MathLineDialog dialog(start, line >= 0, registers_, window()); /* over the window, as its other dialogs */
	dialog.setFastStreams(fastStreams_); /* a formula over one stream's channels is a fast math line */
	if (dialog.exec() != QDialog::Accepted) return;
	MathLine edited = dialog.result();
	/* an edit that would draw a line more (it was off or did not compile) past the cap: kept, but not shown */
	if (line >= 0 && edited.active() && !mathLines_.lines()[line].active() && !roomForLine()) edited.on = false;
	if (line >= 0) mathLines_.replace(line, edited);
	else mathLines_.add(edited);
	rebuildMath();
	emit logged(LogLevel::Info, tr("math line %1 = %2").arg(edited.name, edited.formula));
}
