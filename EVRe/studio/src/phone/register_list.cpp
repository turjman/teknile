/* SPDX-License-Identifier: Apache-2.0 */
/* The Registers screen's rows: see register_list.h. */
#include "phone/register_list.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QHash>
#include <QPointF>
#include <algorithm>
#include <cmath>
#include <limits>

#include "evre/registers.h"

RegisterList::RegisterList(RegisterModel *model, QObject *parent, Kind kind)
	: QAbstractListModel(parent), model_(model), kind_(kind) {
	/* the filter is asked only in rebuild(): a value's change never moves a row, so it need not look at changes */
	filter_.setDynamicSortFilter(false);
	filter_.setSourceModel(model_); /* before our own connections: it is reset first */
	connect(model_, &QAbstractItemModel::modelReset, this, [this] {
		trends_.clear(); /* another map: its rows are other registers */
		series_.clear();
		rebuild();
	});
	connect(model_, &QAbstractItemModel::dataChanged, this, &RegisterList::forward);
	staleTimer_.setInterval(STALE_CHECK_MS);
	connect(&staleTimer_, &QTimer::timeout, this, &RegisterList::checkStale);
	staleTimer_.start();
	rebuild();
}

/* the rows the search keeps, each group's together in the order of its first register in the map */
void RegisterList::rebuild() {
	const QVector<RegisterModel::Row> &rows = model_->rows();
	QHash<QString, int> rank;
	for (const RegisterModel::Row &row : rows)
		if (!rank.contains(row.def.group)) rank.insert(row.def.group, int(rank.size()));
	if (kind_ == Plottable) /* a group with registers of the protocol's bank after every other */
		for (const RegisterModel::Row &row : rows)
			if (row.def.addr >= evre::RESERVED_FIRST && row.def.addr < evre::RESERVED_END && rank[row.def.group] < rows.size())
				rank[row.def.group] += int(rows.size());
	QVector<int> shown;
	for (int i = 0; i < rows.size(); ++i)
		if ((kind_ == Every || rows[i].def.canPlot()) && filter_.mapFromSource(model_->index(i, 0)).isValid()) shown << i;
	std::stable_sort(shown.begin(), shown.end(),
			[&](int a, int b) { return rank.value(rows[a].def.group) < rank.value(rows[b].def.group); });

	beginResetModel();
	shown_ = shown;
	listRow_.fill(-1, rows.size());
	for (int i = 0; i < shown_.size(); ++i) listRow_[shown_[i]] = i;
	lit_.resize(rows.size());
	stale_.resize(rows.size());
	told_.resize(rows.size());
	for (int i = 0; i < rows.size(); ++i) {
		lit_[i] = rows[i].litMs;
		(void) noteStale(i);
	}
	endResetModel();
	emit countChanged(); /* the rows shown, or the map's (another map) */
}

void RegisterList::setSearch(const QString &text) {
	if (text == search_) return;
	search_ = text;
	filter_.setText(text.trimmed());
	rebuild();
	emit searchChanged();
}

int RegisterList::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(shown_.size()); }

/* no value to show: the device refused the register, or the last read failed (RegisterModel's own rule) */
bool RegisterList::showsError(int source) const {
	const RegisterModel::Row &row = model_->rows()[source];
	return row.unavailable || (!row.error.isEmpty() && !row.valid);
}

/* RegisterModel greys a value that was not refreshed: its Value cell's colour is set then, or for an error */
bool RegisterList::isStale(int source) const {
	const RegisterModel::Row &row = model_->rows()[source];
	return row.valid && !showsError(source)
			&& model_->data(model_->index(source, RegisterModel::ColValue), Qt::ForegroundRole).isValid();
}

QVariant RegisterList::data(const QModelIndex &index, int role) const {
	return value(index.isValid() ? sourceRow(index.row()) : -1, role);
}

QVariant RegisterList::value(int source, int role) const {
	if (source < 0 || source >= model_->rows().size()) return {};
	const RegisterModel::Row &row = model_->rows()[source];
	const RegDef &def = row.def;
	switch (role) {
	case NameRole: return def.name;
	case GroupRole: return def.group;
	case AddrRole: return addrText(def.addr);
	case ValueRole: return model_->data(model_->index(source, RegisterModel::ColValue), Qt::DisplayRole);
	case UnitRole: return def.unit;
	case DecodedRole: return model_->data(model_->index(source, RegisterModel::ColDecoded), Qt::DisplayRole);
	case GlowRole: return model_->glow(source);
	case DirectionRole: return model_->glow(source) > 0 ? row.litDirection : 0;
	case WritableRole: return def.rw;
	case PlottedRole: return row.plot;
	case ErrorRole:
		if (!showsError(source)) return QString();
		return row.error.isEmpty() ? tr("the device refused this address") : row.error;
	case StaleRole: return isStale(source);
	case StaleToldRole: return told_.value(source) && isStale(source);
	case PlottableRole: return def.canPlot();
	case DangerRole: return def.danger;
	case SourceRole: return source;
	case NumericRole: return def.isNumeric();
	case SeriesRole: return row.plot ? series_.value(source, -1) : -1;
	case NamedRole:
		if (def.enumValues.isEmpty() || !row.valid || showsError(source) || row.raw.size() < def.size) return QString();
		return def.enumValues.value(decodeRaw(def, row.raw));
	default: return {};
	}
}

QHash<int, QByteArray> RegisterList::roleNames() const {
	return { { NameRole, "name" }, { GroupRole, "group" }, { AddrRole, "addr" }, { ValueRole, "value" },
		{ UnitRole, "unit" }, { DecodedRole, "decoded" }, { GlowRole, "glow" }, { DirectionRole, "direction" },
		{ WritableRole, "writable" }, { PlottedRole, "plotted" }, { ErrorRole, "error" }, { StaleRole, "stale" }, { StaleToldRole, "staleTold" },
		{ PlottableRole, "plottable" }, { DangerRole, "danger" }, { SourceRole, "source" }, { NumericRole, "numeric" },
		{ SeriesRole, "series" }, { NamedRole, "named" } };
}

/* RegisterModel's change, row by row: its columns become the roles a card shows. Its glow's own repaints (GlowRole
 * alone, every 50 ms while a value fades) pass only when a new glow begins: the card fades it by itself. */
void RegisterList::forward(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles) {
	if (!topLeft.isValid() || !bottomRight.isValid()) return;
	const bool glowOnly = roles.size() == 1 && roles.first() == RegisterModel::GlowRole;
	const int first = topLeft.column(), last = bottomRight.column();
	auto spans = [&](int column) { return first <= column && column <= last; };
	QList<int> changed;
	if (!glowOnly) {
		if (spans(RegisterModel::ColPlot)) changed << PlottedRole << SeriesRole;
		if (spans(RegisterModel::ColName)) changed << NameRole << GroupRole << AddrRole << UnitRole << WritableRole
				<< PlottableRole << DangerRole;
		if (spans(RegisterModel::ColValue) || spans(RegisterModel::ColDecoded))
			changed << ValueRole << DecodedRole << NamedRole << ErrorRole << StaleRole << StaleToldRole;
	}
	const bool valueSpan = spans(RegisterModel::ColValue);
	for (int source = topLeft.row(); source <= bottomRight.row() && source < model_->rows().size(); ++source) {
		QList<int> rowRoles = changed;
		if (valueSpan && source < lit_.size() && model_->rows()[source].litMs != lit_[source]) {
			lit_[source] = model_->rows()[source].litMs;
			if (model_->glow(source) > 0) rowRoles << GlowRole << DirectionRole;
		}
		if (source < stale_.size())
			for (int role : noteStale(source)) /* a glow's own repaint may be the first to see it */
				if (!rowRoles.contains(role)) rowRoles << role;
		if (rowRoles.isEmpty()) continue;
		emit registerChanged(source, rowRoles);
		const int row = rowOf(source);
		if (row < 0) continue;
		emit dataChanged(index(row), index(row), rowRoles);
	}
}

void RegisterList::retranslate() {
	const QList<int> texts{ ValueRole, DecodedRole, NamedRole, ErrorRole };
	for (int source = 0; source < model_->rows().size(); ++source) emit registerChanged(source, texts);
	if (!shown_.isEmpty()) emit dataChanged(index(0), index(int(shown_.size()) - 1), texts);
}

/* time passes: a value not refreshed for a while greys, without a change of its own */
void RegisterList::checkStale() {
	const int rows = int(std::min(model_->rows().size(), qsizetype(stale_.size())));
	for (int source = 0; source < rows; ++source) {
		const QList<int> changed = noteStale(source);
		if (changed.isEmpty()) continue;
		emit registerChanged(source, changed);
		const int row = rowOf(source);
		if (row >= 0) emit dataChanged(index(row), index(row), changed);
	}
}

/* a row's stale state now, and whether it says it: the roles that changed */
QList<int> RegisterList::noteStale(int source) {
	const bool stale = isStale(source);
	const bool told = stale && (told_[source] || telling_ == All || (telling_ == WithNewer && othersNewer(source)));
	QList<int> changed;
	if (stale != stale_[source]) changed << StaleRole;
	if (told != told_[source]) changed << StaleToldRole;
	stale_[source] = stale;
	told_[source] = told;
	return changed;
}

/* another register's value came after this one's had gone stale: the link answers, this row is left out */
bool RegisterList::othersNewer(int source) const {
	const qint64 since = model_->rows()[source].updatedMs + model_->staleAfterMs();
	return std::any_of(model_->rows().cbegin(), model_->rows().cend(),
			[since](const RegisterModel::Row &row) { return row.valid && row.updatedMs > since; });
}

void RegisterList::setTelling(Telling telling) {
	if (telling == telling_) return;
	telling_ = telling;
	checkStale();
}

void RegisterList::breakTrends() {
	for (Trend &trend : trends_) trend.broken = true;
}

QVariantMap RegisterList::entry(int source) const {
	QVariantMap map;
	if (source < 0 || source >= model_->rows().size()) return map;
	const QHash<int, QByteArray> names = roleNames();
	for (auto it = names.constBegin(); it != names.constEnd(); ++it)
		map.insert(QString::fromLatin1(it.value()), value(source, it.key()));
	return map;
}

QString RegisterList::copy(int source) const {
	if (source < 0 || source >= model_->rows().size()) return QString();
	const RegDef &def = model_->rows()[source].def;
	const QModelIndex cell = model_->index(source, RegisterModel::ColValue);
	/* the value whole (the row shows the first bytes of many); without one what the row says ("—", "not available") */
	QString value = model_->data(cell, Qt::EditRole).toString();
	if (value.isEmpty() || !model_->rows()[source].error.isEmpty()) value = model_->data(cell, Qt::DisplayRole).toString();
	const QString text = def.unit.isEmpty() ? QStringLiteral("%1 = %2").arg(def.name, value)
			: QStringLiteral("%1 = %2 %3").arg(def.name, value, def.unit);
	if (QClipboard *clipboard = QGuiApplication::clipboard()) clipboard->setText(text);
	return text;
}

void RegisterList::sample(int source, qint64 ms, double value) {
	if (source < 0 || source >= model_->rows().size() || !std::isfinite(value)) return;
	/* a plain number only: an enum's, a bit field's or a hex value's line says nothing */
	const RegDef &def = model_->rows()[source].def;
	if (!def.canPlot() || !RegisterModel::showsDirection(def)) return;
	if (trends_.size() != model_->rows().size()) trends_.resize(model_->rows().size());
	Trend &trend = trends_[source];
	if (trend.ms.isEmpty()) {
		trend.ms.resize(TREND_POINTS);
		trend.values.resize(TREND_POINTS);
		trend.starts.resize(TREND_POINTS);
	}
	/* a clock that went back (another link's engine): the old values are of another time */
	const int newest = (trend.head + trend.size - 1) % TREND_POINTS;
	const qint64 since = trend.size > 0 ? ms - trend.ms[newest] : 0;
	if (since < 0 || since > TREND_AFRESH_MS) trend.head = trend.size = 0;
	const int at = (trend.head + trend.size) % TREND_POINTS;
	trend.starts[at] = trend.size > 0 && (trend.broken || since > model_->staleAfterMs() + std::max(TREND_GAP_MS, sinceCopyMs_));
	trend.broken = false;
	trend.ms[at] = ms;
	trend.values[at] = value;
	if (trend.size < TREND_POINTS) trend.size++;
	else trend.head = (trend.head + 1) % TREND_POINTS;
	trend.count++;
	sampled_ = true;
}

void RegisterList::endSamples() {
	if (!sampled_) return;
	sampled_ = false;
	emit trendsMoved();
}

/* The groups' bounds are multiples of their size in the count of values ever read, not in the ring: a group keeps the
 * same values as the ring turns, so its mean holds and the line only moves on; a gap ends its group. The scale is the raw values', so a peak
 * inside a group reads a little under the top */
bool RegisterList::trendLine(int source, int most, QVector<QPointF> &line, QVector<int> &starts) const {
	line.clear();
	starts.clear();
	if (source < 0 || source >= trends_.size() || trends_[source].size < 2) return false;
	const Trend &trend = trends_[source];
	double low = std::numeric_limits<double>::infinity(), high = -low;
	for (int i = 0; i < trend.size; ++i) {
		low = std::min(low, trend.values[i]);
		high = std::max(high, trend.values[i]);
	}
	const double range = high - low;
	if (!(range > 0) || !std::isfinite(range)) return false;
	const quint64 oldest = trend.count - quint64(trend.size);
	const quint64 group = quint64((trend.size + std::max(2, most) - 1) / std::max(2, most));
	const double t0 = double(trend.ms[trend.head]);
	const double span = std::max(1.0, double(trend.ms[(trend.head + trend.size - 1) % TREND_POINTS]) - t0);
	line.reserve(trend.size / int(group) + 2);
	double ms = 0, sum = 0;
	int in = 0;
	for (int i = 0; i < trend.size; ++i) {
		const int at = (trend.head + i) % TREND_POINTS;
		if (i > 0 && trend.starts[at]) {
			if (in > 0) line << QPointF(ms / in / span, sum / in / range);
			ms = sum = 0;
			in = 0;
			starts << int(line.size());
		}
		ms += double(trend.ms[at]) - t0;
		sum += trend.values[at] - low;
		in++;
		if ((oldest + quint64(i) + 1) % group != 0 && i + 1 < trend.size) continue;
		line << QPointF(ms / in / span, sum / in / range);
		ms = sum = 0;
		in = 0;
	}
	/* from edge to edge: a group's middle lies half its width inside */
	line.first().setX(0);
	line.last().setX(1);
	return line.size() >= 2;
}

void RegisterList::setSeries(int source, int index) {
	if (index < 0) series_.remove(source);
	else series_.insert(source, index);
	emit registerChanged(source, { SeriesRole });
	const int row = rowOf(source);
	if (row >= 0) emit dataChanged(this->index(row), this->index(row), { SeriesRole });
}

QVariantMap RegisterList::trend(int source) const {
	QVariantMap map;
	if (source < 0 || source >= trends_.size() || trends_[source].size < 2) return map;
	const Trend &trend = trends_[source];
	const qint64 newest = trend.ms[(trend.head + trend.size - 1) % TREND_POINTS];
	QVariantList points, starts;
	double low = std::numeric_limits<double>::infinity(), high = -low;
	for (int i = 0; i < trend.size; ++i) {
		const int at = (trend.head + i) % TREND_POINTS;
		points << QPointF((trend.ms[at] - newest) / 1000.0, trend.values[at]);
		if (i > 0 && trend.starts[at]) starts << i;
		low = std::min(low, trend.values[at]);
		high = std::max(high, trend.values[at]);
	}
	const RegDef &def = model_->rows()[source].def;
	map.insert(QStringLiteral("points"), points);
	map.insert(QStringLiteral("starts"), starts);
	map.insert(QStringLiteral("min"), low);
	map.insert(QStringLiteral("max"), high);
	map.insert(QStringLiteral("minText"), formatNumber(def, low));
	map.insert(QStringLiteral("maxText"), formatNumber(def, high));
	map.insert(QStringLiteral("seconds"), (newest - trend.ms[trend.head]) / 1000.0);
	return map;
}
