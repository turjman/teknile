/* SPDX-License-Identifier: Apache-2.0 */
/* The shared helpers of the window: see ui_helpers.h. */
#include "ui/ui_helpers.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwmapi.h>
#endif

namespace {

QString secondsPlain(double seconds) {
	/* four digits; from what they round up to 10000 on, whole: "1.081e+04 s" is no length parseSeconds reads */
	const auto number = [](double v) { return v >= 9999.5 ? QString::number(v, 'f', 0) : QString::number(v, 'g', 4); };
	if (seconds < 1e-3) return QStringLiteral("%1 µs").arg(number(seconds * 1e6));
	if (seconds < 1) return QStringLiteral("%1 ms").arg(number(seconds * 1000));
	if (seconds < 60 || std::fmod(seconds, 60) != 0) return QStringLiteral("%1 s").arg(number(seconds));
	if (seconds < 3600 || std::fmod(seconds, 3600) != 0) return QStringLiteral("%1 min").arg(number(seconds / 60));
	return QStringLiteral("%1 h").arg(number(seconds / 3600));
}

QString durationPlain(double seconds) {
	const double s = std::fabs(seconds);
	/* 4 significant digits, in the first unit where they stay below 1000 (999.96 ms is "1 s", not "1000 ms") */
	const auto below = [](double v, double limit) { return QString::number(v, 'g', 4).toDouble() < limit; };
	if (below(s * 1e6, 1000)) return QStringLiteral("%1 µs").arg(QString::number(s * 1e6, 'g', 4));
	if (below(s * 1e3, 1000)) return QStringLiteral("%1 ms").arg(QString::number(s * 1e3, 'g', 4));
	if (below(s, 60)) return QStringLiteral("%1 s").arg(QString::number(s, 'g', 4));
	const qint64 tenths = std::llround(s * 10);
	if (tenths < 36000)
		return QStringLiteral("%1 min %2 s").arg(tenths / 600).arg((tenths % 600) / 10.0, 0, 'f', 1);
	const qint64 minutes = std::llround(s / 60);
	return QStringLiteral("%1 h %2 min").arg(minutes / 60).arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

QString ltrPiece(const QString &text) {
	if (text.isEmpty() || !QGuiApplication::isRightToLeft()) return text;
	return QChar(0x2066) + text + QChar(0x2069);
}

QString cutText(const QFontMetrics &metrics, const QString &text, int width) {
	const QString cut = metrics.elidedText(text, Qt::ElideRight, width);
	return cut == text || text.isRightToLeft() ? cut : ltrPiece(cut);
}

QString listeningText() { return QCoreApplication::translate("Listen", "Listening: the Studio sends nothing"); }

namespace {

class LtrCells : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;
	QString displayText(const QVariant &value, const QLocale &locale) const override {
		return ltrPiece(QStyledItemDelegate::displayText(value, locale));
	}
};

} // namespace

QStyledItemDelegate *ltrCells(QObject *parent) { return new LtrCells(parent); }

QString secondsText(double seconds) { return ltrPiece(secondsPlain(seconds)); }

QString durationText(double seconds) { return ltrPiece(durationPlain(seconds)); }

double parseSeconds(const QString &text) {
	static const QRegularExpression length(QStringLiteral("^\\s*([0-9]*[.,]?[0-9]+)\\s*(us|µs|ms|s|sec|m|min|h)?\\s*$"),
			QRegularExpression::CaseInsensitiveOption);
	QString plain = text;
	plain.remove(QChar(0x2066)).remove(QChar(0x2069)); /* the isolates of a right-to-left window's own texts */
	const QRegularExpressionMatch match = length.match(plain);
	if (!match.hasMatch()) return -1;
	const double value = match.captured(1).replace(QLatin1Char(','), QLatin1Char('.')).toDouble();
	const QString unit = match.captured(2).toLower();
	if (unit == QLatin1String("us") || unit == QStringLiteral("µs")) return value / 1e6;
	if (unit == QLatin1String("ms")) return value / 1000;
	if (unit == QLatin1String("m") || unit == QLatin1String("min")) return value * 60;
	if (unit == QLatin1String("h")) return value * 3600;
	return value;
}

QString noMnemonic(QString text) { return text.replace(QLatin1Char('&'), QStringLiteral("&&")); }

QString coloredSpan(const QString &html, const QColor &color) {
	return QStringLiteral("<span style='color:%1'>%2</span>").arg(color.name(), html);
}

/* on Android the maps travel in the APK's assets (CMakeLists.txt), which QDir and QFile read as they are */
bool chartOnly() { return qEnvironmentVariableIntValue("EVRE_CHART_ONLY") == 1; }

QString mapsFolder() {
#ifdef Q_OS_ANDROID
	return QStringLiteral("assets:/maps");
#else
	return QCoreApplication::applicationDirPath() + QStringLiteral("/maps");
#endif
}

QWidget *card(const QString &title, QLayout *content) {
	auto *frame = new QFrame;
	frame->setObjectName(QStringLiteral("card"));
	auto *layout = new QVBoxLayout(frame);
	layout->setContentsMargins(14, 12, 14, 14);
	layout->setSpacing(8);
	auto *heading = new QLabel(title.toUpper());
	heading->setObjectName(QStringLiteral("cardTitle"));
	layout->addWidget(heading);
	layout->addLayout(content);
	return frame;
}

QLabel *mutedLabel(const QString &text) {
	auto *label = new QLabel(text);
	label->setObjectName(QStringLiteral("muted"));
	return label;
}

QPushButton *segmentButton(const QString &text, const char *position) {
	auto *button = new QPushButton(text);
	button->setCheckable(true);
	button->setProperty("segment", true);
	button->setProperty("segmentPos", position);
	button->setCursor(Qt::PointingHandCursor);
	return button;
}

void setButtonMenu(QPushButton *button, QMenu *menu) {
	button->setMenu(menu);
	button->setProperty("menuButton", true);
}

bool confirmed(QWidget *parent, const QString &title, const QString &html, const QString &goAhead) {
	/* in Arabic said to be right to left: a question that starts with a register's name was laid out from the left, its
	 * words in the wrong order */
	const QString text = QGuiApplication::isRightToLeft() ? QStringLiteral("<div dir='rtl'>%1</div>").arg(html) : html;
	QMessageBox box(QMessageBox::Warning, title, text, QMessageBox::Cancel, parent);
	box.setTextFormat(Qt::RichText);
	const QPushButton *go = box.addButton(goAhead, QMessageBox::AcceptRole);
	box.setDefaultButton(QMessageBox::Cancel);
	box.exec();
	return box.clickedButton() == go;
}

void noWindowAnimation(QWidget *dialog) {
	dialog->setProperty("noAnimation", true);
#ifdef Q_OS_WIN
	const BOOL disabled = TRUE; /* winId: the dialog's window made now, so the attribute is there before it shows */
	DwmSetWindowAttribute(HWND(dialog->winId()), DWMWA_TRANSITIONS_FORCEDISABLED, &disabled, sizeof disabled);
#endif
}

namespace {
int g_forcedMotion = -1; /* forceReducedMotion's answer; -1: the system's */
}

bool reducedMotion() {
	if (g_forcedMotion >= 0) return g_forcedMotion == 1;
#ifdef Q_OS_WIN
	BOOL animations = TRUE;
	if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0)) return !animations;
#endif
	return false;
}

void forceReducedMotion(int reduced) { g_forcedMotion = reduced < 0 ? -1 : reduced ? 1 : 0; }

namespace {

/* clearSelectionOnEmpty's and clearSelectionOnEscape's watcher: on the view (its keys) and on its viewport (the mouse) */
class SelectionClearer : public QObject {
public:
	SelectionClearer(QAbstractScrollArea *view, bool escape) : QObject(view), view_(view), escape_(escape) {}

	bool eventFilter(QObject *watched, QEvent *event) override {
		auto *items = qobject_cast<QAbstractItemView *>(view_);
		if (event->type() == QEvent::MouseButtonPress && items && watched == view_->viewport()) {
			/* a plain click: Ctrl and Shift keep adding to the selection, as Qt does */
			const auto *mouse = static_cast<QMouseEvent *>(event);
			if (mouse->button() == Qt::LeftButton && !(mouse->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))
					&& !items->indexAt(mouse->position().toPoint()).isValid() && items->selectionModel())
				items->selectionModel()->clear(); /* the selection and the current row: currentChanged follows */
			return false; /* Qt's own press goes on (a drag from there still selects rows) */
		}
		if (event->type() != QEvent::KeyPress || !escape_ || watched != view_) return false;
		const auto *key = static_cast<QKeyEvent *>(event);
		if (key->key() != Qt::Key_Escape || key->modifiers() != Qt::NoModifier) return false;
		if (items) {
			QItemSelectionModel *selection = items->selectionModel();
			if (!selection || (!selection->hasSelection() && !selection->currentIndex().isValid())) return false;
			selection->clear();
			return true;
		}
		auto *text = qobject_cast<QPlainTextEdit *>(view_);
		if (!text || !text->textCursor().hasSelection()) return false; /* nothing to clear: Escape goes on */
		QTextCursor cursor = text->textCursor();
		cursor.clearSelection();
		text->setTextCursor(cursor);
		return true;
	}

private:
	QAbstractScrollArea *view_;
	bool escape_;
};

/* keepCurrentInView's watcher, on the viewport: it gets shorter with the current row in view, the row stays in view */
class CurrentRowKeeper : public QObject {
public:
	explicit CurrentRowKeeper(QAbstractItemView *view) : QObject(view), view_(view) {
		setObjectName(QStringLiteral("currentRowKeeper"));
	}

	bool eventFilter(QObject *watched, QEvent *event) override {
		if (event->type() != QEvent::Resize || watched != view_->viewport()) return false;
		const auto *resize = static_cast<QResizeEvent *>(event);
		const QModelIndex current = view_->currentIndex();
		if (!current.isValid() || resize->size().height() >= resize->oldSize().height()) return false;
		const QRect cell = view_->visualRect(current);
		if (cell.isEmpty() || cell.bottom() < 0 || cell.top() >= resize->oldSize().height()) return false; /* away: left */
		/* once the resize is done (the scroll bar's range follows it), up or down only */
		QTimer::singleShot(0, view_, [view = view_, row = QPersistentModelIndex(current)] {
			if (!row.isValid() || row != view->currentIndex()) return;
			const int across = view->horizontalScrollBar()->value();
			view->scrollTo(row, QAbstractItemView::EnsureVisible);
			view->horizontalScrollBar()->setValue(across);
		});
		return false;
	}

private:
	QAbstractItemView *view_;
};

} // namespace

void clearSelectionOnEmpty(QAbstractItemView *view, bool escape) {
	auto *clearer = new SelectionClearer(view, escape);
	view->installEventFilter(clearer);
	view->viewport()->installEventFilter(clearer);
}

void clearSelectionOnEscape(QPlainTextEdit *view) { view->installEventFilter(new SelectionClearer(view, true)); }

void keepCurrentInView(QAbstractItemView *view) { view->viewport()->installEventFilter(new CurrentRowKeeper(view)); }

namespace {

/* onResized's watcher */
class SizeWatcher : public QObject {
public:
	SizeWatcher(QWidget *widget, std::function<void()> act) : QObject(widget), act_(std::move(act)) { widget->installEventFilter(this); }
	bool eventFilter(QObject *watched, QEvent *event) override {
		if (event->type() == QEvent::Resize && watched == parent()) QTimer::singleShot(0, this, [this] { act_(); });
		return false;
	}

private:
	std::function<void()> act_;
};

/* keepRoomForWraps's: at each new width, and when the layout's content changes */
class WrapRoom : public QObject {
public:
	explicit WrapRoom(QWidget *window) : QObject(window), window_(window) { window->installEventFilter(this); }
	bool eventFilter(QObject *, QEvent *event) override {
		const QEvent::Type type = event->type();
		if (type == QEvent::Resize || type == QEvent::Show || type == QEvent::LayoutRequest) fit();
		return false;
	}

private:
	void fit() {
		const QLayout *layout = window_->layout();
		if (!layout || !layout->hasHeightForWidth()) return;
		const int need = std::max(layout->totalMinimumHeightForWidth(window_->width()), layout->totalMinimumSize().height());
		if (need != window_->minimumHeight()) window_->setMinimumHeight(need);
	}
	QWidget *window_;
};

/* widePopup's: the list measured when the box shows and when its entries change */
class PopupWidth : public QObject {
public:
	explicit PopupWidth(QComboBox *box) : QObject(box), box_(box) {
		box->installEventFilter(this);
		connect(box->model(), &QAbstractItemModel::rowsInserted, this, &PopupWidth::fit);
		connect(box->model(), &QAbstractItemModel::dataChanged, this, &PopupWidth::fit);
		connect(box->model(), &QAbstractItemModel::modelReset, this, &PopupWidth::fit);
		fit();
	}
	bool eventFilter(QObject *, QEvent *event) override {
		if (event->type() == QEvent::Show || event->type() == QEvent::StyleChange) fit();
		return false;
	}

private:
	void fit() {
		QAbstractItemView *view = box_->view();
		const bool scrolls = box_->count() > box_->maxVisibleItems();
		view->setMinimumWidth(view->sizeHintForColumn(box_->modelColumn()) + 2 * view->frameWidth() + 10
				+ (scrolls ? view->verticalScrollBar()->sizeHint().width() : 0));
	}
	QComboBox *box_;
};

/* wheelScrolls's: the event ignored goes on to the scroll area */
class WheelPasser : public QObject {
public:
	using QObject::QObject;
	bool eventFilter(QObject *, QEvent *event) override {
		if (event->type() != QEvent::Wheel) return false;
		event->ignore();
		return true;
	}
};

} // namespace

void onResized(QWidget *widget, const std::function<void()> &act) { new SizeWatcher(widget, act); }

void keepRoomForWraps(QWidget *window) { new WrapRoom(window); }

void widePopup(QComboBox *box) { new PopupWidth(box); }

void wheelScrolls(QWidget *form) {
	auto *passer = new WheelPasser(form);
	for (QComboBox *box : form->findChildren<QComboBox *>()) box->installEventFilter(passer);
	for (QAbstractSpinBox *box : form->findChildren<QAbstractSpinBox *>()) box->installEventFilter(passer);
}

void repolish(QWidget *widget) {
	widget->style()->unpolish(widget);
	widget->style()->polish(widget);
}

void setHighlighted(QWidget *widget, bool on, const QColor &color) {
	const QString bold = QStringLiteral("color:%1; font-weight:600").arg(color.name());
	/* as wide as in bold, measured in bold once (the font's 600 may be drawn wider than a metric says): the
	 * bold text would widen it and push the row beside it */
	if (!widget->property("highlightWidth").isValid()) {
		widget->ensurePolished(); /* the application's font and style sheet, as it will be shown */
		widget->setStyleSheet(bold);
		const int width = widget->sizeHint().width();
		widget->setStyleSheet(QString());
		widget->setMinimumWidth(std::max(width, widget->sizeHint().width()));
		widget->setProperty("highlightWidth", width);
	}
	widget->setStyleSheet(on ? bold : QString());
}

QFont monospaceFont() {
	QFont mono(QStringLiteral("Cascadia Mono"));
	mono.setStyleHint(QFont::Monospace);
	mono.setPointSize(9);
	return mono;
}

namespace {

/* the program's whole path (its first line: "Usage: C:/.../EVReStudio.exe [options]") cut to its name */
QString withProgramName(QString text) {
	const QStringList arguments = QCoreApplication::arguments();
	if (!arguments.isEmpty() && !arguments.first().isEmpty())
		text.replace(arguments.first(), QFileInfo(arguments.first()).completeBaseName());
	return text;
}

} // namespace

QDialog *commandLineWindow(const QString &text) {
	auto *dialog = new QDialog;
	dialog->setWindowTitle(QStringLiteral("EVRe Studio"));
	auto *view = new QPlainTextEdit(withProgramName(text));
	view->setObjectName(QStringLiteral("commandLineText"));
	view->setReadOnly(true);
	view->setLineWrapMode(QPlainTextEdit::NoWrap);
	view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
	view->setFrameShape(QFrame::NoFrame);
	const QFontMetrics metrics(view->font());
	int widest = 0;
	const QStringList lines = view->toPlainText().split(QLatin1Char('\n'));
	for (const QString &line : lines) widest = std::max(widest, metrics.horizontalAdvance(line));
	const QRect screen = QGuiApplication::primaryScreen() ? QGuiApplication::primaryScreen()->availableGeometry()
			: QRect(0, 0, 1280, 800);
	const int margin = 2 * int(view->document()->documentMargin()) + view->verticalScrollBar()->sizeHint().width() + 8;
	view->setMinimumSize(std::min(widest + margin, screen.width() * 9 / 10),
			std::min(int(lines.size() + 1) * metrics.lineSpacing() + margin, screen.height() * 7 / 10));
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok);
	QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
	auto *layout = new QVBoxLayout(dialog);
	layout->addWidget(view);
	layout->addWidget(buttons);
	return dialog;
}

void showCommandLineText(const QString &text, bool error) {
	const QByteArray bytes = withProgramName(text).toLocal8Bit();
	FILE *out = error ? stderr : stdout;
#ifdef Q_OS_WIN
	/* output sent to a file or a pipe goes there; else the console of the program that started this one, if any */
	const HANDLE handle = GetStdHandle(error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
	const bool sent = handle && handle != INVALID_HANDLE_VALUE && GetFileType(handle) != FILE_TYPE_UNKNOWN;
	if (!sent) {
		if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
			std::unique_ptr<QDialog> window(commandLineWindow(text));
			window->exec();
			return;
		}
		out = std::freopen("CONOUT$", "w", out);
		if (!out) return;
		std::fputs("\n", out); /* the prompt came back before this was written: start on a line of its own */
	}
#endif
	std::fwrite(bytes.constData(), 1, size_t(bytes.size()), out);
	std::fflush(out);
}

QIcon mediaIcon(MediaIcon kind, const QColor &color, int size) {
	/* drawn at the screen's pixel ratio: sharp on a 4K display too */
	const qreal ratio = qApp ? qApp->devicePixelRatio() : 1.0;
	QPixmap pixmap(int(size * ratio), int(size * ratio));
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);
	QPainter p(&pixmap);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	const qreal s = size, margin = s * 0.12;
	if (kind == MediaIcon::Pause) {
		const qreal bar = s * 0.26, gap = s * 0.2;
		const qreal left = (s - 2 * bar - gap) / 2;
		p.drawRoundedRect(QRectF(left, margin, bar, s - 2 * margin), 1.2, 1.2);
		p.drawRoundedRect(QRectF(left + bar + gap, margin, bar, s - 2 * margin), 1.2, 1.2);
	} else {
		QPainterPath triangle;
		triangle.moveTo(s * 0.2, margin);
		triangle.lineTo(s * 0.88, s / 2);
		triangle.lineTo(s * 0.2, s - margin);
		triangle.closeSubpath();
		p.drawPath(triangle);
	}
	return QIcon(pixmap);
}

QIcon refreshIcon(const QColor &color, int size) {
	const qreal ratio = qApp ? qApp->devicePixelRatio() : 1.0;
	QPixmap pixmap(int(size * ratio), int(size * ratio));
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);
	QPainter p(&pixmap);
	p.setRenderHint(QPainter::Antialiasing);
	const qreal s = size, pen = s * 0.11;
	const QRectF ring(s * 0.2, s * 0.2, s * 0.6, s * 0.6);
	const qreal r = ring.width() / 2, cx = ring.center().x(), cy = ring.center().y();
	/* the arc: clockwise from 30 degrees (the right, a little up) round to the top, 300 degrees; the gap at the top
	 * right is where the arrow points */
	p.setPen(QPen(color, pen, Qt::SolidLine, Qt::FlatCap));
	p.setBrush(Qt::NoBrush);
	p.drawArc(ring, 30 * 16, -300 * 16);
	/* the arrowhead at the arc's end (the top), along the turn: clockwise on screen is (sin a, cos a) */
	const qreal a = M_PI / 2, head = s * 0.34;
	const QPointF end(cx + r * std::cos(a), cy - r * std::sin(a));
	const QPointF along(std::sin(a), std::cos(a)), out(std::cos(a), -std::sin(a));
	QPainterPath arrow;
	arrow.moveTo(end + along * head * 0.55);
	arrow.lineTo(end - along * head * 0.15 + out * head * 0.5);
	arrow.lineTo(end - along * head * 0.15 - out * head * 0.5);
	arrow.closeSubpath();
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawPath(arrow);
	return QIcon(pixmap);
}

QIcon warningIcon(const QColor &color, int size) {
	const qreal ratio = qApp ? qApp->devicePixelRatio() : 1.0;
	QPixmap pixmap(int(size * ratio), int(size * ratio));
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);
	QPainter p(&pixmap);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(color, size * 0.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(color);
	const qreal s = size;
	QPainterPath triangle;
	triangle.moveTo(s / 2, s * 0.08);
	triangle.lineTo(s * 0.95, s * 0.9);
	triangle.lineTo(s * 0.05, s * 0.9);
	triangle.closeSubpath();
	p.drawPath(triangle);
	/* the mark cut out: the tab's background shows through it */
	p.setCompositionMode(QPainter::CompositionMode_Clear);
	p.setPen(Qt::NoPen);
	p.setBrush(Qt::black);
	const qreal bar = s * 0.13;
	p.drawRoundedRect(QRectF(s / 2 - bar / 2, s * 0.34, bar, s * 0.3), bar / 2, bar / 2);
	p.drawEllipse(QRectF(s / 2 - bar / 2, s * 0.7, bar, bar));
	return QIcon(pixmap);
}

QIcon studioIcon() {
	QIcon icon;
	for (const int size : { 16, 24, 32, 48, 64, 128, 256 })
		icon.addFile(QStringLiteral(":/icons/evre-studio-%1.png").arg(size), QSize(size, size));
	return icon;
}

QIcon stateDot(const QColor &color, qreal ratio) {
	QPixmap pixmap(QSize(10, 10) * ratio);
	pixmap.setDevicePixelRatio(ratio);
	pixmap.fill(Qt::transparent);
	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.setPen(Qt::NoPen);
	painter.setBrush(color);
	painter.drawEllipse(QRectF(1, 1, 8, 8));
	return QIcon(pixmap);
}

void fillDevicePicker(QComboBox *box, const QVector<PickerDevice> &devices, int current) {
	const QSignalBlocker blocker(box);
	box->setIconSize(QSize(10, 10));
	/* room for "D12 · slave 255" and "Broadcast · slave 0"; the dot, the box's padding and its arrow (theme.cpp)
	 * beside it */
	const QFontMetrics metrics(box->font());
	const int textRoom = std::max(metrics.horizontalAdvance(QObject::tr("Broadcast · slave 0")),
			metrics.horizontalAdvance(QObject::tr("%1 · slave %2").arg(QStringLiteral("D12345")).arg(255)));
	box->setFixedWidth(textRoom + 64);
	const bool inPlace = box->count() == devices.size();
	if (!inPlace) box->clear();
	const qreal ratio = box->devicePixelRatioF();
	for (int i = 0; i < devices.size(); i++) {
		const PickerDevice &device = devices[i];
		const bool isDevice = device.dot.isValid();
		const QString slave = QObject::tr(" · slave %1").arg(device.slave);
		const QString full = isDevice ? device.name + slave : device.name;
		/* a long name cut, never its slave address */
		const QString text = metrics.horizontalAdvance(full) <= textRoom ? full : isDevice
				? cutText(metrics, device.name, textRoom - metrics.horizontalAdvance(slave)) + slave
				: cutText(metrics, device.name, textRoom);
		/* a choice that is no device gets an empty dot: its text starts where the devices' names do */
		const QIcon icon = stateDot(isDevice ? device.dot : QColor(Qt::transparent), ratio);
		if (inPlace) {
			box->setItemText(i, text);
			box->setItemIcon(i, icon);
			box->setItemData(i, device.slave);
		} else {
			box->addItem(icon, text, device.slave);
		}
		box->setItemData(i, text == full ? device.state : full + QLatin1Char('\n') + device.state, Qt::ToolTipRole);
	}
	box->setCurrentIndex(std::max(0, box->findData(current)));
}
