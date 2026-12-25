/* SPDX-License-Identifier: Apache-2.0 */
/* The Registers screen's rows (RegisterList, a list model for QML) over the desktop's RegisterModel: a table's ten
 * columns are no use at 412 px, so each register is one row with the roles a card shows. The values, their texts, the
 * glow and the plot are RegisterModel's, as on the desktop; this class only lays them out as a list.
 *
 *   order     the groups in the order of their first register in the map, each group's registers in the map's order
 *             (the screen's sections need a group's rows together; the example map's System comes back after Power)
 *   search    RegisterFilter's, the desktop's search box: the name, description, group, unit or address
 *   changes   RegisterModel's dataChanged forwarded row by row, with the roles that changed; its glow's own repaints
 *             (every 50 ms while a value fades) only when a new glow begins: the screen fades it by itself
 *   stale     a value not refreshed for a while (RegisterModel::setStaleAfterMs) is looked at every STALE_CHECK_MS, as
 *             time passes without a change
 *             A row says "not refreshed" (StaleToldRole) only when it is the row's own affair (setTelling): others got
 *             newer values meanwhile, or polling is off. When all of them grow old together, the link lost or silent, the
 *             header says why, and no row changes its lines
 *   trend     the last TREND_POINTS values a plottable plain number was read with (no enum, bit fields or hex: their
 *             line says nothing; PhoneSession::sync gives them, at the values' pace), for the sheet's line and the rows'
 *             (TrendLine, told once a copy by trendsMoved); a ring per register, made at its first value, so the
 *             memory stays TREND_POINTS x 17 bytes a register at most; cleared with another map. Where no value came for
 *             longer than one takes to go stale (and TREND_GAP_MS, or the time a busy screen copied nothing), or the link was lost (breakTrends), the line breaks, as the chart's; after
 *             TREND_AFRESH_MS without one it starts anew: the gap would leave it no room
 *   series    the chart's line of a plotted register, as the index of the theme's colour the chart gave it
 *             (PhoneSession): the row wears that colour
 *
 * A second list (Plottable) is the Chart's sheet of lines: only the registers that can be drawn, with a search of its own,
 * the protocol's own groups after the device's.
 *
 * The rows QML gets are this list's; `source` is the row in RegisterModel, which PhoneSession's write and plot take. */
#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QPointF>
#include <QTimer>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include "model/register_model.h"

class RegisterList : public QAbstractListModel {
	Q_OBJECT
	QML_ELEMENT
	QML_UNCREATABLE("the registers are PhoneSession's: PhoneSession.registerList")
	Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
	Q_PROPERTY(int count READ count NOTIFY countChanged)
	Q_PROPERTY(int total READ total NOTIFY countChanged)
	Q_PROPERTY(int glowMs READ glowMs CONSTANT)

public:
	enum Role {
		NameRole = Qt::UserRole + 1,
		GroupRole,
		AddrRole,      /* "0xD080" */
		ValueRole,     /* the value column's text: the number, "—" not read yet, "not available", "error" */
		UnitRole,
		DecodedRole,   /* an enum's name, the bit fields, a special value's name */
		GlowRole,      /* how strongly it glows now, 1 .. 0 (signalled only when a glow begins) */
		DirectionRole, /* that change: +1 up, -1 down, 0 no arrow */
		WritableRole,  /* the map lets it be written */
		PlottedRole,
		ErrorRole,     /* why there is no value (the device's answer), empty when there is one */
		StaleRole,     /* the value was not refreshed for a while: greyed */
		StaleToldRole, /* ... and its row says so */
		PlottableRole, /* a number the map lets plot */
		DangerRole,    /* a write moves, powers or changes something: asked first */
		SourceRole,    /* the row in RegisterModel */
		NumericRole,   /* a number (not bytes): the sheet's field brings up the number pad */
		SeriesRole,    /* its line's colour on the chart, an index into PhoneTheme.series; -1: not on the chart */
		NamedRole      /* an enum's value by its name ("blink"), shown in place of the number; empty: none */
	};
	static constexpr int STALE_CHECK_MS = 250;
	static constexpr int TREND_POINTS = 120;
	static constexpr qint64 TREND_GAP_MS = 1000; /* past the time a value goes stale: a busy screen's late copy is no gap */
	static constexpr qint64 TREND_AFRESH_MS = 30000;

	enum Kind { Every, Plottable };
	explicit RegisterList(RegisterModel *model, QObject *parent = nullptr, Kind kind = Every);

	int rowCount(const QModelIndex &parent = QModelIndex()) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QHash<int, QByteArray> roleNames() const override;
	/* one register's role by its row in RegisterModel, shown by the search or not (PinList's) */
	QVariant value(int source, int role) const;

	QString search() const { return search_; }
	void setSearch(const QString &text);
	int count() const { return int(shown_.size()); }
	int total() const { return int(model_->rows().size()); }
	int sourceRow(int row) const { return row >= 0 && row < shown_.size() ? shown_[row] : -1; }
	Q_INVOKABLE int rowOf(int source) const { return source >= 0 && source < listRow_.size() ? listRow_[source] : -1; }
	int glowMs() const { return int(RegisterModel::GLOW_MS); } /* a glow's fade, the desktop's */
	/* one register's roles by its source row, as a map of the role names (the write sheet's) */
	Q_INVOKABLE QVariantMap entry(int source) const;
	/* "SETPOINT = 25.0 °C" on the clipboard (the detail sheet's Copy); the text, or empty */
	Q_INVOKABLE QString copy(int source) const;
	/* a value read at `ms` (the engine's clock) into the register's trend; only a plottable plain number keeps one */
	void sample(int source, qint64 ms, double value);
	/* before a copy's samples: the time since the copy before. A screen busy for seconds copies late what was read all
	 * the while: that is no gap in the values */
	void beginSamples(qint64 sinceCopyMs) { sinceCopyMs_ = sinceCopyMs; }
	/* the trend for the sheet: { points: [Qt.point(seconds before the newest, value)], min, max (numbers), minText,
	 * maxText (as the value column writes them), seconds (the span), starts (the points a new piece begins with, after a
	 * gap) }; empty under two points */
	Q_INVOKABLE QVariantMap trend(int source) const;
	/* the trend as a line of at most `most` points, 0 .. 1 across (the oldest at 0) and 0 .. 1 up (the lowest at 0), the
	 * values averaged in groups, `starts` the points that begin a new piece; false: nothing to draw, under two values or all
	 * the same */
	bool trendLine(int source, int most, QVector<QPointF> &line, QVector<int> &starts) const;
	/* how many values the trend was ever given: another number, a new value */
	quint64 trendCount(int source) const { return source >= 0 && source < trends_.size() ? trends_[source].count : 0; }
	/* the rows say which values were not refreshed: none that does not say it yet (Nothing); those that others got newer
	 * values since (WithNewer); every one (All: polling is off) */
	enum Telling { Nothing, WithNewer, All };
	void setTelling(Telling telling);
	/* the link was lost: each trend's next value begins a new piece of its line */
	void breakTrends();
	/* another language: the texts of every row again ("not available", why a value is not there) */
	void retranslate();
	/* a copy of the values is over (PhoneSession::sync): the rows' trends look at theirs */
	void endSamples();
	/* the register's line on the chart has the theme's series colour `index`; -1: no line */
	void setSeries(int source, int index);
	int trendSize(int source) const { return source >= 0 && source < trends_.size() ? trends_[source].size : 0; }

signals:
	void searchChanged();
	void countChanged();
	void trendsMoved();
	/* a register's roles changed, shown by the search or not */
	void registerChanged(int source, const QList<int> &roles);

private:
	void rebuild();
	void forward(const QModelIndex &topLeft, const QModelIndex &bottomRight, const QList<int> &roles);
	void checkStale();
	QList<int> noteStale(int source);
	bool isStale(int source) const;
	bool othersNewer(int source) const;
	bool showsError(int source) const;

	RegisterModel *model_;
	Kind kind_;
	RegisterFilter filter_; /* the desktop's search, asked row by row in rebuild() */
	QString search_;
	QVector<int> shown_;    /* the source rows shown, in the list's order */
	QVector<int> listRow_;  /* each source row's row here, -1 when the search hides it */
	QVector<qint64> lit_;   /* each source row's glow start last signalled */
	QVector<bool> stale_;   /* each source row's stale state last signalled */
	QVector<bool> told_;    /* ... and whether its row says it */
	Telling telling_ = Nothing;
	QTimer staleTimer_;
	/* a register's last values, oldest first from `head` round; empty until its first value */
	struct Trend {
		QVector<qint64> ms;
		QVector<double> values;
		QVector<bool> starts; /* the value begins a new piece of the line */
		int head = 0, size = 0;
		quint64 count = 0;
		bool broken = false;  /* the next one does */
	};
	QVector<Trend> trends_;
	qint64 sinceCopyMs_ = 0;
	bool sampled_ = false;  /* a value taken since the last endSamples() */
	QHash<int, int> series_; /* the plotted registers' colours, by source row */
};
