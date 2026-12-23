/* SPDX-License-Identifier: Apache-2.0 */
/* A register's small live trend (TrendLine, a Qt Quick item): its last values (RegisterList's ring, TREND_POINTS at
 * most) as a thin line over the item, the oldest at the left, the newest at the right in every language, the lowest
 * and the highest at its foot and top. No axis and no number: the sheet has those. For a register's row and a pinned
 * register's tile, many at once on a list that scrolls, so it is cheap:
 *
 *   when it is made   once per copy of the values (RegisterList::trendsMoved, the values' pace), and only when its own
 *                     register has a new value, while `active` (in the list's view, its row not folded away) and the
 *                     item is visible; coming into view it is made at once
 *   what it draws     the values averaged in groups, a point every STEP dp or wider, so at most a few dozen points;
 *                     a group's bounds are fixed in the count of values read, so the line glides and does not shimmer
 *   how               one node of triangles, the line's edges fading over FEATHER dp (no multisampling asked for)
 *
 * varies: the values in the ring are not all one: a value that holds still has no line to show (a flat stroke in every
 * settings row would say nothing), so the row hides it. */
#pragma once

#include <QColor>
#include <QPointer>
#include <QQuickItem>
#include <QVector>

#include "phone/register_list.h"

class TrendLine : public QQuickItem {
	Q_OBJECT
	QML_ELEMENT
	Q_PROPERTY(RegisterList *registers READ registers WRITE setRegisters NOTIFY sourceChanged)
	Q_PROPERTY(int source READ source WRITE setSource NOTIFY sourceChanged)
	Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
	Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
	Q_PROPERTY(bool varies READ varies NOTIFY variesChanged)

public:
	static constexpr double STEP = 2, WIDTH = 1.5, FEATHER = 0.75; /* dp */

	explicit TrendLine(QQuickItem *parent = nullptr);

	RegisterList *registers() const { return registers_; }
	void setRegisters(RegisterList *registers);
	int source() const { return source_; } /* the row in RegisterModel */
	void setSource(int source);
	QColor color() const { return color_; }
	void setColor(const QColor &color);
	bool active() const { return active_; }
	void setActive(bool active);
	bool varies() const { return varies_; }

	/* for the tests: how often the line was made, and its points now (in the item) */
	int made() const { return made_; }
	const QVector<QPointF> &points() const { return points_; }
	const QVector<int> &starts() const { return starts_; } /* the points that begin a new piece, after a gap */

signals:
	void sourceChanged();
	void colorChanged();
	void activeChanged();
	void variesChanged();

protected:
	QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
	void geometryChange(const QRectF &now, const QRectF &before) override;
	void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
	void look(); /* a new value of the register: the line made again */
	void make();

	QPointer<RegisterList> registers_;
	int source_ = -1;
	QColor color_;
	bool active_ = true, varies_ = false;
	quint64 seen_ = 0; /* the register's count of values when the line was made */
	bool fresh_ = false;
	int made_ = 0;
	QVector<QPointF> points_;
	QVector<int> starts_;
};
