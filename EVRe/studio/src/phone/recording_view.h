/* SPDX-License-Identifier: Apache-2.0 */
/* A recording opened on the phone (RecordingView, PhoneSession.viewer): its file read on a thread of its own
 * (recording::read, the desktop's), then fed to a Chart screen of its own (RecordingScreen.qml) whose ChartItem is held on
 * the recording's time (ChartItem::setFixed). A row per column of the file for the sheet of lines: a tick puts it on the
 * chart, LINES at most, each in a colour of its own. It opens with the lines that are on the live chart, by their names, else with
 * the first columns that go up and down. The link and the live chart go on meanwhile.
 *
 * A file with more samples than a phone should hold (MAX_SAMPLES) opens with its last part, and `part` says how much. */
#pragma once

#include <QAbstractListModel>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>

#include "model/recording_file.h"
#include "phone/chart_item.h"

class QThread;

class RecordingView : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the recording opened is PhoneSession's: PhoneSession.viewer")
	Q_PROPERTY(ChartItem *chart READ chart WRITE setChart NOTIFY chartChanged)
	Q_PROPERTY(QString path READ path NOTIFY changed)
	Q_PROPERTY(QString name READ name NOTIFY changed)
	Q_PROPERTY(bool loading READ loading NOTIFY changed)
	Q_PROPERTY(bool ready READ ready NOTIFY changed)
	Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
	Q_PROPERTY(QString error READ error NOTIFY changed)
	Q_PROPERTY(QString detail READ detail NOTIFY changed)
	Q_PROPERTY(double seconds READ seconds NOTIFY changed)
	Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)

public:
	enum Role { ColumnRole = Qt::UserRole + 1, NameRole, UnitRole, PlottedRole, SeriesRole };
	static constexpr int LINES = 8;
	static constexpr qint64 MAX_SAMPLES = 6000000; /* 16 bytes each, and once more for the lines on the chart */

	explicit RecordingView(QObject *parent = nullptr);
	~RecordingView() override;

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;

	ChartItem *chart() const { return chart_; }
	void setChart(ChartItem *chart);
	QString path() const { return path_; }
	QString name() const;
	bool loading() const { return thread_ != nullptr; }
	bool ready() const { return !loading() && !data_.columns.isEmpty(); }
	double progress() const { return progress_; }
	QString error() const { return error_; }
	QString detail() const; /* "02:31", or how much of a big file: "the last 12:00" */
	double seconds() const { return t1_ - t0_; }
	QString search() const { return search_; }
	void setSearch(const QString &text);

	/* preferred: the names of the lines on the live chart */
	void open(const QString &path, const QStringList &preferred);
	Q_INVOKABLE void close(); /* the reading stopped, the samples let go */
	/* false: LINES are on it already */
	Q_INVOKABLE bool setPlotted(int column, bool on);
	void retranslate() { emit changed(); }

signals:
	void chartChanged();
	void changed();
	void progressChanged();
	void searchChanged();

private:
	struct Reading {
		std::atomic<bool> cancel{ false };
		recording::Data data;
		QString error;
		bool part = false;
	};
	void finished(const std::shared_ptr<Reading> &reading);
	void stopReading();
	void feed();
	void filter();
	bool moves(int column, bool turning) const;

	QPointer<ChartItem> chart_;
	QString path_, error_, search_;
	QThread *thread_ = nullptr;
	std::shared_ptr<Reading> reading_;
	recording::Data data_;
	QVector<int> series_, rows_; /* by column: its colour, -1 not on the chart; the columns the search leaves */
	QStringList preferred_;
	double t0_ = 0, t1_ = 0, progress_ = 0;
	bool part_ = false;
};
