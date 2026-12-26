/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's chart: see chart_item.h. */
#include "phone/chart_item.h"

#include <QDateTime>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QQuickWindow>
#include <QSGFlatColorMaterial>
#include <QSGGeometryNode>
#include <QSGNode>
#include <algorithm>
#include <cmath>
#include <utility>
#include <cstring>
#include <limits>

/* ------------------------------------------------------------------ the ticks */

int ChartTicks::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(ticks_.size()); }

QVariant ChartTicks::data(const QModelIndex &index, int role) const {
	if (!index.isValid() || index.row() >= ticks_.size()) return {};
	const Tick &tick = ticks_[index.row()];
	if (role == AtRole) return tick.at;
	if (role == TextRole) return tick.text;
	if (role == LowRole) return tick.low;
	if (role == HighRole) return tick.high;
	return {};
}

QHash<int, QByteArray> ChartTicks::roleNames() const {
	return { { AtRole, "at" }, { TextRole, "label" }, { LowRole, "low" }, { HighRole, "high" } };
}

void ChartTicks::set(const QVector<Tick> &ticks) {
	const int had = int(ticks_.size()), has = int(ticks.size());
	if (has < had) {
		beginRemoveRows(QModelIndex(), has, had - 1);
		ticks_.resize(has);
		endRemoveRows();
	}
	/* the rows both have: one dataChanged over the span that changed */
	int first = -1, last = -1;
	for (int i = 0; i < std::min(had, has); ++i) {
		if (ticks_[i] == ticks[i]) continue;
		ticks_[i] = ticks[i];
		if (first < 0) first = i;
		last = i;
	}
	if (first >= 0) emit dataChanged(index(first), index(last), { AtRole, TextRole, LowRole, HighRole });
	if (has > had) {
		beginInsertRows(QModelIndex(), had, has - 1);
		ticks_ = ticks;
		endInsertRows();
	}
}

/* ------------------------------------------------------------------ the legend */

int ChartLines::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(entries_.size()); }

QVariant ChartLines::data(const QModelIndex &index, int role) const {
	if (!index.isValid() || index.row() >= entries_.size()) return {};
	const Entry &entry = entries_[index.row()];
	switch (role) {
	case IdRole: return entry.id;
	case NameRole: return entry.name;
	case UnitRole: return entry.unit;
	case ColourRole: return entry.colour;
	case ValueRole: return entry.value;
	case ShownRole: return entry.shown;
	case FastRole: return entry.fast;
	default: return {};
	}
}

QHash<int, QByteArray> ChartLines::roleNames() const {
	return { { IdRole, "lineId" }, { NameRole, "name" }, { UnitRole, "unit" }, { ColourRole, "colour" },
		{ ValueRole, "value" }, { ShownRole, "shown" }, { FastRole, "fast" } };
}

void ChartLines::set(const QVector<Entry> &entries) {
	bool sameLines = entries.size() == entries_.size();
	for (qsizetype i = 0; sameLines && i < entries.size(); ++i) sameLines = entries[i].id == entries_[i].id;
	if (!sameLines) {
		beginResetModel();
		entries_ = entries;
		endResetModel();
		return;
	}
	for (qsizetype i = 0; i < entries.size(); ++i) {
		if (entries[i] == entries_[i]) continue;
		entries_[i] = entries[i];
		emit dataChanged(index(int(i)), index(int(i)));
	}
}

/* ------------------------------------------------------------------ the lanes */

int ChartLanes::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(rows_.size()); }

QVariant ChartLanes::data(const QModelIndex &index, int role) const {
	if (!index.isValid() || index.row() >= rows_.size()) return {};
	const Row &row = rows_[index.row()];
	switch (role) {
	case UnitRole: return row.unit;
	case YRole: return row.y;
	case HeightRole: return row.height;
	case PlotYRole: return row.plotY;
	case PlotHeightRole: return row.plotHeight;
	case FoldedRole: return row.folded;
	case YAutoRole: return row.yAuto;
	case LowRole: return row.low;
	case HighRole: return row.high;
	case LinesRole: return QVariant::fromValue(row.lines);
	default: return {};
	}
}

QHash<int, QByteArray> ChartLanes::roleNames() const {
	return { { UnitRole, "unit" }, { YRole, "laneY" }, { HeightRole, "laneHeight" }, { PlotYRole, "plotY" },
		{ PlotHeightRole, "plotHeight" }, { FoldedRole, "folded" }, { YAutoRole, "yAuto" }, { LowRole, "low" },
		{ HighRole, "high" }, { LinesRole, "lines" } };
}

void ChartLanes::set(const QVector<Row> &rows) {
	bool same = rows.size() == rows_.size();
	for (qsizetype i = 0; same && i < rows.size(); ++i) same = rows[i].unit == rows_[i].unit && rows[i].lines == rows_[i].lines;
	if (!same) {
		beginResetModel();
		rows_ = rows;
		endResetModel();
		return;
	}
	for (qsizetype i = 0; i < rows.size(); ++i) {
		if (rows[i] == rows_[i]) continue;
		rows_[i] = rows[i];
		emit dataChanged(index(int(i)), index(int(i)));
	}
}

/* ------------------------------------------------------------------ the Measure strip's rows */

int MeasureRows::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(rows_.size()); }

QVariant MeasureRows::data(const QModelIndex &index, int role) const {
	if (!index.isValid() || index.row() >= rows_.size()) return {};
	const Row &row = rows_[index.row()];
	switch (role) {
	case IdRole: return row.id;
	case NameRole: return row.name;
	case ColourRole: return row.colour;
	case AtARole: return row.atA;
	case AtBRole: return row.atB;
	case DeltaRole: return row.delta;
	case MinRole: return row.min;
	case MaxRole: return row.max;
	case MeanRole: return row.mean;
	case RmsRole: return row.rms;
	case StdRole: return row.std;
	case P2pRole: return row.p2p;
	default: return {};
	}
}

QHash<int, QByteArray> MeasureRows::roleNames() const {
	return { { IdRole, "lineId" }, { NameRole, "name" }, { ColourRole, "colour" }, { AtARole, "atA" }, { AtBRole, "atB" },
		{ DeltaRole, "delta" }, { MinRole, "min" }, { MaxRole, "max" }, { MeanRole, "mean" }, { RmsRole, "rms" },
		{ StdRole, "std" }, { P2pRole, "p2p" } };
}

void MeasureRows::set(const QVector<Row> &rows) {
	bool same = rows.size() == rows_.size();
	for (qsizetype i = 0; same && i < rows.size(); ++i) same = rows[i].id == rows_[i].id;
	if (!same) {
		beginResetModel();
		rows_ = rows;
		endResetModel();
		return;
	}
	for (qsizetype i = 0; i < rows.size(); ++i) {
		if (rows[i] == rows_[i]) continue;
		rows_[i] = rows[i];
		emit dataChanged(index(int(i)), index(int(i)));
	}
}

/* ------------------------------------------------------------------ helpers */

namespace {

/* the step of 1, 2 or 5 times a power of ten nearest to `rough` (by ratio) */
double niceStep(double rough) {
	if (!(rough > 0) || !std::isfinite(rough)) return 1;
	const double power = std::pow(10.0, std::floor(std::log10(rough)));
	double best = power;
	for (const double m : { 1.0, 2.0, 5.0, 10.0 })
		if (std::fabs(std::log(m * power / rough)) < std::fabs(std::log(best / rough))) best = m * power;
	return best;
}

/* the decimals a step needs (0.2: 1, 0.05: 2, 5: 0) */
int decimalsFor(double step) { return std::clamp(int(std::ceil(-std::log10(step) - 1e-9)), 0, 9); }

/* the time grid's smallest step of at least `least` seconds, of the desktop's steps (chart_widget.cpp niceTimeStep):
 * 1-2-5 under a second, then steps a clock reads well */
double timeStepAtLeast(double least) {
	if (!(least > 0) || !std::isfinite(least)) return 1;
	if (least < 1) {
		const double power = std::pow(10.0, std::floor(std::log10(least)));
		for (const double m : { 1.0, 2.0, 5.0, 10.0 })
			if (m * power >= least * (1 - 1e-9)) return m * power;
	}
	static const double steps[] = { 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 14400 };
	for (double s : steps)
		if (s >= least * (1 - 1e-9)) return s;
	return 14400;
}

/* the font the time labels are drawn in (ChartScreen.qml: the application's at 11 px) */
QFont timeLabelFont() {
	QFont font = QGuiApplication::font();
	font.setPixelSize(int(ChartItem::TIME_LABEL_PX));
	return font;
}

QString valueLabel(double v, double step) {
	if (std::fabs(v) < step * 1e-6) v = 0; /* no "-0" */
	if (std::fabs(v) >= 1e6 || (std::fabs(v) > 0 && std::fabs(v) < 1e-4)) return QString::number(v, 'g', 4);
	return QString::number(v, 'f', decimalsFor(step));
}

/* two triangles, a quad of the corners a, b, c, d (in order round it) */
void quad(QVector<float> &out, QPointF a, QPointF b, QPointF c, QPointF d) {
	for (const QPointF &p : { a, b, c, a, c, d }) {
		out << float(p.x()) << float(p.y());
	}
}

void rect(QVector<float> &out, double x0, double y0, double x1, double y1) {
	quad(out, QPointF(x0, y0), QPointF(x1, y0), QPointF(x1, y1), QPointF(x0, y1));
}

/* a segment from a to b as a quad `width` wide, its ends squared off half the width past a and b: the next segment's
 * end covers the corner, so the line has no notch where it turns */
void segment(QVector<float> &out, QPointF a, QPointF b, double width) {
	const double dx = b.x() - a.x(), dy = b.y() - a.y();
	const double length = std::hypot(dx, dy);
	const double half = width / 2;
	if (length < 1e-9) { /* a dot */
		rect(out, a.x() - half, a.y() - half, a.x() + half, a.y() + half);
		return;
	}
	const QPointF along(dx / length * half, dy / length * half), across(-dy / length * half, dx / length * half);
	const QPointF from = a - along, to = b + along;
	quad(out, from + across, to + across, to - across, from - across);
}

QSGGeometryNode *flatNode(const QColor &color) {
	auto *node = new QSGGeometryNode;
	auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 0);
	geometry->setDrawingMode(QSGGeometry::DrawTriangles);
	geometry->setVertexDataPattern(QSGGeometry::StreamPattern);
	node->setGeometry(geometry);
	node->setFlag(QSGNode::OwnsGeometry);
	auto *material = new QSGFlatColorMaterial;
	material->setColor(color);
	node->setMaterial(material);
	node->setFlag(QSGNode::OwnsMaterial);
	return node;
}

/* a node's triangles from x, y pairs */
void fill(QSGGeometryNode *node, const QVector<float> &vertices) {
	QSGGeometry *geometry = node->geometry();
	const int count = int(vertices.size() / 2);
	if (geometry->vertexCount() != count) geometry->allocate(count);
	if (count > 0) std::memcpy(geometry->vertexData(), vertices.constData(), size_t(count) * 2 * sizeof(float));
	node->markDirty(QSGNode::DirtyGeometry);
}

void recolor(QSGGeometryNode *node, const QColor &color) {
	auto *material = static_cast<QSGFlatColorMaterial *>(node->material());
	if (material->color() == color) return;
	material->setColor(color);
	node->markDirty(QSGNode::DirtyMaterial);
}

} // namespace

/* ------------------------------------------------------------------ the item */

ChartItem::ChartItem(QQuickItem *parent) : QQuickItem(parent) {
	setFlag(ItemHasContents);
	timeTicks_ = new ChartTicks(this);
	valueTicks_ = new ChartTicks(this);
	legend_ = new ChartLines(this);
	laneModel_ = new ChartLanes(this);
	measureRows_ = new MeasureRows(this);
	measureTimer_ = new QTimer(this);
	measureTimer_->setInterval(MEASURE_MS);
	connect(measureTimer_, &QTimer::timeout, this, &ChartItem::updateMeasure);
	epochMs_ = QDateTime::currentMSecsSinceEpoch(); /* no clock yet: a time 0 is now */
	groupLanes();
}

/* a clock time as the desktop's time labels write it (chart_widget.cpp timeLabel), local time, Western digits */
QString ChartItem::clockText(double t, double step) const {
	if (!std::isfinite(t)) return QString();
	const QDateTime at = QDateTime::fromMSecsSinceEpoch(epochMs_ + qint64(std::llround(t * 1000)));
	if (step >= 1) return at.toString(QStringLiteral("HH:mm:ss"));
	if (step >= 0.1) return at.toString(QStringLiteral("HH:mm:ss.z"));
	QString label = at.toString(QStringLiteral("HH:mm:ss.zzz"));
	if (step >= 0.01) label.chop(1); /* hundredths */
	return label;
}

/* ------------------------------------------------------------------ the cursors */

double ChartItem::cursorX(double t) const {
	if (!std::isfinite(t) || !(axes_.span > 0) || plot_.isEmpty() || t < axes_.t0 || t > axes_.t1) return NAN;
	return axes_.x(t);
}

QString ChartItem::cursorAText() const { return std::isfinite(cursorA_) ? clockText(cursorA_, 0.01) : QString(); }
QString ChartItem::cursorBText() const { return std::isfinite(cursorB_) ? clockText(cursorB_, 0.01) : QString(); }

QString ChartItem::cursorSpanText() const {
	if (!cursorsOn()) return QString();
	return ChartData::number(cursorB_ - cursorA_) + QStringLiteral(" s");
}

/* where a line has samples in [t0, t1]: its first and last there (a fast line's whole records only: before them its
 * summaries have no values at a time); false when it has none */
static bool samplesInView(const ChartData::Series &s, double t0, double t1, double &first, double &last) {
	if (s.fast) {
		if (!s.fast->hasTime()) return false;
		const qsizetype k0 = std::max(s.fast->lowerBound(t0), s.fast->recordsFrom()), k1 = s.fast->upperBound(t1) - 1;
		if (k0 > k1) return false;
		first = s.fast->timeAt(k0);
		last = s.fast->timeAt(k1);
		return true;
	}
	const qsizetype k0 = std::lower_bound(s.times.begin(), s.times.end(), t0) - s.times.begin();
	const qsizetype k1 = std::upper_bound(s.times.begin(), s.times.end(), t1) - s.times.begin() - 1;
	if (k0 > k1) return false;
	first = s.times[k0];
	last = s.times[k1];
	return true;
}

/* A and B where the lines have values: at a quarter and three quarters of the span every shown line has samples in, in
 * view (a view whose data starts late put A before the first sample, and every readout read a dash); when the lines
 * share no span, of the span any of them has; with no samples in view, of the view */
void ChartItem::placeCursors() {
	if (!(axes_.span > 0)) return;
	setLive(false); /* the readouts hold still */
	double lo = axes_.t0, hi = axes_.t1;
	double shareFrom = -INFINITY, shareTo = INFINITY, anyFrom = INFINITY, anyTo = -INFINITY;
	bool any = false;
	for (const auto &line : lines_) {
		double first = 0, last = 0;
		if (!line->shown || !samplesInView(line->series, axes_.t0, axes_.t1, first, last)) continue;
		any = true;
		shareFrom = std::max(shareFrom, first);
		shareTo = std::min(shareTo, last);
		anyFrom = std::min(anyFrom, first);
		anyTo = std::max(anyTo, last);
	}
	if (any && shareTo > shareFrom) {
		lo = shareFrom;
		hi = shareTo;
	} else if (any && anyTo > anyFrom) {
		lo = anyFrom;
		hi = anyTo;
	}
	setCursors(lo + (hi - lo) / 4, lo + (hi - lo) * 3 / 4);
}

void ChartItem::clearCursors() { setCursors(NAN, NAN); }

void ChartItem::moveCursor(int which, double x) {
	if (!cursorsOn() || plot_.width() <= 0) return;
	const double clamped = std::clamp(x, plot_.left(), plot_.right());
	const double t = axes_.t0 + (clamped - plot_.left()) / plot_.width() * axes_.span;
	if (which == 0) setCursors(t, cursorB_);
	else setCursors(cursorA_, t);
}

void ChartItem::setCursors(double a, double b) {
	const bool same = (a == cursorA_ || (std::isnan(a) && std::isnan(cursorA_)))
			&& (b == cursorB_ || (std::isnan(b) && std::isnan(cursorB_)));
	if (same) return;
	cursorA_ = a;
	cursorB_ = b;
	emit cursorsChanged();
	if (measuring_) updateMeasure(); /* at each step of a drag: the values at A and B follow the finger */
	polish();
}

/* a line's measurements over t0..t1, its values at a and b (the desktop's: statsOf, statsOfFast for a fast line) */
ChartData::Stats ChartItem::statsOver(const Line &line, double t0, double t1, double a, double b) const {
	const ChartData::Series &s = line.series;
	if (s.fast) return s.fast->hasTime() ? ChartData::statsOfFast(*s.fast, s.channel, t0, t1, a, b) : ChartData::Stats();
	return s.times.isEmpty() ? ChartData::Stats() : ChartData::statsOf(s.times, s.values, t0, t1, a, b);
}

ChartData::Stats ChartItem::cursorStats(int id) const {
	const Line *line = find(id);
	if (!line || !cursorsOn()) return ChartData::Stats();
	return statsOver(*line, std::min(cursorA_, cursorB_), std::max(cursorA_, cursorB_), cursorA_, cursorB_);
}

/* ------------------------------------------------------------------ the Measure strip */

void ChartItem::setMeasuring(bool on) {
	if (on == measuring_) return;
	measuring_ = on;
	if (on) {
		updateMeasure();
		measureTimer_->start();
	} else {
		measureTimer_->stop();
	}
	emit measuringChanged();
}

/* the range measured: A -> B with both cursors placed, else the view as last drawn */
ChartData::Stats ChartItem::measureStats(int id) const {
	const Line *line = find(id);
	if (!line) return ChartData::Stats();
	if (cursorsOn()) return cursorStats(id);
	if (!(axes_.span > 0)) return ChartData::Stats();
	return statsOver(*line, axes_.t0, axes_.t1, axes_.t0, axes_.t1);
}

/* each shown line's min, max, mean, RMS, std dev and peak-peak over the range, written as the legend writes a value,
 * with its unit (the time-weighted statistics of statsOf, so an uneven poll does not tilt them); a value the line has
 * not there (no sample in the range; the mean, RMS and std dev where a fast line kept only its summaries): an em dash.
 * With both cursors placed the values at A and B and B - A too. Every MEASURE_MS while the strip is open, and when a
 * cursor moves. The em dash: an en dash beside "B - A" read as one more minus, in Arabic most of all */
void ChartItem::updateMeasure() {
	++measureCount_;
	QVector<MeasureRows::Row> rows;
	for (const auto &line : lines_) {
		if (!line->shown) continue;
		const ChartData::Stats st = measureStats(line->id);
		const QString unit = line->series.unit.isEmpty() ? QString() : QLatin1Char(' ') + line->series.unit;
		const auto text = [&unit](double v, bool ok) {
			return ok && std::isfinite(v) ? ChartData::number(v) + unit : QStringLiteral("\u2014");
		};
		const bool samples = st.ok && !st.summaries;
		MeasureRows::Row row;
		row.id = line->id;
		row.name = line->series.name;
		row.colour = colourOf(*line);
		if (cursorsOn()) {
			row.atA = text(st.atA, true);
			row.atB = text(st.atB, true);
			row.delta = text(st.atB - st.atA, true);
		}
		row.min = text(st.min, st.ok);
		row.max = text(st.max, st.ok);
		row.mean = text(st.mean, samples);
		row.rms = text(st.rms, samples);
		row.std = text(st.std, samples);
		row.p2p = text(st.p2p, st.ok);
		rows << row;
	}
	measureRows_->set(rows);
	measureCursors_ = cursorsOn();
	measureSeconds_ = measureCursors_ ? std::fabs(cursorB_ - cursorA_) : (axes_.span > 0 ? axes_.span : window_);
	emit measured();
}

/* ------------------------------------------------------------------ the lanes in the item */

void ChartItem::setLanes(bool on) {
	if (on == lanes_) return;
	lanes_ = on;
	laneScroll_ = 0;
	laneScrolled_ = false;
	groupLanes();
	updateLegend(false);
	emit lanesChanged();
	polish();
}

const ChartItem::Lane *ChartItem::laneOf(int id) const {
	for (const Lane &lane : plots_)
		for (int i : lane.lines)
			if (lines_[size_t(i)]->id == id) return &lane;
	return nullptr;
}

QRectF ChartItem::linePlot(int id) const {
	const Lane *lane = laneOf(id);
	return lane ? lane->plot : QRectF();
}

ChartData::Axes ChartItem::lineAxes(int id) const {
	const Lane *lane = laneOf(id);
	return lane ? lane->axes : axes_;
}

/* the plots: a lane per unit in the order the units came, each with its lines (lanes on), or the one plot with every
 * line. After every change of the lines, their units or which are shown */
void ChartItem::groupLanes() {
	plots_.clear();
	if (!lanesShown()) {
		Lane whole;
		for (int i = 0; i < int(lines_.size()); ++i) whole.lines << i;
		whole.range = &range_;
		plots_.push_back(whole);
	} else {
		for (int i = 0; i < int(lines_.size()); ++i) {
			const QString &unit = lines_[size_t(i)]->series.unit;
			auto lane = std::find_if(plots_.begin(), plots_.end(), [&unit](const Lane &l) { return l.unit == unit; });
			if (lane == plots_.end()) {
				Lane fresh;
				fresh.unit = unit;
				fresh.range = &laneRanges_[unit];
				ChartLines *&legend = laneLegends_[unit];
				if (!legend) legend = new ChartLines(this);
				fresh.legend = legend;
				plots_.push_back(fresh);
				lane = plots_.end() - 1;
			}
			lane->lines << i;
		}
		for (Lane &lane : plots_)
			lane.folded = std::none_of(lane.lines.cbegin(), lane.lines.cend(),
					[this](int i) { return lines_[size_t(i)]->shown; });
	}
	linesDirty_ = true;
	placeLanes();
	tellLanes();
}

/* each plot's place in the item: without lanes the whole rect; with them stacked, the open ones of equal height. They
 * share the room the folded ones leave; lower than LANE_MIN they would not hold two value labels, so then a whole
 * number of them fills the room and the rest is scrolled to. Their edges on whole pixels, as the scroll at rest is */
void ChartItem::placeLanes() {
	if (!lanesShown()) {
		plots_.front().plot = plot_;
		laneContent_ = 0;
		laneScroll_ = 0;
		return;
	}
	const double room = plot_.height();
	const int folded = int(std::count_if(plots_.cbegin(), plots_.cend(), [](const Lane &lane) { return lane.folded; }));
	const int open = int(plots_.size()) - folded;
	double height = open > 0 ? (room - folded * LANE_FOLDED) / open : 0;
	if (open > 0 && height < LANE_MIN) height = std::max(LANE_MIN, room / std::max(1.0, std::floor(room / LANE_MIN)));
	double y = 0;
	for (Lane &lane : plots_) {
		lane.top = std::round(y);
		y += lane.folded ? LANE_FOLDED : height;
		lane.height = std::round(y) - lane.top;
	}
	/* rounded up by a part of a pixel the last lane would ask for a scroll of nothing */
	laneContent_ = y <= room + 0.5 ? std::min(std::round(y), room) : std::round(y);
	laneScroll_ = std::clamp(laneScroll_, 0.0, std::max(0.0, laneContent_ - room));
	for (Lane &lane : plots_)
		lane.plot = QRectF(plot_.left(), plot_.top() + lane.top - laneScroll_ + LANE_HEAD, plot_.width(),
				lane.folded ? 0 : std::max(0.0, lane.height - LANE_HEAD - LANE_FOOT));
}

/* the lanes told to QML, and the legends of units no longer on the chart let go (after the model: its rows held them) */
void ChartItem::tellLanes() {
	QVector<ChartLanes::Row> rows;
	if (lanesShown())
		for (const Lane &lane : plots_) {
			ChartLanes::Row row;
			row.unit = lane.unit;
			row.y = plot_.top() + lane.top - laneScroll_;
			row.height = lane.height;
			row.plotY = lane.plot.top();
			row.plotHeight = lane.plot.height();
			row.folded = lane.folded;
			row.yAuto = lane.range->automatic;
			if (!row.yAuto) {
				row.low = lane.range->lo;
				row.high = lane.range->hi;
			}
			row.lines = lane.legend;
			rows << row;
		}
	laneModel_->set(rows);
	for (auto it = laneLegends_.begin(); it != laneLegends_.end();) {
		const bool there = std::any_of(rows.cbegin(), rows.cend(), [&it](const ChartLanes::Row &row) { return row.lines == it->second; });
		if (!there) it->second->deleteLater();
		it = there ? std::next(it) : laneLegends_.erase(it);
	}
	if (toldShown_ != lanesShown()) {
		toldShown_ = lanesShown();
		emit lanesShownChanged();
	}
	if (toldScroll_ == laneScroll_ && toldContent_ == laneContent_ && toldRoom_ == plot_.height()) return;
	toldScroll_ = laneScroll_;
	toldContent_ = laneContent_;
	toldRoom_ = plot_.height();
	emit laneLayoutChanged();
}

void ChartItem::setLaneScroll(double y) {
	if (!std::isfinite(y)) return;
	const double clamped = std::clamp(y, 0.0, std::max(0.0, laneContent_ - plot_.height()));
	if (clamped == laneScroll_) return;
	laneScroll_ = clamped;
	laneScrolled_ = clamped > 0;
	for (const Lane &lane : plots_)
		if (lane.top + lane.height / 2 >= clamped) {
			topLane_ = lane.unit;
			break;
		}
	placeLanes();
	tellLanes();
	polish();
}

double ChartItem::laneSnap(double y, int direction) const {
	const double most = std::max(0.0, laneContent_ - plot_.height());
	double best = std::clamp(y, 0.0, most);
	double nearest = std::numeric_limits<double>::max();
	for (const Lane &lane : plots_) {
		const double top = std::min(lane.top, most);
		if ((direction < 0 && top > y + 0.5) || (direction > 0 && top < y - 0.5)) continue;
		if (std::fabs(top - y) < nearest) {
			nearest = std::fabs(top - y);
			best = top;
		}
	}
	return best;
}

bool ChartItem::setLaneRange(const QString &unit, double lo, double hi) {
	if (!std::isfinite(lo) || !std::isfinite(hi) || !(hi > lo)) return false;
	Range &range = laneRanges_[unit];
	range.automatic = false;
	range.lo = lo;
	range.hi = hi;
	tellLanes();
	polish();
	return true;
}

void ChartItem::setLaneAuto(const QString &unit) {
	Range &range = laneRanges_[unit];
	if (range.automatic) return;
	range.automatic = true;
	range.held = false; /* the values in view at once, as setYAuto */
	tellLanes();
	polish();
}

bool ChartItem::laneAuto(const QString &unit) const {
	const auto it = laneRanges_.find(unit);
	return it == laneRanges_.end() || it->second.automatic;
}

double ChartItem::laneLow(const QString &unit) const {
	const auto it = laneRanges_.find(unit);
	return it == laneRanges_.end() ? 0 : it->second.lo;
}

double ChartItem::laneHigh(const QString &unit) const {
	const auto it = laneRanges_.find(unit);
	return it == laneRanges_.end() ? 1 : it->second.hi;
}

ChartItem::~ChartItem() = default;

ChartItem::Line *ChartItem::find(int id) {
	for (auto &line : lines_)
		if (line->id == id) return line.get();
	return nullptr;
}

const ChartItem::Line *ChartItem::find(int id) const { return const_cast<ChartItem *>(this)->find(id); }

void ChartItem::setWindowSeconds(double seconds) {
	seconds = std::clamp(seconds, MIN_WINDOW, fixed() ? std::max(MIN_WINDOW, fixed1_ - fixed0_) : MAX_WINDOW);
	if (seconds == window_) return;
	/* a held view keeps its end, a recording's its middle */
	if (fixed()) viewEnd_ = std::clamp(viewEnd_ + (seconds - window_) / 2, std::min(fixed0_ + seconds, fixed1_), fixed1_);
	else if (!live_) viewEnd_ = axes_.t1;
	window_ = seconds;
	emit windowSecondsChanged();
	polish();
}

void ChartItem::setFixed(double t0, double t1) {
	fixed0_ = t0;
	fixed1_ = std::max(t1, t0 + MIN_WINDOW);
	memory_ = fixed1_ - fixed0_ + 1; /* nothing of it trimmed */
	if (std::exchange(live_, false)) emit liveChanged();
	showAll();
}

void ChartItem::showAll() {
	if (!fixed()) return;
	viewEnd_ = fixed1_;
	window_ = fixed1_ - fixed0_;
	emit windowSecondsChanged();
	polish();
}

void ChartItem::setLive(bool live) {
	if (fixed()) {
		if (live) showAll();
		return;
	}
	if (live == live_) return;
	if (!live) viewEnd_ = axes_.t1 > axes_.t0 ? axes_.t1 : now(); /* held where it was drawn last */
	live_ = live;
	emit liveChanged();
	polish();
}

void ChartItem::setYAuto(bool on) {
	if (on == range_.automatic) return;
	range_.automatic = on;
	if (on) range_.held = false; /* Auto again: the values in view at once, not by a twentieth a frame from the manual range */
	emit yAutoChanged();
	polish();
}

bool ChartItem::setYRange(double lo, double hi) {
	if (!std::isfinite(lo) || !std::isfinite(hi) || !(hi > lo)) return false;
	range_.lo = lo;
	range_.hi = hi;
	setYAuto(false);
	emit yRangeChanged();
	polish();
	return true;
}

void ChartItem::setColours(const QVariantList &colours) {
	if (colours == colours_) return;
	colours_ = colours;
	colorsDirty_ = true;
	emit colorsChanged();
	updateLegend(false);
	update();
}

QColor ChartItem::colourOf(const Line &line) const {
	if (line.colourIndex < 0 || colours_.isEmpty()) return line.series.color;
	return colours_[line.colourIndex % colours_.size()].value<QColor>();
}

void ChartItem::setGridColor(const QColor &color) {
	if (color == gridColor_) return;
	gridColor_ = color;
	colorsDirty_ = true;
	emit colorsChanged();
	update();
}

void ChartItem::setFrameColor(const QColor &color) {
	if (color == frameColor_) return;
	frameColor_ = color;
	colorsDirty_ = true;
	emit colorsChanged();
	update();
}

void ChartItem::addLine(int id, const QColor &colour, const QString &name, const QString &unit) {
	auto line = std::make_unique<Line>();
	line->id = id;
	line->series.color = colour;
	line->series.name = name;
	line->series.unit = unit;
	addLine(std::move(line));
}

/* a line in the theme's series colour `colourIndex` (as the desktop gives each new line the palette's next); a fast one
 * reads its stream's store, channel `channel` */
void ChartItem::addThemedLine(int id, int colourIndex, const QString &name, const QString &unit,
		std::shared_ptr<fast::Store> fast, int channel) {
	auto line = std::make_unique<Line>();
	line->id = id;
	line->colourIndex = colourIndex;
	line->series.name = name;
	line->series.unit = unit;
	line->series.fast = std::move(fast);
	line->series.channel = channel;
	line->series.color = colourOf(*line);
	addLine(std::move(line));
}

/* a line already there takes the new colour and names, its samples kept */
void ChartItem::addLine(std::unique_ptr<Line> line) {
	if (Line *had = find(line->id)) {
		had->series.color = line->series.color;
		had->series.name = line->series.name;
		had->series.unit = line->series.unit;
		had->colourIndex = line->colourIndex;
		colorsDirty_ = true;
		groupLanes(); /* its unit may be another */
		updateLegend(false);
		update();
		return;
	}
	line->series.spread = int(lines_.size() % 8);
	lines_.push_back(std::move(line));
	++generation_;
	groupLanes();
	updateLegend(true);
	emit linesChanged();
	polish();
}

void ChartItem::removeLine(int id) {
	const auto it = std::find_if(lines_.begin(), lines_.end(), [id](const auto &line) { return line->id == id; });
	if (it == lines_.end()) return;
	lines_.erase(it);
	++generation_;
	groupLanes();
	updateLegend(false);
	emit linesChanged();
	polish();
}

void ChartItem::removeAll() {
	if (lines_.empty()) return;
	lines_.clear();
	++generation_;
	groupLanes();
	range_.held = false;
	for (auto &range : laneRanges_) range.second.held = false;
	updateLegend(false);
	emit linesChanged();
	polish();
}

void ChartItem::setLineShown(int id, bool shown) {
	Line *line = find(id);
	if (!line || line->shown == shown) return;
	line->shown = shown;
	line->binned = ChartData::BinnedLine();
	line->vertices.clear();
	groupLanes(); /* a lane with none shown folds to its header */
	updateLegend(false);
	if (measuring_) updateMeasure();
	polish();
}

bool ChartItem::lineShown(int id) const {
	const Line *line = find(id);
	return line && line->shown;
}

QColor ChartItem::lineColour(int id) const {
	const Line *line = find(id);
	return line ? colourOf(*line) : QColor();
}

const ChartData::Series *ChartItem::series(int id) const {
	const Line *line = find(id);
	return line ? &line->series : nullptr;
}

/* the legend's rows; values: the latest value in view of each line again (else the texts kept) */
void ChartItem::updateLegend(bool values) {
	QVector<ChartLines::Entry> entries;
	entries.reserve(qsizetype(lines_.size()));
	for (auto &line : lines_) {
		if (values) {
			double v = 0;
			/* a fast line's records have times once its stream's first mark came */
			const bool timed = !line->series.fast || line->series.fast->hasTime();
			const bool any = timed && axes_.t1 > axes_.t0 && ChartData::latestInView(line->series, axes_.t0, axes_.t1, v);
			line->value = any ? ChartData::number(v) + (line->series.unit.isEmpty() ? QString() : QLatin1Char(' ')
					+ line->series.unit) : QString();
		}
		ChartLines::Entry entry;
		entry.id = line->id;
		entry.name = line->series.name;
		entry.unit = line->series.unit;
		entry.value = line->value;
		entry.colour = colourOf(*line);
		entry.shown = line->shown;
		entry.fast = line->series.fast != nullptr;
		entries << entry;
	}
	legend_->set(entries);
	for (const Lane &lane : plots_) {
		if (!lane.legend) continue;
		QVector<ChartLines::Entry> own;
		for (int i : lane.lines) own << entries[i];
		lane.legend->set(own);
	}
}

void ChartItem::clear() {
	for (auto &line : lines_) {
		ChartData::Series kept;
		kept.color = line->series.color;
		kept.spread = line->series.spread;
		kept.name = line->series.name;
		kept.unit = line->series.unit;
		kept.fast = line->series.fast;
		kept.channel = line->series.channel;
		if (kept.fast) kept.fast->clear(); /* its stream's records, the desktop's Clear (ChartView::clearData) */
		line->series = std::move(kept);
		line->binned = ChartData::BinnedLine();
		line->vertices.clear();
		line->value.clear();
		line->pieceStarts.clear();
		line->breakNext = false;
	}
	++generation_;
	range_.held = false;
	for (auto &range : laneRanges_) range.second.held = false;
	updateLegend(false);
	if (measuring_) updateMeasure();
	polish();
}

void ChartItem::setClock(std::function<double()> clock) {
	/* its zero in wall-clock time: now, less the clock's time now (as the desktop's ChartTab gives it) */
	const qint64 wall = QDateTime::currentMSecsSinceEpoch();
	const qint64 epoch = clock ? wall - qint64(std::llround(clock() * 1000.0)) : wall;
	setClock(std::move(clock), epoch);
}

void ChartItem::setClock(std::function<double()> clock, qint64 epochMs) {
	clock_ = std::move(clock);
	epochMs_ = epochMs;
	if (std::isfinite(std::exchange(stoppedAt_, NAN))) emit clockChanged();
	polish();
}

void ChartItem::stopClock() {
	if (clockStopped() || !clock_) return;
	double at = clock_(), newest = -INFINITY;
	for (const auto &line : lines_)
		if (!line->series.times.isEmpty()) newest = std::max(newest, line->series.times.last());
	stoppedAt_ = std::isfinite(newest) ? std::min(at, newest) : at;
	emit clockChanged();
	polish();
}

void ChartItem::runClock() {
	if (!clockStopped()) return;
	stoppedAt_ = NAN;
	emit clockChanged();
	polish();
}

double ChartItem::now() const {
	if (clockStopped()) return stoppedAt_;
	if (clock_) return clock_();
	double newest = 0;
	bool any = false;
	for (const auto &line : lines_)
		if (!line->series.times.isEmpty()) {
			newest = any ? std::max(newest, line->series.times.last()) : line->series.times.last();
			any = true;
		}
	return newest;
}

/* as the desktop's chart takes a sample (ChartView::appendNow): room for it, then the chunks it completes */
void ChartItem::appendSamples(int id, const QVector<double> &times, const QVector<double> &values) {
	Line *line = find(id);
	if (!line) return;
	ChartData::Series &s = line->series;
	const qsizetype most = qsizetype(memory_ * 20000) + ChartData::CHUNK_SIZE[ChartData::LEVELS - 1] * 2;
	for (qsizetype i = 0; i < std::min(times.size(), values.size()); ++i) {
		const double t = times[i], v = values[i];
		if (!std::isfinite(v) || !std::isfinite(t) || (!s.times.isEmpty() && t < s.times.last())) continue;
		/* after a lost link or a gap no poll filled: a new piece of the line from this sample */
		if (!s.times.isEmpty() && (line->breakNext || (gapSeconds_ > 0 && t - s.times.last() > gapSeconds_)))
			line->pieceStarts.push_back(s.dropped + s.times.size());
		line->breakNext = false;
		ChartData::roomForOne(s.times, most, s.spread);
		ChartData::roomForOne(s.values, most, s.spread);
		s.times.push_back(t);
		s.values.push_back(v);
		ChartData::addChunks(s, most);
		s.last = v;
		s.hasLast = true;
	}
	trim(s);
	const auto kept = std::lower_bound(line->pieceStarts.begin(), line->pieceStarts.end(), s.dropped);
	line->pieceStarts.erase(line->pieceStarts.begin(), kept);
	polish();
}

void ChartItem::setGapSeconds(double seconds) {
	if (!(seconds >= 0) || seconds == gapSeconds_) return;
	gapSeconds_ = seconds;
}

void ChartItem::breakLines() {
	for (auto &line : lines_)
		if (!line->series.fast) line->breakNext = true;
}

/* a polled line's pieces (pieceStarts) as the bins' gaps, as a fast line's lost records are: the bin that starts with a
 * piece's first sample begins a new piece of the polyline. A piece that starts inside a column (a gap shorter than
 * one) is not seen at that zoom, and is not marked */
void ChartItem::markPieces(Line &line) {
	if (line.series.fast || line.pieceStarts.isEmpty() || line.binned.bins.isEmpty()) return;
	QVector<ChartData::Bin> &bins = line.binned.bins;
	for (qsizetype start : std::as_const(line.pieceStarts)) {
		const auto at = std::lower_bound(bins.cbegin(), bins.cend(), start,
				[](const ChartData::Bin &bin, qsizetype sample) { return bin.firstSample < sample; });
		if (at != bins.cend() && at->firstSample == start && at != bins.cbegin()) bins[at - bins.cbegin()].gap = true;
	}
}

/* past the memory: the oldest samples go, in whole chunks of the largest level as the desktop's memory drops them
 * (ChartView::dropExpired), so chunk k of each level still covers samples k times its size on */
void ChartItem::trim(ChartData::Series &s) {
	if (s.times.isEmpty() || s.times.last() - s.times.first() <= memory_ * 1.05 + 0.5) return;
	const qsizetype largest = ChartData::CHUNK_SIZE[ChartData::LEVELS - 1];
	qsizetype drop = std::lower_bound(s.times.begin(), s.times.end(), s.times.last() - memory_) - s.times.begin();
	drop = drop / largest * largest;
	if (drop <= 0) return;
	s.times.remove(0, drop);
	s.values.remove(0, drop);
	s.dropped += drop;
	for (int level = 0; level < ChartData::LEVELS; ++level)
		s.chunks[level].remove(0, std::min(s.chunks[level].size(), drop / ChartData::CHUNK_SIZE[level]));
}

void ChartItem::zoomTime(double factor) {
	if (!(factor > 0) || !std::isfinite(factor)) return;
	setWindowSeconds(window_ / factor);
}

void ChartItem::panPixels(double dx) {
	if (plot_.width() <= 0) return;
	setLive(false);
	viewEnd_ -= dx / plot_.width() * window_;
	if (fixed()) viewEnd_ = std::clamp(viewEnd_, std::min(fixed0_ + window_, fixed1_), fixed1_);
	polish();
}

QVector<ChartData::Bin> ChartItem::bins(int id) const {
	const Line *line = find(id);
	return line ? line->binned.bins : QVector<ChartData::Bin>();
}

void ChartItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
	QQuickItem::geometryChange(newGeometry, oldGeometry);
	updatePlotRect();
}

void ChartItem::setTopPad(double pad) {
	if (!(pad >= 0) || pad == topPad_) return;
	topPad_ = pad;
	updatePlotRect();
}

void ChartItem::updatePlotRect() {
	const QRectF plot(LEFT_PAD, topPad_, std::max(0.0, width() - LEFT_PAD - RIGHT_PAD),
			std::max(0.0, height() - topPad_ - BOTTOM_PAD));
	if (plot != plot_) {
		/* another height (the phone turned): scrolled lanes keep the one on top there, through every step of the layout */
		const bool resized = plot.height() != plot_.height();
		plot_ = plot;
		placeLanes();
		if (resized && laneScrolled_)
			for (const Lane &lane : plots_)
				if (lane.unit == topLane_) {
					laneScroll_ = lane.top;
					placeLanes();
					break;
				}
		emit plotRectChanged();
		tellLanes();
	}
	polish();
}

void ChartItem::itemChange(ItemChange change, const ItemChangeData &value) {
	QQuickItem::itemChange(change, value);
	if (change == ItemSceneChange) {
		disconnect(frameConnection_);
		/* frameSwapped comes on the render thread: queued, the next frame is asked for on this one */
		if (value.window)
			frameConnection_ = connect(value.window, &QQuickWindow::frameSwapped, this, &ChartItem::frameTick,
					Qt::QueuedConnection);
	}
	if (change == ItemVisibleHasChanged && value.boolValue) polish();
}

void ChartItem::frameTick() {
	if (live_ && isVisible() && !lines_.empty() && !clockStopped()) polish();
}

/* a plot's Y range of this frame: Auto grows at once and shrinks gently (a twentieth of the way a frame), as the
 * desktop's; held, it stays */
void ChartItem::updateYRange(Lane &lane) {
	Range &range = *lane.range;
	double lo = std::numeric_limits<double>::max(), hi = -lo;
	/* a fast line's float channel may hold an infinity (fast::Store passes it on): such a range is left out, or the
	 * ticks' loop never ended */
	for (int i : std::as_const(lane.lines)) {
		const Line &line = *lines_[size_t(i)];
		if (line.shown && !line.binned.bins.isEmpty() && std::isfinite(line.binned.lo) && std::isfinite(line.binned.hi)
				&& line.binned.lo <= line.binned.hi) {
			lo = std::min(lo, line.binned.lo);
			hi = std::max(hi, line.binned.hi);
		}
	}
	const double loBefore = range.lo, hiBefore = range.hi;
	if (range.automatic && lo <= hi) {
		double margin = (hi - lo) * 0.05;
		if (margin <= 0) margin = std::max(std::fabs(hi) * 0.1, 0.5); /* a flat line: in the middle */
		const double wantLo = lo - margin, wantHi = hi + margin;
		if (!std::isfinite(wantLo) || !std::isfinite(wantHi)) {
			/* a span past the doubles' range: kept as it was */
		} else if (!range.held) {
			range.lo = wantLo;
			range.hi = wantHi;
			range.held = true;
		} else {
			range.lo = wantLo < range.lo ? wantLo : range.lo + (wantLo - range.lo) * 0.05;
			range.hi = wantHi > range.hi ? wantHi : range.hi + (wantHi - range.hi) * 0.05;
		}
	}
	if (!std::isfinite(range.lo) || !std::isfinite(range.hi)) { /* never kept: every later frame would be NaN */
		range.lo = 0;
		range.hi = 1;
		range.held = false;
	}
	if (!(range.hi > range.lo)) range.hi = range.lo + 1;
	lane.axes = axes_;
	lane.axes.rect = lane.plot;
	lane.axes.setRange(range.lo, range.hi, false);
	if (lane.range == &range_ && (loBefore != range.lo || hiBefore != range.hi)) emit yRangeChanged();
}

/* a plot's value labels: 1-2-5 steps, about one every 40 dp, six at most and two at least. A low lane may hold one such
 * step alone, so the step goes finer until two labels fit, each its line's height from the next where it is drawn (kept
 * between the plot's top and foot) */
void ChartItem::makeValueTicks(const Lane &lane, QVector<ChartTicks::Tick> &values) {
	const ChartData::Axes &axes = lane.axes;
	const QRectF &plot = lane.plot;
	if (plot.height() < 1 || !std::isfinite(axes.lo) || !std::isfinite(axes.hi)) return;
	/* at most MAX_LOOP steps: a step under a value's precision (v + step == v) cannot spin either */
	constexpr int MAX_LOOP = 64;
	const double half = std::min(VALUE_LABEL_H, plot.height()) / 2;
	const auto drawnAt = [&](double y) { return std::clamp(y, plot.top() + half, plot.bottom() - half); };
	double step = niceStep((axes.hi - axes.lo) / std::clamp(int(plot.height() / 40), 2, MAX_TICKS_Y));
	QVector<ChartTicks::Tick> kept;
	for (int finer = 0; finer < 4 && std::isfinite(step) && step > 0; ++finer) {
		QVector<ChartTicks::Tick> all;
		int steps = 0;
		for (double v = std::ceil(axes.lo / step) * step; v <= axes.hi + step * 1e-9 && steps < MAX_LOOP; v += step, ++steps) {
			const double y = axes.y(v);
			if (y >= plot.top() && y < plot.bottom()) all.push_back({ y, valueLabel(v, step), plot.top(), plot.bottom() });
		}
		QVector<ChartTicks::Tick> fits;
		for (const ChartTicks::Tick &tick : std::as_const(all))
			if (fits.isEmpty() || drawnAt(fits.last().at) - drawnAt(tick.at) >= VALUE_LABEL_H) fits << tick;
		if (fits.size() > kept.size()) kept = fits;
		if (kept.size() >= 2) break;
		step = niceStep(step / 2);
	}
	values += kept;
}

/* the grid at 1-2-5 steps in time and value, one device pixel wide on whole device pixels, and its labels; in each plot
 * of the item, cut where a lane is scrolled past the edge */
void ChartItem::makeTicks() {
	const double dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
	const double hair = 1 / dpr;
	/* whole device pixels of the window, not of the item: it may sit at a fraction of one */
	const QPointF at = mapToScene(QPointF(0, 0));
	const auto snapX = [dpr, at](double x) { return std::floor((x + at.x()) * dpr + 1e-6) / dpr - at.x(); };
	const auto snapY = [dpr, at](double y) { return std::floor((y + at.y()) * dpr + 1e-6) / dpr - at.y(); };
	grid_.clear();
	QVector<ChartTicks::Tick> times, values;
	constexpr int MAX_LOOP = 64; /* as makeValueTicks' */
	/* clock times as the desktop's (17:50:50): the smallest step a clock reads well that leaves each label its width
	 * and a gap to the next (each is centred on its line: the step in pixels is the room of one), and 90 dp at least
	 * between two lines, so a narrower plot has fewer */
	const QFontMetricsF labelMetrics(timeLabelFont());
	const auto room = [&](double step) {
		return std::max(TIME_LINE_SPACING, labelMetrics.horizontalAdvance(clockText(axes_.t1, step)) + TIME_LABEL_GAP);
	};
	const double perPixel = plot_.width() > 0 ? axes_.span / plot_.width() : 1;
	double tStep = timeStepAtLeast(room(1) * perPixel);
	/* a step under a second writes decimals: wider labels, so perhaps a larger step */
	for (int i = 0; i < 4 && tStep < 1 && tStep < room(tStep) * perPixel; ++i) tStep = timeStepAtLeast(room(tStep) * perPixel);
	const bool timesOk = std::isfinite(axes_.t0) && std::isfinite(axes_.t1) && std::isfinite(tStep) && tStep > 0;
	int steps = 0;
	for (double t = std::ceil(axes_.t0 / tStep) * tStep; timesOk && t <= axes_.t1 + tStep * 1e-9 && steps < MAX_LOOP;
			t += tStep, ++steps) {
		const double x = snapX(axes_.x(t));
		if (x < plot_.left() || x >= plot_.right()) continue;
		times.push_back({ x, clockText(t, tStep) });
	}
	for (const Lane &lane : plots_) {
		const QRectF seen = lane.plot.intersected(plot_);
		if (seen.isEmpty()) continue; /* folded, or scrolled out of view */
		for (const ChartTicks::Tick &time : std::as_const(times)) rect(grid_, time.at, seen.top(), time.at + hair, seen.bottom());
		const qsizetype first = values.size();
		makeValueTicks(lane, values);
		for (qsizetype i = first; i < values.size(); ++i) {
			values[i].at = snapY(values[i].at);
			if (values[i].at >= seen.top() && values[i].at < seen.bottom())
				rect(grid_, seen.left(), values[i].at, seen.right(), values[i].at + hair);
		}
	}
	timeTicks_->set(times);
	valueTicks_->set(values);
	/* the one plot's edge, a device pixel inside it; with lanes a line under each, from the value labels across: the
	 * lanes read as plots of their own. None under the last one, the time labels are there, unless more lies below */
	frame_.clear();
	if (plot_.isEmpty()) return;
	if (!lanesShown()) {
		rect(frame_, plot_.left(), plot_.top(), plot_.right(), plot_.top() + hair);
		rect(frame_, plot_.left(), plot_.bottom() - hair, plot_.right(), plot_.bottom());
		rect(frame_, plot_.left(), plot_.top(), plot_.left() + hair, plot_.bottom());
		rect(frame_, plot_.right() - hair, plot_.top(), plot_.right(), plot_.bottom());
		return;
	}
	for (const Lane &lane : plots_) {
		const double y = snapY(plot_.top() + lane.top + lane.height - laneScroll_ - hair);
		const bool last = &lane == &plots_.back();
		if (last || y < plot_.top() || y > plot_.bottom()) continue;
		rect(frame_, LANE_LINE_LEFT, y, plot_.right(), y + hair);
	}
}

void ChartItem::updatePolish() {
	++polishes_;
	QElapsedTimer took;
	took.start();
	const double dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
	const double t1 = live_ ? now() : viewEnd_;
	axes_.rect = plot_;
	axes_.t0 = t1 - window_;
	axes_.t1 = t1;
	axes_.span = window_;
	axes_.columns = std::max(1.0, std::round(plot_.width()));
	/* each line binned as ChartView::binView bins the view's (the bins kept from the frame before) */
	for (auto &line : lines_) {
		if (!line->shown) continue; /* hidden: nothing binned, nothing drawn */
		ChartData::BinnedLine fresh;
		ChartData::binViewSeries(line->series, axes_.t0, axes_.t1, axes_.columns, fresh, &line->binned, generation_,
				polledBinned_, fastBinned_);
		line->binned = std::move(fresh);
		markPieces(*line);
	}
	placeLanes();
	for (Lane &lane : plots_) updateYRange(lane);
	tellLanes();
	makeTicks();
	/* each line's triangles in its plot: a full column's min..max a band, the line through its first and last value; a
	 * lane scrolled out of view has none */
	const double hair = 1 / dpr;
	for (const Lane &lane : plots_) {
		const auto x = [&lane](double t) { return lane.axes.x(t); };
		const auto y = [&lane](double v) { return lane.axes.y(v); };
		const bool seen = !lane.plot.intersected(plot_).isEmpty();
		for (int place : lane.lines) {
			Line &line = *lines_[size_t(place)];
			QVector<float> &out = line.vertices;
			out.clear();
			if (line.binned.bins.isEmpty() || !seen) continue;
			QVector<QRectF> bands;
			QVector<qsizetype> breaks;
			const QPolygonF poly = ChartData::toPolyline(line.binned.bins, axes_.columnSeconds(), x, y, &bands, LINE_WIDTH,
					hair, &breaks);
			out.reserve((bands.size() + poly.size()) * 12);
			for (const QRectF &band : std::as_const(bands)) rect(out, band.left(), band.top(), band.right(), band.bottom());
			/* piece by piece between the breaks (a fast line's gaps, a polled line's lost link): nothing across one; a
			 * piece of one point a dot */
			qsizetype start = 0;
			for (qsizetype k = 0; k <= breaks.size(); ++k) {
				const qsizetype end = k < breaks.size() ? breaks[k] : poly.size();
				if (end - start == 1) segment(out, poly[start], poly[start], LINE_WIDTH);
				for (qsizetype i = start + 1; i < end; ++i) segment(out, poly[i - 1], poly[i], LINE_WIDTH);
				start = end;
			}
		}
	}
	/* the legend's values: at their pace while live, at once for a view that moved by hand */
	if (!live_ || !legendClock_.isValid() || legendClock_.elapsed() >= LEGEND_MS) {
		legendClock_.start();
		updateLegend(true);
	}
	const double ax = cursorAX(), bx = cursorBX();
	const auto moved = [](double was, double now) { return std::isnan(was) != std::isnan(now) || (!std::isnan(now) && was != now); };
	if (moved(cursorAtX_, ax) || moved(cursorBtX_, bx)) {
		cursorAtX_ = ax;
		cursorBtX_ = bx;
		emit cursorsMoved();
	}
	polishSeconds_ += took.nsecsElapsed() / 1e9;
	emit framed();
	update();
}

/* on the render thread, the window's thread waiting: the triangles made by updatePolish into the nodes. The tree: the
 * grid, the plot's edge (or the lines between the lanes), then a node holding a clip per plot (a lane's part in view)
 * with a node per line in it */
QSGNode *ChartItem::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
	QSGNode *root = old;
	if (!root) {
		root = new QSGNode;
		root->appendChildNode(flatNode(gridColor_));
		root->appendChildNode(flatNode(frameColor_));
		root->appendChildNode(new QSGNode);
		colorsDirty_ = linesDirty_ = true;
	}
	auto *gridNode = static_cast<QSGGeometryNode *>(root->childAtIndex(0));
	auto *frameNode = static_cast<QSGGeometryNode *>(root->childAtIndex(1));
	QSGNode *plots = root->childAtIndex(2);
	fill(gridNode, grid_);
	fill(frameNode, frame_);
	if (linesDirty_) { /* other lines or other lanes: seldom, so the plots' nodes are made again */
		while (QSGNode *last = plots->lastChild()) {
			plots->removeChildNode(last);
			delete last;
		}
		for (const Lane &lane : plots_) {
			auto *clip = new QSGClipNode;
			clip->setIsRectangular(true);
			clip->setGeometry(new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 4));
			clip->setFlag(QSGNode::OwnsGeometry);
			for (qsizetype i = 0; i < lane.lines.size(); ++i) clip->appendChildNode(flatNode(Qt::black));
			plots->appendChildNode(clip);
		}
	}
	if (colorsDirty_ || linesDirty_) {
		recolor(gridNode, gridColor_);
		recolor(frameNode, frameColor_);
	}
	auto *clip = static_cast<QSGClipNode *>(plots->firstChild());
	for (const Lane &lane : plots_) {
		const QRectF seen = lane.plot.intersected(plot_);
		if (linesDirty_ || clip->clipRect() != seen) {
			clip->setClipRect(seen);
			QSGGeometry::updateRectGeometry(clip->geometry(), seen);
			clip->markDirty(QSGNode::DirtyGeometry);
		}
		auto *node = static_cast<QSGGeometryNode *>(clip->firstChild());
		for (int i : lane.lines) {
			const Line &line = *lines_[size_t(i)];
			if (colorsDirty_ || linesDirty_) recolor(node, colourOf(line));
			fill(node, line.vertices);
			node = static_cast<QSGGeometryNode *>(node->nextSibling());
		}
		clip = static_cast<QSGClipNode *>(clip->nextSibling());
	}
	colorsDirty_ = linesDirty_ = false;
	return root;
}
