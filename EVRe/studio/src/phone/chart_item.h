/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's chart (android_plan 10.3, Q-1; STUDIO.md 25.6): a QQuickItem that the GPU draws from nodes of its own.
 *
 *   ChartItem   the lines (per line a ChartData::Series and a colour), the view (windowSeconds, live or held, the Y
 *               range automatic or held) and the plot inside the item, with the labels' room left of it and under it.
 *               updatePolish(), on the window's thread, bins each line for the view with the desktop's binning
 *               (ChartData::binViewSeries, as ChartView::binView does: a live view bins only the samples since the
 *               frame before), maps the bins through ChartData::Axes and makes each line's triangles: a column's
 *               min..max a quad (toPolyline's band), the line through the first and last values quads 1.5 dp wide
 *               (a GPU's line width is not portable: they draw 1 px lines). updatePaintNode(), on the render thread
 *               while the window's thread waits, copies them into one QSGGeometryNode per line (flat colour, clipped
 *               to the plot) and one for the grid, at 1-2-5 steps in time and value.
 *   ChartTicks  a ticks model, the labels of one axis (`at`: x or y in the item, `label`): QML draws them as Text
 *               over the item, so only a label that changes is laid out again.
 *   ChartLines  the legend's model: a row per line (its id, name, unit, colour, shown, and the latest value in view
 *               with its unit, as the desktop's legend writes it: ChartData::number), the values at most LEGEND_MS
 *               apart (a number that changes at every frame cannot be read).
 *
 *   ChartLanes  the lanes' model (lanes on): a row per lane, a lane per unit in the order the units came, with where it
 *               lies in the item now (y, height, the plot in it), its Y range and its lines (a ChartLines of its own):
 *               QML draws the lane's header line from it.
 *   MeasureRows the Measure strip's table, as the desktop's measurements under its chart: a row per shown line, its
 *               min, max, mean, RMS, std dev and peak-peak over the view, or over A -> B when both cursors are placed,
 *               with its values at A and B and B - A then (ChartData::statsOf, statsOfFast for a fast line), written
 *               as the legend writes a value. Taken while the strip is open (measuring) every MEASURE_MS, so a live
 *               view's numbers change at most four times a second, and at each step of a cursor's drag.
 *
 * Lanes (setLanes; off in this item, on by the screen's saved choice): one plot per unit, stacked, as the desktop's
 * (STUDIO.md 7.12). A lane is a header line LANE_HEAD high (its lines' names and values, drawn by QML: nothing is
 * written over the curves), its plot with a Y range of its own (automatic, or held by unit: setLaneRange), and a line
 * under it. The lanes share the height; when they would be lower than LANE_MIN they are as high as lets a whole number
 * of them fit, and scroll (scrollLanes; laneSnap says where a scroll comes to rest: at a lane's top, so none is left
 * cut). A lane whose lines are all hidden is its header alone (LANE_FOLDED high). One time axis under them all.
 *
 * Cursors A and B (B.4): placeCursors() puts A and B at a quarter and three quarters of the span the shown lines have
 * samples in, in view (of the view when there are none), and holds the view;
 * moveCursor(which, x) drags one (its handle's x in the item, kept inside the plot); clearCursors() takes them off.
 * cursorAX and cursorBX say where they are drawn (NaN: off the view).
 *
 * Times on the axis and in the cursors' readouts are clock times, as the desktop's (17:50:50): the chart's clock's zero
 * in wall-clock time (epochMs, taken when the clock is set). The time step is the desktop's (1-2-5 under a second, then
 * 1, 2, 5, 10, 15, 30 s, 1, 2, 5, 10, 15, 30 min ...), with fewer labels while one would not keep a gap to the next.
 *
 * While the link is down or silent the clock stands (stopClock, runClock: PhoneSession): a live view stays on the last samples and
 * its time axis with it, instead of sliding away from them; the link back, the view is at now again.
 *
 * Fed from C++: addLine(id, colour, name, unit) with a colour of its own, or addThemedLine(id, index, ...) with the
 * theme's series colour `index` (colours, recoloured with the theme), a fast line with its stream's store and channel
 * (binned by ChartData::binFast through binViewSeries); appendSamples(id, times, values), removeLine(id), clear() (the
 * samples, the lines kept). A polled line breaks where its samples lie further apart than gapSeconds and after a lost
 * link (breakLines): nothing is drawn across the gap, as over a fast line's lost records. A hidden line (setLineShown) is neither drawn nor counted in the Y range. Times in seconds
 * of the chart's clock (setClock; without one the newest sample's time is now). Y: Auto spans the values in view
 * (growing at once, shrinking gently, as the desktop's), or a manual range (setYRange). A pinch zooms the time
 * (zoomTime), a drag pans it and holds (panPixels), a double tap goes live again (ChartScreen.qml). Time runs left to
 * right in any language. */
#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QElapsedTimer>
#include <QQuickItem>
#include <QRectF>
#include <QTimer>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "ui/chart_data.h"

class ChartTicks : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the chart's own")

public:
	enum Role { AtRole = Qt::UserRole + 1, TextRole, LowRole, HighRole };
	struct Tick {
		double at = 0; /* x (the time axis) or y (the value axis) in the item, logical pixels */
		QString text;
		double low = 0, high = 0; /* a value's label stays between these (its plot's top and foot) */
		bool operator==(const Tick &o) const { return at == o.at && text == o.text && low == o.low && high == o.high; }
	};

	explicit ChartTicks(QObject *parent = nullptr) : QAbstractListModel(parent) {}
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	const QVector<Tick> &ticks() const { return ticks_; }
	/* the new ticks: rows added or removed at the end, a changed row told by dataChanged (a Repeater keeps its Texts) */
	void set(const QVector<Tick> &ticks);

private:
	QVector<Tick> ticks_;
};

class ChartLines : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the chart's own")

public:
	enum Role { IdRole = Qt::UserRole + 1, NameRole, UnitRole, ColourRole, ValueRole, ShownRole, FastRole };
	struct Entry {
		int id = 0;
		QString name, unit, value;
		QColor colour;
		bool shown = true, fast = false;
		bool operator==(const Entry &o) const {
			return id == o.id && name == o.name && unit == o.unit && value == o.value && colour == o.colour
					&& shown == o.shown && fast == o.fast;
		}
	};

	explicit ChartLines(QObject *parent = nullptr) : QAbstractListModel(parent) {}
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	const QVector<Entry> &entries() const { return entries_; }
	/* the new rows: the same lines in the same order tell their changes by dataChanged (the chips stay), others reset */
	void set(const QVector<Entry> &entries);

private:
	QVector<Entry> entries_;
};

class ChartLanes : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the chart's own")

public:
	enum Role { UnitRole = Qt::UserRole + 1, YRole, HeightRole, PlotYRole, PlotHeightRole, FoldedRole, YAutoRole, LowRole,
		HighRole, LinesRole };
	struct Row {
		QString unit;
		double y = 0, height = 0;         /* in the item, the scroll taken off: outside the plot's rect when scrolled away */
		double plotY = 0, plotHeight = 0; /* under the header (0 high: folded) */
		bool folded = false;              /* every line of it hidden: its header alone */
		bool yAuto = true;
		double low = 0, high = 1;         /* a held range (yAuto off); not told while automatic: it moves at every frame */
		ChartLines *lines = nullptr;
		bool operator==(const Row &o) const {
			return unit == o.unit && y == o.y && height == o.height && plotY == o.plotY && plotHeight == o.plotHeight
					&& folded == o.folded && yAuto == o.yAuto && low == o.low && high == o.high && lines == o.lines;
		}
	};

	explicit ChartLanes(QObject *parent = nullptr) : QAbstractListModel(parent) {}
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;
	const QVector<Row> &rows() const { return rows_; }
	void set(const QVector<Row> &rows); /* the same units: dataChanged by row; others: reset */

private:
	QVector<Row> rows_;
};

class MeasureRows : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the chart's own")

public:
	enum Role { IdRole = Qt::UserRole + 1, NameRole, ColourRole, AtARole, AtBRole, DeltaRole, MinRole, MaxRole, MeanRole,
		RmsRole, StdRole, P2pRole };
	struct Row {
		int id = 0;
		QString name, atA, atB, delta, min, max, mean, rms, std, p2p; /* atA, atB, delta: empty without the cursors */
		QColor colour;
		bool operator==(const Row &o) const {
			return id == o.id && name == o.name && atA == o.atA && atB == o.atB && delta == o.delta && min == o.min
					&& max == o.max && mean == o.mean && rms == o.rms && std == o.std && p2p == o.p2p && colour == o.colour;
		}
	};

	explicit MeasureRows(QObject *parent = nullptr) : QAbstractListModel(parent) {}
	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;
	const QVector<Row> &rows() const { return rows_; }
	void set(const QVector<Row> &rows); /* the same lines: dataChanged by row; others: reset */

private:
	QVector<Row> rows_;
};

class ChartItem : public QQuickItem {
	Q_OBJECT
	QML_ELEMENT
	Q_PROPERTY(double windowSeconds READ windowSeconds WRITE setWindowSeconds NOTIFY windowSecondsChanged)
	Q_PROPERTY(bool live READ live WRITE setLive NOTIFY liveChanged)
	Q_PROPERTY(QString stoppedText READ stoppedText NOTIFY clockChanged)
	Q_PROPERTY(bool allShown READ allShown NOTIFY windowSecondsChanged)
	Q_PROPERTY(bool yAuto READ yAuto WRITE setYAuto NOTIFY yAutoChanged)
	Q_PROPERTY(double yLow READ yLow NOTIFY yRangeChanged)
	Q_PROPERTY(double yHigh READ yHigh NOTIFY yRangeChanged)
	Q_PROPERTY(QVariantList colours READ colours WRITE setColours NOTIFY colorsChanged)
	Q_PROPERTY(QColor gridColor READ gridColor WRITE setGridColor NOTIFY colorsChanged)
	Q_PROPERTY(QColor frameColor READ frameColor WRITE setFrameColor NOTIFY colorsChanged)
	Q_PROPERTY(QRectF plotRect READ plotRect NOTIFY plotRectChanged)
	Q_PROPERTY(double topPad READ topPad WRITE setTopPad NOTIFY plotRectChanged)
	Q_PROPERTY(int lineCount READ lineCount NOTIFY linesChanged)
	Q_PROPERTY(bool lanes READ lanes WRITE setLanes NOTIFY lanesChanged)
	Q_PROPERTY(bool lanesShown READ lanesShown NOTIFY lanesShownChanged)
	Q_PROPERTY(ChartLanes *laneModel READ laneModel CONSTANT)
	Q_PROPERTY(double laneScroll READ laneScroll WRITE setLaneScroll NOTIFY laneLayoutChanged)
	Q_PROPERTY(double laneContentHeight READ laneContentHeight NOTIFY laneLayoutChanged)
	Q_PROPERTY(bool lanesOverflow READ lanesOverflow NOTIFY laneLayoutChanged)
	Q_PROPERTY(ChartTicks *timeTicks READ timeTicks CONSTANT)
	Q_PROPERTY(ChartTicks *valueTicks READ valueTicks CONSTANT)
	Q_PROPERTY(ChartLines *legend READ legend CONSTANT)
	Q_PROPERTY(bool cursorsOn READ cursorsOn NOTIFY cursorsChanged)
	Q_PROPERTY(double cursorA READ cursorA NOTIFY cursorsChanged)
	Q_PROPERTY(double cursorB READ cursorB NOTIFY cursorsChanged)
	Q_PROPERTY(double cursorAX READ cursorAX NOTIFY cursorsMoved)
	Q_PROPERTY(double cursorBX READ cursorBX NOTIFY cursorsMoved)
	Q_PROPERTY(QString cursorAText READ cursorAText NOTIFY cursorsMoved)
	Q_PROPERTY(QString cursorBText READ cursorBText NOTIFY cursorsMoved)
	Q_PROPERTY(QString cursorSpanText READ cursorSpanText NOTIFY cursorsMoved)
	Q_PROPERTY(bool measuring READ measuring WRITE setMeasuring NOTIFY measuringChanged)
	Q_PROPERTY(MeasureRows *measureRows READ measureRows CONSTANT)
	Q_PROPERTY(bool measureOverCursors READ measureOverCursors NOTIFY measured)
	Q_PROPERTY(double measureSeconds READ measureSeconds NOTIFY measured)

public:
	static constexpr double MIN_WINDOW = 0.01;  /* seconds: the shortest view a pinch gives */
	static constexpr double MAX_WINDOW = 300;   /* the longest, the window choice's 5 min */
	static constexpr double LINE_WIDTH = 1.5;   /* dp, the line through the columns */
	/* the labels' room around the plot, dp: the value labels left of it, the time labels under it; over it TOP_PAD, or
	 * the legend's row (topPad, ChartScreen.qml: its chips over the plot's top, as the desktop's) */
	static constexpr double LEFT_PAD = 52, RIGHT_PAD = 10, TOP_PAD = 8, BOTTOM_PAD = 24;
	static constexpr int MAX_TICKS_X = 6, MAX_TICKS_Y = 6;
	static constexpr int LEGEND_MS = 250; /* the legend's values at most this often (4 a second) */
	static constexpr int MEASURE_MS = 250; /* the Measure strip's numbers, as often */
	static constexpr double TIME_LABEL_PX = 11; /* the time labels' font size, as ChartScreen.qml draws them */
	static constexpr double TIME_LABEL_GAP = 16; /* dp at least between two time labels */
	static constexpr double TIME_LINE_SPACING = 90; /* dp at least between two time lines */
	/* a lane, dp: its header line, the least height of all of it (room for two value labels in its plot), what is left
	 * free under its plot, and its height with every line hidden (a touch target) */
	static constexpr double LANE_HEAD = 22, LANE_MIN = 56, LANE_FOOT = 3, LANE_FOLDED = 44;
	static constexpr double LANE_LINE_LEFT = 8; /* where the line between two lanes starts, under the value labels */
	static constexpr double VALUE_LABEL_H = 14; /* a value label's line, dp: two labels never closer than this */

	explicit ChartItem(QQuickItem *parent = nullptr);
	~ChartItem() override;

	double windowSeconds() const { return window_; }
	void setWindowSeconds(double seconds);
	bool live() const { return live_; }
	void setLive(bool live);
	bool yAuto() const { return range_.automatic; }
	void setYAuto(bool on);
	QColor gridColor() const { return gridColor_; }
	void setGridColor(const QColor &color);
	QColor frameColor() const { return frameColor_; }
	void setFrameColor(const QColor &color);
	QVariantList colours() const { return colours_; }
	void setColours(const QVariantList &colours); /* the theme's series colours, for the lines added by index */
	QRectF plotRect() const { return plot_; }
	double topPad() const { return topPad_; }
	void setTopPad(double pad);
	int lineCount() const { return int(lines_.size()); }
	ChartTicks *timeTicks() const { return timeTicks_; }
	ChartTicks *valueTicks() const { return valueTicks_; }
	ChartLines *legend() const { return legend_; }
	MeasureRows *measureRows() const { return measureRows_; }

	/* the lanes: on (setLanes), and shown (on, with a line on the chart: with none the empty plot's grid); the model; the
	 * scroll, px from the top, kept between the ends; the lanes' height all together; more of them than the plot shows */
	bool lanes() const { return lanes_; }
	void setLanes(bool on);
	bool lanesShown() const { return lanes_ && !lines_.empty(); }
	ChartLanes *laneModel() const { return laneModel_; }
	double laneScroll() const { return laneScroll_; }
	void setLaneScroll(double y);
	double laneContentHeight() const { return laneContent_; }
	bool lanesOverflow() const { return lanesShown() && laneContent_ > plot_.height() + 0.5; }
	/* where a scroll at y comes to rest: the nearest lane's top; direction -1 or 1: the next one that way (a flick) */
	Q_INVOKABLE double laneSnap(double y, int direction) const;
	/* a lane's Y range by its unit: held between lo and hi (false when hi is not above lo), or automatic again */
	Q_INVOKABLE bool setLaneRange(const QString &unit, double lo, double hi);
	Q_INVOKABLE void setLaneAuto(const QString &unit);
	Q_INVOKABLE bool laneAuto(const QString &unit) const;
	Q_INVOKABLE double laneLow(const QString &unit) const;
	Q_INVOKABLE double laneHigh(const QString &unit) const;
	/* tests: where a line is drawn (its lane's plot, or the plot), and its value axis as last drawn */
	QRectF linePlot(int id) const;
	ChartData::Axes lineAxes(int id) const;

	/* the Measure strip: open (measuring), its rows taken now and every MEASURE_MS; over A -> B with both cursors
	 * placed, else over the view; the range's length in seconds */
	bool measuring() const { return measuring_; }
	void setMeasuring(bool on);
	bool measureOverCursors() const { return measureCursors_; }
	double measureSeconds() const { return measureSeconds_; }
	/* tests: a line's statistics over the strip's range, and how many times the strip's rows were taken */
	ChartData::Stats measureStats(int id) const;
	qint64 measureCount() const { return measureCount_; }
	/* the clock's zero in wall-clock time, ms since the epoch: a time t of the chart is epochMs + t * 1000 */
	qint64 epochMs() const { return epochMs_; }
	/* a time of the chart as a clock time, as precise as `step` needs: "17:50:50", "17:50:50.2", "17:50:50.25" */
	QString clockText(double t, double step) const;

	/* the cursors: times of the chart's clock; off: NaN */
	bool cursorsOn() const { return std::isfinite(cursorA_) && std::isfinite(cursorB_); }
	double cursorA() const { return cursorA_; }
	double cursorB() const { return cursorB_; }
	double cursorAX() const { return cursorX(cursorA_); }
	double cursorBX() const { return cursorX(cursorB_); }
	QString cursorAText() const;  /* "0:12.34" */
	QString cursorBText() const;
	QString cursorSpanText() const; /* B - A: "3.33 s" */
	/* A and B at a quarter and three quarters of where the lines have samples in view; the view held */
	Q_INVOKABLE void placeCursors();
	Q_INVOKABLE void clearCursors();
	/* a cursor's handle dragged: which 0 (A) or 1 (B), x in the item, kept inside the plot */
	Q_INVOKABLE void moveCursor(int which, double x);
	void setCursors(double a, double b);
	/* tests: a line's measurements over A..B as the strip took them */
	ChartData::Stats cursorStats(int id) const;

	/* the lines, for the session's feed (PhoneSession) and the demo: a line by its id, its samples in rising time (an
	 * older one than the line's newest is left out); clear() empties every line, keeping them (a fast line's store
	 * too); removeAll() takes them all off */
	void addLine(int id, const QColor &colour, const QString &name = QString(), const QString &unit = QString());
	void addThemedLine(int id, int colourIndex, const QString &name, const QString &unit,
			std::shared_ptr<fast::Store> fast = nullptr, int channel = 0);
	void removeLine(int id);
	void removeAll();
	bool hasLine(int id) const { return find(id) != nullptr; }
	void appendSamples(int id, const QVector<double> &times, const QVector<double> &values);
	Q_INVOKABLE void clear();
	/* a line drawn or not (the legend's chip): hidden, it is not drawn and not in the Y range */
	Q_INVOKABLE void setLineShown(int id, bool shown);
	Q_INVOKABLE bool lineShown(int id) const;
	/* Y held between lo and hi (Auto off); false when hi is not above lo */
	Q_INVOKABLE bool setYRange(double lo, double hi);
	/* a fast line's records came into its store (the session's): the next frame draws them */
	void storeChanged() { polish(); }
	/* now, in seconds of the samples' times; not set: the newest sample's time. Its zero in wall-clock time is taken
	 * from it (now less its time), or given (epochMs) */
	void setClock(std::function<double()> clock);
	void setClock(std::function<double()> clock, qint64 epochMs);
	/* the clock held at the newest sample (a link quiet for seconds had slid a short window past the last of them), where
	 * there is none at now; or let go (a new clock runs) */
	void stopClock();
	void runClock();
	bool clockStopped() const { return std::isfinite(stoppedAt_); }
	/* "17:50:12", the time it stands at; empty while it runs */
	QString stoppedText() const { return clockStopped() ? clockText(stoppedAt_, 1) : QString(); }
	/* a polled line is broken where two samples lie further apart than this, seconds (0: never), as a fast line is
	 * over lost records: no segment across a stretch no poll filled. The session gives the time a value goes stale */
	void setGapSeconds(double seconds);
	double gapSeconds() const { return gapSeconds_; }
	/* the link was lost: every polled line's next sample begins a new piece, however soon it comes */
	void breakLines();
	/* the samples kept per line, seconds (the longest window and a margin) */
	void setMemorySeconds(double seconds) { memory_ = seconds; }
	double memorySeconds() const { return memory_; }

	/* the touch, from ChartScreen.qml: a pinch's factor (> 1 zooms in: a shorter window, the same end), a drag by dx
	 * logical pixels (to the right: older times), which holds the view */
	Q_INVOKABLE void zoomTime(double factor);
	/* a recording's chart (RecordingView): the view held between these times, all of them at first; a pinch zooms around its
	 * middle, a drag ends at their ends, live means all of it again */
	void setFixed(double t0, double t1);
	Q_INVOKABLE void showAll();
	bool allShown() const { return fixed() && window_ >= fixed1_ - fixed0_; }
	Q_INVOKABLE void panPixels(double dx);

	/* tests: the view as last drawn, a line's bins then, and what the frames binned */
	double viewStart() const { return axes_.t0; }
	double viewEnd() const { return axes_.t1; }
	double columns() const { return axes_.columns; }
	double yLow() const { return range_.lo; } /* the plot's range without lanes */
	double yHigh() const { return range_.hi; }
	QVector<ChartData::Bin> bins(int id) const;
	const ChartData::Series *series(int id) const; /* the line's samples (null: no such line) */
	QColor lineColour(int id) const;
	quint64 generation() const { return generation_; }
	qint64 polishes() const { return polishes_; }
	double polishSeconds() const { return polishSeconds_; } /* the time updatePolish took, all its frames */
	qint64 polledColumnsBinned() const { return polledBinned_; }

signals:
	void windowSecondsChanged();
	void liveChanged();
	void clockChanged(); /* held, or let go */
	void yAutoChanged();
	void yRangeChanged();
	void colorsChanged();
	void plotRectChanged();
	void linesChanged();
	void framed(); /* a frame's lines were made (updatePolish): tests wait for it */
	void cursorsChanged();
	void cursorsMoved(); /* placed, dragged, or the view moved under them */
	void measuringChanged();
	void measured(); /* the Measure strip's rows were taken */
	void lanesChanged();      /* on or off */
	void lanesShownChanged();
	void laneLayoutChanged(); /* the lanes' heights, their scroll, or how many */

protected:
	void updatePolish() override;
	QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *data) override;
	void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
	void itemChange(ItemChange change, const ItemChangeData &value) override;

private:
	struct Line { /* held by pointer: its BinnedLine points at its Series */
		int id = 0;
		ChartData::Series series;
		ChartData::BinnedLine binned;
		int colourIndex = -1; /* the theme's series colour; -1: its own */
		bool shown = true;
		QString value;        /* the legend's text */
		QVector<float> vertices; /* x, y pairs of this frame's triangles (updatePolish), read by updatePaintNode */
		/* a polled line's pieces: the samples (counted since the line began) that start one, after a gap or a lost
		 * link; breakNext: the next sample starts one */
		QVector<qsizetype> pieceStarts;
		bool breakNext = false;
	};
	/* a Y range: the plot's, or a lane's (kept by unit, so a unit that comes back finds its own) */
	struct Range {
		bool automatic = true, held = false; /* held: a range has been taken */
		double lo = 0, hi = 1;
	};
	/* a plot of the item: a lane, or without lanes the only one (its unit empty, every line in it) */
	struct Lane {
		QString unit;
		QVector<int> lines; /* their places in lines_ */
		bool folded = false;
		double top = 0, height = 0; /* in the lanes' stack, before the scroll */
		QRectF plot;                /* in the item, the scroll taken off */
		ChartData::Axes axes;       /* the time axis of all, its own rect and values */
		Range *range = nullptr;
		ChartLines *legend = nullptr;
	};
	Line *find(int id);
	const Line *find(int id) const;
	const Lane *laneOf(int id) const;
	void groupLanes();
	void placeLanes();
	void tellLanes();
	double now() const;
	void trim(ChartData::Series &s);
	void markPieces(Line &line);
	void updateYRange(Lane &lane);
	void makeTicks();
	void makeValueTicks(const Lane &lane, QVector<ChartTicks::Tick> &values);
	void frameTick(); /* after each frame while live and shown: the next one polished */
	void addLine(std::unique_ptr<Line> line);
	QColor colourOf(const Line &line) const;
	void updateLegend(bool values);
	void updateMeasure();
	void updatePlotRect();
	ChartData::Stats statsOver(const Line &line, double t0, double t1, double a, double b) const;
	double cursorX(double t) const;

	std::vector<std::unique_ptr<Line>> lines_;
	std::function<double()> clock_;
	double stoppedAt_ = NAN;
	double fixed0_ = 0, fixed1_ = 0; /* setFixed's; equal: a live chart */
	bool fixed() const { return fixed1_ > fixed0_; }
	double window_ = 60, viewEnd_ = 0, memory_ = MAX_WINDOW * 1.1 + 5, gapSeconds_ = 0;
	bool live_ = true, lanes_ = false;
	Range range_;                        /* the plot's, without lanes */
	std::map<QString, Range> laneRanges_; /* by unit; a map: a lane points at its own */
	std::map<QString, ChartLines *> laneLegends_;
	std::vector<Lane> plots_; /* the lanes, or the one plot */
	double laneScroll_ = 0, laneContent_ = 0;
	QString topLane_; /* the lane scrolled to the top, by its unit: kept there as the item's height changes */
	bool laneScrolled_ = false;
	bool toldShown_ = false; /* what laneLayoutChanged said last */
	double toldScroll_ = 0, toldContent_ = 0, toldRoom_ = 0;
	QColor gridColor_ = Qt::gray, frameColor_ = Qt::darkGray;
	QVariantList colours_;
	QElapsedTimer legendClock_;
	QRectF plot_;
	ChartData::Axes axes_;
	quint64 generation_ = 1;
	std::atomic<qint64> polledBinned_{ 0 }, fastBinned_{ 0 };
	qint64 polishes_ = 0;
	double polishSeconds_ = 0;
	/* the grid's triangles and the plot's edge (with lanes the lines between them), as a line's */
	QVector<float> grid_, frame_;
	bool linesDirty_ = true, colorsDirty_ = true; /* linesDirty_: other lines or other lanes, the nodes made again */
	ChartTicks *timeTicks_ = nullptr, *valueTicks_ = nullptr;
	ChartLines *legend_ = nullptr;
	ChartLanes *laneModel_ = nullptr;
	MeasureRows *measureRows_ = nullptr;
	bool measuring_ = false, measureCursors_ = false;
	double measureSeconds_ = 0;
	qint64 measureCount_ = 0;
	QTimer *measureTimer_ = nullptr;
	qint64 epochMs_ = 0;
	double topPad_ = TOP_PAD;
	double cursorA_ = NAN, cursorB_ = NAN;
	double cursorAtX_ = NAN, cursorBtX_ = NAN; /* where they were drawn last: cursorsMoved when it changes */
	QMetaObject::Connection frameConnection_;
};
