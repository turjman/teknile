/* SPDX-License-Identifier: Apache-2.0 */
/* A recording opened on the phone: see recording_view.h. */
#include "phone/recording_view.h"

#include <QFileInfo>
#include <QThread>
#include <algorithm>
#include <utility>

#include "phone/recording_list.h"

RecordingView::RecordingView(QObject *parent) : QAbstractListModel(parent) {}

RecordingView::~RecordingView() { stopReading(); }

int RecordingView::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(rows_.size()); }

QHash<int, QByteArray> RecordingView::roleNames() const {
	return { { ColumnRole, "column" }, { NameRole, "name" }, { UnitRole, "unit" }, { PlottedRole, "plotted" }, { SeriesRole, "series" } };
}

QVariant RecordingView::data(const QModelIndex &index, int role) const {
	if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
	const int column = rows_[index.row()];
	switch (role) {
	case ColumnRole: return column;
	case NameRole: return data_.columns[column].name;
	case UnitRole: return data_.columns[column].unit;
	case PlottedRole: return series_[column] >= 0;
	case SeriesRole: return series_[column];
	default: return {};
	}
}

QString RecordingView::name() const { return QFileInfo(path_).fileName(); }

QString RecordingView::detail() const {
	if (!ready()) return {};
	const QString length = RecordingList::lengthText(seconds());
	return part_ ? tr("the last %1 of it").arg(length) : length;
}

void RecordingView::setChart(ChartItem *chart) {
	if (chart == chart_) return;
	chart_ = chart;
	feed();
	emit chartChanged();
}

void RecordingView::setSearch(const QString &text) {
	if (text == search_) return;
	search_ = text;
	filter();
	emit searchChanged();
}

void RecordingView::filter() {
	beginResetModel();
	rows_.clear();
	const QString wanted = search_.trimmed();
	for (int i = 0; i < data_.columns.size(); ++i)
		if (wanted.isEmpty() || data_.columns[i].name.contains(wanted, Qt::CaseInsensitive) || data_.columns[i].unit.compare(wanted, Qt::CaseInsensitive) == 0)
			rows_ << i;
	endResetModel();
}

void RecordingView::open(const QString &path, const QStringList &preferred) {
	close();
	path_ = path;
	preferred_ = preferred;
	auto reading = std::make_shared<Reading>();
	reading_ = reading;
	thread_ = QThread::create([this, reading, path] {
		recording::Estimate estimate;
		if (!recording::estimate(path, estimate, reading->error)) return;
		/* a big file: from the row on that leaves MAX_SAMPLES */
		qint64 from = 0;
		if (estimate.samples() > MAX_SAMPLES) {
			const double share = double(MAX_SAMPLES) / double(estimate.samples());
			from = estimate.bytes - qint64(double(estimate.bytes - estimate.headerBytes) * share);
			reading->part = true;
		}
		recording::read(path, from, reading->cancel, [this, reading](double share) {
			QMetaObject::invokeMethod(this, [this, reading, share] {
				if (reading != reading_) return;
				progress_ = share;
				emit progressChanged();
			}, Qt::QueuedConnection);
		}, reading->data, reading->error);
	});
	connect(thread_, &QThread::finished, this, [this, reading] { finished(reading); });
	thread_->start(QThread::LowPriority);
	emit changed();
}

void RecordingView::finished(const std::shared_ptr<Reading> &reading) {
	if (reading != reading_) return; /* closed, or another one opened, before its end came through */
	thread_->wait();
	thread_->deleteLater();
	thread_ = nullptr;
	reading_.reset();
	error_ = reading->error;
	data_ = std::move(reading->data);
	part_ = reading->part;
	t0_ = t1_ = 0;
	bool any = false;
	for (const recording::Column &column : std::as_const(data_.columns)) {
		if (column.times.isEmpty()) continue;
		t0_ = any ? std::min(t0_, column.times.first()) : column.times.first();
		t1_ = any ? std::max(t1_, column.times.last()) : column.times.last();
		any = true;
	}
	if (!any) {
		data_ = recording::Data();
		if (error_.isEmpty()) error_ = tr("There are no values in it");
	}
	series_.fill(-1, data_.columns.size());
	/* the lines of the live chart; else the first two that go up and down, else that move at all (a clock only climbs), else
	 * the first */
	int lines = 0;
	const auto choose = [&](int column) {
		if (lines < LINES && series_[column] < 0) series_[column] = lines++;
	};
	for (const QString &name : std::as_const(preferred_))
		for (int i = 0; i < data_.columns.size(); ++i)
			if (data_.columns[i].name == name) choose(i);
	if (lines == 0) {
		for (bool turning : { true, false })
			for (int i = 0; i < data_.columns.size() && lines < 2; ++i)
				if (moves(i, turning)) choose(i);
		if (lines == 0 && !data_.columns.isEmpty()) choose(0);
	}
	filter(); /* the sheet's rows with their ticks */
	feed();
	emit changed();
}

/* it changes; turning: up and down both */
bool RecordingView::moves(int column, bool turning) const {
	const QVector<double> &values = data_.columns[column].values;
	bool up = false, down = false;
	for (qsizetype i = 1; i < values.size(); ++i) {
		up = up || values[i] > values[i - 1];
		down = down || values[i] < values[i - 1];
		if (turning ? up && down : up || down) return true;
	}
	return false;
}

/* the chart held on the recording's time, its lines those ticked */
void RecordingView::feed() {
	if (!chart_ || !ready()) return;
	chart_->removeAll();
	/* its clock stands at the recording's end: "now" is when it ended */
	chart_->setClock([end = t1_] { return end; }, data_.epochMs);
	chart_->setFixed(t0_, t1_);
	/* a stretch no poll filled stays a gap, as on the live chart */
	double step = 0;
	for (const recording::Column &column : std::as_const(data_.columns))
		if (column.times.size() > 1) step = std::max(step, (column.times.last() - column.times.first()) / double(column.times.size() - 1));
	chart_->setGapSeconds(std::max(1.0, 5 * step));
	for (int i = 0; i < series_.size(); ++i) {
		if (series_[i] < 0) continue;
		chart_->addThemedLine(i + 1, series_[i], data_.columns[i].name, data_.columns[i].unit);
		chart_->appendSamples(i + 1, data_.columns[i].times, data_.columns[i].values);
	}
}

bool RecordingView::setPlotted(int column, bool on) {
	if (!ready() || column < 0 || column >= series_.size() || (series_[column] >= 0) == on) return true;
	if (on) {
		int colour = 0;
		while (colour < LINES && series_.contains(colour)) ++colour;
		if (colour == LINES) return false;
		series_[column] = colour;
		if (chart_) {
			chart_->addThemedLine(column + 1, colour, data_.columns[column].name, data_.columns[column].unit);
			chart_->appendSamples(column + 1, data_.columns[column].times, data_.columns[column].values);
		}
	} else {
		series_[column] = -1;
		if (chart_) chart_->removeLine(column + 1);
	}
	const qsizetype row = rows_.indexOf(column);
	if (row >= 0) emit dataChanged(index(int(row)), index(int(row)), { PlottedRole, SeriesRole });
	return true;
}

void RecordingView::stopReading() {
	if (!thread_) return;
	reading_->cancel = true;
	thread_->disconnect(this);
	thread_->wait();
	delete std::exchange(thread_, nullptr);
	reading_.reset();
}

void RecordingView::close() {
	stopReading();
	if (chart_) chart_->removeAll();
	beginResetModel();
	data_ = recording::Data();
	series_.clear();
	rows_.clear();
	endResetModel();
	path_.clear();
	error_.clear();
	search_.clear();
	t0_ = t1_ = progress_ = 0;
	part_ = false;
	emit searchChanged();
	emit progressChanged();
	emit changed();
}
