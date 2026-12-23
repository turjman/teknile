/* SPDX-License-Identifier: Apache-2.0 */
/* A register's small live trend: see trend_line.h. */
#include "phone/trend_line.h"

#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <algorithm>
#include <cmath>
#include <utility>

TrendLine::TrendLine(QQuickItem *parent) : QQuickItem(parent) { setFlag(ItemHasContents); }

void TrendLine::setRegisters(RegisterList *registers) {
	if (registers == registers_) return;
	if (registers_) disconnect(registers_, nullptr, this, nullptr);
	registers_ = registers;
	if (registers_) connect(registers_, &RegisterList::trendsMoved, this, &TrendLine::look);
	fresh_ = false;
	look();
	emit sourceChanged();
}

void TrendLine::setSource(int source) {
	if (source == source_) return;
	source_ = source;
	fresh_ = false; /* a row used again for another register */
	look();
	emit sourceChanged();
}

void TrendLine::setColor(const QColor &color) {
	if (color == color_) return;
	color_ = color;
	update();
	emit colorChanged();
}

void TrendLine::setActive(bool active) {
	if (active == active_) return;
	active_ = active;
	look();
	emit activeChanged();
}

void TrendLine::geometryChange(const QRectF &now, const QRectF &before) {
	QQuickItem::geometryChange(now, before);
	if (now.size() == before.size()) return;
	fresh_ = false;
	look();
}

void TrendLine::itemChange(ItemChange change, const ItemChangeData &data) {
	QQuickItem::itemChange(change, data);
	if (change == ItemVisibleHasChanged && data.boolValue) look();
}

/* not isVisible(): the row hides the item while nothing varies, and what varies is found here */
void TrendLine::look() {
	if (!active_) return;
	const quint64 count = registers_ ? registers_->trendCount(source_) : 0;
	if (fresh_ && count == seen_) return;
	seen_ = count;
	fresh_ = true;
	make();
}

void TrendLine::make() {
	const int most = std::max(2, int(width() / STEP));
	QVector<QPointF> line; /* 0 .. 1 across, 0 the lowest .. 1 the highest */
	const bool varies = registers_ && registers_->trendLine(source_, most, line, starts_);
	points_.clear();
	const double inset = WIDTH / 2 + FEATHER, w = width() - 2 * inset, h = height() - 2 * inset;
	if (varies && w > 0 && h > 0)
		for (const QPointF &p : std::as_const(line)) points_ << QPointF(inset + p.x() * w, inset + (1 - p.y()) * h);
	made_++;
	update();
	if (varies == varies_) return;
	varies_ = varies;
	emit variesChanged();
}

/* a strip of three bands along the line: a feathered edge, the line, a feathered edge. At each point the bands' cut is
 * along the mean of the normals of the two segments that meet there. Between two pieces (starts_) nothing is drawn */
QSGNode *TrendLine::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
	const int n = int(points_.size());
	if (n < 2) {
		delete old;
		return nullptr;
	}
	auto *node = static_cast<QSGGeometryNode *>(old);
	if (!node) {
		node = new QSGGeometryNode;
		auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0, 0, QSGGeometry::UnsignedShortType);
		geometry->setDrawingMode(QSGGeometry::DrawTriangles);
		node->setGeometry(geometry);
		node->setFlag(QSGNode::OwnsGeometry);
		auto *material = new QSGVertexColorMaterial;
		material->setFlag(QSGMaterial::Blending);
		node->setMaterial(material);
		node->setFlag(QSGNode::OwnsMaterial);
	}
	QSGGeometry *geometry = node->geometry();
	const auto joined = [&](int i) { return i >= 0 && i + 1 < n && !starts_.contains(i + 1); }; /* point i to the next */
	int segments = 0;
	for (int i = 0; i + 1 < n; ++i) segments += joined(i);
	geometry->allocate(n * 4, segments * 18);
	auto *vertices = geometry->vertexDataAsColoredPoint2D();
	quint16 *indices = geometry->indexDataAsUShort();
	/* premultiplied, as the scene graph blends */
	const auto alpha = float(color_.alphaF());
	const auto channel = [&](float value) { return uchar(std::lround(value * alpha * 255)); };
	const uchar r = channel(color_.redF()), g = channel(color_.greenF()), b = channel(color_.blueF()),
				a = uchar(std::lround(alpha * 255));
	const auto normal = [&](int i) { /* of the segment from point i to the next */
		const QPointF d = points_[i + 1] - points_[i];
		const double length = std::max(std::hypot(d.x(), d.y()), 1e-9);
		return QPointF(-d.y() / length, d.x() / length);
	};
	const double inner = WIDTH / 2, outer = inner + FEATHER;
	for (int i = 0; i < n; ++i) {
		const bool from = joined(i - 1), to = joined(i);
		const QPointF before = from ? normal(i - 1) : to ? normal(i) : QPointF(0, 1);
		const QPointF after = to ? normal(i) : before;
		QPointF across = before + after;
		const double length = std::hypot(across.x(), across.y());
		across = length > 1e-6 ? across / length : after;
		/* as wide in the corner as along the line, a sharp one held to twice that */
		across *= 1 / std::max(0.5, QPointF::dotProduct(across, after));
		const QPointF &p = points_[i];
		const double offsets[] = { -outer, -inner, inner, outer };
		for (int k = 0; k < 4; ++k) {
			const QPointF at = p + across * offsets[k];
			const bool solid = k == 1 || k == 2;
			vertices[i * 4 + k].set(float(at.x()), float(at.y()), solid ? r : 0, solid ? g : 0, solid ? b : 0, solid ? a : 0);
		}
	}
	for (int i = 0; i + 1 < n; ++i)
		for (int band = 0; joined(i) && band < 3; ++band) {
			const auto first = quint16(i * 4 + band);
			for (const int step : { 0, 1, 4, 1, 5, 4 }) *indices++ = quint16(first + step);
		}
	node->markDirty(QSGNode::DirtyGeometry);
	return node;
}
