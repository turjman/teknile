/* SPDX-License-Identifier: Apache-2.0 */
/* evre_phone_test: the phone's window (src/phone, Qt Quick) driven by QtTest, as the phone program loads it
 * (phone_app.cpp): Main.qml at a phone's portrait (412 x 915) and landscape (915 x 412), touched by QTest::touchEvent,
 * its pixels read from QQuickWindow::grabWindow() (an area scaled by the picture's devicePixelRatio: the owner's
 * Windows runs at 225 %). STUDIO.md 26.11.
 *
 *   python3 tests/fake_device.py --port 1210 --map maps/example_device.json &
 *   evre_phone_test
 *
 * The link's checks run over TCP against the fake device on 1210 (its DEVICE_ID 0x1001), against stand-ins of its own
 * (a proxy that drops the link, a device that refuses every request) and, for USB, a fake UsbBridge that speaks for
 * Android and the board. The maps beside it (the build copies maps/) give the session and P-9 their rows. Settings: its
 * own application (EVReStudioPhoneTest), cleared at the start. On Linux under xvfb it draws with Mesa through OpenGL
 * (QSG_RHI_BACKEND=opengl); the software adaptation would not draw the chart's nodes to come.
 *
 * The Registers screen's checks (B.2) run against the fake device too: its rows' values, a write read back, the limits
 * asked first, a refused write (a map with a register the device does not have), the glow in the picture; a stand-in that
 * leaves the first DEVICE_ID request unanswered checks that the ID is read again by itself. The chart's checks (B.3a)
 * feed its lines from the test (a sine at 1 kHz), compare its bins with the desktop chart's binning (chart_data.h),
 * find the line's colour in the picture, and pinch, drag and double tap it. The chart wired (B.3b): registers plotted
 * through the session and polled from the fake device, the legend's chips (the latest value, hide, Take off the
 * chart), Clear, Y auto and the manual sheet, the empty state; a fast stream's channel against evre_fake_fast with
 * maps/example_fast.json, started by the check on EVRE_FAKE_FAST_PORT (default 1213: 1221 to 1320 are often taken on
 * Windows).
 *
 * EVRE_PHONE_SHOT=<prefix> also saves the window's pictures for the eye: <prefix>_<en|ar>_<dark|light>_<name>.png,
 * the names portrait, drawer, help, helppage (the phone's own topic; helppage2 a screen down, helppage_end its end),
 * connected, drawerkb, log, registers, search, sheet, question, keyboard, enum and, at 915 x 412, land_registers,
 * land_sheet, land_drawer, land_log, landscape, then chartdemo and chartdemo_portrait (not checks; all but the Help's
 * and the two before them, and the chart's with the fake device, chartdemo with the
 * chart's test feed; drawerkb and keyboard with a keyboard stood for, drawn grey). EVRE_PHONE_ONLY=shots saves them
 * without running the checks.
 * EVRE_FAKE_PORT: the fake device on another port than 1210 (a second run on the same PC).
 * The design pass (part A): the Registers screen's rows counted in view against the cards before, a register's sheet
 * (its trend, Plot, Copy, the quick write by Enter, the number pad), the trend's bounded ring, the pill's poll rate and
 * chevron, the slimmer header, the empty Log and the empty search with their one button, no group header over a row
 * while the list scrolls.
 * The cursors and the Monitor (B.4): placed by the Cursors button, A dragged by its tag, the Measure strip against
 * statsOf; the fake device's frames, Pause, Clear, the empty state; texts in both languages and themes. Their pictures:
 * <prefix>_<en|ar>_<dark|light>_<cursors|cursors6|cursors6end|monitor|paused>_<portrait|landscape>.png.
 * The Chart screen's pictures too: <prefix>_<en|ar>_<dark|light>_chart_<empty|two|hidden|manual|ysheet|chipmenu|six|
 * sixend|regsheet>_<portrait|landscape>.png (six: six lines, whole chips and "+N"; sixend: the Lines sheet;
 * regsheet: a plotted register's sheet on the Registers screen). EVRE_PHONE_ONLY=<text> (other than shots): only the checks
 * whose function's name holds it, and with a prefix only the chart's pictures.
 * Part D of the design pass: no pill or circle on any screen (rounded squares), a press without a ripple's circle (a
 * finger held 1 s on each kind of item), the drawer's names wrapped, the drawer at its top, the popups
 * read from the right in Arabic, the Monitor's "paused" whole, the Lines sheet's names at the start edge; its pictures
 * <prefix>_<en|ar>_<dark|light>_d11_<name>_<upright|across>.png (EVRE_PHONE_ONLY=partd: those alone).
 * The redesigned Chart (lanes, the icon bar, upright and turned, the Measure strip under the plot): checkLanes to
 * checkChartRecord, checkMeasureUnderPlot; its pictures <prefix>_<en|ar>_<dark|light>_r_<name>_<width>x<height>.png
 * (EVRE_PHONE_ONLY=partr: those alone; EVRE_SHOT_CODES=en or ar: that language alone).
 *
 * Exit code: 0 all passed, 1 a check failed. */
#include <QClipboard>
#include <QHash>
#include <csignal>
#if defined(__linux__)
#include <execinfo.h>
#include <unistd.h>
#endif
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMap>
#include <QMutex>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlEngine>
#include <QQmlError>
#include <QQmlProperty>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <thread>
#include <tuple>
#include <utility>

#include "evre/frame.h"
#include "evre/registers.h"
#include "evre/usb_bridge.h"
#include "model/device_map.h"
#include "model/register_model.h"
#include "phone/chart_demo.h"
#include "phone/chart_item.h"
#include "phone/p9_proof.h"
#include "phone/phone_app.h"
#include "phone/phone_language.h"
#include "phone/phone_session.h"
#include "phone/phone_system.h"
#include "phone/phone_theme.h"
#include "phone/register_list.h"
#include "phone/trend_line.h"
#include "ui/chart_data.h"
#include "ui/language.h"
#include "ui/help_topics.h"
#include "ui/theme.h"

Q_IMPORT_QML_PLUGIN(EVRePhonePlugin)

namespace {

/* ---- results */

int passed = 0, failed = 0;

void check(bool ok, const char *what) {
	std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	std::fflush(stdout);
	(ok ? passed : failed)++;
}

void check(bool ok, const QString &what) { check(ok, what.toUtf8().constData()); }

/* ---- Qt's warnings about objects used across threads (the render thread's), counted, then passed on */

std::atomic<int> threadWarnings{ 0 };
QtMessageHandler previousHandler = nullptr;

void countThreadWarnings(QtMsgType type, const QMessageLogContext &context, const QString &message) {
	if (message.contains(QLatin1String("QObject::")) || message.contains(QLatin1String("QBasicTimer"))
			|| message.contains(QLatin1String("Timers cannot")))
		++threadWarnings;
	if (previousHandler) previousHandler(type, context, message);
}

/* ---- the window */

/* the window's top item: the content and the overlay (where a popup's items are) under it */
QQuickItem *topItem(QQuickWindow *window) {
	QQuickItem *item = window->contentItem();
	while (item && item->parentItem()) item = item->parentItem();
	return item;
}

/* every item under `root`, depth first */
void forEachItem(QQuickItem *root, const std::function<void(QQuickItem *)> &visit) {
	if (!root) return;
	visit(root);
	for (QQuickItem *child : root->childItems()) forEachItem(child, visit);
}

const QSize PORTRAIT(412, 915), LANDSCAPE(915, 412);

QString sizeText(QSize size) { return QStringLiteral("%1 x %2").arg(size.width()).arg(size.height()); }

/* a window's frames swapped, counted on this thread. frameSwapped comes on the render thread (the threaded render loop),
 * and a QSignalSpy's direct connection ran the spy there: a spy ended by its function while the render thread was still
 * calling it was the Linux CI's crash ("CRASH in checkChartUnplot", the render thread in QMetaObject::metacall). Queued
 * to an object of this thread, a call still on its way when the object ends is dropped with it */
struct SwapCounter {
	QObject context;
	int count = 0;
	explicit SwapCounter(QQuickWindow *window) {
		if (window)
			QObject::connect(window, &QQuickWindow::frameSwapped, &context, [this] { ++count; }, Qt::QueuedConnection);
	}
};

/* A phone of a check starts as the app's first start does, whatever the checks before left: not connected by itself, on
 * the Registers, no line on the chart. While an AsLeft lives, a start is the owner's next one: everything as saved */
bool startsAsLeft = false;
void forgetLast() {
	QSettings settings;
	settings.setValue(QStringLiteral("phone/connectAtStart"), false);
	for (const char *key : { "phone/disconnected", "phone/tab", "phone/chartWindow", "phone/plotted" })
		settings.remove(QLatin1String(key));
}
struct AsLeft {
	AsLeft() {
		forgetLast();
		QSettings().remove(QStringLiteral("phone/connectAtStart")); /* the switch as it comes */
		startsAsLeft = true;
	}
	~AsLeft() {
		startsAsLeft = false;
		forgetLast();
		QSettings().remove(QStringLiteral("phone/recents"));
	}
};

/* Main.qml in an engine of its own, as main_phone.cpp loads it, shown and drawn once; its QML warnings kept */
struct Phone {
	std::unique_ptr<QQmlApplicationEngine> engine;
	QPointer<QQuickWindow> window;
	QStringList warnings;

	explicit Phone(QSize size, bool p9 = false, bool perf = false, bool chartDemo = false) : engine(std::make_unique<QQmlApplicationEngine>()) {
		QObject::connect(engine.get(), &QQmlEngine::warnings, [this](const QList<QQmlError> &list) {
			for (const QQmlError &error : list) warnings << error.toString();
		});
		if (!startsAsLeft) forgetLast();
		window = phone::loadMain(*engine, p9, size, perf, chartDemo);
		if (!window) return;
		SwapCounter frames(window.data());
		window->show();
		/* both may time out on a slow machine: the checks then see what is there */
		(void) QTest::qWaitForWindowExposed(window);
		(void) QTest::qWaitFor([&] { return frames.count > 0; }, 5000);
		settle();
	}
	~Phone() {
		/* closed, its render loop let go of it, then deleted with its engine */
		if (window) window->close();
		QTest::qWait(50);
		engine.reset();
		QCoreApplication::processEvents();
	}
	explicit operator bool() const { return window; }

	/* by objectName: among the window's QObject children, else in its item tree (a Repeater's items are only there) */
	QObject *object(const char *name) const;
	QQuickItem *item(const char *name) const { return qobject_cast<QQuickItem *>(object(name)); }

	/* a few frames, so animations started by a tap (the drawer's slide, a tab's ink) end */
	void settle(int ms = 450) const { QTest::qWait(ms); }

	/* a finger's tap at a point of the window, in its logical pixels */
	void tap(QPointF at) const {
		static QPointingDevice *finger = QTest::createTouchDevice();
		QTest::touchEvent(window, finger).press(0, at.toPoint(), window.data());
		QTest::qWait(30);
		QTest::touchEvent(window, finger).release(0, at.toPoint(), window.data());
		settle();
	}
	void tap(const QQuickItem *on) const {
		reveal(on);
		if (on) tap(on->mapToScene(QPointF(on->width() / 2, on->height() / 2)));
	}
	/* an item of the Connect or the Settings drawer scrolled into its view first: they may be taller than the screen */
	void reveal(const QQuickItem *on) const {
		QQuickItem *flick = item("drawerFlick");
		if (flick && on && !flick->isAncestorOf(on)) flick = item("settingsFlick");
		if (!flick || !on || !flick->isAncestorOf(on)) return;
		const double top = on->mapToItem(flick, QPointF(0, 0)).y();
		if (top >= 0 && top + on->height() <= flick->height()) return;
		const double most = std::max(0.0, flick->property("contentHeight").toDouble() - flick->height());
		const double y = flick->property("contentY").toDouble() + top - (flick->height() - on->height()) / 2;
		flick->setProperty("contentY", std::clamp(y, 0.0, most));
		QTest::qWait(50);
	}
	/* the window's session (the QML singleton), made when Main.qml loaded */
	PhoneSession *session() const {
		return engine ? engine->singletonInstance<PhoneSession *>("EVRe.Phone", "PhoneSession") : nullptr;
	}
	QString text(const char *name) const {
		const QObject *found = object(name);
		return found ? found->property("text").toString() : QString();
	}
	/* a text field given its text, as typing would */
	void type(const char *name, const QString &text) const {
		if (QObject *field = object(name)) field->setProperty("text", text);
	}

	/* the window as drawn, and a colour in it at a point of logical pixels (scaled by the picture's dpr) */
	QImage grab() const { return window ? window->grabWindow() : QImage(); }
	static QColor pixel(const QImage &image, QPointF at) {
		const qreal dpr = image.devicePixelRatio();
		const QPoint p(int(at.x() * dpr), int(at.y() * dpr));
		return image.rect().contains(p) ? image.pixelColor(p) : QColor();
	}

	/* open and its slide ended (`opened`): a position over 0.99 alone came about a fifth of the slide early, and on a
	 * busy PC what the step did next (a back, a tap) met a drawer still coming in */
	bool drawerOpen(const char *name = "connectDrawer") const {
		const QObject *drawer = object(name);
		return drawer && drawer->property("visible").toBool() && drawer->property("position").toReal() > 0.99
				&& drawer->property("opened").toBool();
	}
	bool drawerClosed(const char *name = "connectDrawer") const {
		const QObject *drawer = object(name);
		return drawer && !drawer->property("visible").toBool();
	}
	void openDrawer() const {
		tap(item("linkPill"));
		(void) QTest::qWaitFor([this] { return drawerOpen(); }, 3000);
	}
	/* its cross closes it */
	void closeDrawer() const {
		tap(item("drawerClose"));
		(void) QTest::qWaitFor([this] { return drawerClosed(); }, 3000);
		settle();
	}
	bool settingsOpen() const { return drawerOpen("settingsDrawer"); }
	void openSettings() const {
		tap(item("settingsButton"));
		(void) QTest::qWaitFor([this] { return settingsOpen(); }, 3000);
	}
	void closeSettings() const {
		tap(item("settingsClose"));
		(void) QTest::qWaitFor([this] { return drawerClosed("settingsDrawer"); }, 3000);
		settle();
	}
};

QObject *Phone::object(const char *name) const {
	if (!window) return nullptr;
	if (QObject *found = window->findChild<QObject *>(QLatin1String(name))) return found;
	QQuickItem *found = nullptr;
	forEachItem(topItem(window), [&](QQuickItem *item) {
		if (!found && item->objectName() == QLatin1String(name)) found = item;
	});
	/* a tab while the Chart has the whole window (no rail, no tab bar): its bars brought back first, as a finger would
	 * with the bars button */
	if (!found && QByteArray(name).startsWith("tab") && window->property("chartFull").toBool()) {
		window->setProperty("chartBars", true);
		settle(300);
		return object(name);
	}
	return found;
}

QRectF sceneRect(const QQuickItem *item);
QList<QQuickItem *> visibleNamed(QQuickItem *root, const QString &name);
void holdPress(const Phone &phone, QPointF at, int ms, const std::function<void()> &during);
bool pressBack(const Phone &phone);
QQuickItem *within(QQuickItem *root, const QString &name);
QPointF at(const QQuickItem *item, double x, double y);
bool sheetOpen(const Phone &phone);
void closeSheet(const Phone &phone);
QList<QQuickItem *> visibleNamed(QQuickItem *root, const QString &name);
QQuickItem *groupHeader(const Phone &phone, const QString &group);
ChartItem *chartWithFedLines(const Phone &phone, int count);
ChartItem *chartWithUnits(const Phone &phone, int count, bool twoInFirst = false);
QQuickItem *pinTile(const Phone &phone, const char *reg);
QStringList laneNames(const Phone &phone);

bool near(const QColor &a, const QColor &b, int tolerance = 6) {
	return a.isValid() && std::abs(a.red() - b.red()) <= tolerance && std::abs(a.green() - b.green()) <= tolerance
			&& std::abs(a.blue() - b.blue()) <= tolerance;
}

/* the visible Texts that do not lie inside their parent, or whose text is wider or taller than the Text itself (cut),
 * as "text (where)" */
QStringList textsOutside(QQuickWindow *window, int &seen) {
	QStringList bad;
	forEachItem(topItem(window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickText") || !item->isVisible() || item->opacity() <= 0) return;
		const QString text = item->property("text").toString();
		if (text.isEmpty()) return;
		QQuickItem *parent = item->parentItem();
		if (!parent || parent->width() <= 0 || parent->height() <= 0) return;
		++seen;
		const QRectF inParent(item->position(), QSizeF(item->width(), item->height()));
		const QRectF room(0, 0, parent->width(), parent->height());
		const double contentWidth = item->property("contentWidth").toDouble();
		const double contentHeight = item->property("contentHeight").toDouble();
		const bool elided = item->property("truncated").toBool() && item->property("elide").toInt() != 0;
		const bool inside = room.adjusted(-0.5, -0.5, 0.5, 0.5).contains(inParent);
		/* inside its paddings: a text in a box keeps off the box's edge */
		const double roomWidth = item->width() - item->property("leftPadding").toDouble()
				- item->property("rightPadding").toDouble();
		const double roomHeight = item->height() - item->property("topPadding").toDouble()
				- item->property("bottomPadding").toDouble();
		const bool fits = elided || (contentWidth <= roomWidth + 1 && contentHeight <= roomHeight + 1);
		if (!inside || !fits)
			bad << QStringLiteral("\"%1\" (%2,%3 %4x%5 in %6x%7, text %8x%9)").arg(text.left(30)).arg(inParent.x())
					.arg(inParent.y()).arg(inParent.width()).arg(inParent.height()).arg(room.width()).arg(room.height())
					.arg(contentWidth).arg(contentHeight);
	});
	return bad;
}

/* the visible Texts in Latin letters alone: in Arabic none but names that stay as they are (a text with Arabic in it
 * is translated; USB and TCP stay in it as they are) */
QStringList latinTexts(QQuickWindow *window) {
	static const QRegularExpression latin(QStringLiteral("[A-Za-z]"));
	static const QRegularExpression arabic(QStringLiteral("[\\x{0600}-\\x{06FF}]"));
	/* the language list (each language in its own words), the links' names, and the chart's windows (a unit stays as it
	 * is) */
	static const QStringList kept{ QStringLiteral("English"), QStringLiteral("USB"), QStringLiteral("TCP"),
		QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("B \u2212 A"), /* the cursors' letters */
		QStringLiteral("RMS"), /* the same word in Arabic, as in the desktop's table */
		QStringLiteral("10 s"), QStringLiteral("1 min"), QStringLiteral("5 min"), QStringLiteral("TX"), QStringLiteral("RX") };
	/* the data shown as it is: the map's device name, a USB device's name and IDs; a register's name, group, value,
	 * unit, decoded text, address and the device's error */
	static const QStringList data{ QStringLiteral("mapText"), QStringLiteral("portText"), QStringLiteral("regName"),
		QStringLiteral("pinName"), QStringLiteral("pinValue"), QStringLiteral("pinUnit"),
		QStringLiteral("regGroup"), QStringLiteral("regValue"), QStringLiteral("regUnit"), QStringLiteral("regDecoded"),
		QStringLiteral("regAddr"), QStringLiteral("regError"), QStringLiteral("sheetName"), QStringLiteral("sheetAddr"),
		QStringLiteral("sheetValue"), QStringLiteral("sheetValueUnit"), QStringLiteral("sheetUnit"), QStringLiteral("sheetDecoded"),
		QStringLiteral("sheetError"), QStringLiteral("sheetTrendMin"), QStringLiteral("sheetTrendMax"), QStringLiteral("linkPillText"), QStringLiteral("linkPillRate"),
		QStringLiteral("offlineDevice"), QStringLiteral("plotGroup"), QStringLiteral("plotRowName"), QStringLiteral("plotRowValue"),
		QStringLiteral("plotRowUnit"), QStringLiteral("chipName"), QStringLiteral("chipValue"),
		QStringLiteral("fastChannel"), QStringLiteral("frameTime"), QStringLiteral("frameDirection"),
		QStringLiteral("frameBytes"), QStringLiteral("frameSize"), QStringLiteral("frameNote"), QStringLiteral("cursorName"), QStringLiteral("laneName"), QStringLiteral("laneValue"),
		QStringLiteral("measureName"), QStringLiteral("measureA"), QStringLiteral("measureB"), QStringLiteral("measureDelta"),
		QStringLiteral("measureMin"), QStringLiteral("measureMax"), QStringLiteral("measureMean"), QStringLiteral("measureRms"),
		QStringLiteral("measureStd"), QStringLiteral("measureP2p"), QStringLiteral("measureSpan"), QStringLiteral("frameType"),
		QStringLiteral("frameSheetType"), QStringLiteral("frameSheetWhen"), QStringLiteral("frameFieldName"),
		QStringLiteral("frameFieldBytes"), QStringLiteral("frameFieldMeaning"), QStringLiteral("menuButtonLabel"),
		QStringLiteral("chipMenuName"), QStringLiteral("chipMenuValue"), QStringLiteral("choiceText"), QStringLiteral("choiceNote") };
	QStringList found;
	forEachItem(topItem(window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickText") || !item->isVisible() || data.contains(item->objectName())) return;
		const QString text = item->property("text").toString();
		if (text.contains(latin) && !text.contains(arabic) && !kept.contains(text)) found << text;
	});
	return found;
}

/* ---- the checks */

void checkLoads() {
	bool ok = true;
	QStringList problems;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		Phone phone(size);
		/* the size asked for; a screen smaller than it (a CI runner's 1024 x 768) keeps the window inside itself */
		const QSize room = phone && phone.window->screen() ? phone.window->screen()->availableGeometry().size() : size;
		const QSize got = phone ? phone.window->size() : QSize();
		const bool tooBig = size.width() > room.width() || size.height() > room.height();
		const bool sized = got == size
				|| (tooBig && !got.isEmpty() && got.width() <= size.width() && got.height() <= size.height());
		const bool whole = phone && sized && phone.item("header") && phone.item("tabBar")
				&& phone.item("screens") && phone.item("screens")->childItems().size() == 4
				&& phone.object("connectDrawer") && phone.warnings.isEmpty();
		if (!whole)
			problems << QStringLiteral("%1: got %2 on a screen of %3 %4").arg(sizeText(size), sizeText(got), sizeText(room),
					phone.warnings.join(QStringLiteral("; ")));
		ok = ok && whole;
	}
	check(ok, QStringLiteral("phone, Main.qml: loads at 412 x 915 and at 915 x 412, without a QML warning: the header, "
			"the tab bar, four screens, the drawer %1").arg(problems.join(QStringLiteral(" | "))));
}

void checkTabs() {
	Phone phone(PORTRAIT);
	const char *tabs[] = { "tabRegisters", "tabChart", "tabMonitor", "tabLog" };
	const char *screens[] = { "screenRegisters", "screenChart", "screenMonitor", "screenLog" };
	bool ok = bool(phone);
	QString seen;
	/* the last first: a tap that did nothing would leave the first shown */
	for (int i : { 3, 1, 2, 0 }) {
		QQuickItem *tab = phone.item(tabs[i]);
		phone.tap(tab);
		const int current = phone.item("screens") ? phone.item("screens")->property("currentIndex").toInt() : -1;
		bool onlyThis = true;
		for (int j = 0; j < 4; ++j)
			onlyThis = onlyThis && phone.item(screens[j]) && phone.item(screens[j])->isVisible() == (j == i);
		const QString title = phone.item("screenTitle") ? phone.item("screenTitle")->property("text").toString() : QString();
		const bool named = tab && title == tab->property("text").toString();
		seen += QStringLiteral(" %1:%2%3%4").arg(i).arg(current).arg(onlyThis ? "" : " others shown")
				.arg(named ? "" : " title " + title);
		ok = ok && current == i && onlyThis && named;
	}
	check(ok, QStringLiteral("phone, tabs: a tap on each of the four tabs shows its screen alone and names it in the "
			"header (%1)").arg(seen.trimmed()));
}

/* Connect from the start edge and Settings from the end edge, each a page over the whole window with its title and a
 * cross that closes it; one at a time */
void checkDrawer() {
	QStringList seen, bad;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		Phone phone(size);
		if (!phone.drawerClosed() || !phone.drawerClosed("settingsDrawer")) bad << QStringLiteral("open at the start");
		for (const bool connect : { true, false }) {
			const char *name = connect ? "connectDrawer" : "settingsDrawer";
			const QObject *drawer = phone.object(name);
			/* on its way in, from its own edge */
			double slid = 0;
			QMetaObject::Connection watch;
			if (drawer)
				watch = QObject::connect(phone.window.data(), &QQuickWindow::afterAnimating, phone.window.data(), [&] {
					const double x = drawer->property("x").toDouble();
					if (std::fabs(x) > std::fabs(slid)) slid = x;
				});
			if (connect) phone.openDrawer();
			else phone.openSettings();
			QObject::disconnect(watch);
			const QQuickItem *title = phone.item(connect ? "drawerTitle" : "settingsTitle");
			const bool opened = phone.drawerOpen(name), other = phone.drawerClosed(connect ? "settingsDrawer" : "connectDrawer");
			const bool titled = title && title->isVisible()
					&& title->property("text").toString() == QLatin1String(connect ? "Connect" : "Settings");
			const bool whole = drawer && std::fabs(drawer->property("width").toDouble() - phone.window->width()) < 1
					&& std::fabs(drawer->property("x").toDouble()) < 1;
			const bool from = connect ? slid < 0 : slid > 0;
			if (connect) phone.closeDrawer();
			else phone.closeSettings();
			const bool closed = phone.drawerClosed(name);
			seen << QStringLiteral("%1 %2 from %3").arg(sizeText(size), QLatin1String(name)).arg(slid);
			if (!opened || !other || !titled || !whole || !from || !closed)
				bad << QStringLiteral("%1 %2: opened %3, the other closed %4, title %5, whole %6, from its edge %7, closed %8")
							   .arg(sizeText(size), QLatin1String(name)).arg(opened).arg(other).arg(titled).arg(whole).arg(from)
							   .arg(closed);
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, drawers: closed at the start; a tap on the header's name and link line opens "
			"Connect from the left, Settings' button Settings from the right, each over the whole window with its title, "
			"its cross closes it (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Settings' Theme: System at a new install (nothing saved), following the phone's day and night while the app runs, its
 * tile the one lit; a look chosen stays when the phone turns and at the next start; one saved before (1.7's switch) is
 * the choice shown; System chosen again follows at once and is kept as nothing saved. The three tiles 48 dp high, each
 * in the card, their words whole, on a narrow phone and in Arabic too */
void checkThemeSystem() {
	const QString key = QStringLiteral("ui/dark");
	QStringList bad;
	const auto lit = [](const Phone &phone) {
		QStringList codes;
		for (const char *name : { "theme_system", "theme_light", "theme_dark" })
			if (const QQuickItem *tile = phone.item(name); tile && tile->property("chosen").toBool())
				codes << QString::fromLatin1(name).mid(6);
		return codes.join(QLatin1Char('+'));
	};
	const auto shown = [](const Phone &phone) {
		const QColor bg = phone.window ? phone.window->color() : QColor();
		return bg == Theme::colorsFor(true).bg ? QStringLiteral("dark") : bg == Theme::colorsFor(false).bg ? QStringLiteral("light") : bg.name();
	};
	const auto want = [&](const Phone &phone, const char *when, const char *code, const char *look) {
		const QString is = lit(phone) + QLatin1Char(' ') + shown(phone), should = QStringLiteral("%1 %2").arg(QLatin1String(code), QLatin1String(look));
		if (is != should) bad << QStringLiteral("%1: %2, not %3").arg(QLatin1String(when), is, should);
	};
	QSettings().remove(key);
	{
		Phone phone(PORTRAIT);
		auto *theme = phone.engine->singletonInstance<PhoneTheme *>("EVRe.Phone", "PhoneTheme");
		const auto phoneTurns = [&](bool dark) {
			PhoneTheme::setSystemDarkForTests(dark);
			if (theme) theme->followSystem();
			phone.settle(100);
		};
		want(phone, "a new install", "system", "dark");
		phoneTurns(false);
		want(phone, "the phone's day", "system", "light");
		if (QSettings().contains(key)) bad << QStringLiteral("System saved as a look");
		phone.openSettings();
		phone.tap(phone.item("theme_dark"));
		want(phone, "Dark by day", "dark", "dark");
		phoneTurns(true);
		phoneTurns(false);
		want(phone, "Dark, the phone turned", "dark", "dark");
	}
	{
		Phone phone(PORTRAIT);
		want(phone, "Dark at the next start, by day", "dark", "dark");
		phone.openSettings();
		phone.tap(phone.item("theme_system"));
		want(phone, "System again, by day", "system", "light");
		if (QSettings().contains(key)) bad << QStringLiteral("a look still saved under System");
	}
	PhoneTheme::setSystemDarkForTests(true);
	QSettings().setValue(key, false);
	{
		Phone phone(PORTRAIT);
		want(phone, "light saved before, by night", "light", "light");
	}
	QSettings().remove(key);
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(320, 568), QSize(384, 832), QSize(760, 384) }) {
			Phone phone(size);
			phone.openSettings();
			const QQuickItem *row = phone.item("themeRow");
			phone.reveal(row);
			const QRectF card = sceneRect(row);
			for (const char *name : { "theme_system", "theme_light", "theme_dark" }) {
				QQuickItem *tile = phone.item(name);
				const QQuickItem *text = within(tile, QStringLiteral("themeText"));
				const QRectF at = sceneRect(tile);
				if (!tile || !text || at.height() < 48 || at.width() < 48 || at.left() < card.left() - 0.5 || at.right() > card.right() + 0.5
						|| text->width() > at.width() - 8)
					bad << QStringLiteral("%1 %2 %3: %4 x %5 at %6 in %7 to %8").arg(code).arg(size.width()).arg(QLatin1String(name))
									.arg(at.width()).arg(at.height()).arg(at.left()).arg(card.left()).arg(card.right());
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Settings' Theme: System follows the phone's day and night while the app runs, a look "
			"chosen or saved before stays; the three tiles 48 dp, whole on a narrow phone and in Arabic %1").arg(bad.join(QStringLiteral(" | "))));
}

/* behind an open sheet the screen darkens in both themes: Material's grey wash lightened the dark one (the drawers
 * cover the whole window) */
void checkScrim() {
	QStringList seen;
	bool ok = true;
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		Phone phone(PORTRAIT);
		/* a group's header, over the sheet: the background at the spot */
		const QPointF spot = at(within(phone.item("registerList"), QStringLiteral("groupHeader")), 4, 4);
		const QColor before = Phone::pixel(phone.grab(), spot);
		if (QObject *sheet = phone.object("registerSheet")) QMetaObject::invokeMethod(sheet, "openFor", Q_ARG(QVariant, 0));
		(void) QTest::qWaitFor([&] { return sheetOpen(phone); }, 3000);
		phone.settle(300);
		const QColor behind = Phone::pixel(phone.grab(), spot);
		closeSheet(phone);
		const QColor bg = Theme::colorsFor(dark).bg;
		const bool darker = near(before, bg, 3) && behind.red() <= before.red() && behind.green() <= before.green()
				&& behind.blue() <= before.blue() && behind.lightness() < before.lightness() - 3;
		seen << QStringLiteral("%1: %2 -> %3").arg(dark ? "dark" : "light", before.name(), behind.name());
		ok = ok && darker;
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	check(ok, QStringLiteral("phone, a sheet: the screen behind it darker than the background, in the dark theme too (%1)")
			.arg(seen.join(QStringLiteral("; "))));
}

void checkTheme() {
	Phone phone(PORTRAIT);
	const ThemeColors dark = Theme::colorsFor(true), light = Theme::colorsFor(false);
	/* a point of the screen between the rows' panels, behind a section's header: the window's background; one in the
	 * header: its panel */
	const QQuickItem *group = within(phone.item("registerList"), QStringLiteral("groupHeader"));
	const QPointF inScreen = group ? group->mapToScene(QPointF(4, 4)) : QPointF(4, 600);
	const QPointF inHeader(phone.window ? phone.window->width() / 2.0 : 200, 6);
	const QImage before = phone.grab();
	const QColor bgBefore = Phone::pixel(before, inScreen), headerBefore = Phone::pixel(before, inHeader);

	phone.openSettings();
	QQuickItem *lightTile = phone.item("theme_light"), *darkTile = phone.item("theme_dark");
	phone.tap(lightTile);
	const bool switchedOff = lightTile && lightTile->property("chosen").toBool();
	const bool saved = !QSettings().value(QStringLiteral("ui/dark"), true).toBool();
	phone.closeSettings();
	const QImage after = phone.grab();
	const QColor bgAfter = Phone::pixel(after, inScreen), headerAfter = Phone::pixel(after, inHeader);

	phone.openSettings();
	phone.tap(darkTile);
	const bool back = QSettings().value(QStringLiteral("ui/dark"), false).toBool();
	phone.closeSettings();
	const QColor bgBack = Phone::pixel(phone.grab(), inScreen);
	QSettings().remove(QStringLiteral("ui/dark"));

	check(near(bgBefore, dark.bg) && near(headerBefore, dark.surface) && switchedOff && saved
			&& near(bgAfter, light.bg) && near(headerAfter, light.surface) && back && near(bgBack, dark.bg),
			QStringLiteral("phone, theme: Settings' Light and Dark turn the look and back; the window's background and "
					"the header follow in the picture (dpr %1: %2 -> %3 -> %4, header %5 -> %6), saved in ui/dark")
					.arg(before.devicePixelRatio()).arg(bgBefore.name(), bgAfter.name(), bgBack.name(),
							headerBefore.name(), headerAfter.name()));
}

void checkArabic() {
	language::apply(*qApp, QStringLiteral("ar"));
	{
		Phone phone(PORTRAIT);
		const double width = phone.window ? phone.window->width() : 0;
		auto centreX = [](QQuickItem *item) {
			return item ? item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).x() : -1.0;
		};
		const double settings = centreX(phone.item("settingsButton")), pill = centreX(phone.item("linkPill"));
		const double registers = centreX(phone.item("tabRegisters")), log = centreX(phone.item("tabLog"));
		const QString title = phone.item("screenTitle") ? phone.item("screenTitle")->property("text").toString() : QString();
		phone.openDrawer();
		const bool drawerRight = phone.drawerOpen() && phone.object("connectDrawer")->property("edge").toInt() == Qt::RightEdge;
		phone.closeDrawer();
		phone.openSettings();
		const bool settingsLeft = phone.settingsOpen()
				&& phone.object("settingsDrawer")->property("edge").toInt() == Qt::LeftEdge;
		phone.closeSettings();
		check(phone && settings < width / 2 && pill > width / 2 && registers > log && title == QStringLiteral("المسجّلات")
				&& drawerRight && settingsLeft,
				QStringLiteral("phone, Arabic: the header mirrored (the name and link line at the right, Settings at the left), "
						"the tab bar mirrored (Registers the right-most tab), the texts in Arabic, Connect from the "
						"right, Settings from the left (Settings %1, the link %2, Registers %3, Log %4 of %5)")
						.arg(settings).arg(pill).arg(registers).arg(log).arg(width));
	}
	language::apply(*qApp, QStringLiteral("en"));
}

void checkTexts() {
	QStringList bad, latin;
	int seen = 0;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { PORTRAIT, LANDSCAPE }) {
			Phone phone(size);
			if (!phone) {
				bad << code + QStringLiteral(" ") + sizeText(size) + QStringLiteral(": not loaded");
				continue;
			}
			for (const char *tab : { "tabRegisters", "tabChart", "tabMonitor", "tabLog" }) {
				phone.tap(phone.item(tab));
				for (const QString &text : textsOutside(phone.window, seen))
					bad << QStringLiteral("%1 %2 %3: %4").arg(code, sizeText(size), QLatin1String(tab), text);
				if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			}
			phone.openDrawer();
			for (const QString &text : textsOutside(phone.window, seen))
				bad << QStringLiteral("%1 %2 drawer: %3").arg(code, sizeText(size), text);
			if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			phone.closeDrawer();
			phone.openSettings();
			for (const QString &text : textsOutside(phone.window, seen))
				bad << QStringLiteral("%1 %2 settings: %3").arg(code, sizeText(size), text);
			if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			phone.closeSettings();
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	latin.removeDuplicates();
	check(bad.isEmpty() && seen > 50, QStringLiteral("phone, texts: every Text inside its parent and not cut, at 412 x 915 "
			"and 915 x 412, in English and Arabic, on each screen, in Connect and in Settings (%1 seen) %2")
			.arg(seen).arg(bad.join(QStringLiteral(" | "))));
	check(latin.isEmpty(), QStringLiteral("phone, Arabic: every text shown is translated (none left in English) %1")
			.arg(latin.join(QStringLiteral(" | "))));
}

void checkP9() {
	DeviceMap map;
	QString error;
	map.load(phone::mapsFolder() + QStringLiteral("/example_device.json"), error);
	Phone phone(PORTRAIT, true);
	QObject *list = phone.object("p9List");
	auto *model = phone.window ? phone.window->findChild<P9Registers *>() : nullptr;
	auto *meter = phone.window ? phone.window->findChild<P9Meter *>() : nullptr;
	const bool tabsHidden = phone.item("tabBar") && !phone.item("tabBar")->isVisible();
	const int rows = model ? model->rowCount() : -1;
	const QString first = model ? model->data(model->index(0), P9Registers::NameRole).toString() : QString();
	/* a numeric register's value, a second apart: 20 ticks, a changed text */
	int numeric = 0;
	while (numeric < map.regs.size() && !map.regs[numeric].isNumeric()) ++numeric;
	const QString valueBefore = model ? model->data(model->index(numeric), P9Registers::ValueRole).toString() : QString();
	const int ticksBefore = model ? model->ticks() : 0;
	QSignalSpy lines(meter, &P9Meter::logged);
	QElapsedTimer waited;
	waited.start();
	(void) QTest::qWaitFor([&] { return waited.elapsed() >= 1000 && !lines.isEmpty(); }, 4000);
	const double perSecond = model ? (model->ticks() - ticksBefore) * 1000.0 / std::max<qint64>(waited.elapsed(), 1) : 0;
	const QString valueAfter = model ? model->data(model->index(numeric), P9Registers::ValueRole).toString() : QString();
	const QString line = lines.isEmpty() ? QString() : lines.constLast().constFirst().toString();
	static const QRegularExpression shape(QStringLiteral("^fps [0-9.]+, longest [0-9.]+ ms, over 20 ms: [0-9]+$"));
	/* 20 a second by the timer (TICK_MS); a busy machine's window thread, waiting on its frames, keeps fewer: the
	 * phone's own run is P-9's measure, this checks that the values move */
	check(list && tabsHidden && rows == map.regs.size() && first == map.regs.value(0).name
			&& P9Registers::TICK_MS == 50 && perSecond >= 2
			&& valueAfter != valueBefore && shape.match(line).hasMatch(),
			QStringLiteral("phone, P-9: the proof's list alone, its rows the example map's registers (%1 of %2), the values "
					"changing 20 times a second (%3 a second, %4 -> %5), a line a second for logcat: \"%6\"")
					.arg(rows).arg(map.regs.size()).arg(perSecond, 0, 'f', 1).arg(valueBefore, valueAfter, line));
}

/* ---- the chart (B.3a): its own nodes on the GPU, the desktop's binning */

/* the Chart's Lanes as the last user left them, for the windows made while it lives: off (one plot), or on, the start's
 * choice */
struct OnePlot {
	explicit OnePlot(bool lanes = false) { QSettings().setValue(QStringLiteral("phone/chartLanes"), lanes); }
	~OnePlot() { QSettings().remove(QStringLiteral("phone/chartLanes")); }
};

/* a menu's row as a person reads it: its words, and what it is set to at its other end ("Y range: Auto") */
QString rowSays(const Phone &phone, const char *name) {
	const QObject *row = phone.object(name);
	const QString value = row ? row->property("value").toString() : QString();
	return value.isEmpty() ? phone.text(name) : phone.text(name) + QStringLiteral(": ") + value;
}

/* an item of the Chart bar's more menu tapped (the Y range, Clear, Fast lines) */
void tapMore(const Phone &phone, const char *name) {
	phone.tap(phone.item("chartMore"));
	QObject *menu = phone.object("moreMenu");
	(void) QTest::qWaitFor([&] { return menu && menu->property("opened").toBool(); }, 3000);
	phone.tap(phone.item(name));
	(void) QTest::qWaitFor([&] { return menu && !menu->property("visible").toBool(); }, 3000);
}

/* the Chart screen's chart, the screen shown */
ChartItem *showChart(const Phone &phone) {
	phone.tap(phone.item("tabChart"));
	return phone.window ? phone.window->findChild<ChartItem *>(QStringLiteral("chartItem")) : nullptr;
}

/* the same for lines the test feeds itself, at times from 0 s: the chart's clock is the newest sample's, not the
 * session's (the engine's, set by ChartScreen.qml) */
ChartItem *showFedChart(const Phone &phone) {
	ChartItem *chart = showChart(phone);
	if (chart) chart->setClock({});
	return chart;
}

/* the Chart screen's area under the legend or the first lane's header line (the plot and its labels), in the picture's
 * pixels: both show the lines' colours */
QRectF areaInPicture(const Phone &phone, const QImage &image) {
	const QQuickItem *area = phone.item("chartArea");
	if (!area) return QRectF();
	const qreal dpr = image.devicePixelRatio();
	const QPointF at = area->mapToScene(QPointF(0, 0));
	const QQuickItem *legend = phone.item("legendStrip");
	const QList<QQuickItem *> headers = visibleNamed(phone.item("chartArea"), QStringLiteral("laneHeader"));
	const double under = legend && legend->isVisible() ? legend->y() + legend->height()
			: !headers.isEmpty() ? headers.first()->y() + headers.first()->height() : 0;
	return QRectF(at.x() * dpr, (at.y() + under) * dpr, area->width() * dpr, (area->height() - under) * dpr);
}

/* waits for the chart's next frame made (updatePolish) and drawn */
void chartFrame(const Phone &phone, ChartItem *chart, int frames = 2) {
	if (!chart || !phone.window) return;
	QSignalSpy made(chart, &ChartItem::framed);
	SwapCounter swapped(phone.window.data());
	chart->polish();
	(void) QTest::qWaitFor([&] { return made.count() >= frames && swapped.count >= frames; }, 3000);
}

/* a sine of `hz` sampled at 1 kHz from 0 to `seconds`, as a polled line would come */
void sine(double hz, double seconds, QVector<double> &times, QVector<double> &values) {
	times.clear();
	values.clear();
	for (int i = 0; i <= int(seconds * 1000); ++i) {
		times << i / 1000.0;
		values << 2.0 + 1.5 * std::sin(2 * M_PI * hz * i / 1000.0);
	}
}

/* a line's samples taken as the desktop's chart takes them (ChartView::appendNow), binned for a view as its view is
 * (ChartView::binView: binViewSeries, the lines' generation, nothing kept yet) */
QVector<ChartData::Bin> desktopBins(const QVector<double> &times, const QVector<double> &values, double t0, double t1,
		double columns) {
	ChartData::Series s;
	const qsizetype most = 1 << 24;
	for (qsizetype i = 0; i < times.size(); ++i) {
		ChartData::roomForOne(s.times, most, s.spread);
		ChartData::roomForOne(s.values, most, s.spread);
		s.times.push_back(times[i]);
		s.values.push_back(values[i]);
		ChartData::addChunks(s, most);
	}
	ChartData::BinnedLine out;
	std::atomic<qint64> polled{ 0 }, fast{ 0 };
	ChartData::binViewSeries(s, t0, t1, columns, out, nullptr, 1, polled, fast);
	return out.bins;
}

bool sameBins(const QVector<ChartData::Bin> &a, const QVector<ChartData::Bin> &b) {
	if (a.size() != b.size()) return false;
	for (qsizetype i = 0; i < a.size(); ++i) {
		const ChartData::Bin &x = a[i], &y = b[i];
		if (x.column != y.column || x.count != y.count || x.firstSample != y.firstSample || x.t0 != y.t0 || x.t1 != y.t1
				|| x.first != y.first || x.last != y.last || x.min != y.min || x.max != y.max || x.gap != y.gap)
			return false;
	}
	return true;
}

const QColor SINE_COLOUR(255, 0, 255); /* a colour of no theme: what has it in the picture is the line */

void checkChartBins() {
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	QVector<double> times, values;
	sine(5, 20, times, values);
	if (chart) {
		chart->setWindowSeconds(10);
		chart->addLine(1, SINE_COLOUR);
		chart->appendSamples(1, times, values);
	}
	chartFrame(phone, chart, 3);
	const QVector<ChartData::Bin> phoneBins = chart ? chart->bins(1) : QVector<ChartData::Bin>();
	const double t0 = chart ? chart->viewStart() : 0, t1 = chart ? chart->viewEnd() : 0;
	const double columns = chart ? chart->columns() : 0;
	const QVector<ChartData::Bin> desktop = desktopBins(times, values, t0, t1, columns);
	const double plotWidth = chart ? chart->plotRect().width() : 0;
	check(chart && !phoneBins.isEmpty() && sameBins(phoneBins, desktop) && t1 == 20.0 && t0 == 10.0
			&& columns == std::round(plotWidth),
			QStringLiteral("phone, chart: a fed line's bins equal the desktop chart's binning of the same samples, view "
					"and width (%1 bins against %2; view %3 .. %4 s, %5 columns for a plot %6 wide)")
					.arg(phoneBins.size()).arg(desktop.size()).arg(t0).arg(t1).arg(columns).arg(plotWidth));
}

void checkChartDrawn() {
	for (bool lanes : { true, false }) {
	const OnePlot kept(lanes);
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	QVector<double> times, values;
	sine(5, 20, times, values);
	if (chart) {
		chart->setWindowSeconds(10);
		chart->addLine(1, SINE_COLOUR);
		chart->appendSamples(1, times, values);
	}
	chartFrame(phone, chart, 3);
	const QImage image = phone.grab();
	const qreal dpr = image.devicePixelRatio();
	/* the plot in the picture's pixels; outside it by more than a pixel nothing of the line */
	const QRectF plot = chart ? QRectF(chart->mapToScene(chart->linePlot(1).topLeft()), chart->linePlot(1).size()) : QRectF();
	const QRectF device(plot.x() * dpr, plot.y() * dpr, plot.width() * dpr, plot.height() * dpr);
	const QRectF room = device.adjusted(-1, -1, 1, 1);
	/* the chart's area (the plot and its labels' room): the legend's chip above it shows the line's colour on purpose */
	const QRectF area = areaInPicture(phone, image);
	int inside = 0, outside = 0, columnsHit = 0;
	QVector<bool> column(image.width(), false);
	for (int y = 0; y < image.height(); ++y)
		for (int x = 0; x < image.width(); ++x) {
			if (!near(image.pixelColor(x, y), SINE_COLOUR, 8)) continue;
			if (device.contains(QPointF(x + 0.5, y + 0.5))) {
				++inside;
				column[x] = true;
			} else if (!room.contains(QPointF(x + 0.5, y + 0.5)) && area.contains(QPointF(x + 0.5, y + 0.5))) {
				++outside;
			}
		}
	for (bool hit : std::as_const(column)) columnsHit += hit;
	/* the line runs across the plot: nearly every column of it holds some of the line */
	check(chart && inside > 0 && outside == 0 && columnsHit >= int(device.width() * 0.95),
			QStringLiteral("phone, chart (%6): a fed sine is drawn in its colour inside the plot and nowhere else in the chart's "
					"area (dpr %1: "
					"%2 pixels inside, in %3 of %4 columns; %5 outside)")
					.arg(dpr).arg(inside).arg(columnsHit).arg(int(device.width())).arg(outside)
					.arg(lanes ? "lanes" : "one plot"));
	}
}

/* two fingers at the plot's middle, `from` apart, spread to `middle` apart (there `atMiddle` is called), then to `to`
 * apart, in steps, and lifted */
void pinch(const Phone &phone, QQuickItem *on, double from, double middle, double to, const std::function<void()> &atMiddle) {
	static QPointingDevice *fingers = QTest::createTouchDevice();
	const QPointF c = on->mapToScene(QPointF(on->width() / 2, on->height() / 2));
	auto at = [&c](double spread, int side) { return (c + QPointF(side * spread / 2, 0)).toPoint(); };
	QTest::touchEvent(phone.window, fingers).press(0, at(from, -1), phone.window.data()).press(1, at(from, 1), phone.window.data());
	QTest::qWait(20);
	auto spreadTo = [&](double a, double b, int steps) {
		for (int i = 1; i <= steps; ++i) {
			const double spread = a + (b - a) * i / steps;
			QTest::touchEvent(phone.window, fingers).move(0, at(spread, -1), phone.window.data()).move(1, at(spread, 1), phone.window.data());
			QTest::qWait(16);
		}
	};
	spreadTo(from, middle, 10);
	/* the last move handled before the reading (a Windows runner read the window one step early: 48.3 s for 46.5) */
	QTest::qWait(50);
	atMiddle();
	spreadTo(middle, to, 20);
	QTest::touchEvent(phone.window, fingers).release(0, at(to, -1), phone.window.data()).release(1, at(to, 1), phone.window.data());
	QTest::qWait(50);
}

/* one finger on the plot dragged by dx */
void dragBy(const Phone &phone, QQuickItem *on, double dx) {
	static QPointingDevice *finger = QTest::createTouchDevice();
	const QPointF c = on->mapToScene(QPointF(on->width() / 2, on->height() / 2));
	QTest::touchEvent(phone.window, finger).press(0, c.toPoint(), phone.window.data());
	QTest::qWait(20);
	const int steps = 15;
	for (int i = 1; i <= steps; ++i) {
		QTest::touchEvent(phone.window, finger).move(0, (c + QPointF(dx * i / steps, 0)).toPoint(), phone.window.data());
		QTest::qWait(16);
	}
	QTest::touchEvent(phone.window, finger).release(0, (c + QPointF(dx, 0)).toPoint(), phone.window.data());
	QTest::qWait(50);
}

/* two quick taps on the same spot */
void doubleTap(const Phone &phone, QQuickItem *on) {
	static QPointingDevice *finger = QTest::createTouchDevice();
	const QPoint c = on->mapToScene(QPointF(on->width() / 2, on->height() / 2)).toPoint();
	for (int i = 0; i < 2; ++i) {
		QTest::touchEvent(phone.window, finger).press(0, c, phone.window.data());
		QTest::qWait(30);
		QTest::touchEvent(phone.window, finger).release(0, c, phone.window.data());
		QTest::qWait(60);
	}
	QTest::qWait(100);
}

/* the window's button tapped, its menu's item for `seconds` (10, 60, 300) found while it shows; nullptr: none */
QQuickItem *windowItem(const Phone &phone, int seconds) {
	phone.tap(phone.item("windowButton"));
	QQuickItem *found = nullptr;
	const QString name = QStringLiteral("window%1").arg(seconds);
	forEachItem(topItem(phone.window), [&](QQuickItem *item) {
		if (!found && item->objectName() == name && item->isVisible()) found = item;
	});
	return found;
}

/* the window chosen from its menu, as a finger does */
void chooseWindow(const Phone &phone, int seconds) {
	phone.tap(windowItem(phone, seconds));
}

void checkChartPinch() {
	for (bool lanes : { true, false }) {
	const OnePlot kept(lanes);
	Phone phone(LANDSCAPE);
	ChartItem *chart = showChart(phone);
	QQuickItem *area = phone.item("chartArea");
	const double before = chart ? chart->windowSeconds() : 0;
	const QString shownBefore = phone.text("windowButton");
	/* the handler takes the fingers once they have moved past the drag threshold: from 160 px apart (taken by then)
	 * to 320, twice the spread, the window is halved */
	double middle = 0;
	if (area) pinch(phone, area, 100, 160, 320, [&] { middle = chart ? chart->windowSeconds() : 0; });
	const double after = chart ? chart->windowSeconds() : 0;
	const QString shownAfter = phone.text("windowButton");
	/* the window's menu: no length marked now */
	QQuickItem *oneMinute = windowItem(phone, 60);
	const bool chosenAfter = oneMinute && oneMinute->property("checked").toBool();
	if (QObject *menu = phone.object("windowMenu")) QMetaObject::invokeMethod(menu, "close");
	phone.settle();
	const double ratio = after > 0 ? middle / after : 0;
	const QString want = QString::number(after, 'g', 3) + QStringLiteral(" s");
	check(chart && before == 60 && middle < 60 && ratio > 1.95 && ratio < 2.05 && chart->live() && oneMinute
					&& !chosenAfter && shownBefore == QLatin1String("1 min") && shownAfter == want,
			QStringLiteral("phone, chart (") + QLatin1String(lanes ? "lanes" : "one plot") + QStringLiteral("): a pinch to twice the fingers' spread halves the window (%1 s, %2 s at 160 px "
					"apart, %3 s at 320: %4 times shorter), the view stays live, the window's button says it (\"%5\", then "
					"\"%6\") and its menu marks none of its lengths")
					.arg(before).arg(middle, 0, 'f', 2).arg(after, 0, 'f', 2).arg(ratio, 0, 'f', 3).arg(shownBefore, shownAfter));
	}
}

void checkChartDragAndLive() {
	for (bool lanes : { true, false }) {
	const OnePlot kept(lanes);
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	QQuickItem *area = phone.item("chartArea");
	QVector<double> times, values;
	sine(5, 30, times, values);
	if (chart) {
		chart->setWindowSeconds(10);
		chart->addLine(1, SINE_COLOUR);
		chart->appendSamples(1, times, values);
	}
	chartFrame(phone, chart);
	const bool liveBefore = chart && chart->live();
	const double endBefore = chart ? chart->viewEnd() : 0;
	const double width = chart ? chart->plotRect().width() : 1;
	if (area) dragBy(phone, area, 200);
	chartFrame(phone, chart);
	const bool held = chart && !chart->live();
	const double endHeld = chart ? chart->viewEnd() : 0;
	/* the finger's 200 px less the drag threshold, in the window's seconds a pixel: back by about 2 s */
	const double back = endBefore - endHeld, most = 200 / width * 10;
	QQuickItem *hold = phone.item("holdButton");
	const bool holdShown = hold && hold->property("chosen").toBool();
	if (area) doubleTap(phone, area);
	chartFrame(phone, chart);
	const bool liveAgain = chart && chart->live() && chart->viewEnd() == 30.0;
	check(liveBefore && held && back > most * 0.6 && back <= most * 1.01 && holdShown && liveAgain,
			QStringLiteral("phone, chart (") + QLatin1String(lanes ? "lanes" : "one plot") + QStringLiteral("): a drag to the right looks back and holds (the view's end %1 s -> %2 s, at most "
					"%3 s back; Hold marked), a double tap goes live again (end %4 s)")
					.arg(endBefore).arg(endHeld, 0, 'f', 2).arg(most, 0, 'f', 2).arg(chart ? chart->viewEnd() : 0));
	}
}

/* the grid's colour on a value tick between two time ticks, the background between ticks; both themes */
void checkChartTheme() {
	QStringList seen;
	bool ok = true;
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		Phone phone(LANDSCAPE);
		ChartItem *chart = showChart(phone);
		chartFrame(phone, chart);
		const ThemeColors colors = Theme::colorsFor(dark);
		const QImage image = phone.grab();
		const qreal dpr = image.devicePixelRatio();
		const QVector<ChartTicks::Tick> xs = chart ? chart->timeTicks()->ticks() : QVector<ChartTicks::Tick>();
		const QVector<ChartTicks::Tick> ys = chart ? chart->valueTicks()->ticks() : QVector<ChartTicks::Tick>();
		QColor grid, background;
		if (chart && xs.size() >= 2 && ys.size() >= 2) {
			const double midX = (xs[0].at + xs[1].at) / 2, midY = (ys[0].at + ys[1].at) / 2;
			const QPointF onGrid = chart->mapToScene(QPointF(midX, ys[1].at));
			const QPointF between = chart->mapToScene(QPointF(midX, midY));
			grid = image.pixelColor(int(onGrid.x() * dpr), int(std::lround(onGrid.y() * dpr)));
			background = image.pixelColor(int(between.x() * dpr), int(between.y() * dpr));
		}
		const bool good = near(grid, colors.grid, 3) && near(background, colors.bg, 3);
		seen << QStringLiteral("%1: grid %2 (%3), background %4 (%5)").arg(dark ? "dark" : "light", grid.name(),
				colors.grid.name(), background.name(), colors.bg.name());
		ok = ok && good;
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	check(ok, QStringLiteral("phone, chart: the grid and the plot's background in the theme's colours, dark and light "
			"(%1)").arg(seen.join(QStringLiteral("; "))));
}

QQuickItem *chip(const Phone &phone, const QString &name);

/* in Arabic the screen is mirrored but the plot is not: value labels left of it, time labels in rising order left to
 * right, each under its grid line */
void checkChartArabic() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	language::apply(*qApp, QStringLiteral("ar"));
	{
		Phone phone(LANDSCAPE);
		ChartItem *chart = showFedChart(phone);
		QVector<double> times, values;
		sine(5, 20, times, values);
		if (chart) {
			chart->setWindowSeconds(10);
			chart->addLine(1, SINE_COLOUR, QStringLiteral("SINE"), QStringLiteral("V"));
			chart->addLine(2, Qt::cyan, QStringLiteral("COSINE"), QStringLiteral("V"));
			chart->appendSamples(1, times, values);
			chart->appendSamples(2, times, values);
		}
		chartFrame(phone, chart);
		const QRectF plot = chart ? QRectF(chart->mapToScene(chart->plotRect().topLeft()), chart->plotRect().size()) : QRectF();
		int valueLabels = 0, timeLabels = 0;
		bool valuesLeft = true, timesUnder = true;
		forEachItem(topItem(phone.window), [&](QQuickItem *item) {
			if (!item->isVisible()) return;
			const QRectF r(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
			if (item->objectName() == QLatin1String("valueLabel")) {
				++valueLabels;
				valuesLeft = valuesLeft && r.right() <= plot.left();
			} else if (item->objectName() == QLatin1String("timeLabel") && chart) {
				++timeLabels;
				/* its tick: the one of its text */
				const QString text = item->property("text").toString();
				double at = -1;
				for (const ChartTicks::Tick &tick : chart->timeTicks()->ticks())
					if (tick.text == text) at = chart->mapToScene(QPointF(tick.at, 0)).x();
				timesUnder = timesUnder && std::fabs(r.center().x() - at) <= 1 && r.top() >= plot.bottom();
			}
		});
		bool rising = chart != nullptr;
		if (chart) {
			const QVector<ChartTicks::Tick> ticks = chart->timeTicks()->ticks();
			for (qsizetype i = 1; i < ticks.size(); ++i) rising = rising && ticks[i].at > ticks[i - 1].at;
		}
		const double rightEdge = phone.window ? phone.window->width() : 0;
		/* the legend reads left to right as the plot does: the first line's chip left of the second's, at the left */
		phone.settle(300);
		const QQuickItem *firstChip = chip(phone, QStringLiteral("SINE")), *secondChip = chip(phone, QStringLiteral("COSINE"));
		const double firstX = firstChip ? firstChip->mapToScene(QPointF(0, 0)).x() : -1;
		const double secondX = secondChip ? secondChip->mapToScene(QPointF(0, 0)).x() : -1;
		const bool legendLtr = firstChip && secondChip && firstX < secondX && firstX < rightEdge / 4;
		const bool screenMirrored = phone.item("liveButton")
				&& phone.item("liveButton")->mapToScene(QPointF(0, 0)).x() > rightEdge / 2;
		check(chart && valueLabels >= 2 && timeLabels >= 2 && valuesLeft && timesUnder && rising && screenMirrored
				&& plot.left() < rightEdge / 4 && legendLtr,
				QStringLiteral("phone, Arabic: the controls mirrored (Live at the right), the plot not: its value labels "
						"left of it (%1), time rising left to right, each label under its grid line (%2), the plot from "
						"x %3, the legend's chips left to right (x %4, %5)").arg(valueLabels).arg(timeLabels).arg(plot.left())
						.arg(firstX).arg(secondX));
	}
	language::apply(*qApp, QStringLiteral("en"));
}

/* the test feed (chartdemo): 8 lines at 1 kHz live in a 1 min window, a line a second for logcat under EVRE_PERF */
void checkChartDemo() {
	Phone phone(LANDSCAPE, false, false, true);
	ChartItem *chart = phone.window ? phone.window->findChild<ChartItem *>(QStringLiteral("chartItem")) : nullptr;
	auto *meter = phone.window ? phone.window->findChild<P9Meter *>() : nullptr;
	const int tab = phone.item("screens") ? phone.item("screens")->property("currentIndex").toInt() : -1;
	QSignalSpy lines(meter, &P9Meter::logged);
	const double endBefore = chart ? chart->viewEnd() : 0;
	const qint64 polishesBefore = chart ? chart->polishes() : 0;
	QElapsedTimer waited;
	waited.start();
	(void) QTest::qWaitFor([&] { return waited.elapsed() >= 1500 && !lines.isEmpty(); }, 5000);
	chartFrame(phone, chart);
	const double endAfter = chart ? chart->viewEnd() : 0;
	int drawn = 0;
	if (chart)
		for (int k = 0; k < ChartDemo::LINES; ++k) drawn += !chart->bins(k).isEmpty();
	const QString line = lines.isEmpty() ? QString() : lines.constLast().constFirst().toString();
	const double polishMs = chart && chart->polishes() > polishesBefore
			? chart->polishSeconds() * 1000 / double(chart->polishes()) : 0;
	static const QRegularExpression shape(QStringLiteral("^fps [0-9.]+, longest [0-9.]+ ms, over 20 ms: [0-9]+$"));
	check(chart && tab == 1 && meter && meter->tag() == "EVRE_PERF" && chart->lineCount() == 8 && drawn == 8 && chart->windowSeconds() == 60 && chart->live()
			&& endAfter > endBefore + 0.5 && shape.match(line).hasMatch(),
			QStringLiteral("phone, chart demo: with chartdemo the Chart screen shows 8 lines (%1 drawn) live in a 1 min "
					"window (its end %2 s -> %3 s; a frame's lines made in %5 ms on average), and a line a second for "
					"logcat: \"%4\"").arg(drawn).arg(endBefore, 0, 'f', 2).arg(endAfter, 0, 'f', 2).arg(line)
					.arg(polishMs, 0, 'f', 2));
}

/* ---- the link (B.1): over TCP against the fake device and stand-ins, over USB through a fake bridge */

/* tests/fake_device.py --port 1210 --map maps/example_device.json (EVRE_FAKE_PORT: another port) */
const quint16 FAKE_DEVICE_PORT = quint16(qEnvironmentVariableIsSet("EVRE_FAKE_PORT") ? qEnvironmentVariableIntValue("EVRE_FAKE_PORT") : 1210);
constexpr quint16 NOBODY_PORT = 1209;          /* nothing listens there: a refused connection */
const QString USB_DEVICE = QStringLiteral("/dev/bus/usb/001/002");

QColor themeColor(QColor ThemeColors::*which) {
	return Theme::colorsFor(QSettings().value(QStringLiteral("ui/dark"), true).toBool()).*which;
}

/* waits until the session is in `state` (or the time is up) */
bool waitForState(PhoneSession *session, PhoneSession::State state, int ms = 5000) {
	return session && QTest::qWaitFor([&] { return session->state() == state; }, ms);
}

/* A stand-in between the phone and the fake device: it passes the bytes both ways, counts the links and drops them all
 * at drop(), as a device reset or a cable pulled out would. On a thread of its own. */
class DroppingProxy : public QObject {
public:
	std::atomic<int> connections{ 0 };
	std::atomic<quint16> port{ 0 };

	void start() {
		auto *server = new QTcpServer(this);
		QObject::connect(server, &QTcpServer::newConnection, this, [this, server] {
			while (QTcpSocket *client = server->nextPendingConnection()) {
				connections++;
				clients_ << client;
				auto *device = new QTcpSocket(client);
				device->connectToHost(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT);
				QObject::connect(client, &QTcpSocket::readyRead, device, [client, device] { device->write(client->readAll()); });
				QObject::connect(device, &QTcpSocket::readyRead, client, [client, device] { client->write(device->readAll()); });
				QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
			}
		});
		if (server->listen(QHostAddress::LocalHost)) port = server->serverPort();
		server_ = server;
	}
	void drop() {
		for (const QPointer<QTcpSocket> &client : std::as_const(clients_))
			if (client) client->disconnectFromHost();
		clients_.clear();
	}

	/* gone for a while (the device switched off), then there again at the same port */
	void leave() {
		server_->close();
		drop();
	}
	void come() { server_->listen(QHostAddress::LocalHost, port); }

private:
	QTcpServer *server_ = nullptr;
	QList<QPointer<QTcpSocket>> clients_;
};

/* A device that refuses every request (ERROR_RESP permission denied) and closes the link right after, as a board whose
 * token was changed does (gui_test's RefusingDevice). On a thread of its own. */
class RefusingDevice : public QObject {
public:
	std::atomic<int> connections{ 0 };
	std::atomic<quint16> port{ 0 };

	void start() {
		auto *server = new QTcpServer(this);
		QObject::connect(server, &QTcpServer::newConnection, this, [this, server] {
			while (QTcpSocket *socket = server->nextPendingConnection()) {
				connections++;
				auto parser = std::make_shared<evre::Parser>();
				QObject::connect(socket, &QTcpSocket::readyRead, socket, [socket, parser] {
					parser->feed(socket->readAll());
					evre::Frame frame;
					bool any = false;
					while (parser->next(frame)) {
						socket->write(evre::build(frame.slave, evre::ERROR_RESP, frame.addr, frame.cnt, QByteArray(1, char(3))));
						any = true;
					}
					if (any) QTimer::singleShot(20, socket, [socket] { socket->disconnectFromHost(); });
				});
				QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
			}
		});
		if (server->listen(QHostAddress::LocalHost)) port = server->serverPort();
	}
};

/* a stand-in run on a thread of its own, started and stopped there */
template <typename Stand> struct OnThread {
	QThread thread;
	Stand *stand = new Stand;
	OnThread() {
		stand->moveToThread(&thread);
		thread.start();
		QMetaObject::invokeMethod(stand, [this] { stand->start(); }, Qt::BlockingQueuedConnection);
	}
	~OnThread() {
		QMetaObject::invokeMethod(stand, [this] { delete stand; }, Qt::BlockingQueuedConnection);
		thread.quit();
		thread.wait();
	}
	template <typename Do> void run(Do work) { QMetaObject::invokeMethod(stand, [this, work] { work(stand); }, Qt::BlockingQueuedConnection); }
};

/* A stand-in for Android's Java USB layer (usb_bridge.h), as gui_test's: it keeps what the link asks (open() comes on
 * the engine's thread), and the test speaks for Android and the board through the sink, from a thread of its own as
 * Java's reader does */
class FakeUsbBridge : public evre::UsbBridge {
public:
	QVector<Device> list; /* read on the window's thread (the port list) */
	std::atomic<int> opens{ 0 }, closes{ 0 };
	std::atomic<Sink *> sink{ nullptr };
	QVector<Device> devices() override { return list; }
	void open(const QString &name, qint32, Sink *to) override {
		{
			QMutexLocker lock(&mutex);
			opened = name;
		}
		sink = to;
		opens++;
	}
	/* the device the last open() asked for (on the engine's thread) */
	QString lastOpened() {
		QMutexLocker lock(&mutex);
		return opened;
	}
	/* the board: each read answered at once, DEVICE_ID as the example map's, the rest zeros */
	void send(const QByteArray &bytes) override {
		parser.feed(bytes);
		evre::Frame frame;
		while (answers && parser.next(frame)) {
			if (frame.fn != evre::READ) continue;
			QByteArray data(frame.cnt, char(0));
			if (frame.addr == evre::DEVICE_ID && data.size() >= 2) {
				data[0] = 0x01;
				data[1] = 0x10;
			}
			if (Sink *to = sink) to->usbBytes(evre::build(frame.slave, evre::READ_RESP, frame.addr, frame.cnt, data));
		}
	}
	std::atomic<bool> answers{ true };
	evre::Parser parser;
	void close() override {
		closes++;
		sink = nullptr;
	}
	QMutex mutex;
	QString opened;
	void fromJava(const std::function<void(Sink *)> &word) {
		Sink *to = sink;
		if (!to) return;
		std::thread java([&word, to] { word(to); });
		java.join();
	}
};

/* Connect over TCP from the drawer, the device's ID, polling and writes, a recording, Disconnect: one link */
void checkTcpLink() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) {
		session->setAutoReconnect(true);
		session->setPolling(true);
		session->setIntervalMs(100);
	}
	phone.openDrawer();
	phone.type("hostField", QStringLiteral("127.0.0.1"));
	phone.type("portField", QString::number(FAKE_DEVICE_PORT));
	phone.tap(phone.item("connectButton"));
	const bool up = waitForState(session, PhoneSession::Connected);
	const QString link = phone.text("linkText"), pill = phone.text("linkPillText");
	const QObject *dot = phone.object("linkPillDot");
	const bool green = dot && near(dot->property("color").value<QColor>(), themeColor(&ThemeColors::good), 2);
	const QString wanted = QStringLiteral("127.0.0.1:%1").arg(FAKE_DEVICE_PORT);
	check(session && up && session->tcp() && link == QStringLiteral("Connected: ") + wanted
					&& pill == QLatin1String("Example device")
					&& green && phone.text("connectButton") == QLatin1String("Disconnect")
					&& session->log()->contains(QStringLiteral("connected: ") + wanted)
					&& QSettings().value(QStringLiteral("phone/host")).toString() == QLatin1String("127.0.0.1"),
			QStringLiteral("phone, connect: in the drawer the host and port typed, Connect: connected to the fake "
					"device, the drawer says \"%1\", the pill \"%2\" with a green dot, the button Disconnect, the Log "
					"\"connected: ...\", the host saved").arg(link, pill));

	const bool read = session && QTest::qWaitFor([&] { return session->deviceId() == 0x1001; }, 3000);
	/* the page closes by itself once the link is up (checkConnectCloses): opened again to look at the link */
	(void) QTest::qWaitFor([&] { return phone.drawerClosed(); }, 4000);
	phone.settle();
	phone.openDrawer();
	const QString device = phone.text("deviceText");
	check(read && device.startsWith(QStringLiteral("Device ID 0x1001 · protocol rev ")) && phone.item("deviceText")
					&& phone.item("deviceText")->isVisible() && phone.text("deviceWarning").isEmpty()
					&& session->log()->contains(QStringLiteral("device ID 0x1001")),
			QStringLiteral("phone, DEVICE_ID: the drawer shows \"%1\" (the example map's 0x1001, no warning), the Log the "
					"same").arg(device));

	phone.closeDrawer();
	phone.openSettings();
	/* polling: 50 ms gives about 20 polls a second, 200 ms about 5, off none */
	auto rateAfter = [&](int ms) {
		QTest::qWait(ms);
		return session ? session->pollHz() : -1;
	};
	/* the engine measures over a second or more: 4 s leaves a whole window after each change */
	if (session) session->setIntervalMs(50);
	const double fast = rateAfter(4000);
	if (session) session->setIntervalMs(200);
	const double slow = rateAfter(4000);
	phone.tap(phone.item("pollSwitch"));
	const double off = rateAfter(1200);
	const bool offSaved = !QSettings().value(QStringLiteral("phone/polling"), true).toBool();
	const QString offText = phone.text("pollText");
	phone.tap(phone.item("pollSwitch"));
	phone.tap(phone.item("writesSwitch"));
	const bool writes = session && session->writesEnabled() && session->registers()->writesEnabled()
			&& session->log()->contains(QStringLiteral("writes allowed"));
	phone.tap(phone.item("writesSwitch"));
	const bool writesOff = session && !session->registers()->writesEnabled();
	check(fast >= 12 && fast <= 24 && slow >= 3.5 && slow <= 6.5 && off == 0 && offSaved
					&& QSettings().value(QStringLiteral("phone/interval")).toInt() == 200 && !offText.contains(QLatin1String("polls"))
					&& writes && writesOff,
			QStringLiteral("phone, polling and writes: an interval of 50 ms polls %1 times a second, 200 ms %2, Polling off "
					"none (%3; Settings' line \"%4\"), both saved; Allow writes turns the registers' writes on and off")
					.arg(fast, 0, 'f', 1).arg(slow, 0, 'f', 1).arg(off).arg(offText));

	/* a recording: the header's Record, a while at 50 ms, Stop; the file in the app's folder, every row whole */
	if (session) session->setIntervalMs(50);
	phone.closeSettings();
	phone.tap(phone.item("recordButton"));
	const bool recording = session && QTest::qWaitFor([&] { return session->recording(); }, 3000);
	const QQuickItem *recordItem = phone.item("recordButton");
	QQmlProperty recordName(const_cast<QQuickItem *>(recordItem), QStringLiteral("Accessible.name"), qmlContext(recordItem));
	const QString during = recordName.read().toString();
	QTest::qWait(1500);
	phone.tap(phone.item("recordButton"));
	const bool stopped = session && QTest::qWaitFor([&] { return !session->recording(); }, 3000);
	const QString file = session ? session->recordFile() : QString();
	QFile csv(file);
	QStringList lines;
	if (csv.open(QIODevice::ReadOnly | QIODevice::Text)) lines = QString::fromUtf8(csv.readAll()).split(QLatin1Char('\n'));
	const bool endsWhole = !lines.isEmpty() && lines.constLast().isEmpty(); /* the last row ended by its newline */
	if (endsWhole) lines.removeLast();
	const int columns = lines.isEmpty() ? 0 : int(lines.constFirst().count(QLatin1Char(',')));
	bool rowsWhole = lines.size() > 1;
	for (const QString &line : lines) rowsWhole = rowsWhole && line.count(QLatin1Char(',')) == columns;
	const int rows = int(lines.size()) - 1;
	const QString saved = phone.text("recordText");
	check(recording && during == QLatin1String("Stop recording") && stopped && endsWhole && rowsWhole && rows >= 10
					&& columns >= 3 && lines.value(0).startsWith(QLatin1String("time_s,datetime,"))
					&& QFileInfo(file).absolutePath() == QFileInfo(PhoneSession::recordingsFolder()).absoluteFilePath()
					&& saved == QStringLiteral("Saved %1 · rows: %2").arg(QFileInfo(file).fileName()).arg(rows)
					&& session->log()->contains(QStringLiteral("CSV recording stopped: %1 rows").arg(rows)),
			QStringLiteral("phone, recording: Record writes a CSV into the app's folder (%1), Stop closes it whole: %2 rows "
					"of %3 columns each, the last ended by its newline; Settings says \"%4\"")
					.arg(QDir::toNativeSeparators(file)).arg(rows).arg(columns + 1).arg(saved));
	QFile::remove(file);

	phone.openDrawer();
	phone.tap(phone.item("connectButton"));
	const bool off2 = waitForState(session, PhoneSession::Off, 2000);
	const QString closedText = phone.text("linkText"), closedPill = phone.text("linkPillText");
	const QString lastSeen = phone.text("deviceText");
	check(off2 && closedText == QLatin1String("Not connected") && closedPill == QLatin1String("Not connected")
					&& phone.text("connectButton") == QLatin1String("Connect") && session->log()->contains(QStringLiteral("disconnected"))
					&& lastSeen.startsWith(QStringLiteral("last seen: Device ID 0x1001")),
			QStringLiteral("phone, disconnect: Disconnect closes the link, the drawer and the pill say \"%1\", the Log "
					"\"disconnected\", the device's ID kept as \"%2\", Connect offered").arg(closedText, lastSeen));
}

/* a port where nothing listens: the reason in the drawer and the Log, no try by itself with Reconnect by itself off */
void checkRefusedLink() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) {
		session->setAutoReconnect(false);
		session->connectTcp(QStringLiteral("127.0.0.1"), NOBODY_PORT, QString());
	}
	const bool closed = waitForState(session, PhoneSession::Closed, 8000);
	const QString why = phone.text("linkText");
	const QObject *dot = phone.object("linkPillDot");
	const bool red = dot && near(dot->property("color").value<QColor>(), themeColor(&ThemeColors::bad), 2);
	check(closed && why.contains(QLatin1String("refused"), Qt::CaseInsensitive) && red
					&& phone.text("linkPillText") == QLatin1String("Not connected") && !session->wantConnected()
					&& session->log()->contains(QStringLiteral("not connected: ") + why),
			QStringLiteral("phone, a refused connection: nothing listens on port %1, the drawer says why (\"%2\"), the pill "
					"\"Not connected\" with a red dot, the Log \"not connected: ...\", no try by itself").arg(NOBODY_PORT).arg(why));
	if (session) session->setAutoReconnect(true);
}

/* the link dropped under the phone: it says so and comes back by itself */
void checkReconnect() {
	OnThread<DroppingProxy> proxy;
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) {
		session->setAutoReconnect(true);
		session->connectTcp(QStringLiteral("127.0.0.1"), proxy.stand->port, QString());
	}
	const bool up = waitForState(session, PhoneSession::Connected);
	/* every state the session goes through, with the pill's and the drawer's words then: a busy machine may pass
	 * through Reconnecting between two looks */
	bool lost = false;
	QString pill, why;
	QObject *pillText = phone.object("linkPillText"), *detail = phone.object("linkDetail");
	QMetaObject::Connection watch;
	if (session && pillText)
		watch = QObject::connect(session, &PhoneSession::linkChanged, pillText, [&] {
			if (session->state() != PhoneSession::Reconnecting || lost) return;
			lost = true;
			pill = pillText->property("text").toString();
			why = detail ? detail->property("text").toString() : QString();
		});
	proxy.run([](DroppingProxy *stand) { stand->drop(); });
	(void) QTest::qWaitFor([&] { return lost; }, 3000);
	const bool back = QTest::qWaitFor([&] { return lost && session->state() == PhoneSession::Connected; }, 5000);
	const int links = proxy.stand->connections;
	check(up && lost && pill == QStringLiteral("Reconnecting…") && why.startsWith(QLatin1String("closed by 127.0.0.1:")) && back
					&& links == 2 && session->log()->contains(QStringLiteral("connection lost: closed by")),
			QStringLiteral("phone, reconnect: the link dropped, the pill says \"%1\" and the drawer why (\"%2\"), the Log "
					"\"connection lost: ...\"; connected again by itself (%3 links; up %4, lost %5, back %6)").arg(pill, why).arg(links)
					.arg(up).arg(lost).arg(back));
	QObject::disconnect(watch);
	if (session) session->disconnectLink();
}

/* tests: evre_fake_fast on a port of its own (EVRE_FAKE_FAST_PORT; Docker holds 1221-1320 on the owner's PC) */
const quint16 FAKE_FAST_PORT = quint16(qEnvironmentVariableIsSet("EVRE_FAKE_FAST_PORT")
		? qEnvironmentVariableIntValue("EVRE_FAKE_FAST_PORT") : 1213);

/* a refused token closes the link: one try, no more by itself, the drawer says what to do */
void checkTokenStops() {
	OnThread<RefusingDevice> device;
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) {
		session->setAutoReconnect(true);
		session->connectTcp(QStringLiteral("127.0.0.1"), device.stand->port, QStringLiteral("not-the-token"));
	}
	QTest::qWait(3000); /* at least five tries twice a second, were they made */
	const int tries = device.stand->connections;
	const QString said = phone.text("linkText");
	check(session && tries == 1 && session->state() == PhoneSession::Closed && !session->wantConnected()
					&& said == QLatin1String("token refused: type the right token, then Connect")
					&& session->log()->contains(QStringLiteral("not reconnecting: token refused"))
					&& phone.text("connectButton") == QLatin1String("Connect"),
			QStringLiteral("phone, a wrong token: the device refuses it and closes the link; one try in 3 s (%1), not "
					"reconnected by itself, the drawer says \"%2\", Connect offered").arg(tries).arg(said));
}

/* a map with the USB IDs of a device plugged in, written to `folder` */
QString mapWithUsb(const QString &folder) {
	QFile in(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	if (!in.open(QIODevice::ReadOnly)) return QString();
	QByteArray text = in.readAll();
	text.replace("\"slave\": 1,", "\"slave\": 1,\n  \"usb\": { \"vid\": \"0x0483\", \"pid\": \"0x5740\" },");
	const QString file = folder + QStringLiteral("/example_usb.json");
	QFile out(file);
	if (!out.open(QIODevice::WriteOnly) || out.write(text) != text.size()) return QString();
	return file;
}

/* the drawer's USB list: the bridge's devices, the map's own named by it; one unplugged leaves the list while open */
void checkUsbPorts() {
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QStringLiteral("STM32 Virtual ComPort") },
		{ QStringLiteral("/dev/bus/usb/001/003"), 0x1a86, 0x7523, QStringLiteral("USB Serial") } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	QTemporaryDir folder;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		const QString file = mapWithUsb(folder.path());
		const bool loaded = session && !file.isEmpty() && session->loadMap(file);
		phone.openDrawer();
		const QString first = session ? session->ports()->data(session->ports()->index(0), PortList::LabelRole).toString() : QString();
		const QString second = session ? session->ports()->data(session->ports()->index(1), PortList::LabelRole).toString() : QString();
		const QList<QQuickItem *> rows = visibleNamed(phone.item("usbPanel"), QStringLiteral("portRow"));
		QStringList texts;
		for (QQuickItem *row : rows)
			for (const char *part : { "deviceName", "deviceDetail" })
				texts << within(row, QLatin1String(part))->property("text").toString();
		const bool listed = texts == QStringList({ QStringLiteral("Example device"), QStringLiteral("USB 0483:5740, found by its map"),
											   QStringLiteral("USB Serial"), QStringLiteral("USB 1a86:7523") })
				&& phone.item("noPorts") && !phone.item("noPorts")->isVisible() && phone.item("baudBox")->isVisible();
		bridge.list.removeLast();
		const bool gone = session && QTest::qWaitFor([&] { return session->ports()->count() == 1; }, 4000);
		const bool rowGone = QTest::qWaitFor([&] {
			return visibleNamed(phone.item("usbPanel"), QStringLiteral("portRow")).size() == 1;
		}, 2000);
		check(loaded && listed && rowGone && first == USB_DEVICE + QStringLiteral(" · Example device · 0483:5740")
						&& second == QStringLiteral("/dev/bus/usb/001/003 · USB Serial · 1a86:7523") && gone,
				QStringLiteral("phone, USB ports: Connect lists the bridge's devices under Plugged in now, the map's own named "
						"by it (%1), their baud rate under them (labels \"%2\", \"%3\"); one unplugged leaves the list while the drawer is open").arg(texts.join(QStringLiteral(" / ")), first, second));
		if (session) session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
}

/* Android's permission dialog: waiting, then refused; no try by itself after a refusal */
void checkUsbPermission() {
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		phone.openDrawer();
		if (session) session->setAutoReconnect(true);
		phone.tap(phone.item("portRow"));
		const bool asked = QTest::qWaitFor([&] { return bridge.opens == 1 && bridge.sink; }, 3000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbAsking(); });
		const bool waiting = waitForState(session, PhoneSession::Waiting, 3000);
		const QString pill = phone.text("linkPillText"), hint = phone.text("linkDetail");
		check(asked && waiting && pill == QStringLiteral("Waiting for permission…") && phone.text("linkText") == pill
						&& hint.contains(USB_DEVICE) && phone.text("connectButton") == QLatin1String("Cancel"),
				QStringLiteral("phone, USB permission: a tap on its row opens the device through the bridge; Android's dialog up, the "
						"pill says \"%1\", the drawer names the device (\"%2\"), Cancel offered (asked %3, button %4)").arg(pill, hint)
						.arg(asked).arg(phone.text("connectButton")));
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbRefused(); });
		const bool closed = waitForState(session, PhoneSession::Closed, 3000);
		const QString why = phone.text("linkText");
		QTest::qWait(2500); /* a try by itself would have come by now */
		check(closed && why == QStringLiteral("permission refused for ") + USB_DEVICE && bridge.opens == 1
						&& !session->wantConnected() && session->log()->contains(QStringLiteral("not reconnecting: permission refused")),
				QStringLiteral("phone, USB refused: the person says no, the drawer says \"%1\", the Log too, and the "
						"permission is not asked again by itself (%2 opens)").arg(why).arg(bridge.opens.load()));
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
}

/* the board unplugged while connected: said, and tried again by itself */
void checkUsbGone() {
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (session) {
			session->setAutoReconnect(true);
			session->connectUsb(USB_DEVICE, 115200);
		}
		(void) QTest::qWaitFor([&] { return bridge.opens == 1 && bridge.sink; }, 3000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		const bool up = waitForState(session, PhoneSession::Connected, 3000);
		const QString link = phone.text("linkText");
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbGone(); });
		const bool lost = waitForState(session, PhoneSession::Reconnecting, 3000);
		const QString why = phone.text("linkDetail");
		const bool again = QTest::qWaitFor([&] { return bridge.opens == 2; }, 3000);
		check(up && link == QStringLiteral("Connected: %1 @ 115200").arg(USB_DEVICE) && lost
						&& why == USB_DEVICE + QStringLiteral(" is gone: unplugged or reset?") && again
						&& session->log()->contains(QStringLiteral("connection lost: ") + why),
				QStringLiteral("phone, USB gone: connected (\"%1\"), the board unplugged: the drawer says \"%2\", the Log "
						"\"connection lost: ...\", and the device is opened again by itself").arg(link, why));
		if (session) session->disconnectLink();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
}

/* the Log screen: the session's lines, an error in red, Clear */
void checkLogScreen() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) session->loadMap(QStringLiteral("no_such_map.json")); /* an error line */
	phone.tap(phone.item("tabLog"));
	QQuickItem *list = phone.item("logList");
	const int lines = session ? session->log()->count() : 0;
	(void) QTest::qWaitFor([&] { return list && list->property("count").toInt() == lines; }, 2000);
	/* the newest line's text item: the list follows the end */
	QQuickItem *newest = nullptr;
	forEachItem(list, [&](QQuickItem *item) {
		if (item->objectName() == QLatin1String("logText") && item->property("text").toString().startsWith(QLatin1String("map not loaded")))
			newest = item;
	});
	const bool red = newest && newest->isVisible() && near(newest->property("color").value<QColor>(), themeColor(&ThemeColors::bad), 2);
	/* the levels' chips count the lines: "Info 1, Warnings 0, Errors 1" */
	int counted = 0;
	for (const char *chipName : { "logLevel0", "logLevel1", "logLevel2" })
		if (const QObject *levelChip = phone.object(chipName)) counted += levelChip->property("count").toInt();
	const QString count = QStringLiteral("%1 in the chips").arg(counted);
	const bool mapLine = session && session->log()->contains(QStringLiteral("map loaded: "));
	phone.tap(phone.item("logClear"));
	const bool cleared = session && session->log()->count() == 0 && list && list->property("count").toInt() == 0
			&& phone.item("logEmptyText") && phone.item("logEmptyText")->isVisible();
	check(lines >= 2 && mapLine && red && counted == lines && cleared,
			QStringLiteral("phone, Log screen: the session's lines (%1: the map loaded, a map that did not), an error in "
					"red, \"%2\"; Clear empties it and says nothing is there yet").arg(lines).arg(count));
}

/* ---- the Registers screen (B.2): the rows over TCP against the fake device */

/* an item under `root` by its objectName (a row's own: every row has a "regValue") */
QQuickItem *within(QQuickItem *root, const QString &name) {
	QQuickItem *found = nullptr;
	forEachItem(root, [&](QQuickItem *item) {
		if (!found && item->objectName() == name) found = item;
	});
	return found;
}

/* the Registers' list scrolled until the row is whole in its view (a window cut by a low screen shows fewer rows) */
void revealRow(const Phone &phone, const QQuickItem *row) {
	QQuickItem *list = phone.item("registerList");
	if (!list || !row) return;
	const double under = row->mapToItem(list, QPointF(0, row->height())).y() - list->height();
	if (under <= 0) return;
	list->setProperty("contentY", list->property("contentY").toDouble() + under + 4);
	phone.settle(600);
}

/* a register's row, by its name: created only while it is in the list's view (search for it first). The list's own
 * item for its index (ListView.itemAtIndex): a row the list keeps aside for reuse keeps the name it last had and its
 * place, and a tap there met nothing */
QQuickItem *regRow(const Phone &phone, const QString &reg) {
	QQuickItem *list = phone.item("registerList");
	PhoneSession *session = phone.session();
	if (!list || !session) return nullptr;
	const QVector<RegisterModel::Row> &rows = session->registers()->rows();
	int source = -1;
	for (int i = 0; i < rows.size() && source < 0; ++i)
		if (rows[i].def.name == reg) source = i;
	const int index = session->registerList()->rowOf(source);
	QQuickItem *item = nullptr;
	if (index >= 0) QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, item), Q_ARG(int, index));
	return item && item->objectName() == QStringLiteral("row_") + reg ? item : nullptr;
}

QString rowText(const Phone &phone, const QString &reg, const char *part) {
	QQuickItem *found = within(regRow(phone, reg), QLatin1String(part));
	return found ? found->property("text").toString() : QString();
}

/* the register's row in RegisterModel, by its name */
int modelRow(PhoneSession *session, const QString &reg) {
	if (!session) return -1;
	const QVector<RegisterModel::Row> &rows = session->registers()->rows();
	for (int i = 0; i < rows.size(); ++i)
		if (rows[i].def.name == reg) return i;
	return -1;
}

QString modelValue(PhoneSession *session, const QString &reg) {
	const int row = modelRow(session, reg);
	if (row < 0) return QString();
	return session->registers()->data(session->registers()->index(row, RegisterModel::ColValue), Qt::DisplayRole).toString();
}

/* connected to the fake device (or `port`), polling every 100 ms, its values in the table; the session or null */
PhoneSession *connectFake(const Phone &phone, quint16 port = FAKE_DEVICE_PORT) {
	PhoneSession *session = phone.session();
	if (!session) return nullptr;
	session->setAutoReconnect(true);
	session->setPolling(true);
	session->setIntervalMs(100);
	session->connectTcp(QStringLiteral("127.0.0.1"), port, QString());
	if (!waitForState(session, PhoneSession::Connected)) return session;
	(void) QTest::qWaitFor([&] {
		const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
		return row >= 0 && session->registers()->rows()[row].valid;
	}, 4000);
	return session;
}

/* the search field given a text, as typing would; a frame or two for the list */
void search(const Phone &phone, const QString &text) {
	phone.type("registerSearch", text);
	phone.settle(250);
}

bool sheetOpen(const Phone &phone) {
	const QObject *sheet = phone.object("registerSheet");
	return sheet && sheet->property("opened").toBool();
}

/* an item's place in the window once it holds still: a list laid out again after a search, or a sheet that grew,
 * moves its items at the next frame's polish, and a tap at the old place met nothing (a hidden desktop draws a frame
 * in 200 ms) */
void waitStill(const Phone &phone, const std::function<QQuickItem *()> &find) {
	QPointF last(-1e9, -1e9);
	QElapsedTimer since;
	since.start();
	(void) QTest::qWaitFor([&] {
		const QQuickItem *item = find();
		const QPointF now = item ? item->mapToScene(QPointF(0, 0)) : QPointF(-1e9, -1e9);
		if (!item || now != last) since.restart();
		last = now;
		return item && since.elapsed() >= 300;
	}, 4000);
	(void) phone;
}

/* a register's sheet, by a tap on its row (once the list shows it after the search, held still), and its content
 * held still in turn */
void openSheet(const Phone &phone, const QString &reg) {
	search(phone, reg);
	waitStill(phone, [&] { return regRow(phone, reg); });
	phone.tap(regRow(phone, reg));
	(void) QTest::qWaitFor([&] { return sheetOpen(phone); }, 3000);
	waitStill(phone, [&] { return phone.item("sheetCopy"); });
	phone.settle();
}

void closeSheet(const Phone &phone) {
	if (QObject *sheet = phone.object("registerSheet")) QMetaObject::invokeMethod(sheet, "close");
	(void) QTest::qWaitFor([&] { return !phone.object("registerSheet")->property("visible").toBool(); }, 3000);
	phone.settle();
}

/* a point of an item, in the window's logical pixels */
QPointF at(const QQuickItem *item, double x, double y) { return item ? item->mapToScene(QPointF(x, y)) : QPointF(-1, -1); }

/* how far two colours are apart, channel by channel */
int distance(const QColor &a, const QColor &b) {
	return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
}

void checkRegisterRows() {
	DeviceMap map;
	QString error;
	map.load(phone::mapsFolder() + QStringLiteral("/example_device.json"), error);
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	RegisterList *list = session ? session->registerList() : nullptr;
	QStringList names, mapNames, groups;
	for (const RegDef &def : map.regs) mapNames << def.name;
	bool together = true;
	for (int i = 0; list && i < list->rowCount(); ++i) {
		names << list->data(list->index(i), RegisterList::NameRole).toString();
		const QString group = list->data(list->index(i), RegisterList::GroupRole).toString();
		if (groups.isEmpty() || groups.constLast() != group) {
			together = together && !groups.contains(group);
			groups << group;
		}
	}
	QStringList sortedNames = names, sortedMap = mapNames;
	sortedNames.sort();
	sortedMap.sort();
	/* the first section's header and row drawn: the map's first group and register */
	QQuickItem *view = phone.item("registerList");
	const QString header = view ? within(view, QStringLiteral("regGroup")) ? within(view, QStringLiteral("regGroup"))->property("text").toString() : QString() : QString();
	/* the address is the sheet's and the search's: no row has it */
	QStringList addresses;
	forEachItem(view, [&](QQuickItem *item) {
		if (item->inherits("QQuickText") && item->isVisible() && item->property("text").toString().startsWith(QLatin1String("0xA0")))
			addresses << item->property("text").toString();
	});
	const bool rowSeen = regRow(phone, map.regs.value(0).name);
	const bool offline = phone.item("registersOffline") && phone.item("registersOffline")->isVisible();
	check(list && list->total() == map.regs.size() && list->count() == map.regs.size() && sortedNames == sortedMap && together
					&& groups.size() == 5 && header == map.regs.value(0).group && rowSeen && addresses.isEmpty()
					&& offline && phone.text("registerCount") == QStringLiteral("registers: %1").arg(map.regs.size()),
			QStringLiteral("phone, Registers: a row per register of the map (%1 of %2), each group's together in sections "
					"(%3), the first header \"%4\", no address in a row %5; not connected, a strip says so with Connect")
					.arg(names.size()).arg(map.regs.size()).arg(groups.join(QStringLiteral(", ")), header, addresses.join(QStringLiteral(", "))));
}

void checkRegisterValues() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	search(phone, QStringLiteral("SUPPLY_V"));
	(void) QTest::qWaitFor([&] { return !rowText(phone, QStringLiteral("SUPPLY_V"), "regValue").startsWith(QStringLiteral("—")); }, 3000);
	const QString value = rowText(phone, QStringLiteral("SUPPLY_V"), "regValue");
	const QString unit = rowText(phone, QStringLiteral("SUPPLY_V"), "regUnit");
	bool number = false;
	value.toDouble(&number);
	/* the fake device's sine moves it: a second later another value, from the table */
	QTest::qWait(1000);
	const QString later = rowText(phone, QStringLiteral("SUPPLY_V"), "regValue");
	const QString inModel = modelValue(session, QStringLiteral("SUPPLY_V"));
	const bool offline = phone.item("registersOffline") && phone.item("registersOffline")->isVisible();
	check(session && session->connected() && number && unit == QLatin1String("V") && later != value
					&& (later == inModel || QTest::qWaitFor([&] {
						   return rowText(phone, QStringLiteral("SUPPLY_V"), "regValue") == modelValue(session, QStringLiteral("SUPPLY_V"));
					   }, 1000))
					&& !offline,
			QStringLiteral("phone, Registers: connected to the fake device, SUPPLY_V's row shows its value with its unit "
					"(\"%1\" \"%2\", then \"%3\"), the table's (RegisterModel's text); the not-connected line gone")
					.arg(value, unit, later));
	if (session) session->disconnectLink();
}

/* a write through the sheet: Write, the answer, the row shows what the device holds (read back) */
void checkRegisterWrite() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	const bool opened = sheetOpen(phone);
	const QString before = phone.text("sheetField");
	const bool startsWithNow = before == modelValue(session, QStringLiteral("FAN_SPEED"));
	const QString wanted = before == QLatin1String("42") ? QStringLiteral("43") : QStringLiteral("42");
	const QString limits = phone.text("sheetLimits");
	phone.type("sheetField", wanted);
	phone.tap(phone.item("sheetApply"));
	const bool answered = QTest::qWaitFor([&] { return phone.text("sheetAnswer") == QLatin1String("FAN_SPEED written"); }, 3000);
	const QQuickItem *answer = phone.item("sheetAnswer");
	const bool green = answer && near(answer->property("color").value<QColor>(), themeColor(&ThemeColors::good), 2);
	const bool readBack = QTest::qWaitFor([&] {
		return modelValue(session, QStringLiteral("FAN_SPEED")) == wanted && rowText(phone, QStringLiteral("FAN_SPEED"), "regValue") == wanted
				&& phone.text("sheetValue") == wanted && phone.text("sheetValueUnit") == QLatin1String("%")
				&& phone.item("sheetReadBack") && phone.item("sheetReadBack")->isVisible()
				&& phone.text("sheetReadBack") == QStringLiteral("Read back: %1 %").arg(wanted);
	}, 3000);
	check(opened && startsWithNow && limits == QStringLiteral("The map's limits: from 0 to 100 %")
					&& answered && green && readBack
					&& session->log()->contains(QStringLiteral("written: FAN_SPEED = %1").arg(wanted)),
			QStringLiteral("phone, write: a tap on FAN_SPEED's row opens its sheet (the field starts with the value now \"%1\", "
					"\"%2\"); %3 typed, Write: \"%4\" in green, then \"%5\"; the row and the sheet's value show %3 read back "
					"from the device, the Log \"written: ...\"")
					.arg(before, limits, wanted, phone.text("sheetAnswer"), phone.text("sheetReadBack")));
	if (session) session->disconnectLink();
}

/* past the map's maximum: asked first, nothing written until Write anyway */
void checkRegisterLimit() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	const QString before = modelValue(session, QStringLiteral("FAN_SPEED"));
	phone.type("sheetField", QStringLiteral("150"));
	phone.tap(phone.item("sheetApply"));
	const QQuickItem *question = phone.item("sheetQuestion");
	const bool asked = question && question->isVisible();
	const QString text = phone.text("sheetQuestionText");
	QTest::qWait(600);
	const bool notYet = modelValue(session, QStringLiteral("FAN_SPEED")) == before && phone.text("sheetAnswer").isEmpty()
			&& !phone.item("sheetApply")->isEnabled();
	phone.tap(phone.item("sheetCancel"));
	const bool cancelled = question && !question->isVisible() && phone.text("sheetAnswer") == QLatin1String("Not written")
			&& modelValue(session, QStringLiteral("FAN_SPEED")) == before;
	phone.tap(phone.item("sheetApply"));
	phone.tap(phone.item("sheetWriteAnyway"));
	const bool written = QTest::qWaitFor([&] { return modelValue(session, QStringLiteral("FAN_SPEED")) == QLatin1String("150"); }, 3000);
	check(asked && text.startsWith(QStringLiteral("FAN_SPEED = 150 is above the maximum 100 % the map gives it."))
					&& text.endsWith(QStringLiteral("Write it anyway?")) && notYet && cancelled && written,
			QStringLiteral("phone, write past the limits: 150 for FAN_SPEED (0 to 100) asks first (\"%1\"), nothing is written "
					"(still %2); Cancel says \"Not written\"; Write anyway writes it (read back 150)").arg(text, before));
	if (session) session->disconnectLink();
}

/* a register the device does not have: its row in red, a write to it refused with the device's text */
void checkRegisterRefused() {
	QTemporaryDir dir;
	QFile in(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	QString json = in.open(QIODevice::ReadOnly) ? QString::fromUtf8(in.readAll()) : QString();
	const int registers = int(json.indexOf(QLatin1String("\"registers\"")));
	const int open = int(json.indexOf(QLatin1Char('['), registers));
	json.insert(open + 1, QStringLiteral("{ \"name\": \"NOWHERE\", \"addr\": \"0xD0F0\", \"type\": \"u8\", \"access\": \"rw\", "
										  "\"group\": \"Settings\" },"));
	const QString file = dir.filePath(QStringLiteral("nowhere.json"));
	QFile out(file);
	if (out.open(QIODevice::WriteOnly)) out.write(json.toUtf8());
	out.close();

	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	const bool loaded = session && session->loadMap(file);
	session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	search(phone, QStringLiteral("NOWHERE"));
	const bool red = QTest::qWaitFor([&] {
		const QQuickItem *value = within(regRow(phone, QStringLiteral("NOWHERE")), QStringLiteral("regValue"));
		const QQuickItem *error = within(regRow(phone, QStringLiteral("NOWHERE")), QStringLiteral("regError"));
		return value && error && error->isVisible() && near(value->property("color").value<QColor>(), themeColor(&ThemeColors::bad), 2);
	}, 4000);
	const QString shown = rowText(phone, QStringLiteral("NOWHERE"), "regValue");
	const QString why = rowText(phone, QStringLiteral("NOWHERE"), "regError");
	const QQuickItem *redBar = within(regRow(phone, QStringLiteral("NOWHERE")), QStringLiteral("rowErrorBar"));
	const bool barShown = redBar && redBar->isVisible();
	openSheet(phone, QStringLiteral("NOWHERE"));
	phone.type("sheetField", QStringLiteral("1"));
	phone.tap(phone.item("sheetApply"));
	const bool refused = QTest::qWaitFor([&] { return phone.text("sheetAnswer").startsWith(QLatin1String("write refused: NOWHERE = 1")); }, 3000);
	const QString answer = phone.text("sheetAnswer");
	const QQuickItem *answerItem = phone.item("sheetAnswer");
	const bool answerRed = answerItem && near(answerItem->property("color").value<QColor>(), themeColor(&ThemeColors::bad), 2);
	check(loaded && red && barShown && shown == QLatin1String("not available") && !why.isEmpty() && refused && answerRed
					&& answer.contains(QLatin1String("offset out of range"))
					&& session->log()->contains(QStringLiteral("write refused: NOWHERE")),
			QStringLiteral("phone, refused write: a register the device does not have shows \"%1\" in red, a red bar at its row's "
					"start and why (\"%2\"); "
					"a write to it answers \"%3\" in red, the Log the same").arg(shown, why, answer));
	if (session) {
		session->disconnectLink();
		session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
}

/* the map's EVRe Guard keys: the sheet asks as the desktop does. A register the device clamps takes a value past its
 * maximum without a question, one outside a closed set is asked first */
void checkGuardKeys() {
	QTemporaryDir dir;
	QFile in(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	QString json = in.open(QIODevice::ReadOnly) ? QString::fromUtf8(in.readAll()) : QString();
	json.replace(QLatin1String("\"name\": \"FAN_SPEED\","), QLatin1String("\"name\": \"FAN_SPEED\", \"past_limits\": \"clamp\","));
	json.replace(QLatin1String("\"name\": \"LED_MODE\","), QLatin1String("\"name\": \"LED_MODE\", \"closed\": true,"));
	const QString file = dir.filePath(QStringLiteral("guard.json"));
	QFile out(file);
	if (out.open(QIODevice::WriteOnly)) out.write(json.toUtf8());
	out.close();
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	const bool loaded = session && session->loadMap(file);
	const int fan = modelRow(session, QStringLiteral("FAN_SPEED")), led = modelRow(session, QStringLiteral("LED_MODE"));
	const QString clamped = loaded ? session->writeQuestion(fan, QStringLiteral("150")) : QString();
	const QString unlisted = loaded ? session->writeQuestion(led, QStringLiteral("200")) : QString();
	const QString listed = loaded ? session->writeQuestion(led, QStringLiteral("1")) : QString();
	check(loaded && fan >= 0 && led >= 0 && clamped.isEmpty() && listed.isEmpty()
					&& unlisted.startsWith(QLatin1String("LED_MODE = 200 is outside the closed set of values")),
			QStringLiteral("phone, the Guard's keys: 150 for a FAN_SPEED the device clamps is not asked about (\"%1\"); 200 for a "
					"closed LED_MODE is (\"%2\"), a listed value not").arg(clamped, unlisted));
	if (session) session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
}

/* a device with EVRe Guard and no token given: every register refused with 13, said once in the Log with the way out,
 * none marked "not available"; the link stays */
void checkLoginRequired() {
	const QString map = phone::mapsFolder() + QStringLiteral("/example_device.json");
	QProcess fake;
	fake.start(QCoreApplication::applicationDirPath() + QStringLiteral("/evre_fake_fast"),
			{ QString::number(FAKE_FAST_PORT), map, QStringLiteral("a-token"), QStringLiteral("--login-required") });
	const bool started = fake.waitForStarted(3000);
	(void) QTest::qWaitFor([&] {
		QTcpSocket probe;
		probe.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		return probe.waitForConnected(200);
	}, 5000);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (session) {
			session->setPolling(true);
			session->setIntervalMs(100);
			session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT, QString());
		}
		const QString said = QStringLiteral("login required: the device takes no request without a session");
		const int fan = modelRow(session, QStringLiteral("FAN_SPEED"));
		const bool refused = session && fan >= 0 && QTest::qWaitFor([&] {
			return session->registers()->rows()[fan].error == QLatin1String("login required") && session->log()->contains(said);
		}, 5000);
		QTest::qWait(1000); /* many polls, each refused */
		int lines = 0;
		if (session)
			for (int i = 0; i < session->log()->rowCount(); i++)
				for (const int role : session->log()->roleNames().keys())
					if (session->log()->data(session->log()->index(i, 0), role).toString().contains(said)) {
						lines++;
						break;
					}
		check(started && refused && lines == 1 && !session->registers()->rows()[fan].unavailable
						&& session->state() == PhoneSession::Connected,
				QStringLiteral("phone, a device that requires a login, no token given: the registers show \"login required\", none "
						"\"not available\", the Log says it once (%1) with the way out, the link stays").arg(lines));
		if (session) session->disconnectLink();
	}
	fake.kill();
	fake.waitForFinished(3000);
}

/* No link: the sheet says so, no field and no Write, its button the way to Connect. Writes off: its button allows them
 * right there, the sheet still open: the field with the value now and Write come up whole in the view (upright, across, a
 * small phone; Settings' switch is on too, the Log says it), and nothing is written by that tap, nor by a second one
 * that meets Write in its place. The next start has writes off again */
void checkWritesOff() {
	QStringList bad;
	{
		Phone phone(PORTRAIT);
		openSheet(phone, QStringLiteral("SETPOINT"));
		const QString said = phone.text("sheetBlocked"), button = phone.text("sheetConnect");
		if (said != QLatin1String("Not connected: connect in the Connect drawer first.") || button != QLatin1String("Open the Connect drawer")
				|| !phone.item("sheetBlocked")->isVisible() || phone.item("sheetApply")->isVisible() || phone.item("sheetField")->isVisible())
			bad << QStringLiteral("no link: \"%1\", \"%2\"").arg(said, button);
		phone.tap(phone.item("sheetConnect"));
		if (!QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000) || sheetOpen(phone)) bad << QStringLiteral("no link: Connect not opened");
	}
	for (QSize size : { PORTRAIT, LANDSCAPE, QSize(320, 568) }) {
		const QString where = sizeText(size);
		Phone phone(size);
		PhoneSession *session = connectFake(phone);
		if (!session) continue;
		if (session->writesEnabled()) bad << where + QStringLiteral(": writes on at the start");
		openSheet(phone, QStringLiteral("SETPOINT"));
		const QString said = phone.text("sheetBlocked"), button = phone.text("sheetConnect");
		if (said != QLatin1String("Writes are off, so nothing is sent by accident.") || button != QLatin1String("Allow writes")
				|| !phone.item("sheetBlocked")->isVisible() || phone.item("sheetApply")->isVisible() || phone.item("sheetField")->isVisible())
			bad << QStringLiteral("%1: \"%2\", \"%3\"").arg(where, said, button);
		/* the tap, and at once another on Write, without the wait after a tap */
		static QPointingDevice *finger = QTest::createTouchDevice();
		const auto quick = [&](const QQuickItem *on) {
			const QPoint at = on ? on->mapToScene(QPointF(on->width() / 2, on->height() / 2)).toPoint() : QPoint();
			QTest::touchEvent(phone.window, finger).press(0, at, phone.window.data());
			QTest::touchEvent(phone.window, finger).release(0, at, phone.window.data());
		};
		QQuickItem *allow = phone.item("sheetConnect"), *apply = phone.item("sheetApply");
		QQuickItem *flick = phone.item("sheetFlick");
		if (flick) flick->setProperty("contentY", std::max(0.0, flick->property("contentHeight").toDouble() - flick->height()));
		QTest::qWait(50);
		QElapsedTimer since;
		since.start();
		quick(allow);
		QTest::qWait(60);
		quick(apply);
		const bool resting = since.elapsed() < 600; /* RegisterSheet's rested() */
		phone.settle(300);
		const QQuickItem *row = phone.item("sheetWriteRow");
		const QRectF view = sceneRect(phone.item("sheetFlick")), at = sceneRect(row);
		if (!sheetOpen(phone) || !session->writesEnabled() || !row->isVisible() || !apply->isEnabled() || phone.item("sheetBlocked")->isVisible()
				|| phone.text("sheetField").toDouble() != modelValue(session, QStringLiteral("SETPOINT")).toDouble() || phone.text("sheetField").isEmpty())
			bad << QStringLiteral("%1: allowed: the sheet open %2, writes %3, the field \"%4\"").arg(where).arg(sheetOpen(phone))
							.arg(session->writesEnabled()).arg(phone.text("sheetField"));
		if (at.top() < view.top() - 0.5 || at.bottom() > view.bottom() + 0.5)
			bad << QStringLiteral("%1: Write at %2..%3 in the view %4..%5").arg(where).arg(at.top()).arg(at.bottom()).arg(view.top()).arg(view.bottom());
		if (!session->log()->contains(QStringLiteral("writes allowed"))) bad << where + QStringLiteral(": the Log does not say it");
		phone.settle(500);
		/* a machine so slow that the rest was over before the second tap says nothing about it */
		if (resting && session->log()->contains(QStringLiteral("written: SETPOINT"))) bad << where + QStringLiteral(": the second tap wrote");
		phone.tap(apply);
		if (!QTest::qWaitFor([&] { return session->log()->contains(QStringLiteral("written: SETPOINT")); }, 3000))
			bad << where + QStringLiteral(": Write does not write after it");
		closeSheet(phone);
		phone.openSettings();
		if (const QQuickItem *toggle = phone.item("writesSwitch"); !toggle || !toggle->property("checked").toBool())
			bad << where + QStringLiteral(": Settings' switch still off");
		session->disconnectLink();
	}
	check(bad.isEmpty(), QStringLiteral("phone, register sheet with no write: no link, its button opens Connect; writes off, its button "
			"allows them there, the field and Write in view, and that tap, or a second one, writes nothing; off again at the next start %1")
					.arg(bad.join(QStringLiteral(" | "))));
}

/* a change glows (the bar and the tint in the picture) and fades */
void checkRegisterGlow() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	search(phone, QStringLiteral("FAN_SPEED"));
	const QString before = modelValue(session, QStringLiteral("FAN_SPEED"));
	const QString wanted = before == QLatin1String("7") ? QStringLiteral("8") : QStringLiteral("7");
	/* a value glows when it changes after holding still (RegisterModel::GLOW_REST_MS) */
	QTest::qWait(int(RegisterModel::GLOW_REST_MS) + 300);
	const int row = modelRow(session, QStringLiteral("FAN_SPEED"));
	if (session) session->write(row, wanted);
	const bool changed = QTest::qWaitFor([&] { return rowText(phone, QStringLiteral("FAN_SPEED"), "regValue") == wanted; }, 3000);
	QQuickItem *panel = within(regRow(phone, QStringLiteral("FAN_SPEED")), QStringLiteral("rowPanel"));
	/* the bar at the row's start edge, and a spot of the row with nothing on it (its end, near its foot) */
	const QPointF barAt = at(panel, 1.5, panel ? panel->height() / 2 : 0);
	const QPointF tintAt = at(panel, panel ? panel->width() - 6 : 0, panel ? panel->height() - 5 : 0);
	const QImage lit = phone.grab();
	const QColor surface = themeColor(&ThemeColors::surface), accent = themeColor(&ThemeColors::accent);
	const QColor barLit = Phone::pixel(lit, barAt), tintLit = Phone::pixel(lit, tintAt);
	QTest::qWait(int(RegisterModel::GLOW_MS) + 400);
	const QImage plain = phone.grab();
	const QColor barPlain = Phone::pixel(plain, barAt), tintPlain = Phone::pixel(plain, tintAt);
	const QQuickItem *bar = within(regRow(phone, QStringLiteral("FAN_SPEED")), QStringLiteral("rowGlowBar"));
	check(changed && distance(barLit, surface) > 60 && distance(barLit, accent) < distance(barLit, surface)
					&& tintLit.blue() > surface.blue() + 4 && near(barPlain, surface, 8) && near(tintPlain, surface, 4)
					&& bar && bar->opacity() == 0,
			QStringLiteral("phone, glow: FAN_SPEED written after a rest, its row glows in the picture (dpr %1: the bar %2, the "
					"row %3, on %4) and fades within %5 ms (the bar %6, the row %7)")
					.arg(lit.devicePixelRatio()).arg(barLit.name(), tintLit.name(), surface.name()).arg(RegisterModel::GLOW_MS)
					.arg(barPlain.name(), tintPlain.name()));
	if (session) session->disconnectLink();
}

/* polling off: the values are not refreshed, the rows say so and grey them */
void checkRegisterStale() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	search(phone, QStringLiteral("SUPPLY_V"));
	const QQuickItem *stale = within(regRow(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("regStale"));
	const bool freshAtFirst = stale && !stale->isVisible();
	if (session) session->setPolling(false);
	const bool greyed = QTest::qWaitFor([&] {
		const QQuickItem *value = within(regRow(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("regValue"));
		return stale && stale->isVisible() && value && near(value->property("color").value<QColor>(), themeColor(&ThemeColors::muted), 2);
	}, 3000);
	const QString said = rowText(phone, QStringLiteral("SUPPLY_V"), "regStale");
	if (session) session->setPolling(true);
	const bool freshAgain = QTest::qWaitFor([&] { return stale && !stale->isVisible(); }, 3000);
	check(freshAtFirst && greyed && said == QLatin1String("not refreshed") && freshAgain,
			QStringLiteral("phone, stale: Polling off, SUPPLY_V's value greys and its row says \"%1\"; polling again, it is "
					"fresh again").arg(said));
	if (session) session->disconnectLink();
}

void checkRegisterSearch() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	RegisterList *list = session ? session->registerList() : nullptr;
	search(phone, QStringLiteral("fan"));
	const int byName = list ? list->count() : -1;
	const bool fanCard = regRow(phone, QStringLiteral("FAN_SPEED")) && !regRow(phone, QStringLiteral("SUPPLY_V"));
	const QString count = phone.text("registerCount");
	search(phone, QStringLiteral("0xd08"));
	const int byAddr = list ? list->count() : -1;
	search(phone, QStringLiteral("zzz"));
	const bool none = list && list->count() == 0 && phone.item("registersEmptyText") && phone.item("registersEmptyText")->isVisible();
	const QString empty = phone.text("registersEmptyText");
	phone.tap(phone.item("searchClear"));
	const bool all = list && list->count() == list->total() && phone.text("registerSearch").isEmpty();
	check(byName == 1 && fanCard && count == QStringLiteral("registers: 1 of %1").arg(list ? list->total() : 0) && byAddr == 4
					&& none && empty == QLatin1String("No register matches \"zzz\".") && all,
			QStringLiteral("phone, search: \"fan\" keeps FAN_SPEED alone (\"%1\"), \"0xd08\" the 4 at 0xD08x, \"zzz\" none "
					"(\"%2\"); Clear shows them all again").arg(count, empty));
}

/* the sheet's Plot marks it plotted, the chart's limit says why not, Copy */
void checkRegisterPlot() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	RegisterModel *model = session ? session->registers() : nullptr;
	openSheet(phone, QStringLiteral("SUPPLY_V"));
	const bool opened = sheetOpen(phone);
	const QString plotText = phone.text("sheetPlot");
	/* the sheet holds still: its height and both buttons where they were (the owner's next tap hit Copy, not the cross) */
	QObject *sheetObject = phone.object("registerSheet");
	const double heightBefore = sheetObject ? sheetObject->property("height").toDouble() : -1;
	const QRectF plotBefore = sceneRect(phone.item("sheetPlot")), copyBefore = sceneRect(phone.item("sheetCopy"));
	phone.tap(phone.item("sheetPlot"));
	phone.settle(300);
	const double heightAfter = sheetObject ? sheetObject->property("height").toDouble() : -2;
	const bool still = std::fabs(heightAfter - heightBefore) < 0.5 && plotBefore == sceneRect(phone.item("sheetPlot"))
			&& copyBefore == sceneRect(phone.item("sheetCopy"));
	const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
	const bool plotted = model && row >= 0 && model->rows()[row].plot;
	const QString plotDone = phone.text("sheetDone");
	const QString offText = phone.text("sheetPlot");
	const QQuickItem *sheetTag = phone.item("sheetPlottedTag");
	const bool sheetMarked = sheetTag && sheetTag->isVisible();
	closeSheet(phone);
	const QQuickItem *mark = within(regRow(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("rowSeriesBar"));
	const bool marked = mark && mark->isVisible();

	/* one line at most: the next is refused with the desktop's words, in the sheet */
	if (model) model->setPlotLimit(1);
	openSheet(phone, QStringLiteral("SUPPLY_I"));
	phone.tap(phone.item("sheetPlot"));
	const int other = modelRow(session, QStringLiteral("SUPPLY_I"));
	const bool refused = model && other >= 0 && !model->rows()[other].plot;
	const QString limitDone = phone.text("sheetDone");
	const QQuickItem *done = phone.item("sheetDone");
	const bool doneShown = done && done->isVisible() && near(done->property("color").value<QColor>(), themeColor(&ThemeColors::warn), 2);

	/* Copy: the name, the value and the unit on the clipboard */
	phone.tap(phone.item("sheetCopy"));
	const QString copied = QGuiApplication::clipboard() ? QGuiApplication::clipboard()->text() : QString();
	const QString copyDone = phone.text("sheetDone");
	closeSheet(phone);
	check(opened && plotText == QLatin1String("Plot") && plotted && sheetMarked && offText == QLatin1String("Take off the chart")
					&& marked && plotDone == QLatin1String("SUPPLY_V on the chart") && refused && doneShown && still
					&& limitDone == QLatin1String("At most 1 registers on the chart at 10 samples a second: take one off first"),
			QStringLiteral("phone, Plot: a row's sheet has Plot; it marks SUPPLY_V plotted (\"%1\", the button now \"%2\", \"on "
					"the chart\" on the sheet, a bar at the row's start), the sheet as high as before (%4 -> %5) and its buttons where "
					"they were; with a limit of one line the next is refused in the sheet: \"%3\"")
					.arg(plotDone, offText, limitDone).arg(heightBefore).arg(heightAfter));
	check(copied == QStringLiteral("SUPPLY_I = %1 A").arg(modelValue(session, QStringLiteral("SUPPLY_I")))
					&& copyDone == QStringLiteral("Copied: ") + copied,
			QStringLiteral("phone, Copy: the sheet's Copy puts \"%1\" on the clipboard and says so").arg(copied));
}

/* no symbol characters a phone's font may not have: the menu's bars, the rows' and the pill's chevrons are drawn */
void checkDrawnSymbols() {
	Phone phone(PORTRAIT);
	static const QString symbols = QStringLiteral("☰⋯▾▸▴▲▼◀▶›‹✎✕");
	QStringList found;
	forEachItem(topItem(phone.window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickText")) return;
		const QString text = item->property("text").toString();
		for (const QChar c : symbols)
			if (text.contains(c)) found << text;
	});
	/* Settings: two sliders of drawn strokes, its name for a screen reader alone */
	int strokes = 0;
	forEachItem(phone.item("settingsButton"), [&](QQuickItem *item) {
		strokes += item->isVisible() && item->objectName() == QLatin1String("iconStroke");
	});
	const QQuickItem *chevron = within(groupHeader(phone, QStringLiteral("Protocol")), QStringLiteral("groupChevron"));
	const QQuickItem *pillChevron = phone.item("linkPillChevron");
	const bool drawn = chevron && chevron->isVisible() && chevron->property("kind").toString() == QLatin1String("down")
			&& pillChevron && pillChevron->isVisible() && pillChevron->property("kind").toString() == QLatin1String("down");
	const QString label = phone.item("settingsButton") ? phone.item("settingsButton")->property("text").toString() : QStringLiteral("?");
	check(found.isEmpty() && strokes == 4 && drawn && label.isEmpty(),
			QStringLiteral("phone, symbols: Settings' sliders, a group's chevron and the link line's are drawn (%1 strokes, "
					"chevrons %2), no Text holds a symbol a phone's font may lack (\"☰\" showed as a box on a Samsung phone) %3")
					.arg(strokes).arg(drawn).arg(found.join(QStringLiteral(" | "))));
}

/* A stand-in between the phone and the fake device that drops the first DEVICE_ID request of each link, as a board still
 * booting when the link comes back answers nothing. On a thread of its own. */
class SleepyProxy : public QObject {
public:
	std::atomic<int> connections{ 0 }, dropped{ 0 }, asked{ 0 };
	std::atomic<quint16> port{ 0 };

	void start() {
		auto *server = new QTcpServer(this);
		QObject::connect(server, &QTcpServer::newConnection, this, [this, server] {
			while (QTcpSocket *client = server->nextPendingConnection()) {
				connections++;
				auto *device = new QTcpSocket(client);
				device->connectToHost(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT);
				auto parser = std::make_shared<evre::Parser>();
				auto first = std::make_shared<bool>(true);
				QObject::connect(client, &QTcpSocket::readyRead, device, [this, client, device, parser, first] {
					parser->feed(client->readAll());
					evre::Frame frame;
					while (parser->next(frame)) {
						const bool deviceId = frame.fn == evre::READ && frame.addr == 0xA000 && frame.cnt == 4;
						if (deviceId) asked++;
						if (deviceId && *first) {
							*first = false;
							dropped++;
							continue;
						}
						device->write(evre::build(frame.slave, frame.fn, frame.addr, frame.cnt, frame.data));
					}
				});
				QObject::connect(device, &QTcpSocket::readyRead, client, [client, device] { client->write(device->readAll()); });
				QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
			}
		});
		if (server->listen(QHostAddress::LocalHost)) port = server->serverPort();
	}
};

/* DEVICE_ID unanswered after a (re)connect: read again by itself, "reading the device ID…" meanwhile */
void checkDeviceIdRetry() {
	OnThread<SleepyProxy> proxy;
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	QStringList texts;
	if (session) {
		QObject::connect(session, &PhoneSession::deviceChanged, session, [&] { texts << session->deviceText(); });
		session->setAutoReconnect(true);
		session->connectTcp(QStringLiteral("127.0.0.1"), proxy.stand->port, QString());
	}
	QElapsedTimer clock;
	clock.start();
	const bool up = waitForState(session, PhoneSession::Connected);
	const bool read = session && QTest::qWaitFor([&] { return session->deviceId() == 0x1001; }, 5000);
	const qint64 ms = clock.elapsed();
	const QString shown = phone.text("deviceText");
	check(up && read && ms < 4000 && proxy.stand->dropped == 1 && proxy.stand->asked >= 2 && proxy.stand->connections == 1
					&& texts.contains(QStringLiteral("reading the device ID…")) && shown.startsWith(QLatin1String("Device ID 0x1001"))
					&& !session->log()->contains(QStringLiteral("DEVICE_ID not read")),
			QStringLiteral("phone, DEVICE_ID again: the first request after the connect gets no answer (a board still booting); "
					"\"reading the device ID…\", then read again by itself: \"%1\" after %2 ms, one link, no failure in the Log "
					"(asked %3 times; %4)").arg(shown).arg(ms).arg(proxy.stand->asked.load()).arg(texts.join(QStringLiteral(" > "))));
	if (session) session->disconnectLink();
}

/* the Registers screen at 412 px in both languages, connected, and its write sheet with a question: every text inside
 * its parent and not cut; Arabic mirrored but the value, its unit and the address left to right */
void checkRegisterTexts() {
	QStringList bad, latin, mirror;
	int seen = 0;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		{
			Phone phone(PORTRAIT);
			PhoneSession *session = connectFake(phone);
			if (session) session->setWritesEnabled(true);
			phone.settle(600);
			for (const QString &text : textsOutside(phone.window, seen)) bad << code + QStringLiteral(" list: ") + text;
			if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			/* a row's parts: the name at the start edge, the value then its unit left to right at the end */
			search(phone, QStringLiteral("SETPOINT"));
			QQuickItem *setpoint = regRow(phone, QStringLiteral("SETPOINT"));
			auto x = [&](const char *part) {
				const QQuickItem *item = within(setpoint, QLatin1String(part));
				return item ? item->mapToScene(QPointF(item->width() / 2, 0)).x() : -1.0;
			};
			const double width = phone.window ? phone.window->width() : 0;
			const double name = x("regName"), value = x("regValue"), unit = x("regUnit");
			const bool rtl = code == QLatin1String("ar");
			/* the map's names (Latin) at the start edge too: their text, not only their item */
			auto align = [&](QQuickItem *in, const char *part) {
				const QQuickItem *item = within(in, QLatin1String(part));
				return item ? item->property("effectiveHorizontalAlignment").toInt() : -1;
			};
			const int start = rtl ? Qt::AlignRight : Qt::AlignLeft;
			const int nameAlign = align(setpoint, "regName"), groupAlign = align(phone.item("registerList"), "regGroup");
			/* the name at the start edge, the value at the end (the left in Arabic) */
			auto left = [&](const char *part) {
				const QQuickItem *item = within(setpoint, QLatin1String(part));
				return item ? item->mapToScene(QPointF(0, 0)).x() : -1.0;
			};
			const bool ok = left("regValue") < left("regUnit")
					&& (rtl ? (name > width / 2 && value < width / 2 && unit < width / 2) : (name < width / 2 && value > width / 2 && unit > value))
					&& nameAlign == start && groupAlign == start;
			if (!ok)
				mirror << QStringLiteral("%1: name %2, value %3, unit %4, aligned %5 %6").arg(code).arg(name).arg(value)
								  .arg(unit).arg(nameAlign).arg(groupAlign);
			openSheet(phone, QStringLiteral("FAN_SPEED"));
			phone.type("sheetField", QStringLiteral("150"));
			phone.tap(phone.item("sheetApply"));
			for (const QString &text : textsOutside(phone.window, seen)) bad << code + QStringLiteral(" sheet: ") + text;
			if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			if (session) session->disconnectLink();
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	latin.removeDuplicates();
	check(bad.isEmpty() && seen > 60, QStringLiteral("phone, Registers texts: at 412 px, connected, in English and Arabic, the "
			"rows and a register's sheet asking first: every Text inside its parent and not cut (%1 seen) %2")
			.arg(seen).arg(bad.join(QStringLiteral(" | "))));
	check(latin.isEmpty() && mirror.isEmpty(), QStringLiteral("phone, Registers in Arabic: every text translated but the "
			"map's names and the values; the row mirrored (its value at the left), the name and the group at the "
			"right, the value and its unit left to right %1 %2").arg(latin.join(QStringLiteral(" | ")), mirror.join(QStringLiteral(" | "))));
}

/* the Registers screen in both themes: the window's background, a row's panel and its name in the picture */
void checkRegisterThemes() {
	QStringList seen;
	bool ok = true;
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		const ThemeColors colors = Theme::colorsFor(dark);
		Phone phone(PORTRAIT);
		QQuickItem *panel = within(regRow(phone, QStringLiteral("DEVICE_ID")), QStringLiteral("rowPanel"));
		const QImage image = phone.grab();
		const QColor rowColor = Phone::pixel(image, at(panel, panel ? panel->width() - 6 : 0, panel ? panel->height() - 5 : 0));
		/* the background: behind a section's header, between the groups' panels */
		const QQuickItem *group = within(phone.item("registerList"), QStringLiteral("groupHeader"));
		const QColor bg = Phone::pixel(image, at(group, 4, 4));
		const QQuickItem *name = within(regRow(phone, QStringLiteral("DEVICE_ID")), QStringLiteral("regName"));
		const bool nameColor = name && near(name->property("color").value<QColor>(), colors.text, 2);
		const bool fine = panel && near(rowColor, colors.surface, 4) && near(bg, colors.bg, 4) && nameColor;
		seen << QStringLiteral("%1: row %2, background %3").arg(dark ? "dark" : "light", rowColor.name(), bg.name());
		ok = ok && fine;
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	check(ok, QStringLiteral("phone, Registers themes: the rows on the theme's surface, the sections' headers on its "
			"background, the names in its text colour, dark and light (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* perf: a line a second while the Registers screen shows, none on another screen */
void checkPerfLine() {
	Phone phone(PORTRAIT, false, true);
	auto *meter = phone.window ? phone.window->findChild<P9Meter *>() : nullptr;
	QSignalSpy lines(meter, &P9Meter::logged);
	const bool runner = phone.item("perfRunner") && phone.item("perfRunner")->isVisible();
	(void) QTest::qWaitFor([&] { return lines.count() >= 2; }, 4000);
	const int onRegisters = int(lines.count());
	const QString line = lines.isEmpty() ? QString() : lines.constLast().constFirst().toString();
	phone.tap(phone.item("tabLog"));
	lines.clear();
	QTest::qWait(2300);
	const int onLog = int(lines.count());
	phone.tap(phone.item("tabRegisters"));
	const bool again = QTest::qWaitFor([&] { return lines.count() >= 1; }, 3000);
	static const QRegularExpression shape(QStringLiteral("^fps [0-9.]+, longest [0-9.]+ ms, over 20 ms: [0-9]+$"));
	check(meter && runner && onRegisters >= 2 && shape.match(line).hasMatch() && onLog == 0 && again,
			QStringLiteral("phone, perf: with perf (am start ... --ez perf true) a line a second for logcat (EVRE_PERF) while the "
					"Registers screen shows (\"%1\"), a bar running at its top; none on the Log screen").arg(line));
}

/* ---- B.2b: the keyboard, the drawn icons, the touch targets, Arabic's start edge, the muted texts' contrast */

/* the bottom of an item, in the window's logical pixels */
double bottomOf(const QQuickItem *item) { return item ? item->mapToScene(QPointF(0, item->height())).y() : 1e9; }
double topOf(const QQuickItem *item) { return item ? item->mapToScene(QPointF(0, 0)).y() : -1e9; }

/* a keyboard of `height` stood for (Main.qml's testKeyboardHeight), a frame or two for the sheet and the drawer */
void fakeKeyboard(const Phone &phone, double height) {
	if (phone.window) phone.window->setProperty("testKeyboardHeight", height);
	phone.settle(500);
}

/* the field typed in: focused as a tap on it would */
void focusField(const Phone &phone, const char *name) {
	if (QObject *field = phone.object(name)) QMetaObject::invokeMethod(field, "forceActiveFocus");
	phone.settle(300);
}

/* the owner's bug (B.2 on a Samsung phone): the keyboard over the write sheet's field. The sheet's field and Apply, and
 * the drawer's token field, stay above a keyboard (one stood for: a desktop has none), in portrait and landscape; and
 * the sheet stays inside a window made smaller for the keyboard (Android's adjustResize) */
void checkKeyboard() {
	QStringList seen;
	bool ok = true;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		const double keyboard = size == PORTRAIT ? 330 : 190;
		Phone phone(size);
		PhoneSession *session = connectFake(phone);
		if (session) session->setWritesEnabled(true);
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		focusField(phone, "sheetField");
		fakeKeyboard(phone, keyboard);
		const double top = phone.window ? phone.window->height() - keyboard : 0;
		const double field = bottomOf(phone.item("sheetField")), apply = bottomOf(phone.item("sheetApply"));
		const double fieldTop = topOf(phone.item("sheetField"));
		const bool sheetOk = sheetOpen(phone) && field <= top + 0.5 && apply <= top + 0.5 && fieldTop >= 0;
		fakeKeyboard(phone, 0);
		closeSheet(phone);

		/* the window made smaller for the keyboard, as adjustResize does: the sheet at its new foot */
		const QSize full = phone.window ? phone.window->size() : size;
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		focusField(phone, "sheetField");
		if (phone.window) phone.window->resize(full.width(), int(full.height() - keyboard));
		phone.settle(600);
		const double shortHeight = phone.window ? phone.window->height() : 0;
		const double fieldShort = bottomOf(phone.item("sheetField")), applyShort = bottomOf(phone.item("sheetApply"));
		const bool resizedOk = fieldShort <= shortHeight + 0.5 && applyShort <= shortHeight + 0.5
				&& topOf(phone.item("sheetField")) >= 0;
		closeSheet(phone);
		if (phone.window) phone.window->resize(full);
		phone.settle();
		if (session) session->disconnectLink();

		/* the drawer's token field, the lowest of its fields */
		phone.openDrawer();
		focusField(phone, "tokenField");
		fakeKeyboard(phone, keyboard);
		const double token = bottomOf(phone.item("tokenField")), tokenTop = topOf(phone.item("tokenField"));
		const bool drawerOk = phone.drawerOpen() && token <= top + 0.5 && tokenTop >= 0;
		fakeKeyboard(phone, 0);
		phone.closeDrawer();

		seen << QStringLiteral("%1, keyboard from %2: field %3, Apply %4, token %5; window %6 high: field %7, Apply %8")
						.arg(sizeText(size)).arg(top).arg(field).arg(apply).arg(token).arg(shortHeight).arg(fieldShort).arg(applyShort);
		ok = ok && sheetOk && resizedOk && drawerOk;
	}
	check(ok, QStringLiteral("phone, keyboard: the write sheet's field and Apply and Connect's token field above the soft "
			"keyboard, and the sheet inside a window made smaller for it (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* the search field's clear cross: drawn, 48 dp, shown only with a text; a tap empties the field and shows them all */
void checkSearchClear() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	RegisterList *list = session ? session->registerList() : nullptr;
	QQuickItem *clear = phone.item("searchClear");
	const bool hiddenEmpty = clear && !clear->isVisible();
	search(phone, QStringLiteral("fan"));
	const bool shown = clear && clear->isVisible() && clear->width() >= 48 && clear->height() >= 48;
	int strokes = 0;
	forEachItem(phone.item("clearIcon"), [&](QQuickItem *item) { strokes += item->isVisible() && item->inherits("QQuickRectangle"); });
	const bool magnifier = phone.item("searchIcon") && phone.item("searchIcon")->isVisible();
	const QString label = clear ? clear->property("text").toString() : QStringLiteral("?");
	phone.tap(clear);
	const bool emptied = phone.text("registerSearch").isEmpty() && list && list->count() == list->total() && clear
			&& !clear->isVisible();
	check(hiddenEmpty && shown && strokes == 2 && magnifier && label.isEmpty() && emptied,
			QStringLiteral("phone, search: the magnifier drawn at its start; the clear cross drawn (%1 strokes, no text), 48 dp, "
					"shown only while the field holds a text; a tap empties the field and shows every register").arg(strokes));
}

/* no link, and no device yet: the strip over the foot of the Registers' list says so, its button opens the drawer */
void checkOfflineButton() {
	QSettings().remove(QStringLiteral("phone/recents")); /* what the checks before connected to */
	Phone phone(PORTRAIT);
	QQuickItem *card = phone.item("registersOffline");
	const bool shown = card && card->isVisible() && !phone.text("offlineText").isEmpty();
	/* a slim strip, no longer a card: 56 high (64 in Arabic's longer words at most), over the list's foot, in view */
	const bool slim = card && card->height() <= 72;
	const QRectF strip = sceneRect(card), view = sceneRect(phone.item("registerList"));
	const bool inView = !strip.isEmpty() && strip.top() >= 48 && std::fabs(strip.bottom() - view.bottom()) <= 0.5;
	QQuickItem *button = phone.item("registersConnect");
	const bool target = button && button->height() >= 48;
	phone.tap(button);
	(void) QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
	const bool opened = phone.drawerOpen();
	check(shown && slim && inView && target && opened, QStringLiteral("phone, not connected: the Registers screen says so in a "
			"slim strip over the list's foot (%1 high at %2, the list to %3, \"%4\") and its Connect button (48 dp) opens the "
			"Connect drawer").arg(card ? card->height() : -1).arg(strip.top()).arg(view.bottom()).arg(phone.text("offlineText")));
}

/* the tab bar: an icon drawn over each name (beside it in landscape), no symbol glyph; the chosen tab in the accent on
 * its pill, the others muted */
void checkTabIcons() {
	QStringList bad;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		Phone phone(size);
		phone.tap(phone.item("tabLog"));
		const QImage image = phone.grab();
		const QColor surface = themeColor(&ThemeColors::surface);
		for (const char *name : { "tabRegisters", "tabChart", "tabMonitor", "tabLog" }) {
			QQuickItem *tab = phone.item(name);
			QQuickItem *icon = within(tab, QStringLiteral("tabIcon"));
			QQuickItem *label = within(tab, QStringLiteral("tabName"));
			int strokes = 0;
			forEachItem(icon, [&](QQuickItem *item) { strokes += item->isVisible() && item->inherits("QQuickRectangle"); });
			bool glyph = false;
			forEachItem(tab, [&](QQuickItem *item) {
				if (item->inherits("QQuickText") && item->property("text").toString() != tab->property("text").toString()
						&& !item->property("text").toString().isEmpty())
					glyph = true;
			});
			/* the icon's pixels: some far from the bar's surface */
			int inked = 0;
			if (icon) {
				const QPointF a = icon->mapToScene(QPointF(0, 0));
				for (int y = 0; y < int(icon->height()); ++y)
					for (int x = 0; x < int(icon->width()); ++x)
						inked += distance(Phone::pixel(image, a + QPointF(x + 0.5, y + 0.5)), surface) > 60;
			}
			const bool chosen = QLatin1String(name) == QLatin1String("tabLog");
			const QColor want = themeColor(chosen ? &ThemeColors::accent : &ThemeColors::muted);
			const bool coloured = icon && label && near(icon->property("color").value<QColor>(), want, 2)
					&& near(label->property("color").value<QColor>(), want, 2);
			/* upright in the tab bar, across in the rail: over its name either way */
			const bool placed = icon && label && bottomOf(icon) <= topOf(label) + 1;
			if (!icon || !icon->isVisible() || icon->width() < 20 || strokes < 3 || glyph || inked < 15 || !coloured || !placed)
				bad << QStringLiteral("%1 %2: %3 strokes, %4 inked px%5%6%7").arg(sizeText(size), QLatin1String(name)).arg(strokes)
								.arg(inked).arg(glyph ? ", a glyph" : "").arg(coloured ? "" : ", colour").arg(placed ? "" : ", placed");
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, tab icons: each tab's icon drawn (rectangles, no glyph) over its name, in the "
			"tab bar upright and the rail across; the chosen tab's in the accent, the others muted %1").arg(bad.join(QStringLiteral(" | "))));
}

/* the buttons on the cards, in the write sheet and around them: at least 48 dp high and wide (Material's own) */
void checkTouchTargets() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	QStringList small;
	auto measure = [&](QQuickItem *item, const QString &what) {
		if (!item || !item->isVisible()) {
			small << what + QStringLiteral(" (not shown)");
			return;
		}
		if (item->width() < 47.5 || item->height() < 47.5)
			small << QStringLiteral("%1 %2x%3").arg(what).arg(item->width()).arg(item->height());
	};
	measure(phone.item("linkPill"), QStringLiteral("the link's line"));
	measure(phone.item("recordButton"), QStringLiteral("Record"));
	measure(phone.item("settingsButton"), QStringLiteral("Settings"));
	search(phone, QStringLiteral("SETPOINT"));
	measure(regRow(phone, QStringLiteral("SETPOINT")), QStringLiteral("a row"));
	measure(phone.item("searchClear"), QStringLiteral("clear"));
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	measure(phone.item("sheetApply"), QStringLiteral("Write"));
	measure(phone.item("sheetClose"), QStringLiteral("Close"));
	measure(phone.item("sheetPlot"), QStringLiteral("Plot"));
	measure(phone.item("sheetCopy"), QStringLiteral("Copy"));
	phone.type("sheetField", QStringLiteral("150"));
	phone.tap(phone.item("sheetApply"));
	measure(phone.item("sheetWriteAnyway"), QStringLiteral("Write anyway"));
	measure(phone.item("sheetCancel"), QStringLiteral("Cancel"));
	closeSheet(phone);
	openSheet(phone, QStringLiteral("LED_MODE"));
	measure(phone.item("sheetChoice_2"), QStringLiteral("a choice"));
	closeSheet(phone);
	for (const char *tab : { "tabRegisters", "tabChart", "tabMonitor", "tabLog" }) measure(phone.item(tab), QLatin1String(tab));
	check(small.isEmpty(), QStringLiteral("phone, touch targets: the link's line, Record, Settings, a register's row, search's clear, the "
			"sheet's Write, Close, Plot, Copy, Write anyway, Cancel and an enum's choice, the tabs: each at least 48 x 48 dp %1")
			.arg(small.join(QStringLiteral(" | "))));
	if (session) session->disconnectLink();
}

/* Plot, Pin and Copy in the sheet at their longest words (Take off the chart, Unpin): none cut on any width, in both
 * languages. Without the room Copy, then Pin, is its icon alone, still 48 dp ("Un..." stood there on a 320 dp phone) */
void checkSheetActions() {
	QStringList bad, alone;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(320, 568), QSize(360, 640), QSize(384, 832), QSize(568, 320) }) {
			Phone phone(size);
			PhoneSession *session = connectFake(phone);
			if (!session) continue;
			const int row = modelRow(session, QStringLiteral("FAN_SPEED"));
			session->setPlot(row, true);
			session->setPin(row, true);
			openSheet(phone, QStringLiteral("FAN_SPEED"));
			for (const char *name : { "sheetPlot", "sheetPin", "sheetCopy" }) {
				QQuickItem *button = phone.item(name);
				const QQuickItem *text = within(button, QStringLiteral("actionText"));
				const QString where = code + QLatin1Char(' ') + sizeText(size) + QLatin1Char(' ') + QLatin1String(name);
				if (!button || !text || button->width() < 47.5 || button->height() < 47.5)
					bad << QStringLiteral("%1: %2 wide").arg(where).arg(button ? button->width() : -1);
				else if (!text->isVisible()) alone << where;
				else if (text->property("truncated").toBool())
					bad << QStringLiteral("%1: \"%2\" cut").arg(where, text->property("text").toString());
			}
			session->setPin(row, false);
			session->setPlot(row, false);
			session->disconnectLink();
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	const bool narrow = alone.contains(QStringLiteral("en 320 x 568 sheetPin"));
	check(bad.isEmpty() && narrow, QStringLiteral("phone, register sheet: Take off the chart, Unpin and Copy whole at 320 to 384 dp and across, in "
			"English and Arabic; the icon alone where there is no room (%1) %2").arg(alone.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* an enum register's sheet: its values as a list, one chosen (its row's tick, the only one shown; no radio's circle);
 * a tap chooses another, Apply writes it */
void checkEnumChoices() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	openSheet(phone, QStringLiteral("LED_MODE"));
	const bool list = phone.item("sheetChoices") && phone.item("sheetChoices")->isVisible() && phone.item("sheetField")
			&& !phone.item("sheetField")->isVisible();
	int rows = 0;
	forEachItem(phone.item("sheetChoices"), [&](QQuickItem *item) { rows += item->objectName().startsWith(QLatin1String("sheetChoice_")); });
	const QString before = modelValue(session, QStringLiteral("LED_MODE"));
	const QString wanted = before.startsWith(QLatin1String("blink")) ? QStringLiteral("1") : QStringLiteral("2");
	phone.tap(phone.item(wanted == QLatin1String("2") ? "sheetChoice_2" : "sheetChoice_1"));
	const bool picked = phone.object("registerSheet") && phone.object("registerSheet")->property("chosen").toString() == wanted;
	/* the tick in the chosen row alone, drawn (a PhoneIcon's strokes), and no round radio left */
	QStringList ticks;
	bool radio = false;
	forEachItem(phone.item("sheetChoices"), [&](QQuickItem *item) {
		if (item->objectName().startsWith(QLatin1String("radio"))) radio = true;
		if (item->objectName() != QLatin1String("choiceCheck") || !item->isVisible()) return;
		for (const QQuickItem *up = item; up; up = up->parentItem())
			if (up->objectName().startsWith(QLatin1String("sheetChoice_"))) {
				ticks << up->objectName().mid(12);
				break;
			}
	});
	const bool ticked = ticks == QStringList{ wanted } && !radio;
	phone.tap(phone.item("sheetApply"));
	const bool written = QTest::qWaitFor([&] {
		return session && session->log()->contains(QStringLiteral("written: LED_MODE = %1").arg(wanted));
	}, 3000);
	check(list && rows == 3 && picked && ticked && written, QStringLiteral("phone, enum: LED_MODE's sheet lists its 3 values to "
			"choose from (no field); a tap chooses %1, its row's tick the only one shown, no radio's circle (ticks: %3), Apply "
			"writes it (was \"%2\")").arg(wanted, before, ticks.join(QLatin1Char(','))));
	if (session) session->disconnectLink();
}

/* the visible Texts with room to spare that are not at the start edge (in Arabic: the right), but the values, units and
 * other texts kept left to right on purpose */
QStringList notAtStart(QQuickWindow *window, const QString &where) {
	static const QStringList leftToRight{ QStringLiteral("regValue"), QStringLiteral("regUnit"), QStringLiteral("sheetUnit") };
	QStringList found;
	forEachItem(topItem(window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickText") || !item->isVisible() || leftToRight.contains(item->objectName())) return;
		const QString text = item->property("text").toString();
		if (text.isEmpty() || item->width() <= item->property("contentWidth").toDouble() + 2) return;
		const int align = item->property("effectiveHorizontalAlignment").toInt();
		if (align != Qt::AlignRight && align != Qt::AlignHCenter)
			found << QStringLiteral("%1: \"%2\" (%3)").arg(where, text.left(24), item->objectName());
	});
	return found;
}

void checkArabicStart() {
	language::apply(*qApp, QStringLiteral("ar"));
	QStringList bad;
	{
		Phone phone(PORTRAIT);
		bad << notAtStart(phone.window, QStringLiteral("not connected"));
		PhoneSession *session = connectFake(phone);
		if (session) session->setWritesEnabled(true);
		phone.settle(600);
		bad << notAtStart(phone.window, QStringLiteral("registers"));
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		phone.type("sheetField", QStringLiteral("150"));
		phone.tap(phone.item("sheetApply"));
		bad << notAtStart(phone.window, QStringLiteral("sheet"));
		closeSheet(phone);
		search(phone, QString());
		phone.openDrawer();
		bad << notAtStart(phone.window, QStringLiteral("drawer"));
		phone.closeDrawer();
		phone.openSettings();
		bad << notAtStart(phone.window, QStringLiteral("settings"));
		phone.closeSettings();
		phone.tap(phone.item("tabLog"));
		bad << notAtStart(phone.window, QStringLiteral("log"));
		if (session) session->disconnectLink();
	}
	language::apply(*qApp, QStringLiteral("en"));
	bad.removeDuplicates();
	check(bad.isEmpty(), QStringLiteral("phone, Arabic: every text with room to spare at the start edge (the right), the "
			"map's Latin names too, on the Registers screen, in the sheet, Connect, Settings and the Log; the values and units left "
			"to right %1").arg(bad.join(QStringLiteral(" | "))));
}

/* WCAG's contrast of two colours */
double contrast(const QColor &a, const QColor &b) {
	auto lum = [](const QColor &c) {
		auto ch = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
		return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
	};
	const double x = lum(a), y = lum(b);
	return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

/* the muted texts in view: each one's colour against what is drawn under it (the commonest colour of its box in the
 * picture), and its letters there (pixels far from that); the lowest contrast found, and any under 4.5:1 */
void mutedContrast(const Phone &phone, const QString &where, double &lowest, QStringList &bad, int &seen,
		QQuickItem *layer = nullptr) {
	const QImage image = phone.grab();
	const QColor muted = themeColor(&ThemeColors::muted);
	const QRectF view(0, 0, phone.window->width(), phone.window->height());
	const QQuickItem *strip = phone.item("registersOffline"), *list = phone.item("registerList");
	const QRectF over = strip && strip->isVisible() ? sceneRect(strip) : QRectF(); /* it lies over the list's rows */
	/* with a popup open, only its own texts: the rest lies under its scrim or under it */
	forEachItem(layer ? layer : topItem(phone.window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickText") || !item->isVisible() || item->opacity() < 0.99) return;
		if (item->property("text").toString().isEmpty() || !near(item->property("color").value<QColor>(), muted, 2)) return;
		const QRectF box = item->mapRectToScene(QRectF(0, 0, std::min(item->width(), item->property("contentWidth").toDouble()),
				std::min(item->height(), item->property("contentHeight").toDouble())));
		if (!view.contains(box) || box.width() < 4 || (over.intersects(box) && list->isAncestorOf(item))) return;
		QHash<QRgb, int> counts;
		for (double y = box.top() + 0.5; y < box.bottom(); y += 1)
			for (double x = box.left() + 0.5; x < box.right(); x += 1) counts[Phone::pixel(image, QPointF(x, y)).rgb()]++;
		QRgb under = 0;
		int most = 0;
		for (auto it = counts.constBegin(); it != counts.constEnd(); ++it)
			if (it.value() > most) {
				most = it.value();
				under = it.key();
			}
		int ink = 0;
		for (auto it = counts.constBegin(); it != counts.constEnd(); ++it)
			ink += distance(QColor(it.key()), QColor(under)) > 60 ? it.value() : 0;
		if (ink == 0) return; /* covered: the letters are not in the picture */
		++seen;
		const double ratio = contrast(muted, QColor(under));
		lowest = std::min(lowest, ratio);
		if (ratio < 4.5)
			bad << QStringLiteral("%1: \"%2\" %3 on %4").arg(where, item->property("text").toString().left(20)).arg(ratio, 0, 'f', 2)
							.arg(QColor(under).name());
	});
}

/* Connect's texts on their fills, in the picture: the lit row of a device plugged in now (its name, its IDs muted, on the
 * accent's soft tone) and the Connect button's white on the accent's fill, each at least 4.5:1, dark and light */
void checkConnectContrast() {
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QStringLiteral("STM32 Virtual ComPort") } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	QSettings().remove(QStringLiteral("phone/recents")); /* the button in sight, whatever ran before */
	QStringList seen;
	bool ok = true;
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		const ThemeColors colors = Theme::colorsFor(dark);
		Phone phone(PORTRAIT);
		phone.openDrawer();
		const QImage image = phone.grab();
		QQuickItem *row = phone.item("portRow"), *button = phone.item("connectButton");
		const QColor lit = Phone::pixel(image, at(row, 8, row ? row->height() / 2 : 0));
		const QColor fill = Phone::pixel(image, at(button, 16, button ? button->height() / 2 : 0));
		const auto on = [&](const char *part) {
			const QQuickItem *text = within(row, QLatin1String(part));
			return text ? contrast(text->property("color").value<QColor>(), lit) : 0;
		};
		const double name = on("deviceName"), detail = on("deviceDetail"), white = contrast(Qt::white, fill);
		const bool fine = near(lit, PhoneTheme().accentSoft(), 4) && near(fill, colors.accentFill, 6) && name >= 4.5
				&& detail >= 4.5 && white >= 4.5;
		seen << QStringLiteral("%1: %2 and %3 on %4, white %5 on %6").arg(dark ? "dark" : "light").arg(name, 0, 'f', 2)
						.arg(detail, 0, 'f', 2).arg(lit.name()).arg(white, 0, 'f', 2).arg(fill.name());
		ok = ok && fine;
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	PhoneSession::setUsbBridgeForTests(nullptr);
	check(ok, QStringLiteral("phone, Connect's colours: a device plugged in now on the accent's soft tone, Connect white on "
			"the accent's fill, every text at least 4.5:1 in the picture, dark and light (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* the texts of the Recent rows shown, "name / detail" */
QStringList recentRows(const Phone &phone) {
	QStringList rows;
	for (QQuickItem *row : visibleNamed(phone.item("recentPanel"), QStringLiteral("recentRow")))
		rows << within(row, QStringLiteral("deviceName"))->property("text").toString() + QStringLiteral(" / ")
						+ within(row, QStringLiteral("deviceDetail"))->property("text").toString();
	return rows;
}

/* Recent: a device that answered is there, newest first, five at most, saved; a tap connects with the map it answered
 * under; the cross forgets it; one refused, or where nothing answers, never comes in */
void checkRecents() {
	QStringList bad, first, again;
	QTemporaryDir folder;
	const QString usbMap = mapWithUsb(folder.path());
	QSettings().remove(QStringLiteral("phone/recents"));
	const QString fake = QStringLiteral("Example device / 127.0.0.1, port %1").arg(FAKE_DEVICE_PORT);
	OnThread<DroppingProxy> proxy; /* the fake device at another port */
	const QString other = QStringLiteral("Example device / 127.0.0.1, port %1").arg(proxy.stand->port);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		phone.openDrawer();
		if (!recentRows(phone).isEmpty() || phone.item("recentPanel")->isVisible()) bad << QStringLiteral("shown while empty");
		/* nothing listens there: not a device */
		if (session) {
			session->setAutoReconnect(false);
			session->connectTcp(QStringLiteral("127.0.0.1"), NOBODY_PORT, QString());
			(void) waitForState(session, PhoneSession::Closed, 8000);
			session->setAutoReconnect(true);
		}
		if (session && !session->recents().isEmpty()) bad << QStringLiteral("a refused address kept");
		if (session) {
			session->loadMap(usbMap);
			session->connectTcp(QStringLiteral("127.0.0.1"), proxy.stand->port, QString());
			(void) QTest::qWaitFor([&] { return session->deviceId() >= 0; }, 5000);
			session->disconnectLink();
			session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
			session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT, QString());
			(void) QTest::qWaitFor([&] { return session->deviceId() >= 0; }, 5000);
			if (phone.item("recentPanel")->isVisible()) bad << QStringLiteral("shown over a link");
			session->disconnectLink();
		}
		phone.settle();
		first = recentRows(phone);
		if (first != QStringList({ fake, other })) bad << QStringLiteral("not newest first");
	}
	{
		/* another start: still there; a tap on the second connects to it, under its own map */
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		phone.openDrawer();
		if (recentRows(phone) != first) bad << QStringLiteral("not kept");
		QList<QQuickItem *> rows = visibleNamed(phone.item("recentPanel"), QStringLiteral("recentRow"));
		phone.tap(rows.value(1));
		const bool up = session && QTest::qWaitFor([&] { return session->deviceId() >= 0; }, 5000);
		if (!up || session->port() != proxy.stand->port || session->mapFile() != usbMap)
			bad << QStringLiteral("a tap: up %1, port %2, map %3").arg(up).arg(session ? session->port() : -1)
						   .arg(session ? session->mapFile() : QString());
		(void) QTest::qWaitFor([&] { return phone.drawerClosed(); }, 4000);
		if (session) session->disconnectLink();
		phone.settle();
		phone.openDrawer();
		again = recentRows(phone);
		if (again != QStringList({ other, fake })) bad << QStringLiteral("not moved to the head");
		/* the cross: the row goes, nothing connects */
		rows = visibleNamed(phone.item("recentPanel"), QStringLiteral("recentRow"));
		phone.tap(within(rows.value(0), QStringLiteral("deviceForget")));
		if (recentRows(phone) != QStringList({ fake }) || !session || session->wantConnected())
			bad << QStringLiteral("forgotten: %1").arg(recentRows(phone).join(QStringLiteral(", ")));
		if (session) session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
	/* seven saved by hand (an older or a broken file): five read */
	QJsonArray many;
	for (int i = 0; i < 7; ++i)
		many << QJsonObject{ { QStringLiteral("name"), QStringLiteral("Device %1").arg(i) }, { QStringLiteral("host"), QStringLiteral("10.0.0.1") },
			{ QStringLiteral("port"), 1210 + i } };
	QSettings().setValue(QStringLiteral("phone/recents"), QString::fromUtf8(QJsonDocument(many).toJson(QJsonDocument::Compact)));
	{
		Phone phone(PORTRAIT);
		phone.openDrawer();
		if (recentRows(phone).size() != PhoneSession::RECENTS) bad << QStringLiteral("%1 rows").arg(recentRows(phone).size());
	}
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, Recent: the devices that answered, newest first (%1), five at most, kept for the "
			"next start; a tap connects under the map it answered with, the cross forgets it, an address where nothing "
			"answered is not there %2").arg(first.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Connect closes by itself once a link asked for there is up, its green state seen first: a new address, a recent
 * device and a USB one. It stays when it was opened with the link up, when the try fails (the reason in view), and when a
 * link comes back by itself, after a loss or after a first try that failed */
void checkConnectCloses() {
	QStringList bad, seen;
	QSettings().remove(QStringLiteral("phone/recents"));
	const auto stays = [](const Phone &phone) {
		QTest::qWait(2000);
		return phone.drawerOpen();
	};
	/* its green state, looked for all the while: a slow machine may be past it when the tap's wait ends */
	const Phone *watched = nullptr;
	bool green = false;
	QTimer look;
	QObject::connect(&look, &QTimer::timeout, &look, [&] {
		const QQuickItem *dot = watched ? watched->item("linkDot") : nullptr;
		green = green || (dot && watched->drawerOpen() && watched->session() && watched->session()->connected() && dot->isVisible()
				&& near(dot->property("color").value<QColor>(), themeColor(&ThemeColors::good), 2));
	});
	const auto watchFor = [&](const Phone *phone) {
		watched = phone;
		green = false;
		if (phone) look.start(10);
		else look.stop();
	};
	/* how long the page stood after the link was up: -1, it did not close */
	const auto closes = [&](const Phone &phone, const QString &what) {
		if (!waitForState(phone.session(), PhoneSession::Connected)) {
			watchFor(nullptr);
			bad << what + QStringLiteral(": not connected");
			return;
		}
		QElapsedTimer since;
		since.start();
		const bool closed = QTest::qWaitFor([&] { return phone.drawerClosed(); }, 4000);
		look.stop();
		seen << QStringLiteral("%1 in %2 ms").arg(what).arg(since.elapsed());
		if (!green || !closed || !phone.session()->connected() || !phone.item("screenRegisters")->isVisible())
			bad << QStringLiteral("%1: green seen %2, closed %3").arg(what).arg(green).arg(closed);
		watchFor(nullptr);
		phone.settle();
	};
	{
		OnThread<DroppingProxy> proxy;
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (session) session->setAutoReconnect(true);
		phone.openDrawer();
		phone.type("hostField", QStringLiteral("127.0.0.1"));
		phone.type("portField", QString::number(proxy.stand->port));
		watchFor(&phone);
		phone.tap(phone.item("connectButton"));
		closes(phone, QStringLiteral("a new address"));
		(void) QTest::qWaitFor([&] { return session && session->deviceId() >= 0; }, 3000);
		phone.openDrawer();
		if (!stays(phone)) bad << QStringLiteral("opened with the link up, it closed");
		/* lost and back by itself, the page open */
		proxy.run([](DroppingProxy *stand) { stand->drop(); });
		(void) waitForState(session, PhoneSession::Reconnecting, 3000);
		if (!waitForState(session, PhoneSession::Connected) || !stays(phone)) bad << QStringLiteral("back by itself, it closed");
		if (session) session->disconnectLink();
		phone.settle();
		watchFor(&phone);
		phone.tap(phone.item("recentRow"));
		closes(phone, QStringLiteral("a recent device"));
		if (session) session->disconnectLink();
	}
	{
		/* nothing listens: the reason stays, and with Reconnect by itself a later success is no longer the tap's */
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		for (const bool again : { false, true }) {
			if (session) session->setAutoReconnect(again);
			phone.openDrawer();
			phone.type("hostField", QStringLiteral("127.0.0.1"));
			phone.type("portField", QString::number(NOBODY_PORT));
			phone.tap(phone.item("connectButton"));
			const bool failed = waitForState(session, again ? PhoneSession::Reconnecting : PhoneSession::Closed, 8000);
			const QString why = phone.text(again ? "linkDetail" : "linkText");
			if (!failed || !stays(phone) || !phone.item("linkText")->isVisible() || !why.contains(QLatin1String("refused"), Qt::CaseInsensitive))
				bad << QStringLiteral("a failed try: failed %1, \"%2\"").arg(failed).arg(why);
			if (!again) phone.closeDrawer();
		}
		if (session) {
			/* the same page still open, a try that is not a tap's comes through */
			session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT, QString());
			if (!waitForState(session, PhoneSession::Connected) || !stays(phone)) bad << QStringLiteral("a later try's link closed it");
			session->disconnectLink();
			session->setAutoReconnect(true);
		}
	}
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	{
		Phone phone(PORTRAIT);
		phone.openDrawer();
		phone.tap(phone.item("portRow"));
		(void) QTest::qWaitFor([&] { return bridge.opens == 1 && bridge.sink; }, 3000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbAsking(); });
		(void) waitForState(phone.session(), PhoneSession::Waiting, 3000);
		watchFor(&phone);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		closes(phone, QStringLiteral("a USB device"));
		if (phone.session()) phone.session()->disconnectLink();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, Connect closes by itself once a link asked for there is up, its green state "
			"seen first (%1); it stays when opened with the link up, when the try fails, its reason in view, and when a link "
			"comes back by itself %2").arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* A recent device that wants a token: the token is in no setting; a tap fills the address in, asks for the token by
 * the device's name with the cursor in the field, and connects only once it is typed */
void checkRecentToken() {
	const QString map = phone::mapsFolder() + QStringLiteral("/example_device.json");
	const QString token = QStringLiteral("look-for-me");
	QSettings().remove(QStringLiteral("phone/recents"));
	QProcess fake;
	fake.start(QCoreApplication::applicationDirPath() + QStringLiteral("/evre_fake_fast"),
			{ QString::number(FAKE_FAST_PORT), map, token, QStringLiteral("--login-required") });
	const bool started = fake.waitForStarted(3000);
	(void) QTest::qWaitFor([&] {
		QTcpSocket probe;
		probe.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		return probe.waitForConnected(200);
	}, 5000);
	bool noted = false, secret = true, asked = false, waits = false, up = false;
	QString said;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (session) {
			session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT, token);
			noted = QTest::qWaitFor([&] { return session->recents().size() == 1; }, 5000)
					&& session->recents().constFirst().toMap().value(QStringLiteral("token")).toBool();
			session->disconnectLink();
		}
		const QSettings settings;
		for (const QString &key : settings.allKeys())
			if (settings.value(key).toString().contains(token)) secret = false;
		phone.openDrawer();
		phone.type("hostField", QStringLiteral("elsewhere"));
		phone.type("tokenField", QStringLiteral("old"));
		phone.tap(phone.item("recentRow"));
		phone.settle(300);
		said = phone.text("tokenAsked");
		const QQuickItem *field = phone.item("tokenField");
		asked = phone.item("tokenAsked") && phone.item("tokenAsked")->isVisible() && field && field->hasActiveFocus()
				&& phone.text("tokenField").isEmpty() && phone.text("hostField") == QLatin1String("127.0.0.1")
				&& phone.text("portField") == QString::number(FAKE_FAST_PORT);
		waits = session && !session->wantConnected();
		phone.type("tokenField", token);
		phone.tap(phone.item("connectButton"));
		up = session && QTest::qWaitFor([&] { return session->deviceId() >= 0; }, 5000);
		if (session) {
			session->disconnectLink();
		}
	}
	fake.kill();
	fake.waitForFinished(3000);
	QSettings().remove(QStringLiteral("phone/recents"));
	check(started && noted && secret && asked && waits && up,
			QStringLiteral("phone, Recent with a token: kept as wanting one (%1), the token in no setting (%2); a tap fills "
					"the address in and asks (\"%3\", the cursor in the field %4), nothing connects before it is typed (%5), "
					"then it does (%6)").arg(noted).arg(secret).arg(said).arg(asked).arg(waits).arg(up));
}

/* a USB device in Recent, known by its IDs: named and connected under the bus name it has now, off while it is not
 * plugged in */
void checkRecentUsb() {
	FakeUsbBridge bridge;
	bridge.list = { { QStringLiteral("/dev/bus/usb/001/009"), 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	QSettings().setValue(QStringLiteral("phone/recents"),
			QStringLiteral("[{\"usb\":true,\"name\":\"Example device\",\"vid\":1155,\"pid\":22336,\"baud\":57600}]"));
	QStringList plugged, gone;
	bool connects = false, off = false, forgets = false;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		phone.openDrawer();
		plugged = recentRows(phone);
		phone.tap(phone.item("recentRow"));
		(void) QTest::qWaitFor([&] { return bridge.opens == 1; }, 3000);
		connects = bridge.lastOpened() == QLatin1String("/dev/bus/usb/001/009") && session && session->baud() == 57600;
		if (session) session->disconnectLink();
		bridge.list.clear();
		(void) QTest::qWaitFor([&] { return session && session->ports()->count() == 0; }, 4000);
		phone.settle();
		gone = recentRows(phone);
		const QQuickItem *button = within(phone.item("recentRow"), QStringLiteral("deviceButton"));
		off = button && !button->isEnabled() && session && !session->connectRecent(0);
		phone.tap(phone.item("deviceForget"));
		forgets = session && session->recents().isEmpty() && !phone.item("recentPanel")->isVisible();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
	check(plugged == QStringList({ QStringLiteral("Example device / USB 0483:5740") }) && connects
					&& gone == QStringList({ QStringLiteral("Example device / USB 0483:5740, not plugged in") }) && off && forgets,
			QStringLiteral("phone, Recent over USB: known by its IDs, a tap opens it under its name now at its baud rate (%1, %2); "
					"unplugged the row says so and is off (%3, %4), its cross still forgets it (%5)")
					.arg(plugged.join(QStringLiteral(", "))).arg(connects).arg(gone.join(QStringLiteral(", "))).arg(off).arg(forgets));
}

/* a device as Recent keeps it, the last one connected to */
void leaveRecent(const QJsonObject &device) {
	QSettings().setValue(QStringLiteral("phone/recents"),
			QString::fromUtf8(QJsonDocument(QJsonArray{ device }).toJson(QJsonDocument::Compact)));
}
QJsonObject recentTcp(quint16 port, bool token = false) {
	return { { QStringLiteral("name"), QStringLiteral("Example device") }, { QStringLiteral("host"), QStringLiteral("127.0.0.1") },
		{ QStringLiteral("port"), int(port) }, { QStringLiteral("token"), token } };
}

/* Not connected, the strip has the last device by its name: one tap on Connect takes it up again, under the map open now,
 * and no page opens; Other… opens Connect. One that wants its token opens Connect at the token, a USB board not plugged in
 * at its row, lit; neither tries. A Disconnect still keeps the app from connecting by itself. The strip whole upright,
 * across and on a narrow phone, in both languages */
void checkLastDevice() {
	QStringList bad;
	const auto say = [&](const QString &what) { bad << what; };
	const QString example = phone::mapsFolder() + QStringLiteral("/example_device.json");
	QJsonObject fake = recentTcp(FAKE_DEVICE_PORT);
	fake.insert(QStringLiteral("map"), QString(phone::mapsFolder() + QStringLiteral("/example_fast.json"))); /* the map it had; not the one open */
	leaveRecent(fake);
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { PORTRAIT, QSize(760, 384), QSize(320, 568) }) {
			Phone phone(size);
			const QQuickItem *strip = phone.item("registersOffline"), *other = phone.item("registersOther"), *connect = phone.item("registersConnect");
			const QRectF s = sceneRect(strip), o = sceneRect(other), c = sceneRect(connect), words = sceneRect(phone.item("offlineDevice"));
			const QString where = code + QLatin1Char(' ') + sizeText(size);
			if (phone.text("offlineDevice") != QLatin1String("Example device") || !phone.text("offlineText").contains(QLatin1String("127.0.0.1")))
				say(QStringLiteral("%1: \"%2\", \"%3\"").arg(where, phone.text("offlineDevice"), phone.text("offlineText")));
			if (!strip || !strip->isVisible() || !other || !other->isVisible() || o.height() < 48 || o.width() < 48 || c.height() < 48
					|| !s.contains(o.center()) || o.left() < s.left() || c.left() < s.left() || o.right() > s.right() + 0.5 || c.right() > s.right() + 0.5
					|| o.intersects(c) || o.intersects(words) || words.width() < 60 || s.height() > 80)
				say(QStringLiteral("%1: the strip %2 x %3, the words %4 wide, Other… %5 to %6, Connect %7 to %8").arg(where).arg(s.width())
								.arg(s.height()).arg(words.width()).arg(o.left()).arg(o.right()).arg(c.left()).arg(c.right()));
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		phone.tap(phone.item("registersOther"));
		if (!QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000)) say(QStringLiteral("Other… opens nothing"));
		if (session && session->state() != PhoneSession::Off) say(QStringLiteral("Other… connects"));
		phone.closeDrawer();
		phone.tap(phone.item("registersConnect"));
		if (!waitForState(session, PhoneSession::Connected) || !phone.drawerClosed()) say(QStringLiteral("one tap does not connect"));
		if (session && QFileInfo(session->mapFile()) != QFileInfo(example)) say(QStringLiteral("the map changed to ") + session->mapFile());
		if (session) session->disconnectLink();
		phone.settle(1500);
		if (!session || session->state() != PhoneSession::Off || phone.text("offlineDevice") != QLatin1String("Example device"))
			say(QStringLiteral("after Disconnect: state %1, \"%2\"").arg(session ? session->state() : -1).arg(phone.text("offlineDevice")));
	}
	{
		const bool was = std::exchange(startsAsLeft, true); /* the next start, as left: disconnected by hand */
		QSettings().remove(QStringLiteral("phone/connectAtStart"));
		Phone phone(PORTRAIT);
		phone.settle(800);
		if (!phone.session() || phone.session()->state() != PhoneSession::Off) say(QStringLiteral("connects by itself after a Disconnect"));
		startsAsLeft = was;
	}
	leaveRecent(recentTcp(FAKE_DEVICE_PORT, true));
	{
		Phone phone(PORTRAIT);
		phone.tap(phone.item("registersConnect"));
		const bool open = QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
		phone.settle(200);
		const QQuickItem *asked = phone.item("tokenAsked"), *field = phone.item("tokenField");
		if (!open || !asked || !asked->isVisible() || !field || !field->hasActiveFocus() || phone.session()->state() != PhoneSession::Off)
			say(QStringLiteral("a token wanted: Connect open %1, asked %2, state %3").arg(open).arg(asked && asked->isVisible())
							.arg(int(phone.session()->state())));
	}
	FakeUsbBridge bridge;
	PhoneSession::setUsbBridgeForTests(&bridge);
	QSettings().setValue(QStringLiteral("phone/recents"),
			QStringLiteral("[{\"usb\":true,\"name\":\"Example device\",\"vid\":1155,\"pid\":22336,\"baud\":57600}]"));
	{
		Phone phone(QSize(384, 832));
		const QString said = phone.text("offlineText");
		phone.tap(phone.item("registersConnect"));
		const bool open = QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
		phone.settle(300);
		QQuickItem *row = phone.item("recentRow");
		const QQuickItem *glow = within(row, QStringLiteral("deviceGlow"));
		const QRectF view = sceneRect(phone.item("drawerFlick")), at = sceneRect(row);
		if (!open || bridge.opens != 0 || !row || !glow || glow->opacity() < 0.5 || at.top() < view.top() - 0.5 || at.bottom() > view.bottom() + 0.5
				|| said != QLatin1String("USB 0483:5740, not plugged in"))
			say(QStringLiteral("a board not plugged in: \"%1\", Connect open %2, its row lit %3").arg(said).arg(open).arg(glow ? glow->opacity() : -1));
		phone.closeDrawer();
		bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
		/* the strip looks for it while the app is in front; a screen with no window manager may never say it is */
		if (phone.window) phone.window->requestActivate();
		if (!QTest::qWaitFor([] { return qGuiApp->applicationState() == Qt::ApplicationActive; }, 2000)) {
			std::printf("     (the app is not in front here, state %d: the list of boards read by hand)\n", int(qGuiApp->applicationState()));
			if (phone.session()) phone.session()->refreshPorts();
		}
		if (!QTest::qWaitFor([&] { return phone.text("offlineText") == QStringLiteral("Not connected · USB 0483:5740"); }, 20000)) /* its Timer goes with the frames: slower than the clock without a graphics card */
			say(QStringLiteral("plugged in, the strip says \"%1\"").arg(phone.text("offlineText")));
		phone.tap(phone.item("registersConnect"));
		if (!QTest::qWaitFor([&] { return bridge.opens == 1; }, 3000) || bridge.lastOpened() != USB_DEVICE) say(QStringLiteral("plugged in, not opened"));
		if (PhoneSession *session = phone.session()) session->disconnectLink();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, the last device on the strip: by its name, one tap connects under the map open now, Other… "
			"opens Connect; one that wants its token, or is not plugged in, opens Connect at that place; whole on a narrow phone "
			"and in Arabic %1").arg(bad.join(QStringLiteral(" | "))));
}

/* this run's settings and recordings are its own (phone::useOwnFolder): an ini file in a folder of the run, not the
 * registry's key that two runs at once shared */
void checkOwnSettings() {
	QSettings settings;
	const QString file = settings.fileName();
	const QString folder = QFileInfo(PhoneSession::recordingsFolder()).absolutePath();
	settings.setValue(QStringLiteral("test/own"), 1);
	settings.sync();
	const bool written = QFileInfo::exists(file);
	settings.remove(QStringLiteral("test/own"));
	const bool own = settings.format() == QSettings::IniFormat && file.startsWith(folder)
			&& QDir(QDir::tempPath()).relativeFilePath(folder).startsWith(QLatin1String("..")) == false;
	check(own && written, QStringLiteral("phone, isolation: this run's settings in an ini file of its own folder (%1), its "
			"recordings beside it (%2): two runs at once share nothing").arg(file, PhoneSession::recordingsFolder()));
}

/* ---- B.5: the service, the screen kept on, the orientation, the Help, the back gesture */

/* the system's stand-in: what the session asked of Android's (phone_system.h), noted */
struct FakeSystem : SystemBridge {
	int holds = 0, releases = 0, toBack = 0, buzzes = 0;
	double scale = 1; /* the animator scale it says: 0, Remove animations */
	bool serviceUp = false, screenOn = false;
	QString text;
	QStringList shared; /* "path type" */
	QStringList orientations, statusBars; /* "#181b21 light": the colour and the icons on it */
	void holdService(const QString &, const QString &line) override {
		++holds;
		serviceUp = true;
		text = line;
	}
	void releaseService() override {
		++releases;
		serviceUp = false;
	}
	void keepScreenOn(bool on) override { screenOn = on; }
	void statusBar(const QColor &color, bool darkIcons) override {
		statusBars << color.name() + (darkIcons ? QStringLiteral(" dark") : QStringLiteral(" light"));
	}
	void moveToBack() override { ++toBack; }
	void haptic() override { ++buzzes; }
	bool shareFile(const QString &path, const QString &type) override {
		shared << path + QLatin1Char(' ') + type;
		return QFile::exists(path);
	}
	double animationScale() override { return scale; }
	void requestOrientation(Orientation orientation) override {
		orientations << (orientation == Portrait ? QStringLiteral("portrait")
						: orientation == Landscape ? QStringLiteral("landscape") : QStringLiteral("any"));
	}
};

/* The app opens and connects to the last device by itself: the switch as it comes (on), then off; not after a
 * Disconnect; not with no device yet; a Connect later makes the next start connect again */
void checkConnectAtStart() {
	const AsLeft left;
	QStringList bad;
	const auto connects = [&](const char *what, bool wanted) {
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (!wanted) QTest::qWait(1200);
		const bool up = wanted ? waitForState(session, PhoneSession::Connected) : session && session->state() != PhoneSession::Off;
		if (up != wanted || !phone.drawerClosed())
			bad << QStringLiteral("%1: %2, state %3, Connect closed %4").arg(QLatin1String(what)).arg(up)
						   .arg(session ? session->state() : -1).arg(phone.drawerClosed());
	};
	connects("no device yet", false);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone); /* closed with the link up, not disconnected */
		(void) QTest::qWaitFor([&] { return session && !session->recents().isEmpty(); }, 3000);
	}
	connects("a device connected to", true);
	{
		Phone phone(PORTRAIT);
		(void) waitForState(phone.session(), PhoneSession::Connected);
		phone.openDrawer();
		phone.tap(phone.item("connectButton"));
	}
	connects("after Disconnect", false);
	{
		Phone phone(PORTRAIT);
		connectFake(phone);
		phone.openSettings();
		QQuickItem *toggle = phone.item("connectStartSwitch");
		if (!toggle || !toggle->property("checked").toBool()) bad << QStringLiteral("the switch not on by default");
		phone.tap(toggle);
	}
	connects("the switch off", false);
	QSettings().remove(QStringLiteral("phone/connectAtStart"));
	{
		Phone phone(PORTRAIT);
		(void) waitForState(phone.session(), PhoneSession::Connected);
		if (phone.session()) phone.session()->disconnectLink();
		connectFake(phone);
	}
	connects("Connect after Disconnect", true);
	{
		Phone phone(PORTRAIT);
		if (phone.session()) {
			phone.session()->disconnectLink();
			phone.session()->connectTcp(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT, QString());
			phone.session()->forgetRecent(0);
		}
	}
	connects("the device forgotten", false);
	check(bad.isEmpty(), QStringLiteral("phone, the start: the app opened connects to the last device by itself, a switch in "
			"Settings (on as it comes); not with it off, not after a Disconnect, not with no device or a forgotten one %1")
			.arg(bad.join(QStringLiteral(" | "))));
}

/* The last device is not there at the start: the header says so quietly, one line in the Log however long, no
 * notification, a back closes the app; the page and the screens stay as they are; there, it connects */
void checkStartNotThere() {
	const AsLeft left;
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	/* a port that was free a moment ago: nobody there, then the fake device behind it */
	quint16 port = 0;
	{
		QTcpServer probe;
		if (probe.listen(QHostAddress::LocalHost)) port = probe.serverPort();
	}
	leaveRecent(recentTcp(port));
	QSet<QString> pills;
	int lines = 0, held = -1;
	bool tried = false, backLeft = false, up = false, amber = false, heldThen = false;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		tried = waitForState(session, PhoneSession::Reconnecting, 8000);
		QMetaObject::Connection watch = QObject::connect(session, &PhoneSession::linkChanged, phone.window.data(),
				[&] { pills << phone.text("linkPillText"); });
		pills << phone.text("linkPillText");
		const QObject *dot = phone.object("linkPillDot");
		amber = dot && near(dot->property("color").value<QColor>(), themeColor(&ThemeColors::warn), 2);
		QTest::qWait(5000); /* two tries more */
		QObject::disconnect(watch);
		for (int i = 0; session && i < session->log()->rowCount(); ++i)
			lines += session->log()->data(session->log()->index(i), LogModel::TextRole).toString().startsWith(QLatin1String("not connected:"));
		held = system.holds;
		backLeft = !pressBack(phone) && system.toBack == 0;
		QTcpServer server;
		QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
			while (QTcpSocket *client = server.nextPendingConnection()) {
				auto *device = new QTcpSocket(client);
				device->connectToHost(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT);
				QObject::connect(client, &QTcpSocket::readyRead, device, [client, device] { device->write(client->readAll()); });
				QObject::connect(device, &QTcpSocket::readyRead, client, [client, device] { client->write(device->readAll()); });
			}
		});
		up = server.listen(QHostAddress::LocalHost, port) && waitForState(session, PhoneSession::Connected, 8000)
				&& phone.drawerClosed();
		heldThen = system.serviceUp;
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
	check(tried && pills == QSet<QString>{ QStringLiteral("Not reached, trying again…") } && amber && lines == 1 && held == 0
					&& backLeft && up && heldThen,
			QStringLiteral("phone, the start, the last device not there: the header says \"%1\" in amber and keeps to it "
					"through the tries, one line in the Log (%2), no notification (%3), a back closes the app (%4); there, it "
					"connects by itself (%5), the notification then (%6)")
					.arg(QStringList(pills.begin(), pills.end()).join(QStringLiteral(" / "))).arg(lines)
					.arg(held).arg(backLeft).arg(up).arg(heldThen));
}

/* The last device is a USB one: plugged in at the start it is opened; not, the Registers say what is waited for, quietly,
 * and it is opened when it comes, under its new name; a Connect to another device ends the wait */
void checkStartUsb() {
	const AsLeft left;
	const QJsonObject board{ { QStringLiteral("usb"), true }, { QStringLiteral("name"), QStringLiteral("Example device") },
		{ QStringLiteral("vid"), 0x0483 }, { QStringLiteral("pid"), 0x5740 }, { QStringLiteral("baud"), 921600 } };
	FakeUsbBridge bridge;
	PhoneSession::setUsbBridgeForTests(&bridge);
	QStringList bad;
	QString said;
	leaveRecent(board);
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	{
		Phone phone(PORTRAIT);
		if (!QTest::qWaitFor([&] { return bridge.opens == 1; }, 3000) || bridge.lastOpened() != USB_DEVICE)
			bad << QStringLiteral("plugged in, not opened");
	}
	leaveRecent(board);
	bridge.list.clear();
	bridge.opens = 0;
	const QString later = QStringLiteral("/dev/bus/usb/001/009");
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		QTest::qWait(1500);
		said = phone.text("offlineText");
		if (!session || session->state() != PhoneSession::Off || phone.text("linkPillText") != QLatin1String("Not connected")
				|| !said.contains(QStringLiteral("Example device")) || !phone.drawerClosed() || bridge.opens != 0
				|| session->log()->warningCount() + session->log()->errorCount() > 0)
			bad << QStringLiteral("waiting: state %1, \"%2\"").arg(session ? session->state() : -1).arg(said);
		bridge.list = { { later, 0x0483, 0x5740, QString() } };
		if (!QTest::qWaitFor([&] { return bridge.opens == 1; }, 3000) || bridge.lastOpened() != later || session->baud() != 921600)
			bad << QStringLiteral("plugged in later, not opened (%1)").arg(bridge.lastOpened());
		(void) QTest::qWaitFor([&] { return bridge.sink != nullptr; }, 2000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		if (!waitForState(session, PhoneSession::Connected, 3000) || !session->waitingFor().isEmpty()) bad << QStringLiteral("not up");
	}
	leaveRecent(board);
	bridge.list.clear();
	bridge.opens = 0;
	{
		Phone phone(PORTRAIT);
		connectFake(phone);
		bridge.list = { { later, 0x0483, 0x5740, QString() } };
		QTest::qWait(1500);
		if (bridge.opens != 0 || !phone.session()->connected()) bad << QStringLiteral("opened over another link");
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	check(bad.isEmpty(), QStringLiteral("phone, the start, a USB device last: opened when it is plugged in; else waited for "
			"quietly (\"%1\"), opened when it comes, under its new name and its baud rate; not over another link %2")
			.arg(said, bad.join(QStringLiteral(" | "))));
}

/* a vault in memory (TokenVault), so a check sees what is kept and nothing goes to this account's own */
struct MemoryVault : TokenVault {
	QHash<QString, QString> kept;
	bool put(const QString &place, const QString &token) override {
		kept.insert(place, token);
		return true;
	}
	QString get(const QString &place) override { return kept.value(place); }
	bool has(const QString &place) override { return kept.contains(place); }
	void drop(const QString &place) override { kept.remove(place); }
};

/* Remember beside the token: kept once the device took it, in no setting; the app opened again connects by itself with it, no
 * page and no field; unticked, or the device taken off Recent, it is forgotten; a device that refuses it has it dropped, one
 * that is silent not; not offered where there is no vault */
void checkTokenRemembered() {
	const AsLeft left;
	MemoryVault vault;
	TokenVault::setForTests(&vault);
	QStringList bad;
	const auto want = [&](bool ok, const char *what) { if (!ok) bad << QLatin1String(what); };
	const QString map = phone::mapsFolder() + QStringLiteral("/example_device.json"), token = QStringLiteral("look-for-me");
	const QString place = TokenVault::place(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
	QProcess fake;
	fake.start(QCoreApplication::applicationDirPath() + QStringLiteral("/evre_fake_fast"),
			{ QString::number(FAKE_FAST_PORT), map, token, QStringLiteral("--login-required") });
	want(fake.waitForStarted(3000) && QTest::qWaitFor([&] {
		QTcpSocket probe;
		probe.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		return probe.waitForConnected(200);
	}, 5000), "no device");
	const auto ticked = [](const Phone &phone) { const QQuickItem *box = phone.item("tokenRemember"); return box && box->property("checked").toBool(); };
	const auto typeIn = [&](Phone &phone) {
		phone.openDrawer();
		phone.type("hostField", QStringLiteral("127.0.0.1"));
		phone.type("portField", QString::number(FAKE_FAST_PORT));
		phone.type("tokenField", token);
	};
	const auto up = [](const Phone &phone) { return QTest::qWaitFor([&] { return phone.session() && phone.session()->deviceId() >= 0; }, 6000); };
	{
		Phone phone(PORTRAIT);
		typeIn(phone);
		want(!ticked(phone), "ticked by itself");
		phone.tap(phone.item("connectButton"));
		want(up(phone) && vault.kept.isEmpty(), "kept without the tick");
		if (phone.session()) phone.session()->disconnectLink();
		phone.settle(300);
		typeIn(phone);
		phone.tap(phone.item("tokenRemember"));
		want(ticked(phone), "the tick not set");
		phone.tap(phone.item("connectButton"));
		want(up(phone) && vault.kept.value(place) == token, "not kept");
		const QSettings settings;
		for (const QString &key : settings.allKeys()) want(!settings.value(key).toString().contains(token), "the token in a setting");
		for (int i = 0; phone.session() && i < phone.session()->log()->rowCount(); ++i)
			want(!phone.session()->log()->data(phone.session()->log()->index(i), LogModel::TextRole).toString().contains(token), "the token in the Log");
	} /* closed with the link up */
	{
		Phone phone(PORTRAIT);
		want(up(phone) && phone.drawerClosed(), "the app opened again asks, or does not connect");
		if (phone.session()) phone.session()->disconnectLink();
		phone.settle(300);
		phone.openDrawer();
		want(ticked(phone) && phone.text("tokenHint") == QLatin1String("Saved") && phone.item("tokenHint")->isVisible(), "a token kept not shown");
		phone.tap(phone.item("recentRow"));
		want(up(phone), "a tap on Recent does not connect");
		if (phone.session()) phone.session()->disconnectLink();
		phone.settle(300);
		phone.openDrawer();
		phone.tap(phone.item("tokenRemember"));
		want(vault.kept.isEmpty() && !ticked(phone) && !phone.item("tokenHint")->isVisible(), "unticked, still kept");
		vault.kept.insert(place, token);
		if (phone.session()) phone.session()->forgetRecent(0);
		want(vault.kept.isEmpty(), "off Recent, still kept");
	}
	fake.kill();
	fake.waitForFinished(3000);
	/* refused: dropped, and not tried on and on; switched off: kept */
	for (bool refuses : { true, false }) {
		OnThread<RefusingDevice> device;
		const quint16 port = device.stand->port;
		const QString there = TokenVault::place(QStringLiteral("127.0.0.1"), port);
		if (!refuses) device.run([](RefusingDevice *stand) { delete stand->findChild<QTcpServer *>(); });
		leaveRecent(recentTcp(port, true));
		vault.kept.insert(there, token);
		QSettings().remove(QStringLiteral("phone/disconnected"));
		Phone phone(PORTRAIT);
		QTest::qWait(2500);
		if (refuses) want(!vault.kept.contains(there) && device.stand->connections <= 2, "refused, still kept or tried on");
		else want(vault.kept.contains(there), "the device switched off, its token dropped");
		if (phone.session()) phone.session()->disconnectLink();
		vault.kept.clear();
	}
	TokenVault::setForTests(nullptr, true);
	{
		Phone phone(PORTRAIT);
		phone.openDrawer();
		const QQuickItem *box = phone.item("tokenRemember");
		want(!box || !box->isVisible(), "offered with nowhere to keep it");
	}
	TokenVault::setForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, Remember: the token kept once the device took it, in no setting and no Log line; the app opened "
			"again connects with it; unticked, off Recent or refused it is forgotten, with the device switched off not; not offered without a vault %1")
			.arg(bad.join(QStringLiteral(" | "))));
}

/* The last device wants a token: no try; Connect opens on it, its address in the fields, the cursor in the token's */
void checkStartToken() {
	const AsLeft left;
	OnThread<RefusingDevice> device;
	leaveRecent(recentTcp(device.stand->port, true));
	QStringList bad;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		Phone phone(size);
		(void) QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
		phone.settle();
		const QQuickItem *field = phone.item("tokenField"), *note = phone.item("tokenAsked");
		const QRectF view = sceneRect(phone.item("drawerFlick")), at = sceneRect(field);
		if (!phone.drawerOpen() || !field || !field->hasActiveFocus() || !note || !note->isVisible()
				|| !phone.text("tokenAsked").contains(QStringLiteral("Example device"))
				|| phone.text("portField") != QString::number(device.stand->port) || !view.contains(at)
				|| !view.contains(sceneRect(phone.item("connectButton")))
				|| device.stand->connections != 0 || phone.session()->state() != PhoneSession::Off)
			bad << QStringLiteral("%1: open %2, field %3, tries %4, \"%5\"").arg(sizeText(size)).arg(phone.drawerOpen())
						   .arg(field && field->hasActiveFocus()).arg(device.stand->connections.load()).arg(phone.text("tokenAsked"));
		phone.closeDrawer();
		phone.openDrawer();
		if (phone.item("tokenAsked")->isVisible()) bad << QStringLiteral("asked again at the next opening");
	}
	check(bad.isEmpty(), QStringLiteral("phone, the start, a device that wants a token: not tried; Connect opens on it, its "
			"address filled in, the token's field in view with the cursor, upright and across %1").arg(bad.join(QStringLiteral(" | "))));
}

/* The token's hint and what is typed are never both there: on a page made low by the keyboard (its own window smaller) and
 * across, empty the hint whole in the field, typed none, in both languages */
void checkTokenHint() {
	QStringList bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		Phone phone(PORTRAIT);
		phone.openDrawer();
		phone.type("tokenField", QStringLiteral("sixteen letters."));
		QQuickItem *field = phone.item("tokenField"), *hint = phone.item("tokenHint");
		if (field) field->forceActiveFocus();
		for (QSize size : { PORTRAIT, QSize(384, 440), QSize(760, 384) }) {
			phone.window->resize(size);
			phone.settle(300);
			const QString where = code + QLatin1Char(' ') + sizeText(size);
			if (!field || !hint || hint->isVisible() || !field->property("placeholderText").toString().isEmpty()) bad << where + QStringLiteral(": a hint over the text");
			phone.type("tokenField", QString());
			phone.settle(100);
			const bool low = size.height() < 500;
			if (hint && hint->isVisible() != low) bad << where + QStringLiteral(": empty, the hint %1").arg(hint->isVisible());
			if (low && hint && (hint->property("truncated").toBool() || hint->width() > field->width() + 0.5)) bad << where + QStringLiteral(": the hint cut");
			phone.type("tokenField", QStringLiteral("sixteen letters."));
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Connect: the token's hint only in an empty field, also as the keyboard makes the page low %1")
			.arg(bad.join(QStringLiteral(" | "))));
}

/* the lines on the chart as its legend has them: "SUPPLY_V #59a14f, ..." */
QString linesOn(const ChartItem *chart) {
	QStringList lines;
	if (chart)
		for (const ChartLines::Entry &line : chart->legend()->entries()) lines << line.name + QLatin1Char(' ') + line.colour.name();
	return lines.join(QStringLiteral(", "));
}

/* What was open comes back at the next start: the tab, the registers on the chart in their order and colours, the time
 * window, lanes, the turn; at once, without a move. Allow writes starts off. Another map has lines of its own */
void checkLeftOpen() {
	const AsLeft left;
	const OnePlot one(true);
	QString before, after;
	QStringList bad;
	const QString example = phone::mapsFolder() + QStringLiteral("/example_device.json");
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		if (!session || session->tab() != 0) bad << QStringLiteral("the first start not on the Registers");
		ChartItem *chart = showChart(phone);
		for (const char *reg : { "SUPPLY_V", "PRESSURE", "SUPPLY_I", "TEMPERATURE" }) session->setPlot(modelRow(session, QLatin1String(reg)), true);
		session->setPlot(modelRow(session, QStringLiteral("SUPPLY_V")), false); /* the colours no longer count from the first */
		session->setWritesEnabled(true);
		session->setChartLanes(false);
		session->setChartTurned(true);
		chart->setWindowSeconds(27.5);
		before = linesOn(chart);
		/* another map: none of these lines on it, and they are back with their own */
		session->loadMap(phone::mapsFolder() + QStringLiteral("/example_fast.json"));
		if (chart->lineCount() != 0) bad << QStringLiteral("lines on another map: %1").arg(linesOn(chart));
		session->loadMap(example);
		if (linesOn(chart) != before) bad << QStringLiteral("back with the map: %1").arg(linesOn(chart));
	}
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		const ChartItem *chart = phone.window ? phone.window->findChild<ChartItem *>(QStringLiteral("chartItem")) : nullptr;
		after = linesOn(chart);
		const QQuickItem *screen = phone.item("screenChart");
		const QObject *motion = phone.object("tabMotion");
		if (!session || session->tab() != 1 || !screen || !screen->isVisible() || screen->opacity() < 1 || phone.item("screenRegisters")->isVisible()
				|| (motion && motion->property("running").toBool()))
			bad << QStringLiteral("not on the Chart");
		if (!chart || std::fabs(chart->windowSeconds() - 27.5) > 1e-6 || phone.text("windowButton") != QLatin1String("27.5 s"))
			bad << QStringLiteral("window %1").arg(chart ? chart->windowSeconds() : -1);
		if (!session || session->chartLanes() || !chart || chart->lanes() || !session->chartTurned()
				|| session->orientation() != QLatin1String("landscape"))
			bad << QStringLiteral("lanes or the turn");
		if (!session || session->writesEnabled()) bad << QStringLiteral("writes allowed");
		const int row = modelRow(session, QStringLiteral("PRESSURE"));
		const int id = row >= 0 ? int(regKey(session->registers()->rows()[row].def)) : -1;
		if (!waitForState(session, PhoneSession::Connected) || !QTest::qWaitFor([&] {
				return chart && chart->series(id) && chart->series(id)->times.size() > 5; }, 4000))
			bad << QStringLiteral("no samples on a line that came back");
		phone.tap(phone.item("tabRegisters"));
		const QQuickItem *bar = within(regRow(phone, QStringLiteral("PRESSURE")), QStringLiteral("rowSeriesBar"));
		if (!bar || !bar->isVisible() || bar->property("color").value<QColor>() != chart->lineColour(id)) bad << QStringLiteral("the row without its colour");
		for (const char *reg : { "PRESSURE", "SUPPLY_I", "TEMPERATURE" }) session->setPlot(modelRow(session, QLatin1String(reg)), false);
	}
	{
		Phone phone(PORTRAIT);
		const ChartItem *chart = phone.window ? phone.window->findChild<ChartItem *>(QStringLiteral("chartItem")) : nullptr;
		if (!chart || chart->lineCount() != 0 || !phone.item("screenRegisters")->isVisible()) bad << QStringLiteral("taken off, still there");
	}
	QSettings().remove(QStringLiteral("phone/chartTurned"));
	check(!before.isEmpty() && before == after && bad.isEmpty(),
			QStringLiteral("phone, the start: what was open comes back at once: the Chart, its lines in their order and colours "
					"(%1), the window of 27.5 s, one plot, the turn; the samples come on them; writes start off; each map has its "
					"own lines %2").arg(after, bad.join(QStringLiteral(" | "))));
}

/* A fast line that comes back does not switch its stream on in the device: the Chart says it is off, with a button */
void checkLeftFast() {
	const AsLeft left;
	const QString fastMap = phone::mapsFolder() + QStringLiteral("/example_fast.json");
	QProcess fake;
	fake.start(QCoreApplication::applicationDirPath() + QStringLiteral("/evre_fake_fast"), { QString::number(FAKE_FAST_PORT), fastMap });
	(void) fake.waitForStarted(3000);
	(void) QTest::qWaitFor([&] {
		QTcpSocket probe;
		probe.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		return probe.waitForConnected(200);
	}, 5000);
	QTest::qWait(300);
	QString before, after, said;
	qsizetype alone = -1, then = 0;
	bool quiet = false, barShown = false, menuOff = false, gone = false;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		ChartItem *chart = showChart(phone);
		session->loadMap(fastMap);
		session->setFastPlot(0, 1, true);
		session->setFastPlot(0, 0, true);
		quiet = session->fastOff().isEmpty(); /* switched on by hand: no strip */
		before = linesOn(chart);
	}
	leaveRecent(recentTcp(FAKE_FAST_PORT));
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		const ChartItem *chart = phone.window ? phone.window->findChild<ChartItem *>(QStringLiteral("chartItem")) : nullptr;
		after = linesOn(chart);
		(void) waitForState(session, PhoneSession::Connected);
		QTest::qWait(1500);
		alone = session->fastStore(0) ? session->fastStore(0)->size() : -1;
		said = phone.text("fastOffText");
		QQuickItem *button = phone.item("fastOffButton");
		barShown = phone.item("fastOffBar")->isVisible() && button && button->isEnabled() && button->height() >= 47.5;
		menuOff = !session->fastChannels().value(0).toMap().value(QStringLiteral("plotted")).toBool();
		phone.tap(button);
		(void) QTest::qWaitFor([&] { return session->fastStore(0)->size() > 1000; }, 5000);
		then = session->fastStore(0)->size();
		gone = !phone.item("fastOffBar")->isVisible();
		session->setFastPlot(0, 0, false);
		session->setFastPlot(0, 1, false);
		session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
	fake.kill();
	fake.waitForFinished(3000);
	check(quiet && !before.isEmpty() && before == after && alone == 0 && barShown && menuOff && said.contains(QLatin1String("ADC")) && then > 1000 && gone,
			QStringLiteral("phone, the start: fast lines come back (%1) with their stream off in the device (%2 records in 1.5 s); "
					"the Chart says \"%3\", its button switches it on (%4 records) and the strip goes (%5)")
					.arg(after).arg(alone).arg(said).arg(then).arg(gone));
}

/* where the texts of the list's rows in view stand, each named by its register: "SUPPLY_V regName 20,312.5" */
QMap<QString, QPointF> rowPlaces(const Phone &phone) {
	QMap<QString, QPointF> places;
	QQuickItem *list = phone.item("registerList");
	const QRectF view = sceneRect(list);
	forEachItem(list, [&](QQuickItem *item) {
		if (!item->objectName().startsWith(QLatin1String("row_")) || !item->isVisible() || !view.intersects(sceneRect(item))) return;
		const QQuickItem *name = within(item, QStringLiteral("regName")), *value = within(item, QStringLiteral("regValue"));
		if (name) places.insert(item->objectName() + QStringLiteral(" name"), sceneRect(name).topLeft());
		if (value) places.insert(item->objectName() + QStringLiteral(" value"), QPointF(0, sceneRect(value).top()));
	});
	return places;
}
double farthest(const QMap<QString, QPointF> &a, const QMap<QString, QPointF> &b) {
	if (a.keys() != b.keys()) return 1e6;
	double most = 0;
	for (auto it = a.cbegin(); it != a.cend(); ++it) most = std::max(most, (it.value() - b.value(it.key())).manhattanLength());
	return most;
}

/* The link lost for some seconds, the device then back: the last values stay, greyed, no row moves at any moment, also at
 * the list's foot; the header says it, the strip comes over the foot and goes; the values come alive in place. A blink of
 * the link brings no strip. Another device's rows start empty */
void checkLinkLost() {
	QStringList bad, seen;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		for (const bool atFoot : { false, true }) {
			OnThread<DroppingProxy> proxy;
			Phone phone(size);
			PhoneSession *session = connectFake(phone, proxy.stand->port);
			session->setPin(modelRow(session, QStringLiteral("TEMPERATURE")), true);
			const QString where = QStringLiteral("%1 %2").arg(sizeText(size), atFoot ? "at the foot" : "in the middle");
			QObject *list = phone.object("registerList");
			phone.settle(1800);
			if (atFoot) QMetaObject::invokeMethod(list, "positionViewAtEnd");
			else list->setProperty("contentY", list->property("contentY").toDouble() + 137);
			phone.settle(300);
			const QMap<QString, QPointF> places = rowPlaces(phone);
			const QQuickItem *strip = phone.item("registersOffline");
			double moved = 0;
			bool blank = false, stripSoon = false;
			const auto watch = [&](int ms) {
				QElapsedTimer t;
				t.start();
				while (t.elapsed() < ms) {
					QTest::qWait(40);
					moved = std::max(moved, farthest(places, rowPlaces(phone)));
					blank = blank || modelValue(session, QStringLiteral("SUPPLY_V")).startsWith(QStringLiteral("—"));
				}
			};
			/* a blink: back half a second later */
			proxy.run([](DroppingProxy *stand) { stand->drop(); });
			(void) waitForState(session, PhoneSession::Reconnecting, 3000);
			QTest::qWait(200);
			stripSoon = strip->isVisible();
			watch(1800);
			if (stripSoon || strip->isVisible() || session->state() != PhoneSession::Connected) bad << where + QStringLiteral(": a strip for a blink");
			/* away */
			proxy.run([](DroppingProxy *stand) { stand->leave(); });
			(void) waitForState(session, PhoneSession::Reconnecting, 3000);
			watch(3600);
			const QString kept = modelValue(session, QStringLiteral("SUPPLY_V"));
			QQuickItem *tile = pinTile(phone, "TEMPERATURE");
			if (!atFoot && tile && within(tile, QStringLiteral("pinValue"))->property("color").value<QColor>() != themeColor(&ThemeColors::muted))
				bad << where + QStringLiteral(": the tile not greyed");
			int grey = 0, said = 0, rows = 0;
			forEachItem(phone.item("registerList"), [&](QQuickItem *item) {
				/* those in view (a row kept for later use is not told of changes) that have a value */
				if (!item->objectName().startsWith(QLatin1String("row_")) || !item->isVisible()
						|| !sceneRect(phone.item("registerList")).intersects(sceneRect(item))) return;
				const QQuickItem *value = within(item, QStringLiteral("regValue")), *tag = within(item, QStringLiteral("regStale"));
				if (!value || value->property("text").toString().startsWith(QStringLiteral("—"))) return;
				++rows;
				grey += value && near(value->property("color").value<QColor>(), themeColor(&ThemeColors::muted), 2);
				said += tag && tag->isVisible();
			});
			const QRectF over = sceneRect(strip), view = sceneRect(phone.item("registerList"));
			const QString pill = size == PORTRAIT ? phone.text("linkPillText") : phone.text("railLinkText");
			if (grey != rows || rows < 3 || said || kept.isEmpty() || kept.startsWith(QStringLiteral("—")) || pill != QStringLiteral("Reconnecting…")
					|| !strip->isVisible() || std::fabs(over.bottom() - view.bottom()) > 0.5
					|| phone.text("offlineText") != QLatin1String("The last values stay until the link is back."))
				bad << QStringLiteral("%1: greyed %2 of %3, \"not refreshed\" %4, SUPPLY_V %5, the header \"%6\", the strip %7 \"%8\"").arg(where)
							   .arg(grey).arg(rows).arg(said).arg(kept, pill).arg(strip->isVisible()).arg(phone.text("offlineText"));
			if (atFoot) { /* the last row is over the strip, not behind it */
				double last = 0;
				for (const QPointF &at : places) last = std::max(last, at.y());
				if (last + 20 > over.top()) bad << QStringLiteral("%1: the last row at %2 behind the strip from %3").arg(where).arg(last).arg(over.top());
			}
			proxy.run([](DroppingProxy *stand) { stand->come(); });
			const bool back = waitForState(session, PhoneSession::Connected, 6000);
			watch(2500);
			const QQuickItem *value = nullptr;
			forEachItem(phone.item("registerList"), [&](QQuickItem *item) {
				if (item->objectName() == QLatin1String("regValue") && item->isVisible()) value = item;
			});
			if (!back || blank || moved > 0.6 || strip->isVisible() || modelValue(session, QStringLiteral("SUPPLY_V")) == kept || !value
					|| near(value->property("color").value<QColor>(), themeColor(&ThemeColors::muted), 2))
				bad << QStringLiteral("%1: back %2, a value blank %3, the rows moved %4, the strip still there %5").arg(where).arg(back).arg(blank)
							   .arg(moved).arg(strip->isVisible());
			seen << QStringLiteral("%1 %2 dp").arg(where).arg(moved);
			session->setPin(modelRow(session, QStringLiteral("TEMPERATURE")), false);
			/* another address: not the last device's values */
			session->setPolling(false);
			session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT, QString());
			(void) waitForState(session, PhoneSession::Connected);
			phone.settle(300);
			if (!modelValue(session, QStringLiteral("SUPPLY_V")).startsWith(QStringLiteral("—"))) bad << where + QStringLiteral(": another device with the last one's values");
			session->setPolling(true);
			session->disconnectLink();
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, a lost link: the last values stay in their rows, greyed, the header says it, a "
			"strip over the list's foot after 2 s; nothing moves, then or when it is back (%1), the values go on in place %2")
			.arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* A gateway whose device is off: it takes the connection and closes it at once (adb's port forward does), or takes it and
 * stays silent, or it is gone itself and refuses. DroppingProxy's clients, by `mode` */
class Gateway : public QObject {
public:
	/* Cuts: a client is dropped at its first bytes, unanswered; Swallows: its first bytes are lost, the rest passes */
	enum Mode { Pass, Closes, Silent, Refuses, Cuts, Swallows };
	std::atomic<quint16> port{ 0 };
	std::atomic<int> connections{ 0 };

	void start() {
		server_ = new QTcpServer(this);
		QObject::connect(server_, &QTcpServer::newConnection, this, [this] {
			while (QTcpSocket *client = server_->nextPendingConnection()) {
				connections++;
				clients_ << client;
				QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
				if (mode_ == Closes) {
					client->disconnectFromHost();
					continue;
				}
				auto *device = new QTcpSocket(client);
				auto heard = std::make_shared<bool>(false);
				QObject::connect(client, &QTcpSocket::readyRead, device, [this, client, device, heard] {
					const QByteArray bytes = client->readAll();
					if (mode_ == Silent) return;
					if (mode_ == Cuts) return client->abort();
					if (mode_ == Swallows && !std::exchange(*heard, true)) return;
					if (device->state() == QAbstractSocket::UnconnectedState) device->connectToHost(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT);
					device->write(bytes);
				});
				QObject::connect(device, &QTcpSocket::readyRead, client, [client, device] { client->write(device->readAll()); });
			}
		});
		if (server_->listen(QHostAddress::LocalHost)) port = server_->serverPort();
	}
	/* the device switched off or on again behind it; `cut`: the clients' connections end with it */
	void become(Mode mode, bool cut) {
		mode_ = mode;
		if (mode == Refuses) server_->close();
		else if (!server_->isListening()) server_->listen(QHostAddress::LocalHost, port);
		for (const QPointer<QTcpSocket> &client : std::as_const(clients_))
			if (client && cut) client->disconnectFromHost();
		if (cut) clients_.clear();
	}

private:
	Mode mode_ = Pass;
	QTcpServer *server_ = nullptr;
	QList<QPointer<QTcpSocket>> clients_;
};

/* The device gone behind such a gateway, 5 s, in its three ways and for a link that stays open but silent: every value
 * stays with its decoded text, greyed, no row changes its lines; the header never says connected meanwhile, one word all
 * through; the device back, the values go on, the trends (rows, tiles, the sheet's) and the chart's line broken where nothing
 * came, and a recording has no old value as a new one. A first connect to such a device is never green either */
void checkGateway() {
	QStringList bad, seen;
	struct Way {
		const char *name;
		Gateway::Mode mode;
		bool cut;
		QString words;
	};
	const Way ways[] = { { "takes and closes", Gateway::Closes, true, QStringLiteral("Reconnecting…") },
		{ "takes and is silent", Gateway::Silent, true, QStringLiteral("Reconnecting…") },
		{ "refuses", Gateway::Refuses, true, QStringLiteral("Reconnecting…") },
		{ "goes silent", Gateway::Silent, false, QStringLiteral("No answer") } };
	OnThread<Gateway> gate;
	QSettings().setValue(QStringLiteral("phone/pinHintSeen"), true);
	for (const Way &way : ways) {
		const QString name = QLatin1String(way.name);
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone, gate.stand->port);
		const int volt = modelRow(session, QStringLiteral("SUPPLY_V"));
		session->setPin(volt, true);
		session->setPlot(volt, true);
		QTest::qWait(3000);
		const auto texts = [&] { /* every row's value and what it means */
			QStringList list;
			for (int row = 0; row < session->registers()->rows().size(); ++row) {
				const QVariantMap entry = session->registerList()->entry(row);
				list << entry.value(QStringLiteral("value")).toString() + QLatin1Char('|') + entry.value(QStringLiteral("decoded")).toString();
			}
			return list;
		};
		const QMap<QString, QPointF> places = rowPlaces(phone);
		/* a register no poll reads has no value at any time */
		const auto blanksIn = [](const QStringList &list) {
			return int(std::count_if(list.begin(), list.end(), [](const QString &text) { return text.startsWith(QStringLiteral("—")); }));
		};
		const int never = blanksIn(texts());
		if (!way.cut) { /* a recording goes on through the silence */
			session->startRecord();
			(void) QTest::qWaitFor([&] { return session->recording(); }, 3000);
			QTest::qWait(500);
		}
		gate.run([&](Gateway *stand) { stand->become(way.mode, way.cut); });
		if (way.cut) (void) waitForState(session, PhoneSession::Reconnecting, 3000);
		else (void) QTest::qWaitFor([&] { return session->silent(); }, 6000);
		const QStringList kept = texts();
		QSet<QString> pills;
		int green = 0, changed = 0, told = 0, moved = 0;
		const qint64 linesBefore = session->log()->warningCount() + session->log()->errorCount();
		QElapsedTimer t;
		t.start();
		while (t.elapsed() < 5000) {
			QTest::qWait(30);
			pills << phone.text("linkPillText");
			green += phone.window->property("linkTone").toString() == QLatin1String("good");
			changed += texts() != kept;
			moved += farthest(places, rowPlaces(phone)) > 0.6;
			forEachItem(phone.item("registerList"), [&](QQuickItem *item) {
				told += item->objectName() == QLatin1String("regStale") && item->isVisible();
			});
		}
		const qint64 lines = session->log()->warningCount() + session->log()->errorCount() - linesBefore;
		const bool grey = near(within(regRow(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("regValue"))->property("color").value<QColor>(),
				themeColor(&ThemeColors::muted), 2);
		const int blanks = blanksIn(kept) - never;
		if (pills != QSet<QString>{ way.words } || green || changed || told || moved || !grey || blanks || lines > 2)
			bad << QStringLiteral("%1: the header \"%2\", green %3 times, values changed %4 times, blank %5, \"not refreshed\" %6, moved %7, "
					"greyed %8, %9 lines in the Log").arg(name, QStringList(pills.begin(), pills.end()).join(QStringLiteral(" / "))).arg(green)
						   .arg(changed).arg(blanks).arg(told).arg(moved).arg(grey).arg(lines);
		gate.run([](Gateway *stand) { stand->become(Gateway::Pass, false); });
		const bool back = QTest::qWaitFor([&] {
			return session->state() == PhoneSession::Connected && !session->silent()
					&& phone.window->property("linkTone").toString() != QLatin1String("bad") && texts() != kept;
		}, 8000);
		QTest::qWait(2500);
		const int anyBlank = blanksIn(texts()) - never;
		if (!back || anyBlank || farthest(places, rowPlaces(phone)) > 0.6) bad << QStringLiteral("%1: back %2, blank %3").arg(name).arg(back).arg(anyBlank);
		/* the lines broken: the row's, the tile's, the sheet's, the chart's */
		const auto *tile = qobject_cast<TrendLine *>(within(pinTile(phone, "SUPPLY_V"), QStringLiteral("pinTrend")));
		const qsizetype tileStarts = tile ? tile->starts().size() : -1;
		revealRow(phone, regRow(phone, QStringLiteral("SUPPLY_V"))); /* its line is made in view alone */
		const auto *row = qobject_cast<TrendLine *>(within(regRow(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("rowTrend")));
		const QVariantMap sheet = session->registerList()->trend(volt);
		const qsizetype sheetStarts = sheet.value(QStringLiteral("starts")).toList().size();
		if (!row || row->starts().size() != 1 || tileStarts != 1 || sheetStarts != 1)
			bad << QStringLiteral("%1: the trends' pieces: the row %2, the tile %3, the sheet %4").arg(name).arg(row ? row->starts().size() : -1)
						   .arg(tileStarts).arg(sheetStarts);
		if (row && row->starts().size() == 1 && row->points().size() > row->starts()[0]) {
			/* nothing of the line in the gap, in the picture */
			/* the picture of these very points: the line goes on moving while a slow machine makes it */
			QPointF from, to;
			QImage image;
			for (int i = 0; i < 20 && row->starts().size() == 1; ++i) {
				const int made = row->made();
				from = row->points()[row->starts()[0] - 1];
				to = row->points()[row->starts()[0]];
				image = phone.grab();
				if (row->made() == made) break;
			}
			const qreal dpr = image.devicePixelRatio();
			const QRectF gap(row->mapToScene(QPointF(from.x() + 3, 0)), row->mapToScene(QPointF(to.x() - 3, row->height())));
			const QColor base = Phone::pixel(image, gap.topLeft() - QPointF(0, 3));
			int drawn = 0;
			for (int y = int(gap.top() * dpr); y < int(gap.bottom() * dpr); ++y)
				for (int x = int(gap.left() * dpr); x < int(gap.right() * dpr); ++x) drawn += distance(image.pixelColor(x, y), base) > 60;
			if (gap.width() < 8 || drawn) bad << QStringLiteral("%1: %2 pixels in the trend's gap of %3 dp").arg(name).arg(drawn).arg(gap.width());
			seen << QStringLiteral("%1 (%2 dp gap)").arg(name).arg(std::lround(gap.width()));
		}
		ChartItem *chart = showChart(phone);
		chart->setWindowSeconds(60); /* the gap in view on a slow PC too */
		chartFrame(phone, chart, 3);
		const int id = int(regKey(session->registers()->rows()[volt].def));
		int gaps = 0;
		for (const ChartData::Bin &bin : chart->bins(id)) gaps += bin.gap;
		if (!chart->lanesShown() || gaps != 1) bad << QStringLiteral("%1: the chart's line in %2 pieces, lanes %3").arg(name).arg(gaps + 1).arg(chart->lanesShown());
		if (session->recording()) {
			/* no value of before the silence written as a new one: its cells are empty, the last filled one 4 s and more
			 * before the next. After the pictures: its word at the foot lies over a row in a low window */
			session->stopRecord();
			(void) QTest::qWaitFor([&] { return !session->recording(); }, 3000);
			QFile csv(session->recordFile());
			QStringList lines;
			if (csv.open(QIODevice::ReadOnly | QIODevice::Text)) lines = QString::fromUtf8(csv.readAll()).split(QLatin1Char('\n'));
			csv.close();
			const qsizetype column = lines.value(0).split(QLatin1Char(',')).indexOf(QStringLiteral("SUPPLY_V [V]"));
			double last = NAN, longest = 0;
			int filled = 0;
			for (const QString &line : lines.mid(1)) {
				const QStringList cells = line.split(QLatin1Char(','));
				if (column < 0 || cells.value(column).isEmpty()) continue;
				const double time = cells[0].toDouble();
				if (filled++ > 0) longest = std::max(longest, time - last);
				last = time;
			}
			if (filled < 10 || longest < 4)
				bad << QStringLiteral("%1: the recording has old values in the silence (%2 filled, %3 s between two at most)").arg(name)
							   .arg(filled).arg(longest, 0, 'f', 2);
			QFile::remove(session->recordFile());
		}
		phone.tap(phone.item("tabRegisters"));
		session->setPlot(volt, false);
		session->setPin(volt, false);
		session->disconnectLink();
	}
	/* a first connect */
	for (const Gateway::Mode mode : { Gateway::Closes, Gateway::Silent }) {
		gate.run([mode](Gateway *stand) { stand->become(mode, true); });
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		session->setAutoReconnect(true);
		session->connectTcp(QStringLiteral("127.0.0.1"), gate.stand->port, QString());
		QSet<QString> pills;
		QElapsedTimer t;
		t.start();
		int up = 0;
		while (t.elapsed() < 5000) {
			QTest::qWait(30);
			pills << phone.text("linkPillText");
			up += session->connected() || phone.window->property("linkTone").toString() == QLatin1String("good");
		}
		if (up || pills.size() > 2 || (mode == Gateway::Silent && session->linkDetail() != QLatin1String("The link is open, but the device does not answer.")))
			bad << QStringLiteral("a first connect, mode %1: up %2 times, \"%3\", \"%4\"").arg(mode).arg(up)
						   .arg(QStringList(pills.begin(), pills.end()).join(QStringLiteral(" / ")), session->linkDetail());
		session->disconnectLink();
		gate.run([](Gateway *stand) { stand->become(Gateway::Pass, true); });
	}
	QSettings().remove(QStringLiteral("phone/pinHintSeen"));
	check(bad.isEmpty(), QStringLiteral("phone, a gateway whose device is off (%1): the last values stay with their decoded text, "
			"greyed, nothing moves, the header keeps to one word and is never green; back, the values go on, the trends and the "
			"chart's line broken where nothing came; a first connect is up only once the device answers %2")
			.arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* ... and with a register's sheet open, a value being typed: the sheet, its field and Write stay where they are, Write
 * waits; the Chart stands still on its last samples and goes on once the link is back */
void checkLinkLostOpen() {
	OnThread<DroppingProxy> proxy;
	QStringList bad;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone, proxy.stand->port);
		session->setWritesEnabled(true);
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		focusField(phone, "sheetField");
		phone.type("sheetField", QStringLiteral("4"));
		phone.settle(1500);
		const auto places = [&] {
			QList<QRectF> list;
			for (const char *name : { "sheetName", "sheetValue", "sheetPlot", "sheetField", "sheetApply" }) list << sceneRect(phone.item(name));
			return list;
		};
		const auto apart = [](const QList<QRectF> &a, const QList<QRectF> &b) {
			double most = 0;
			for (int i = 0; i < a.size(); ++i) most = std::max(most, std::fabs(a[i].top() - b[i].top()) + std::fabs(a[i].left() - b[i].left()));
			return most;
		};
		const QList<QRectF> before = places();
		const QString value = phone.text("sheetValue");
		proxy.run([](DroppingProxy *stand) { stand->leave(); });
		(void) waitForState(session, PhoneSession::Reconnecting, 3000);
		double moved = 0;
		for (int i = 0; i < 60; ++i) {
			QTest::qWait(50);
			moved = std::max(moved, apart(before, places()));
		}
		QQuickItem *apply = phone.item("sheetApply");
		if (!sheetOpen(phone) || moved > 0.6 || phone.text("sheetValue") != value || phone.text("sheetField") != QLatin1String("4")
				|| !phone.item("sheetField")->hasActiveFocus() || apply->isEnabled() || phone.item("sheetBlocked")->isVisible()
				|| phone.text("sheetLimits") != QLatin1String("waits for the link"))
			bad << QStringLiteral("the sheet: open %1, moved %2, \"%3\", Write on %4, \"%5\"").arg(sheetOpen(phone)).arg(moved)
						   .arg(phone.text("sheetField")).arg(apply->isEnabled()).arg(phone.text("sheetLimits"));
		proxy.run([](DroppingProxy *stand) { stand->come(); });
		(void) waitForState(session, PhoneSession::Connected, 6000);
		phone.settle(600);
		if (!apply->isEnabled() || apart(before, places()) > 0.6 || phone.text("sheetField") != QLatin1String("4"))
			bad << QStringLiteral("back: Write on %1, moved %2").arg(apply->isEnabled()).arg(apart(before, places()));
		closeSheet(phone);
		session->disconnectLink();
	}
	double drawn = 0, gap = 0;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone, proxy.stand->port);
		ChartItem *chart = showChart(phone);
		const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
		session->setPlot(row, true);
		chart->setWindowSeconds(10);
		QTest::qWait(3000);
		proxy.run([](DroppingProxy *stand) { stand->leave(); });
		(void) waitForState(session, PhoneSession::Reconnecting, 3000);
		QTest::qWait(300);
		const double end = chart->viewEnd();
		const QString value = laneNames(phone).join(QLatin1Char(',')) + phone.text("laneValue");
		const qint64 frames = chart->polishes();
		QTest::qWait(2500);
		const ChartData::Series *s = chart->series(int(regKey(session->registers()->rows()[row].def)));
		gap = end - (s && !s->times.isEmpty() ? s->times.last() : 0);
		if (chart->viewEnd() != end || !chart->live() || chart->polishes() - frames > 2 || gap > 1.0 || value.isEmpty()
				|| laneNames(phone).join(QLatin1Char(',')) + phone.text("laneValue") != value)
			bad << QStringLiteral("the chart: its view's end from %1 to %2, live %3, %4 frames made").arg(end).arg(chart->viewEnd()).arg(chart->live())
						   .arg(chart->polishes() - frames);
		proxy.run([](DroppingProxy *stand) { stand->come(); });
		(void) waitForState(session, PhoneSession::Connected, 6000);
		QTest::qWait(1500);
		drawn = chart->viewEnd() - end;
		if (drawn < 2.5 || !s || s->times.last() < end + 2) bad << QStringLiteral("back: the view on by %1 s").arg(drawn);
		session->setPlot(row, false);
		session->disconnectLink();
	}
	check(bad.isEmpty(), QStringLiteral("phone, a lost link with a sheet open: it stays as it is with what is typed, Write waits; the "
			"Chart stands on its last samples (%1 s before its end), live again once back (on by %2 s) %3").arg(gap, 0, 'f', 2)
			.arg(drawn, 0, 'f', 1).arg(bad.join(QStringLiteral(" | "))));
}

/* the first register's row whole in view under the bar, and how far under it */
QPair<QString, double> firstRow(const Phone &phone) {
	const double under = std::max(sceneRect(phone.item("registersBar")).bottom(), sceneRect(phone.item("registerList")).top());
	QString name;
	double best = 1e9;
	forEachItem(phone.item("registerList"), [&](QQuickItem *item) {
		if (!item->objectName().startsWith(QLatin1String("row_")) || !item->isVisible()) return;
		const double top = sceneRect(item).top();
		if (top < under - 0.6 || top >= best) return;
		best = top;
		name = item->objectName();
	});
	return { name, best - under };
}

/* The phone turned across and back: the Registers' list keeps its first row, the Chart its window, its held view and the
 * lane on top, an open sheet stays with the text typed in it, and Connect with its address. A tab left and come back to is
 * where it was: the list's place, the Log's */
void checkTurnKeeps() {
	QStringList bad, seen;
	const auto turn = [](const Phone &phone, QSize size) {
		phone.window->resize(size);
		phone.settle(700);
		/* the list holds its place until the turn's layout is over (its `kept`), longer on a busy PC: moved from here before
		 * that, with no finger to end the hold, it went back to the place it held */
		const QObject *list = phone.object("registerList");
		(void) QTest::qWaitFor([&] {
			const QVariant kept = list ? list->property("kept") : QVariant();
			return kept.isNull() || kept.value<QJSValue>().isNull(); /* a null of the script's is either */
		}, 5000);
	};
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		QObject *list = phone.object("registerList");
		for (const bool tiles : { false, true }) {
			for (const char *reg : { "TEMPERATURE", "PRESSURE" }) session->setPin(modelRow(session, QLatin1String(reg)), tiles);
			phone.settle(400);
			const double top = list->property("originY").toDouble() - list->property("topMargin").toDouble();
			for (const double down : { 0.0, 190.0, 330.0 }) {
				list->setProperty("contentY", top + down + (tiles && down > 0 ? 120 : 0));
				phone.settle(200);
				const auto before = firstRow(phone);
				turn(phone, LANDSCAPE);
				const auto across = firstRow(phone);
				turn(phone, PORTRAIT);
				const auto back = firstRow(phone);
				seen << before.first.mid(4);
				/* at the very top the tiles may leave no room for a row across: it is at its top */
				const bool atTop = down == 0 && std::fabs(list->property("contentY").toDouble() + list->property("topMargin").toDouble()
						- list->property("originY").toDouble()) < 1;
				if (before.first.isEmpty() || (down == 0 ? !atTop : across.first != before.first || std::fabs(across.second - before.second * 42 / 48) > 1)
						|| back.first != before.first || std::fabs(back.second - before.second) > 1)
					bad << QStringLiteral("%1 down%2: %3 at %4, across %5 at %6, back %7 at %8").arg(down).arg(tiles ? " with tiles" : "")
								   .arg(before.first).arg(before.second).arg(across.first).arg(across.second).arg(back.first).arg(back.second);
			}
		}
		for (const char *reg : { "TEMPERATURE", "PRESSURE" }) session->setPin(modelRow(session, QLatin1String(reg)), false);
		phone.settle(300);
		/* a tab and back */
		list->setProperty("contentY", 203);
		phone.settle(100);
		for (int i = 0; i < 60; ++i) session->log()->add(LogModel::Info, QStringLiteral("line %1").arg(i));
		phone.tap(phone.item("tabLog"));
		QObject *log = phone.object("logList");
		log->setProperty("following", false);
		log->setProperty("contentY", 111);
		phone.tap(phone.item("tabRegisters"));
		const double there = list->property("contentY").toDouble();
		phone.tap(phone.item("tabLog"));
		if (std::fabs(there - 203) > 1 || std::fabs(log->property("contentY").toDouble() - 111) > 1)
			bad << QStringLiteral("a tab come back to: the list at %1, the Log at %2").arg(there).arg(log->property("contentY").toDouble());
		phone.tap(phone.item("tabRegisters"));
		/* a sheet with a text typed */
		session->setWritesEnabled(true);
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		focusField(phone, "sheetField");
		phone.type("sheetField", QStringLiteral("37"));
		for (QSize size : { LANDSCAPE, PORTRAIT }) {
			turn(phone, size);
			const QRectF field = sceneRect(phone.item("sheetField"));
			if (!sheetOpen(phone) || phone.text("sheetField") != QLatin1String("37") || !phone.item("sheetField")->hasActiveFocus()
					|| !QRectF(QPointF(0, 0), QSizeF(phone.window->size())).contains(field))
				bad << QStringLiteral("the sheet %1: open %2, \"%3\", the cursor there %4").arg(sizeText(size)).arg(sheetOpen(phone))
							   .arg(phone.text("sheetField")).arg(phone.item("sheetField")->hasActiveFocus());
		}
		closeSheet(phone);
		search(phone, QString());
		session->disconnectLink();
		phone.openDrawer();
		focusField(phone, "hostField");
		phone.type("hostField", QStringLiteral("192.168.7.9"));
		turn(phone, LANDSCAPE);
		if (!phone.drawerOpen() || phone.text("hostField") != QLatin1String("192.168.7.9") || !phone.item("hostField")->hasActiveFocus())
			bad << QStringLiteral("Connect: \"%1\"").arg(phone.text("hostField"));
		turn(phone, PORTRAIT);
		phone.closeDrawer();
	}
	{
		Phone phone(PORTRAIT);
		const OnePlot one(true);
		phone.session()->setChartLanes(true);
		ChartItem *chart = chartWithUnits(phone, 8);
		phone.window->resize(412, 560); /* eight lanes do not fit */
		phone.settle(600);
		chart->setWindowSeconds(7.5);
		chart->setLive(false);
		chart->setLaneScroll(chart->laneSnap(chart->laneContentHeight() / 3, 0));
		chartFrame(phone, chart, 2);
		const auto topLane = [&] {
			for (const ChartLanes::Row &row : chart->laneModel()->rows())
				if (row.y >= chart->plotRect().top() - 0.6) return row.unit;
			return QString();
		};
		const QString lane = topLane();
		const double end = chart->viewEnd();
		for (QSize size : { QSize(844, 390), QSize(412, 560) }) {
			turn(phone, size);
			chartFrame(phone, chart, 2);
			if (!chart->lanesOverflow() || topLane() != lane || lane.isEmpty() || chart->live() || chart->windowSeconds() != 7.5 || std::fabs(chart->viewEnd() - end) > 1e-6)
				bad << QStringLiteral("the chart %1: the lane on top %2, not %3; live %4, the window %5").arg(sizeText(size), topLane(), lane)
							   .arg(chart->live()).arg(chart->windowSeconds());
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, turned across and back: the list keeps its first row (%1), the Chart its view, "
			"window and top lane, an open sheet and Connect the text typed; a tab come back to is where it was left %2")
			.arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* The start in the theme's background from the first frame: the window's own colour before anything is drawn, and
 * Android's themes (android/res/values/themes.xml) of the same colours, the manifest's the dark one; no fade at the start */
void checkFirstFrame() {
	QStringList bad;
	for (const bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		QQmlApplicationEngine engine;
		forgetLast();
		QQuickWindow *window = phone::loadMain(engine, false, PORTRAIT);
		if (!window || window->color() != Theme::colorsFor(dark).bg) bad << QStringLiteral("the window's colour, dark %1").arg(dark);
		const QQuickItem *strip = window ? window->findChild<QQuickItem *>(QStringLiteral("registersOffline")) : nullptr;
		if (!strip || strip->opacity() < 1) bad << QStringLiteral("the strip fades in at the start");
		QTest::qWait(300);
		if (window) window->close();
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	const auto read = [&](const QString &name) {
		QFile file(QStringLiteral(EVRE_ANDROID_DIR) + name);
		if (!file.open(QIODevice::ReadOnly)) bad << name + QStringLiteral(" not read");
		return QString::fromUtf8(file.readAll());
	};
	const QString themes = read(QStringLiteral("/res/values/themes.xml")), manifest = read(QStringLiteral("/AndroidManifest.xml"));
	for (const bool dark : { true, false }) {
		const ThemeColors c = Theme::colorsFor(dark);
		const auto has = [&](const char *what, const QColor &colour) {
			return themes.contains(QStringLiteral("<color name=\"evre_%1_%2\">%3</color>").arg(dark ? "dark" : "light", QLatin1String(what),
					colour.name(QColor::HexArgb).toUpper()));
		};
		if (!has("bg", c.bg) || !has("surface", c.surface)) bad << QStringLiteral("themes.xml, dark %1: not the theme's colours").arg(dark);
	}
	if (!manifest.contains(QStringLiteral("android:theme=\"@style/EvreDark\""))) bad << QStringLiteral("the manifest without its theme");
	const QString start = read(QStringLiteral("/res/drawable/evre_start.xml")); /* seconds of it: not an empty screen */
	if (!start.contains(QStringLiteral("?android:attr/colorBackground")) || !start.contains(QStringLiteral("@drawable/ic_launcher_foreground")))
		bad << QStringLiteral("the start without the icon, or not in the theme's colour");
	check(bad.isEmpty(), QStringLiteral("phone, the first frame: the window in the theme's background before anything is drawn, dark and "
			"light, and Android's own start in the same colours %1").arg(bad.join(QStringLiteral(" | "))));
}

/* A word at the foot covers no button that is in use, nor pushes the content: over the strip's Connect on the Registers,
 * over the Measure strip on the Chart */
void checkNoticesClear() {
	QStringList bad;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		Phone phone(size);
		const QRectF list = sceneRect(phone.item("registerList"));
		QMetaObject::invokeMethod(phone.object("screenRegisters"), "showNotice", Q_ARG(QVariant, QStringLiteral("A word at the foot")));
		phone.settle(400);
		const QRectF word = sceneRect(phone.item("registerNotice")), strip = sceneRect(phone.item("registersOffline"));
		if (!phone.item("registerNotice")->isVisible() || word.bottom() > strip.top() || sceneRect(phone.item("registerList")) != list)
			bad << QStringLiteral("%1 Registers: the word to %2, the strip from %3").arg(sizeText(size)).arg(word.bottom()).arg(strip.top());
		chartWithFedLines(phone, 3);
		phone.tap(phone.item("measureButton"));
		phone.settle(300);
		const QRectF plot = sceneRect(phone.item("chartItem"));
		QMetaObject::invokeMethod(phone.object("screenChart"), "showNotice", Q_ARG(QVariant, QStringLiteral("A word at the foot")));
		phone.settle(400);
		const QRectF onChart = sceneRect(phone.item("chartNotice")), measure = sceneRect(phone.item("measureStrip"));
		if (!phone.item("measureStrip")->isVisible() || !phone.item("chartNotice")->isVisible() || onChart.bottom() > measure.top()
				|| sceneRect(phone.item("chartItem")) != plot)
			bad << QStringLiteral("%1 the Chart: the word to %2, Measure from %3").arg(sizeText(size)).arg(onChart.bottom()).arg(measure.top());
	}
	check(bad.isEmpty(), QStringLiteral("phone, a word at the foot: over the Registers' Connect and the Chart's Measure strip, not on "
			"them, and nothing moves for it %1").arg(bad.join(QStringLiteral(" | "))));
}

/* One back, one step: a list of choices closes before its page, a question before its sheet, a search before the app goes */
void checkOneBack() {
	QStringList bad;
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	session->setWritesEnabled(true);
	const auto open = [&](const char *box) {
		QObject *list = phone.object(box);
		return list && list->property("popup").value<QObject *>() && list->property("popup").value<QObject *>()->property("visible").toBool();
	};
	const auto lists = [&](const char *box, const char *page) {
		phone.tap(phone.item(box));
		const bool opened = open(box);
		const bool first = pressBack(phone);
		phone.settle(400);
		const bool listOnly = !open(box) && phone.drawerOpen(page);
		const bool second = pressBack(phone);
		const bool gone = QTest::qWaitFor([&] { return phone.drawerClosed(page); }, 3000);
		phone.settle(200);
		if (!opened || !first || !listOnly || !second || !gone)
			bad << QStringLiteral("%1: opened %2, the list alone %3, then the page %4").arg(QLatin1String(box)).arg(opened).arg(listOnly).arg(gone);
	};
	phone.openSettings();
	lists("languageBox", "settingsDrawer");
	phone.openDrawer();
	lists("mapBox", "connectDrawer");
	/* a question in the sheet */
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	phone.type("sheetField", QStringLiteral("150"));
	phone.tap(phone.item("sheetApply"));
	const bool asked = phone.item("sheetQuestion")->isVisible();
	const bool question = pressBack(phone) && sheetOpen(phone) && !phone.item("sheetQuestion")->isVisible()
			&& phone.text("sheetField") == QLatin1String("150");
	const bool sheet = pressBack(phone) && QTest::qWaitFor([&] { return !phone.object("registerSheet")->property("visible").toBool(); }, 3000);
	if (!asked || !question || !sheet) bad << QStringLiteral("a question: asked %1, it alone %2, then the sheet %3").arg(asked).arg(question).arg(sheet);
	search(phone, QStringLiteral("SUPPLY"));
	const bool cleared = pressBack(phone) && phone.text("registerSearch").isEmpty() && session->registerList()->count() == session->registerList()->total();
	if (!cleared) bad << QStringLiteral("a search not cleared");
	session->disconnectLink();
	if (pressBack(phone)) bad << QStringLiteral("with nothing open and no link not left to Android");
	check(bad.isEmpty(), QStringLiteral("phone, one back, one step: an open list of choices, then its page; a question, then its "
			"sheet; a search cleared; then Android's %1").arg(bad.join(QStringLiteral(" | "))));
}

/* every text on the screen but what lives (values, the Log's lines), digits as '#', with its left edge when it has none
 * and its wrapped lines: two phones in one language show the same */
QStringList textsNow(const Phone &phone) {
	static const QStringList living{ QStringLiteral("logText"), QStringLiteral("linkHealthDot"), QStringLiteral("registerNoticeText"), QStringLiteral("regUnit"), QStringLiteral("logTime"), QStringLiteral("regValue"),
		QStringLiteral("sheetValue"), QStringLiteral("sheetTrendMin"), QStringLiteral("sheetTrendMax"), QStringLiteral("timeLabel"),
		QStringLiteral("frameBytes"), QStringLiteral("frameSize"), QStringLiteral("frameTime"), QStringLiteral("frameType"), QStringLiteral("frameDirection"),
		QStringLiteral("sheetTrendSpan"), QStringLiteral("valueLabel"), QStringLiteral("laneValue"), QStringLiteral("linkPillRate"), QStringLiteral("railLinkText"), QStringLiteral("pollText") };
	static const QRegularExpression digits(QStringLiteral("[0-9][0-9.]*"));
	QStringList list;
	const QRectF rows = sceneRect(phone.item("registerList")); /* a list keeps some rows made out of its view */
	forEachItem(topItem(phone.window), [&](QQuickItem *item) {
		if (item->objectName().startsWith(QLatin1String("reg")) && !rows.intersects(sceneRect(item))) return;
		if (!item->inherits("QQuickText") || !item->isVisible() || item->opacity() <= 0 || living.contains(item->objectName())) return;
		QString text = item->property("text").toString();
		if (text.isEmpty()) return;
		const bool numbers = text.contains(digits);
		text.replace(digits, QStringLiteral("#"));
		list << QStringLiteral("%1 \"%2\"%3").arg(item->objectName(), text.left(4000),
				numbers ? QString() : QStringLiteral(" at %1").arg(std::lround(item->mapToScene(QPointF(0, 0)).x() / 2)));
	});
	list.sort();
	return list;
}

/* the texts of each page in turn: the four tabs, a register's sheet, Connect, Settings, the Help and its first page */
QMap<QString, QStringList> textsOfPages(const Phone &phone) {
	QMap<QString, QStringList> pages;
	for (const char *tab : { "tabRegisters", "tabChart", "tabMonitor", "tabLog" }) {
		phone.tap(phone.item(tab));
		const QObject *motion = phone.object("tabMotion");
		(void) QTest::qWaitFor([&] { return motion && !motion->property("running").toBool(); }, 5000);
		phone.settle(200);
		pages.insert(QLatin1String(tab), textsNow(phone));
	}
	phone.tap(phone.item("tabRegisters"));
	QMetaObject::invokeMethod(phone.object("registerSheet"), "openFor", Q_ARG(QVariant, modelRow(phone.session(), QStringLiteral("LED_MODE"))));
	(void) QTest::qWaitFor([&] { return sheetOpen(phone); }, 3000);
	phone.settle(300);
	pages.insert(QStringLiteral("sheet"), textsNow(phone));
	closeSheet(phone);
	phone.openDrawer();
	pages.insert(QStringLiteral("connect"), textsNow(phone));
	phone.closeDrawer();
	phone.openSettings();
	pages.insert(QStringLiteral("settings"), textsNow(phone));
	phone.tap(phone.item("helpButton"));
	(void) QTest::qWaitFor([&] { return phone.object("helpScreen")->property("opened").toBool(); }, 3000);
	phone.settle(300);
	pages.insert(QStringLiteral("help"), textsNow(phone));
	phone.tap(phone.item("helpTopic_0"));
	pages.insert(QStringLiteral("helppage"), textsNow(phone));
	return pages;
}

/* a language chosen in Settings' list applies at once: every page as a phone started in that language has it, texts and
 * places both, to Arabic and back; nothing is loaded again: the link stays, Settings stays open where it was, the list
 * keeps its place, a pinned register and the chart's line too; no note, no restart; the notification says it too */
void checkLanguageAtOnce() {
	QStringList bad, seen;
	OnThread<DroppingProxy> proxy;
	const auto leaveSaved = [] {
		QSettings().remove(QStringLiteral("ui/language"));
		QSettings().remove(QStringLiteral("phone/pinHintSeen"));
	};
	leaveSaved();
	QSettings().setValue(QStringLiteral("phone/pinHintSeen"), true); /* shown in the first run alone */
	const auto choose = [](const Phone &phone, int index) {
		QObject *box = phone.object("languageBox");
		if (!box) return;
		box->setProperty("currentIndex", index);
		QMetaObject::invokeMethod(box, "activated", Q_ARG(int, index));
	};
	const auto ready = [&](const Phone &phone, quint16 port) {
		PhoneSession *session = connectFake(phone, port);
		(void) QTest::qWaitFor([&] { return session && session->deviceId() >= 0; }, 3000);
		if (!session) return;
		session->setPlot(modelRow(session, QStringLiteral("SUPPLY_V")), true);
		session->startRecord();
		(void) QTest::qWaitFor([&] { return session->recording(); }, 3000);
		session->stopRecord();
		(void) QTest::qWaitFor([&] { return !session->recording(); }, 3000);
		QTest::qWait(8800); /* its word at the foot over */
	};
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		QMap<QString, QMap<QString, QStringList>> fresh;
		FakeSystem system; /* for the phones started in a language too: with none there is no Share */
		PhoneSession::setSystemBridgeForTests(&system);
		for (const QString &code : { QStringLiteral("ar"), QStringLiteral("en") }) {
			language::apply(*qApp, code);
			QSettings().setValue(QStringLiteral("ui/language"), code);
			Phone phone(size);
			ready(phone, proxy.stand->port);
			fresh.insert(code, textsOfPages(phone));
			if (phone.session()) phone.session()->disconnectLink();
		}
		{
			Phone phone(size);
			PhoneSession *session = phone.session();
			ready(phone, proxy.stand->port);
			const int links = proxy.stand->connections;
			const QQuickItem *list = phone.item("registerList");
			for (const QString &code : { QStringLiteral("ar"), QStringLiteral("en") }) {
				phone.object("registerList")->setProperty("contentY", 150);
				phone.settle(200);
				const double listAt = list->property("contentY").toDouble();
				phone.openSettings();
				QQuickItem *flick = phone.item("settingsFlick");
				flick->setProperty("contentY", std::min(60.0, std::max(0.0, flick->property("contentHeight").toDouble() - flick->height())));
				const double at = flick->property("contentY").toDouble();
				choose(phone, code == QLatin1String("ar") ? 2 : 1);
				phone.settle(400);
				const bool rtl = code == QLatin1String("ar");
				const QString box = phone.text("languageText");
				/* where it was, or as far as a page that got shorter goes */
				const double most = std::max(0.0, flick->property("contentHeight").toDouble() - flick->height());
				if (!phone.settingsOpen() || std::fabs(flick->property("contentY").toDouble() - std::min(at, most)) > 1 || phone.object("restartButton")
						|| phone.object("languageNote") || box != (rtl ? QStringLiteral("العربية") : QStringLiteral("English"))
						|| QSettings().value(QStringLiteral("ui/language")).toString() != code
						|| std::fabs(phone.object("settingsDrawer")->property("x").toDouble()) > 0.5)
					bad << QStringLiteral("%1 %2: Settings moved or its list wrong (\"%3\")").arg(sizeText(size), code, box);
				if (std::fabs(list->property("contentY").toDouble() - listAt) > 1) bad << QStringLiteral("%1 %2: the list moved").arg(sizeText(size), code);
				if (session->state() != PhoneSession::Connected || proxy.stand->connections != links) bad << QStringLiteral("the link opened again");
				if (system.text.contains(QStringLiteral("متصل")) != rtl) bad << QStringLiteral("%1: the notification \"%2\"").arg(code, system.text);
				phone.closeSettings();
				QMetaObject::invokeMethod(phone.object("registerList"), "toTop");
				const QMap<QString, QStringList> pages = textsOfPages(phone);
				/* the list and the Help back as they were left for the next turn */
				(void) pressBack(phone);
				(void) pressBack(phone);
				(void) QTest::qWaitFor([&] { return !phone.object("helpScreen")->property("visible").toBool(); }, 3000);
				(void) pressBack(phone); /* Settings, under the Help */
				(void) QTest::qWaitFor([&] { return phone.drawerClosed("settingsDrawer"); }, 3000);
				phone.settle();
				for (auto it = pages.cbegin(); it != pages.cend(); ++it) {
					const QStringList &want = fresh[code][it.key()];
					seen << QString::number(it->size());
					if (*it == want) continue;
					QStringList more = *it, less = want;
					for (const QString &text : want) more.removeOne(text);
					for (const QString &text : *it) less.removeOne(text);
					bad << QStringLiteral("%1 %2 %3: %4 [started so: %5]").arg(sizeText(size), code, it.key(), more.join(QStringLiteral("; ")).left(500),
							less.join(QStringLiteral("; ")).left(500));
				}
			}
			session->disconnectLink();
		}
		PhoneSession::setSystemBridgeForTests(nullptr);
	}
	language::apply(*qApp, QStringLiteral("en"));
	leaveSaved();
	check(bad.isEmpty() && !seen.isEmpty(), QStringLiteral("phone, language: one chosen in Settings applies at once, to Arabic "
			"and back: every page as a phone started in it shows it (%1 texts a page), the notification too; the link, Settings "
			"open and the list's place stay, no restart %2").arg(seen.join(QLatin1Char(' ')), bad.join(QStringLiteral(" | "))));
}

/* the service follows the link (A.4, A-6): up with the link's state while one is wanted, the recording's time in it,
 * gone after Disconnect; the screen kept on while connected (A-5), not with the setting off */
void checkService() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	{
		Phone phone(PORTRAIT);
		const bool quietAtStart = !system.serviceUp && !system.screenOn && system.holds == 0;
		PhoneSession *session = connectFake(phone);
		const bool up = session && system.serviceUp && system.text.startsWith(QLatin1String("Connected: 127.0.0.1:"))
				&& system.screenOn && session->serviceText() == system.text;
		const QString connectedText = system.text;
		if (session) session->startRecord();
		const bool recording = QTest::qWaitFor([&] { return system.text.contains(QStringLiteral(" · recording 00:00:0")); }, 3000);
		const QString first = system.text;
		const bool ticks = QTest::qWaitFor([&] { return system.text != first; }, 2500);
		const QString recordingText = system.text;
		if (session) session->stopRecord();
		(void) QTest::qWaitFor([&] { return session && !session->recording(); }, 3000);
		const bool backToLink = QTest::qWaitFor([&] { return system.text == connectedText; }, 2000);
		/* the setting off: the screen let go while still connected, and saved */
		if (session) session->setKeepScreenOn(false);
		const bool screenLetGo = !system.screenOn && system.serviceUp
				&& !QSettings().value(QStringLiteral("android/keepScreenOn"), true).toBool();
		if (session) session->setKeepScreenOn(true);
		const bool screenAgain = system.screenOn;
		if (session) session->disconnectLink();
		const bool gone = QTest::qWaitFor([&] { return !system.serviceUp && system.releases >= 1; }, 3000) && !system.screenOn
				&& session && session->serviceText().isEmpty();
		check(quietAtStart && up && recording && ticks && backToLink && screenLetGo && screenAgain && gone,
				QStringLiteral("phone, service: up while a link is wanted with the link's state (\"%1\"), the recording's time in it "
						"once a second (\"%2\"), back to the link's state when it stops; gone after Disconnect; the screen kept on "
						"while connected, let go with the setting off (android/keepScreenOn saved); %3")
						.arg(connectedText, recordingText)
						.arg(QStringLiteral("start %1, up %2, recording %3, ticks %4, back %5, let go %6, again %7, gone %8")
								.arg(quietAtStart).arg(up).arg(recording).arg(ticks).arg(backToLink).arg(screenLetGo)
								.arg(screenAgain).arg(gone)));
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
}

/* Android's status bar (it was the system theme's bright blue over the dark header): asked for in the header's colour
 * at the start, light icons on the dark one and dark ones on the light, again when the theme changes, and not again
 * for anything else */
void checkStatusBar() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	const QString dark = Theme::colorsFor(true).surface.name() + QStringLiteral(" light");
	const QString light = Theme::colorsFor(false).surface.name() + QStringLiteral(" dark");
	QStringList seen;
	bool header = false;
	{
		Phone phone(PORTRAIT);
		header = near(Phone::pixel(phone.grab(), QPointF(phone.window->width() / 2.0, 3)), Theme::colorsFor(true).surface);
		phone.tap(phone.item("tabLog"));
		phone.tap(phone.item("tabRegisters"));
		auto *theme = phone.engine->singletonInstance<PhoneTheme *>("EVRe.Phone", "PhoneTheme");
		if (theme) theme->setDark(false);
		phone.settle(200);
		if (theme) theme->setDark(true);
		phone.settle(200);
		seen = system.statusBars;
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	PhoneSession::setSystemBridgeForTests(nullptr);
	check(header && seen == QStringList({ dark, light, dark }),
			QStringLiteral("phone, the status bar: in the header's colour with icons to suit, at the start and with each change "
					"of the theme (%1)").arg(seen.join(QStringLiteral(", "))));
}

/* Record in the header: off with no link; connected a tap records and it shows the time so far, on the danger's soft
 * tone, its width and the buttons beside it unmoved; another tap stops it and the screen's foot says what was saved */
void checkRecordButton() {
	Phone phone(PORTRAIT);
	QQuickItem *record = phone.item("recordButton"), *settings = phone.item("settingsButton");
	const bool offAlone = record && !record->isEnabled() && phone.text("recordButton") == QLatin1String("Record");
	PhoneSession *session = connectFake(phone);
	const bool on = record && record->isEnabled();
	const QRectF before = sceneRect(record), settingsBefore = sceneRect(settings);
	phone.tap(record);
	const bool started = QTest::qWaitFor([&] { return session && session->recording(); }, 3000);
	const bool ticks = QTest::qWaitFor([&] { return phone.text("recordButton") == QLatin1String("00:02"); }, 4000);
	const QQuickItem *face = within(record, QStringLiteral("recordFace"));
	const bool lit = face && near(face->property("color").value<QColor>(), PhoneTheme().badSoft(), 2);
	const bool still = before == sceneRect(record) && settingsBefore == sceneRect(settings);
	phone.tap(record);
	const bool stopped = QTest::qWaitFor([&] { return session && !session->recording(); }, 3000);
	const QQuickItem *notice = phone.item("savedBar");
	const bool said = QTest::qWaitFor([&] { return notice && notice->isVisible(); }, 2000)
			&& phone.text("savedText").startsWith(QStringLiteral("Saved · 00:0")) && phone.text("savedName").startsWith(QLatin1String("evre_"));
	const bool back = phone.text("recordButton") == QLatin1String("Record");
	if (session) {
		QFile::remove(session->recordFile());
		session->disconnectLink();
	}
	const bool offAgain = QTest::qWaitFor([&] { return record && !record->isEnabled(); }, 2000);
	check(offAlone && on && started && ticks && lit && still && stopped && said && back && offAgain,
			QStringLiteral("phone, Record in the header: off with no link (%1, %2), connected a tap records and it shows the "
					"time so far (%3 %4) on the danger's tone (%5), nothing moved (%6); a tap stops it (%7) and \"%8\" (%9)")
					.arg(offAlone).arg(offAgain).arg(started).arg(ticks).arg(lit).arg(still).arg(stopped && back)
					.arg(phone.text("savedText")).arg(said));
}

/* The header at 384 and 412 dp and the rail in the height a phone leaves it across (384 dp less its status bar: 356;
 * there "Log" ran into the link's box): every part whole and inside, 44 dp or more to the touch, none over another,
 * no text cut but a long device name; connected and recording, English and Arabic */
void checkBarsFit() {
	QStringList bad, seen;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), PORTRAIT, QSize(760, 384), QSize(760, 356) }) {
			const bool across = size.width() > size.height();
			Phone phone(size);
			PhoneSession *session = phone.session();
			for (int state = 0; state < 3; ++state) {
				const QString where = QStringLiteral("%1 %2 %3").arg(code, sizeText(size),
						QLatin1String(state == 0 ? "off" : state == 1 ? "connected" : "recording"));
				if (state == 1) {
					connectFake(phone);
					(void) QTest::qWaitFor([&] { return session && session->pollHz() > 0; }, 4000);
				} else if (state == 2 && session) {
					session->startRecord();
					(void) QTest::qWaitFor([&] { return session->recording(); }, 3000);
				}
				phone.settle(300);
				QQuickItem *bar = phone.item(across ? "navRail" : "header");
				QStringList names{ QStringLiteral("linkPill"), QStringLiteral("recordButton"), QStringLiteral("settingsButton") };
				if (across)
					names << QStringLiteral("tabRegisters") << QStringLiteral("tabChart") << QStringLiteral("tabMonitor")
						  << QStringLiteral("tabLog");
				QVector<QPair<QString, QRectF>> parts;
				for (const QString &name : names) {
					const QQuickItem *item = phone.item(name.toLatin1().constData());
					const QRectF r = sceneRect(item);
					if (!item || !item->isVisible() || r.width() < 43.9 || r.height() < 43.9
							|| !sceneRect(bar).adjusted(-0.5, -0.5, 0.5, 0.5).contains(r))
						bad << QStringLiteral("%1: %2 %3x%4 at %5,%6").arg(where, name).arg(r.width()).arg(r.height()).arg(r.left()).arg(r.top());
					for (const auto &other : std::as_const(parts)) {
						const QRectF over = other.second.intersected(r);
						if (over.width() > 0.5 && over.height() > 0.5) bad << QStringLiteral("%1: %2 over %3").arg(where, name, other.first);
					}
					parts.append({ name, r });
				}
				int texts = 0;
				for (const QString &text : textsOutside(phone.window, texts)) bad << where + QStringLiteral(": ") + text;
				for (const char *whole : { "screenTitle", "linkPillRate", "recordLabel", "tabName", "railLinkText" })
					for (QQuickItem *text : visibleNamed(bar, QLatin1String(whole)))
						if (text->property("truncated").toBool()) bad << QStringLiteral("%1: %2 cut").arg(where, QLatin1String(whole));
				if (state == 2)
					seen << QStringLiteral("%1: %2 high").arg(where).arg(across ? sceneRect(phone.item("tabLog")).height()
																					 : sceneRect(bar).height());
			}
			if (session) {
				session->stopRecord();
				(void) QTest::qWaitFor([&] { return !session->recording(); }, 3000);
				QFile::remove(session->recordFile());
				session->disconnectLink();
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, the header and the rail: the link's line, Record, Settings and the rail's tabs "
			"whole, 44 dp or more, none over another, at 384 x 832, 412 x 915, 760 x 384 and 760 x 356, not connected, "
			"connected and recording (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* each tab's orientation (A-16): as the phone is held (Android's unspecified: "any" here, the session's orientation ""). The
 * Monitor turned the screen by itself; it has a turn button now, a choice of its own. The Chart's turn button (upright over the plot's top end, across in the bar): Android asked for landscape while the
 * Chart shows, let go of on the Registers, asked again on the Chart, in a new window too (saved); a second tap lets go */
void checkOrientation() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	QStringList seen, bad;
	const auto last = [&] { return system.orientations.isEmpty() ? QStringLiteral("any") : system.orientations.constLast(); };
	const auto expect = [&](const Phone &phone, const char *what, const char *want) {
		seen << QStringLiteral("%1 %2").arg(QLatin1String(what), last());
		const QString held = QLatin1String(want) == QLatin1String("any") ? QString() : QLatin1String(want);
		if (last() != QLatin1String(want) || !phone.session() || phone.session()->orientation() != held) bad << seen.last();
	};
	{
		Phone phone(PORTRAIT);
		phone.tap(phone.item("tabChart"));
		expect(phone, "Chart", "any");
		phone.tap(phone.item("tabMonitor"));
		expect(phone, "Monitor", "any");
		QQuickItem *own = phone.item("monitorTurn");
		if (!own || !own->isVisible() || own->width() < 47.5 || own->height() < 47.5) bad << QStringLiteral("no turn button on the Monitor");
		phone.tap(own);
		expect(phone, "Monitor turned", "landscape");
		phone.tap(phone.item("tabRegisters"));
		expect(phone, "Registers", "any");
		phone.tap(phone.item("tabChart"));
		expect(phone, "Chart not turned with it", "any");
		phone.tap(phone.item("tabMonitor"));
		expect(phone, "Monitor again", "landscape");
		phone.tap(own);
		expect(phone, "Monitor turned back", "any");
		if (QSettings().value(QStringLiteral("phone/monitorTurned"), true).toBool()) bad << QStringLiteral("the Monitor's not saved");
		phone.tap(phone.item("tabLog"));
		expect(phone, "Log", "any");
		phone.tap(phone.item("tabChart"));
		QQuickItem *turn = phone.item("turnUpright");
		if (!turn || !turn->isVisible() || turn->width() < 47.5 || turn->height() < 47.5
				|| (phone.item("turnButton") && phone.item("turnButton")->isVisible()))
			bad << QStringLiteral("no turn button upright, or under 48 dp");
		phone.tap(turn);
		expect(phone, "Chart turned", "landscape");
		phone.tap(phone.item("tabRegisters"));
		expect(phone, "Registers", "any");
	}
	{
		Phone across(QSize(760, 384));
		across.tap(across.item("tabChart"));
		expect(across, "Chart in a new window", "landscape");
		QQuickItem *turn = across.item("turnButton");
		const bool lit = turn && turn->isVisible() && turn->property("chosen").toBool() && !across.item("turnUpright")->isVisible();
		if (!lit) bad << QStringLiteral("across the turn button not shown lit");
		across.tap(turn);
		expect(across, "turned back", "any");
		if (QSettings().value(QStringLiteral("phone/chartTurned"), true).toBool()) bad << QStringLiteral("not saved");
	}
	QSettings().remove(QStringLiteral("phone/chartTurned"));
	QSettings().remove(QStringLiteral("phone/monitorTurned"));
	PhoneSession::setSystemBridgeForTests(nullptr);
	check(bad.isEmpty(), QStringLiteral("phone, orientation: every screen as the phone is held; the Chart's and the Monitor's turn "
			"buttons ask for landscape, each for its own screen, kept in a new window, and give it back (%1) %2").arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

bool helpOpen(const Phone &phone) {
	const QObject *help = phone.object("helpScreen");
	return help && help->property("opened").toBool();
}

/* the drawer's Help button: the Help screen over the window, its list */
void openHelp(const Phone &phone) {
	phone.openSettings();
	phone.tap(phone.item("helpButton"));
	(void) QTest::qWaitFor([&] { return helpOpen(phone); }, 3000);
	phone.settle();
}

/* every topic of the phone's Help in both languages: the list holds them all, each opens its page (the desktop's, translated), the
 * back button goes to the list; every text of the list inside its row */
void checkHelpTopics() {
	QStringList bad;
	int seen = 0;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		Phone phone(PORTRAIT);
		openHelp(phone);
		QQuickItem *list = phone.item("helpList");
		const int rows = list ? list->property("count").toInt() : -1;
		if (!helpOpen(phone) || rows != help::phoneTopicCount()) bad << QStringLiteral("%1: %2 of %3 topics").arg(code).arg(rows).arg(help::phoneTopicCount());
		for (const QString &text : textsOutside(phone.window, seen)) bad << code + QStringLiteral(" list: ") + text;
		static const QRegularExpression arabic(QStringLiteral("[\\x{0600}-\\x{06FF}]"));
		for (int i = 0; i < help::phoneTopicCount(); ++i) {
			if (QObject *help = phone.object("helpScreen")) QMetaObject::invokeMethod(help, "show", Q_ARG(QVariant, i));
			phone.settle(150);
			QQuickItem *page = phone.item("helpText");
			const QString title = phone.text("helpTitle"), text = page ? page->property("text").toString() : QString();
			const double height = page ? page->property("contentHeight").toDouble() : 0;
			const bool translated = code == QLatin1String("en") || (title.contains(arabic) && text.contains(arabic));
			if (!page || !page->isVisible() || title != help::phoneTitle(i) || text.isEmpty() || height < 40 || !translated)
				bad << QStringLiteral("%1 topic %2 \"%3\": %4 px%5").arg(code).arg(i).arg(title).arg(height)
								.arg(translated ? "" : ", not translated");
		}
		phone.tap(phone.item("helpBack"));
		if (!phone.item("helpList") || !phone.item("helpList")->isVisible()) bad << code + QStringLiteral(": Back did not go to the list");
		/* the code in the phone's own fixed-pitch font, no "\u25b6" (Android's orange picture); one more back: Settings again */
		if (QObject *help = phone.object("helpScreen")) QMetaObject::invokeMethod(help, "show", Q_ARG(QVariant, 4));
		phone.settle(150);
		const QString code4 = phone.text("helpText");
		if (!code4.contains(PhoneTheme::monoFamily()) || code4.contains(QLatin1String("Cascadia")) || code4.contains(QChar(0x25b6)))
			bad << code + QStringLiteral(": the code's font, or the button's sign");
		pressBack(phone);
		pressBack(phone);
		if (!QTest::qWaitFor([&] { return !phone.object("helpScreen")->property("visible").toBool(); }, 2000) || !phone.settingsOpen())
			bad << code + QStringLiteral(": a back from the Help does not return to Settings");
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Help: the drawer's Help shows every topic of the phone's list (%1), each page "
			"in English and in Arabic, its title the topic's; Back goes to the list; the list's texts inside their rows %2")
			.arg(help::phoneTopicCount()).arg(bad.join(QStringLiteral(" | "))));
}


/* the topics the phone lists: its own first, then the desktop's that apply on a phone, none of the five desktop-only
 * ones (the Map editor, the API, the Dump, the command line, Keys & mouse); the desktop's dialog keeps its 14 topics,
 * in its order; the phone's topic in Arabic, its tags and markers as in the English */
void checkHelpPhoneList() {
	language::apply(*qApp, QStringLiteral("en"));
	const QStringList desktopTitles = { QStringLiteral("Getting started"), QStringLiteral("Connecting"),
			QStringLiteral("Polling & speed"), QStringLiteral("Fast streams"), QStringLiteral("Registers & writes"),
			QStringLiteral("Chart & recording"), QStringLiteral("Device maps"), QStringLiteral("Map editor"),
			QStringLiteral("API (MATLAB, LabVIEW, Python)"), QStringLiteral("Dump"), QStringLiteral("Monitor"),
			QStringLiteral("Log & pop-ups"), QStringLiteral("Command line"), QStringLiteral("Keys & mouse") };
	const QStringList desktopOnly = { QStringLiteral("Map editor"), QStringLiteral("API (MATLAB, LabVIEW, Python)"),
			QStringLiteral("Dump"), QStringLiteral("Command line"), QStringLiteral("Keys & mouse") };
	QStringList desktop, phone;
	for (int i = 0; i < help::topicCount(); ++i) desktop << help::title(i);
	for (int i = 0; i < help::phoneTopicCount(); ++i) phone << help::phoneTitle(i);
	QStringList wanted = { QStringLiteral("Using the phone app") };
	for (const QString &title : desktopTitles)
		if (!desktopOnly.contains(title)) wanted << title;
	const bool desktopSame = desktop == desktopTitles;
	const bool phoneList = phone == wanted;
	/* the desktop's pages are not the phone's: its own topic is in no page of the desktop */
	bool notOnDesktop = true;
	for (int i = 0; i < help::topicCount(); ++i)
		notOnDesktop = notOnDesktop && !help::page(i, Theme::colorsFor(true)).contains(QLatin1String("Using the phone app"));
	/* the phone's page in English and in Arabic: the same tags and markers (filled the same), Arabic in both */
	const auto tags = [](const QString &html) {
		static const QRegularExpression token(QStringLiteral("%[1-9][0-9]*|%[A-Z_]+%|<[^<>]+>"));
		QStringList found;
		for (auto it = token.globalMatch(html); it.hasNext();) found << it.next().captured();
		found.sort();
		return found;
	};
	const QString english = help::phonePage(0, Theme::colorsFor(true));
	language::apply(*qApp, QStringLiteral("ar"));
	const QString arabic = help::phonePage(0, Theme::colorsFor(true)), arabicTitle = help::phoneTitle(0);
	language::apply(*qApp, QStringLiteral("en"));
	static const QRegularExpression letters(QStringLiteral("[\x{0600}-\x{06FF}]"));
	const bool translated = arabic != english && arabic.contains(letters) && arabicTitle.contains(letters);
	const bool sameTags = !english.isEmpty() && tags(english) == tags(arabic);
	check(desktopSame && phoneList && notOnDesktop && translated && sameTags,
			QStringLiteral("phone, Help's list: \"Using the phone app\" first, then the desktop's topics but the Map editor, "
					"the API, the Dump, the command line and Keys & mouse (%1 topics: %2); the desktop's dialog keeps its %3 "
					"(same: %4, the phone's page in none: %5); the phone's page in Arabic (\"%6\": %7) with the English's "
					"tags and markers (%8)")
					.arg(phone.size()).arg(phone.join(QStringLiteral(", "))).arg(desktop.size()).arg(desktopSame)
					.arg(notOnDesktop).arg(arabicTitle).arg(translated).arg(sameTags));
}

/* Android's back (Qt::Key_Back), as the gesture sends it: accepted when it closed something. Not accepted to begin
 * with, as QGuiApplication delivers a key (a new event is accepted, and with no item in focus nothing ignores it: on
 * Linux the back at the root read as taken) */
bool pressBack(const Phone &phone) {
	QKeyEvent press(QEvent::KeyPress, Qt::Key_Back, Qt::NoModifier);
	press.setAccepted(false);
	QCoreApplication::sendEvent(phone.window, &press);
	QKeyEvent release(QEvent::KeyRelease, Qt::Key_Back, Qt::NoModifier);
	QCoreApplication::sendEvent(phone.window, &release);
	phone.settle();
	return press.isAccepted();
}

/* back closes in order: a Help page to its list, the Help, the drawer, the write sheet; with nothing open it is left to
 * Android, which leaves the app */
void checkBackOrder() {
	Phone phone(PORTRAIT);
	QStringList steps;
	openHelp(phone);
	if (QObject *help = phone.object("helpScreen")) QMetaObject::invokeMethod(help, "show", Q_ARG(QVariant, 2));
	phone.settle(150);
	pressBack(phone);
	const bool toList = helpOpen(phone) && phone.item("helpList")->isVisible();
	pressBack(phone);
	/* each popup's slide waited for by its state, not by a time: the Help gone before the menu button is tapped (while
	 * it fades it still covers the window), the drawer fully open before its back (drawerOpen: `opened`) */
	const QObject *help = phone.object("helpScreen");
	const bool helpClosed = !helpOpen(phone)
			&& QTest::qWaitFor([&] { return help && !help->property("visible").toBool(); }, 3000)
			&& phone.settingsOpen(); /* where it was opened */
	pressBack(phone);
	(void) QTest::qWaitFor([&] { return phone.drawerClosed("settingsDrawer"); }, 3000);
	phone.openDrawer();
	const bool drawerWasOpen = phone.drawerOpen();
	const bool drawerBack = pressBack(phone);
	const bool drawerClosed = QTest::qWaitFor([&] { return phone.drawerClosed(); }, 3000);
	phone.openSettings();
	const bool settingsBack = phone.settingsOpen() && pressBack(phone)
			&& QTest::qWaitFor([&] { return phone.drawerClosed("settingsDrawer"); }, 3000);
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	const bool sheetWasOpen = sheetOpen(phone);
	const bool sheetBack = pressBack(phone);
	const bool sheetClosed
			= QTest::qWaitFor([&] { return !phone.object("registerSheet")->property("visible").toBool(); }, 3000);
	search(phone, QString());
	const bool leftToAndroid = !pressBack(phone);
	check(toList && helpClosed && drawerWasOpen && drawerBack && drawerClosed && settingsBack && sheetWasOpen && sheetBack && sheetClosed
					&& leftToAndroid,
			QStringLiteral("phone, back: a Help page to the list (%1), the Help closed (%2), Connect closed (open %3, "
					"taken %4, closed %5), Settings closed (%10), the write sheet closed (open %6, taken %7, closed %8); with nothing open the "
					"back is left to Android, which leaves the app (%9)")
					.arg(toList).arg(helpClosed).arg(drawerWasOpen).arg(drawerBack).arg(drawerClosed).arg(sheetWasOpen)
					.arg(sheetBack).arg(sheetClosed).arg(leftToAndroid).arg(settingsBack));
}

/* a back on the Chart closes one thing, the topmost (the owner's phone: with the more menu open across, one back closed it
 * and brought the rail back too). On the whole window, the cursors on and their strip open: each of the Chart's menus and
 * sheets opened (the more menu, the window's list, a line's menu, the Y sheet, the Lines sheet, and a line's menu over
 * that sheet), a back closes it alone: the strip, the cursors and the hidden rail as before. Then a back closes the strip
 * (the cursors stay), the next brings the tabs back */
void checkBackOnChart() {
	QStringList seen, bad;
	Phone phone(QSize(760, 384));
	ChartItem *chart = chartWithFedLines(phone, 3);
	phone.tap(phone.item("cursorsButton"));
	const QQuickItem *strip = phone.item("measureStrip"), *rail = phone.item("navRail");
	const auto shown = [&](const char *popup) { return phone.object(popup) && phone.object(popup)->property("visible").toBool(); };
	const auto same = [&] { return strip && strip->isVisible() && rail && !rail->isVisible() && chart && chart->cursorsOn(); };
	const auto backCloses = [&](const char *popup, const char *under = nullptr) {
		const bool opened = QTest::qWaitFor([&] { return phone.object(popup) && phone.object(popup)->property("opened").toBool(); }, 3000);
		const bool taken = pressBack(phone);
		const bool closed = QTest::qWaitFor([&] { return !shown(popup); }, 3000);
		phone.settle(200);
		const bool stays = !under || shown(under);
		seen << QLatin1String(popup);
		if (!opened || !taken || !closed || !stays || !same())
			bad << QStringLiteral("%1: opened %2, taken %3, closed %4, what is under it stays %5, the rest as before %6")
					.arg(QLatin1String(popup)).arg(opened).arg(taken).arg(closed).arg(stays).arg(same());
	};
	phone.tap(phone.item("chartMore"));
	backCloses("moreMenu");
	phone.tap(phone.item("windowButton"));
	backCloses("windowMenu");
	phone.tap(phone.item("laneLine"));
	backCloses("chipMenu");
	tapMore(phone, "yButton");
	backCloses("ySheet");
	QObject *lines = phone.object("linesSheet");
	if (lines) QMetaObject::invokeMethod(lines, "open");
	(void) QTest::qWaitFor([&] { return lines && lines->property("opened").toBool(); }, 3000);
	phone.tap(phone.item("linesSheetMore"));
	backCloses("chipMenu", "linesSheet");
	backCloses("linesSheet");
	phone.tap(phone.item("addLines"));
	backCloses("plotSheet");
	const bool stripFirst = pressBack(phone) && !strip->isVisible() && !rail->isVisible() && chart && chart->cursorsOn();
	const bool thenTabs = pressBack(phone) && rail->isVisible();
	if (!stripFirst || !thenTabs) bad << QStringLiteral("then the strip %1, then the tabs %2").arg(stripFirst).arg(thenTabs);
	check(bad.isEmpty(), QStringLiteral("phone, back on the Chart: one back closes only the topmost (%1), then the strip, then "
			"brings the tabs back %2").arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* the owner's phone (Android 16): connected, nothing open, one back finished the activity and the process with it, the
 * link, the service and a recording. With a link (and with a recording) the back at the root moves the app to the
 * background and is taken; with no link it is left to Android, which closes the app; the window stays meanwhile */
void checkBackToBackground() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	bool connected = false, takenLinked = false, takenRecording = false, leftOff = false, windowStays = false;
	int linked = 0, recorded = 0, off = 0;
	QString where;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		connected = session && session->state() == PhoneSession::Connected;
		search(phone, QString());
		takenLinked = pressBack(phone);
		linked = system.toBack;
		if (session) session->startRecord();
		(void) QTest::qWaitFor([&] { return session && session->recording(); }, 3000);
		takenRecording = pressBack(phone);
		recorded = system.toBack;
		if (session) {
			session->stopRecord();
			(void) QTest::qWaitFor([&] { return !session->recording(); }, 3000);
			session->disconnectLink();
			(void) QTest::qWaitFor([&] { return session->state() == PhoneSession::Off; }, 3000);
		}
		leftOff = !pressBack(phone);
		off = system.toBack;
		windowStays = phone.window && phone.window->isVisible();
		const QQuickItem *focus = phone.window ? phone.window->activeFocusItem() : nullptr;
		where = QStringLiteral("in focus %1 %2, keyboard %3").arg(focus ? QLatin1String(focus->metaObject()->className()) : QLatin1String("none"),
				focus ? focus->objectName() : QString()).arg(QGuiApplication::inputMethod()->isVisible());
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
	check(connected && takenLinked && linked == 1 && takenRecording && recorded == 2 && leftOff && off == 2 && windowStays,
			QStringLiteral("phone, back: with nothing open a back moves the app to the background while connected (taken %1, "
					"moved %2) and while recording (taken %3, moved %4), the window kept; with no link it is left to "
					"Android, which closes the app (left %5, moved %6; %7)")
					.arg(takenLinked).arg(linked).arg(takenRecording).arg(recorded).arg(leftOff).arg(off).arg(where));
}

/* the owner's phone: typed in the search field, its keyboard up, one back quit the app while connected. A back with the
 * keyboard up (one stood for) only hides it and takes the focus off the field, the link kept and nothing moved to the
 * background; the next back, the keyboard gone, is the root's (the app to the background) */
void checkBackKeyboard() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	bool connected = false, focused = false, taken = false, unfocused = false, stayed = false, cleared = false, rootNext = false;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		connected = session && session->state() == PhoneSession::Connected;
		QQuickItem *field = phone.item("registerSearch");
		if (field) field->forceActiveFocus();
		phone.type("registerSearch", QStringLiteral("SUP"));
		fakeKeyboard(phone, 330);
		focused = field && field->hasActiveFocus();
		taken = pressBack(phone);
		unfocused = field && !field->hasActiveFocus();
		stayed = system.toBack == 0 && session && session->state() == PhoneSession::Connected;
		fakeKeyboard(phone, 0); /* Android hid it */
		/* the search it left is a step of its own */
		cleared = pressBack(phone) && system.toBack == 0 && phone.text("registerSearch").isEmpty();
		rootNext = pressBack(phone) && system.toBack == 1;
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
	check(connected && focused && taken && unfocused && stayed && cleared && rootNext,
			QStringLiteral("phone, back: with the keyboard up over the search field a back only hides it and takes the "
					"focus off the field (focused %1, taken %2, unfocused %3, still connected and not moved %4); the next "
					"back clears the search (%6), the one after is the root's, the app to the background (%5)")
					.arg(focused).arg(taken).arg(unfocused).arg(stayed).arg(rootNext).arg(cleared));
}

/* a tap on a row while the search field has the focus: the sheet, then the list has the focus, not the field (whose
 * keyboard came up again over the list after the old menu's Plot) */
void checkMenuFocus() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	QQuickItem *field = phone.item("registerSearch"), *list = phone.item("registerList");
	search(phone, QStringLiteral("SUPPLY_V"));
	if (field) field->forceActiveFocus();
	const bool focused = field && field->hasActiveFocus();
	phone.tap(regRow(phone, QStringLiteral("SUPPLY_V")));
	const bool opened = QTest::qWaitFor([&] { return sheetOpen(phone); }, 3000);
	phone.tap(phone.item("sheetPlot"));
	closeSheet(phone);
	const bool closed = !phone.object("registerSheet")->property("visible").toBool();
	phone.settle(200);
	const bool fieldLetGo = field && !field->hasActiveFocus();
	const bool listHas = list && list->hasActiveFocus();
	const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
	if (session && row >= 0) session->setPlot(row, false);
	search(phone, QString());
	check(focused && opened && closed && fieldLetGo && listHas,
			QStringLiteral("phone, Registers: after a row's sheet (Plot) the focus goes to the list, not back to the search "
					"field and its keyboard (field focused before %1, sheet opened %2 and closed %3, field let go %4, the list "
					"has it %5)").arg(focused).arg(opened).arg(closed).arg(fieldLetGo).arg(listHas));
	if (session) session->disconnectLink();
}

/* a back while a popup is still sliding in (its `opened` not yet true) closes it, as one fully open: it went to
 * Android before, and the app went to the background with the drawer half open. The drawer and the Help, each caught
 * in its slide */
void checkBackWhileOpening() {
	Phone phone(PORTRAIT);
	QStringList seen;
	bool ok = true;
	for (const char *name : { "connectDrawer", "settingsDrawer", "helpScreen" }) {
		QObject *popup = phone.object(name);
		if (!popup) {
			ok = false;
			seen << QLatin1String(name) + QStringLiteral(": not found");
			continue;
		}
		QMetaObject::invokeMethod(popup, "open");
		const bool caught = QTest::qWaitFor([&] {
			return popup->property("visible").toBool() && !popup->property("opened").toBool();
		}, 2000) && !popup->property("opened").toBool();
		const bool taken = pressBack(phone);
		const bool closed = QTest::qWaitFor([&] { return !popup->property("visible").toBool(); }, 3000);
		seen << QStringLiteral("%1: in its slide %2, back taken %3, closed %4").arg(QLatin1String(name)).arg(caught)
						.arg(taken).arg(closed);
		ok = ok && caught && taken && closed;
	}
	check(ok, QStringLiteral("phone, back: a popup still sliding in is closed by a back, not left to Android (%1)")
			.arg(seen.join(QStringLiteral("; "))));
}

/* ---- fixes from the review of the phone's line */

/* a board reset or plugged in again comes back under another name: Reconnect by itself finds it by its USB IDs */
void checkUsbBack() {
	FakeUsbBridge bridge;
	const QString renamed = QStringLiteral("/dev/bus/usb/001/003");
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (session) {
			session->setAutoReconnect(true);
			session->connectUsb(USB_DEVICE, 115200);
		}
		(void) QTest::qWaitFor([&] { return bridge.opens == 1 && bridge.sink; }, 3000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		const bool up = waitForState(session, PhoneSession::Connected, 3000);
		/* reset: gone, and back under the next number */
		bridge.list = { { renamed, 0x0483, 0x5740, QString() } };
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbGone(); });
		const bool again = QTest::qWaitFor([&] { return bridge.opens >= 2 && bridge.sink; }, 4000);
		const QString opened = bridge.lastOpened();
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		const bool back = waitForState(session, PhoneSession::Connected, 3000);
		const bool saved = QSettings().value(QStringLiteral("phone/usbDevice")).toString() == renamed;
		check(up && again && opened == renamed && back && saved && session->usbDevice() == renamed
						&& session->log()->contains(QStringLiteral("%1 is back as %2").arg(USB_DEVICE, renamed)),
				QStringLiteral("phone, USB back under another name: the board reset comes back as %1; the retry opens it by its USB "
						"IDs (\"%2\"), connected again, the new name saved and said in the Log").arg(renamed, opened));
		if (session) session->disconnectLink();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
}

/* A TCP device that takes the link and never answers: every request waits for its time */
class SilentDevice : public QObject {
public:
	std::atomic<quint16> port{ 0 };
	void start() {
		auto *server = new QTcpServer(this);
		QObject::connect(server, &QTcpServer::newConnection, this, [server] {
			while (QTcpSocket *client = server->nextPendingConnection()) {
				QObject::connect(client, &QTcpSocket::readyRead, client, [client] { client->readAll(); });
				QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
			}
		});
		if (server->listen(QHostAddress::LocalHost)) port = server->serverPort();
	}
};

/* no DEVICE_ID answer, then Disconnect: the drawer's line no longer says it is reading, and the read the disconnect
 * cancelled is not an error in the Log */
void checkDeviceLineAfterDisconnect() {
	OnThread<SilentDevice> device;
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) {
		session->setAutoReconnect(false);
		session->connectTcp(QStringLiteral("127.0.0.1"), device.stand->port, QString());
	}
	const bool reading = QTest::qWaitFor([&] { return session->deviceText() == QStringLiteral("reading the device ID…"); }, 3000);
	const bool up = session->state() == PhoneSession::Connecting && !session->connected(); /* open, and never green */
	if (session) session->disconnectLink();
	QTest::qWait(1500);
	const QString shown = phone.text("deviceText");
	const bool noError = session && !session->log()->contains(QStringLiteral("DEVICE_ID not read"));
	check(up && reading && shown == QLatin1String("Device ID not read yet") && noError,
			QStringLiteral("phone, device line after Disconnect: a device that never answers DEVICE_ID (\"reading the device "
					"ID…\"), then Disconnect: the drawer says \"%1\", the cancelled read is no error in the Log").arg(shown));
}

/* the write sheet takes a number as a phone's keypad types it: a decimal comma, Arabic digits; hex as typed */
void checkTypedNumbers() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	QStringList seen;
	bool ok = bool(session);
	struct Case { const char *reg; QString typed; QString wanted; };
	const Case cases[] = { { "SETPOINT", QStringLiteral("1,5"), QStringLiteral("1.5") },
		{ "FAN_SPEED", QStringLiteral("١٢"), QStringLiteral("12") },
		{ "FAN_SPEED", QStringLiteral("۴۵"), QStringLiteral("45") },
		{ "FAN_SPEED", QStringLiteral("0x1A"), QStringLiteral("26") } };
	for (const Case &c : cases) {
		const QString reg = QLatin1String(c.reg);
		openSheet(phone, reg);
		phone.type("sheetField", c.typed);
		phone.tap(phone.item("sheetApply"));
		const bool read = QTest::qWaitFor([&] { return modelValue(session, reg) == c.wanted; }, 3000);
		seen << QStringLiteral("%1 \"%2\" -> %3 (%4)").arg(reg, c.typed, modelValue(session, reg), phone.text("sheetAnswer"));
		ok = ok && read;
		closeSheet(phone);
	}
	check(ok, QStringLiteral("phone, typed numbers: a decimal comma and Arabic digits written as numbers, hex as typed: %1")
			.arg(seen.join(QStringLiteral("; "))));
	if (session) session->disconnectLink();
}



void checkMutedContrast() {
	QStringList bad, lows;
	int seen = 0;
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		double lowest = 99;
		{
			Phone phone(PORTRAIT);
			mutedContrast(phone, QStringLiteral("not connected"), lowest, bad, seen);
			PhoneSession *session = connectFake(phone);
			if (session) session->setWritesEnabled(true);
			phone.settle(600);
			mutedContrast(phone, QStringLiteral("registers"), lowest, bad, seen);
			openSheet(phone, QStringLiteral("FAN_SPEED"));
			QQuickItem *sheetFlick = phone.item("sheetFlick");
			mutedContrast(phone, QStringLiteral("sheet"), lowest, bad, seen, sheetFlick ? sheetFlick->parentItem() : nullptr);
			closeSheet(phone);
			phone.openDrawer();
			QQuickItem *drawerFlick = phone.item("drawerFlick");
			mutedContrast(phone, QStringLiteral("drawer"), lowest, bad, seen, drawerFlick ? drawerFlick->parentItem() : nullptr);
			phone.closeDrawer();
			phone.openSettings();
			QQuickItem *settingsFlick = phone.item("settingsFlick");
			mutedContrast(phone, QStringLiteral("settings"), lowest, bad, seen,
					settingsFlick ? settingsFlick->parentItem() : nullptr);
			phone.closeSettings();
			phone.tap(phone.item("tabLog"));
			mutedContrast(phone, QStringLiteral("log"), lowest, bad, seen);
			if (session) session->disconnectLink();
		}
		lows << QStringLiteral("%1 %2").arg(dark ? "dark" : "light").arg(lowest, 0, 'f', 2);
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	check(bad.isEmpty() && seen >= 20, QStringLiteral("phone, contrast: every muted text in the picture at least 4.5:1 against "
			"what is drawn under it, dark and light (%1 texts, lowest %2) %3")
			.arg(seen).arg(lows.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* ---- the chart, wired (B.3b): the session's lines, the legend, Y, fast lines, the empty state */

/* the legend's chip of a line, by its name */
QQuickItem *chip(const Phone &phone, const QString &name) {
	QQuickItem *legend = phone.item("legendStrip");
	QQuickItem *found = nullptr;
	forEachItem(legend, [&](QQuickItem *item) {
		if (found || item->objectName() != QLatin1String("legendChip")) return;
		const QQuickItem *label = within(item, QStringLiteral("chipName"));
		if (label && label->property("text").toString() == name) found = item;
	});
	return found;
}

/* the lanes' header lines in view: the names of their lines, top to foot */
QStringList laneNames(const Phone &phone) {
	QStringList names;
	for (const QQuickItem *name : visibleNamed(phone.item("chartArea"), QStringLiteral("laneName")))
		names << name->property("text").toString();
	return names;
}

int chipCount(const Phone &phone) {
	int n = 0;
	forEachItem(phone.item("legendStrip"), [&](QQuickItem *item) { n += item->objectName() == QLatin1String("legendChip"); });
	return n;
}

/* where a colour lies in the plot of a picture: its pixels, and the rows (device pixels) of the highest and lowest */
struct Seen {
	int pixels = 0, top = -1, bottom = -1, outside = 0;
};

/* line: the plot that line is drawn in (its lane's); -1 the whole */
QRectF plotInPicture(const ChartItem *chart, const QImage &image, int line = -1) {
	if (!chart) return QRectF();
	const qreal dpr = image.devicePixelRatio();
	const QRectF rect = line < 0 ? chart->plotRect() : chart->linePlot(line);
	const QRectF plot(chart->mapToScene(rect.topLeft()), rect.size());
	return QRectF(plot.x() * dpr, plot.y() * dpr, plot.width() * dpr, plot.height() * dpr);
}

/* outside: counted only inside `area` when one is given (the chart's area: the chips and buttons above it may show the
 * colour) */
Seen colourIn(const QImage &image, const QRectF &device, const QColor &colour, int tolerance = 8, const QRectF &area = QRectF()) {
	Seen seen;
	const QRectF room = device.adjusted(-1, -1, 1, 1);
	for (int y = 0; y < image.height(); ++y)
		for (int x = 0; x < image.width(); ++x) {
			if (!near(image.pixelColor(x, y), colour, tolerance)) continue;
			const QPointF p(x + 0.5, y + 0.5);
			if (device.contains(p)) {
				++seen.pixels;
				if (seen.top < 0) seen.top = y;
				seen.bottom = y;
			} else if (!room.contains(p) && (area.isNull() || area.contains(p))) {
				++seen.outside;
			}
		}
	return seen;
}

/* the fake device's SUPPLY_V and SUPPLY_I plotted (B.2's Plot: the session's setPlot), polled, then the link closed
 * (its lines and samples stay) and the view held: the session's lines on the chart, binned as the desktop bins */
void checkChartPlotted() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	Phone phone(LANDSCAPE);
	PhoneSession *session = connectFake(phone);
	ChartItem *chart = showChart(phone);
	const int voltRow = modelRow(session, QStringLiteral("SUPPLY_V")), ampRow = modelRow(session, QStringLiteral("SUPPLY_I"));
	const bool plotted = session && voltRow >= 0 && ampRow >= 0 && session->setPlot(voltRow, true) && session->setPlot(ampRow, true);
	const int volt = session && voltRow >= 0 ? int(regKey(session->registers()->rows()[voltRow].def)) : -1;
	const int amp = session && ampRow >= 0 ? int(regKey(session->registers()->rows()[ampRow].def)) : -1;
	if (chart) chart->setWindowSeconds(10);
	QTest::qWait(2000);
	const qsizetype polled = chart && chart->series(volt) ? chart->series(volt)->times.size() : 0;
	/* the link closed: nothing more comes, the lines and their samples stay (the desktop's way) */
	if (session) session->disconnectLink();
	(void) waitForState(session, PhoneSession::Off, 3000);
	QTest::qWait(300);
	const qsizetype kept = chart && chart->series(volt) ? chart->series(volt)->times.size() : 0;
	if (chart) chart->setLive(false);
	chartFrame(phone, chart, 3);
	const ChartData::Series *s = chart ? chart->series(volt) : nullptr;
	const QVector<ChartData::Bin> phoneBins = chart ? chart->bins(volt) : QVector<ChartData::Bin>();
	const QVector<ChartData::Bin> desktop = s ? desktopBins(s->times, s->values, chart->viewStart(), chart->viewEnd(),
			chart->columns()) : QVector<ChartData::Bin>();
	const ThemeColors colors = Theme::colorsFor(true);
	const QColor first = chart ? chart->lineColour(volt) : QColor(), second = chart ? chart->lineColour(amp) : QColor();
	const bool coloured = first == colors.series.value(0) && second == colors.series.value(1);
	check(plotted && chart && chart->lineCount() == 2 && s && s->name == QLatin1String("SUPPLY_V")
					&& s->unit == QLatin1String("V") && polled >= 8 && !phoneBins.isEmpty() && sameBins(phoneBins, desktop)
					&& coloured,
			QStringLiteral("phone, chart: Plot on two registers gives two lines in the theme's first series colours (%1, %2), "
					"named with their units; the session's samples (%3 in 2 s at 100 ms) binned as the desktop chart bins "
					"them (%4 bins against %5)").arg(first.name(), second.name()).arg(polled).arg(phoneBins.size())
					.arg(desktop.size()));
	check(chart && chart->lineCount() == 2 && kept >= polled && kept > 0 && session && !session->connected(),
			QStringLiteral("phone, chart: a disconnect keeps the lines and their samples, as the desktop does (%1 samples "
					"before, %2 after)").arg(polled).arg(kept));

	/* the legend: a chip per line, its name and latest value in view with its unit (the desktop's number) */
	phone.settle(400);
	double latest = 0;
	const bool any = s && ChartData::latestInView(*s, chart->viewStart(), chart->viewEnd(), latest);
	const QString want = any ? ChartData::number(latest) + QStringLiteral(" V") : QStringLiteral("?");
	QQuickItem *voltChip = chip(phone, QStringLiteral("SUPPLY_V"));
	const QQuickItem *value = within(voltChip, QStringLiteral("chipValue"));
	const QString shown = value ? value->property("text").toString() : QString();
	check(chipCount(phone) == 2 && voltChip && chip(phone, QStringLiteral("SUPPLY_I")) && shown == want,
			QStringLiteral("phone, legend: a chip per line, SUPPLY_V's showing its latest value in view with its unit "
					"(\"%1\", want \"%2\")").arg(shown, want));
}

/* a fed line's chip tapped: the line hidden (none of its colour in the plot, the chip's dot a ring), tapped again:
 * drawn again */
void checkChartHide() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	QVector<double> times, values;
	sine(5, 20, times, values);
	if (chart) {
		chart->setWindowSeconds(10);
		chart->addLine(1, SINE_COLOUR, QStringLiteral("SINE"), QStringLiteral("V"));
		chart->appendSamples(1, times, values);
	}
	chartFrame(phone, chart, 3);
	phone.settle(300);
	QImage image = phone.grab();
	const int before = colourIn(image, plotInPicture(chart, image), SINE_COLOUR).pixels;
	QQuickItem *sineChip = chip(phone, QStringLiteral("SINE"));
	const QQuickItem *name = within(sineChip, QStringLiteral("chipName"));
	if (name) phone.tap(name->mapToScene(QPointF(name->width() / 2, name->height() / 2)));
	chartFrame(phone, chart, 3);
	const bool hidden = chart && !chart->lineShown(1);
	image = phone.grab();
	const int whileHidden = colourIn(image, plotInPicture(chart, image), SINE_COLOUR).pixels;
	const QQuickItem *dot = within(chip(phone, QStringLiteral("SINE")), QStringLiteral("chipDot"));
	const bool ring = dot && dot->property("color").value<QColor>().alpha() == 0;
	if (name) phone.tap(name->mapToScene(QPointF(name->width() / 2, name->height() / 2)));
	chartFrame(phone, chart, 3);
	image = phone.grab();
	const int after = colourIn(image, plotInPicture(chart, image), SINE_COLOUR).pixels;
	check(before > 100 && hidden && whileHidden == 0 && ring && chart->lineShown(1) && after > 100,
			QStringLiteral("phone, legend: a tap on a chip hides its line (%1 pixels of its colour in the plot, then %2; the "
					"chip's dot a ring: %4) and a second tap draws it again (%3, shown %5, %6 bins)").arg(before).arg(whileHidden)
					.arg(after).arg(ring).arg(chart && chart->lineShown(1)).arg(chart ? chart->bins(1).size() : -1));
}

/* the chip's "..." menu: Take off the chart unplots the register, as the card's menu does */
void checkChartUnplot() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	Phone phone(LANDSCAPE);
	PhoneSession *session = phone.session();
	ChartItem *chart = showChart(phone);
	const int voltRow = modelRow(session, QStringLiteral("SUPPLY_V")), ampRow = modelRow(session, QStringLiteral("SUPPLY_I"));
	if (session && voltRow >= 0 && ampRow >= 0) {
		session->setPlot(voltRow, true);
		session->setPlot(ampRow, true);
	}
	phone.settle(300);
	const int linesBefore = chart ? chart->lineCount() : 0;
	QQuickItem *more = within(chip(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("chipMore"));
	int dots = 0; /* the drawn chevron */
	forEachItem(more, [&](QQuickItem *item) { dots += item->objectName() == QLatin1String("chipArrow"); });
	/* touch targets: the chip and its "..." at least 48 dp (the drawn chip is 40) */
	const QQuickItem *toggle = within(chip(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("chipToggle"));
	const bool targets = more && more->width() >= 47.5 && more->height() >= 47.5 && toggle && toggle->height() >= 47.5;
	phone.tap(more);
	QObject *menu = phone.object("chipMenu");
	const bool open = menu && menu->property("opened").toBool();
	const QString unplotText = phone.text("chipMenuUnplot");
	phone.tap(phone.item("chipMenuUnplot"));
	phone.settle(300);
	const bool off = session && voltRow >= 0 && !session->registers()->rows()[voltRow].plot;
	const bool ampStays = session && ampRow >= 0 && session->registers()->rows()[ampRow].plot;
	check(targets && linesBefore == 2 && dots == 1 && open && unplotText == QLatin1String("Take off the chart") && off && ampStays
					&& chart->lineCount() == 1 && chipCount(phone) == 1 && !chip(phone, QStringLiteral("SUPPLY_V"))
					&& phone.text("chartNoticeText") == QLatin1String("SUPPLY_V off the chart"),
			QStringLiteral("phone, legend: the chip's \"▾\" button (a drawn chevron: %1; it and the chip 48 dp high) opens a menu whose Take off the "
					"chart unplots the register (%2 lines -> %3, its card's Plot off, the other kept, \"%4\")")
					.arg(dots).arg(linesBefore).arg(chart ? chart->lineCount() : -1).arg(phone.text("chartNoticeText")));
	if (session && ampRow >= 0) session->setPlot(ampRow, false);
}

/* Clear: every line's samples go, the lines stay */
void checkChartClear() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	QVector<double> times, values;
	sine(5, 20, times, values);
	if (chart) {
		chart->addLine(1, SINE_COLOUR, QStringLiteral("SINE"), QStringLiteral("V"));
		chart->appendSamples(1, times, values);
	}
	chartFrame(phone, chart);
	const bool hadBins = chart && !chart->bins(1).isEmpty();
	tapMore(phone, "chartClear");
	chartFrame(phone, chart);
	const QImage image = phone.grab();
	const int pixels = colourIn(image, plotInPicture(chart, image), SINE_COLOUR).pixels;
	check(hadBins && chart->lineCount() == 1 && chart->series(1) && chart->series(1)->times.isEmpty()
					&& chart->bins(1).isEmpty() && pixels == 0 && chipCount(phone) == 1,
			QStringLiteral("phone, chart: Clear empties every line (no samples, no bins, %1 pixels of it) and keeps the "
					"lines (%2, its chip too)").arg(pixels).arg(chart ? chart->lineCount() : -1));
}

/* Y: Auto spans the values in view; off, the sheet's Min and Max hold the axis, and the line's rows move to where
 * those values put them */
void checkChartYRange() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	QVector<double> times, values; /* 0.5 .. 3.5 */
	sine(5, 20, times, values);
	if (chart) {
		chart->setWindowSeconds(10);
		chart->addLine(1, SINE_COLOUR, QStringLiteral("SINE"), QStringLiteral("V"));
		chart->appendSamples(1, times, values);
	}
	chartFrame(phone, chart, 3);
	/* the line's highest and lowest rows where the axis puts 3.5 and 0.5, give or take the line's width and a pixel */
	auto rowsRight = [&](QString &said) {
		const QImage image = phone.grab();
		const qreal dpr = image.devicePixelRatio();
		const Seen seen = colourIn(image, plotInPicture(chart, image), SINE_COLOUR);
		const double top = chart->mapToScene(QPointF(0, chart->plotRect().bottom() - (3.5 - chart->yLow())
				/ (chart->yHigh() - chart->yLow()) * chart->plotRect().height())).y() * dpr;
		const double bottom = chart->mapToScene(QPointF(0, chart->plotRect().bottom() - (0.5 - chart->yLow())
				/ (chart->yHigh() - chart->yLow()) * chart->plotRect().height())).y() * dpr;
		const double slack = (ChartItem::LINE_WIDTH / 2 + 1.5) * dpr;
		said = QStringLiteral("Y %1 .. %2: rows %3 .. %4, want %5 .. %6").arg(chart->yLow(), 0, 'f', 2)
				.arg(chart->yHigh(), 0, 'f', 2).arg(seen.top).arg(seen.bottom).arg(top, 0, 'f', 1).arg(bottom, 0, 'f', 1);
		return seen.pixels > 0 && std::fabs(seen.top - top) <= slack && std::fabs(seen.bottom - bottom) <= slack;
	};
	QString autoSaid, manualSaid;
	const bool autoOn = chart && chart->yAuto();
	/* Auto: the values in view and a twentieth of their span each side */
	const bool spans = chart && std::fabs(chart->yLow() - (0.5 - 0.15)) < 0.02 && std::fabs(chart->yHigh() - (3.5 + 0.15)) < 0.02;
	const bool autoRows = chart && rowsRight(autoSaid);
	/* the more menu's Y range opens the sheet with the range drawn; Min 0 and Max 10 applied */
	const QString autoText = rowSays(phone, "yButton");
	tapMore(phone, "yButton");
	QObject *sheet = phone.object("ySheet");
	const bool sheetOpen = sheet && sheet->property("opened").toBool();
	const bool stillAuto = chart && chart->yAuto(); /* nothing applied yet */
	phone.type("yMinField", QStringLiteral("0"));
	phone.type("yMaxField", QStringLiteral("10"));
	phone.tap(phone.item("ySheetApply"));
	chartFrame(phone, chart, 3);
	const bool manual = chart && !chart->yAuto() && chart->yLow() == 0 && chart->yHigh() == 10;
	const bool manualRows = chart && rowsRight(manualSaid);
	const QString rangeText = rowSays(phone, "yButton");
	/* a max under the min is refused with a reason */
	tapMore(phone, "yButton");
	phone.type("yMinField", QStringLiteral("5"));
	phone.type("yMaxField", QStringLiteral("1"));
	phone.tap(phone.item("ySheetApply"));
	const QString refused = phone.text("ySheetError");
	/* Auto again: the sheet's Auto, the sheet closed */
	phone.tap(phone.item("ySheetAuto"));
	chartFrame(phone, chart, 3);
	const bool autoAgain = chart && chart->yAuto() && chart->yHigh() < 4 && !phone.object("ySheet")->property("visible").toBool()
			&& rowSays(phone, "yButton") == QLatin1String("Y range: Auto");
	check(autoOn && spans && autoRows && sheetOpen && stillAuto && manual && manualRows && autoText == QLatin1String("Y range: Auto")
					&& rangeText == QLatin1String("Y range: 0 to 10") && refused == QLatin1String("Max must be above min.") && autoAgain,
			QStringLiteral("phone, chart Y: Auto spans the values in view (%1, the button \"%5\"), its sheet's Min 0 and Max 10 "
					"hold it (%2; \"%3\"), a max under the min is refused (\"%4\"), the sheet's Auto spans the values again")
					.arg(autoSaid, manualSaid, rangeText, refused, autoText));
}

/* a fast line's bins as the desktop's check compares them (ChartView::freshBins against lastBins) */
bool sameFastBins(const QVector<ChartData::Bin> &a, const QVector<ChartData::Bin> &b) {
	if (a.size() != b.size()) return false;
	for (qsizetype i = 0; i < a.size(); ++i) {
		const ChartData::Bin &x = a[i], &y = b[i];
		if (x.t0 != y.t0 || x.t1 != y.t1 || x.min != y.min || x.max != y.max || x.count != y.count || x.gap != y.gap
				|| x.bar != y.bar)
			return false;
	}
	return true;
}

/* a map with a stream (maps/example_fast.json) against evre_fake_fast: Fast lines lists its channels, one plotted
 * switches the stream on, its records drawn as the desktop's binFast bins them */
void checkChartFast() {
	const QString fastMap = phone::mapsFolder() + QStringLiteral("/example_fast.json");
	QProcess fake;
	fake.start(QCoreApplication::applicationDirPath() + QStringLiteral("/evre_fake_fast"),
			{ QString::number(FAKE_FAST_PORT), fastMap });
	const bool started = fake.waitForStarted(3000);
	/* listening: a busy run took longer than half a second to open the port */
	(void) QTest::qWaitFor([&] {
		QTcpSocket probe;
		probe.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		return probe.waitForConnected(200);
	}, 5000);
	QTest::qWait(300);
	{
		Phone phone(LANDSCAPE);
		PhoneSession *session = phone.session();
		ChartItem *chart = showChart(phone);
		const bool loaded = session && session->loadMap(fastMap);
		if (session) {
			session->setPolling(true);
			session->setIntervalMs(100);
			session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT, QString());
		}
		const bool connected = waitForState(session, PhoneSession::Connected);
		phone.settle(300);
		const QQuickItem *button = phone.item("fastLinesButton");
		const bool offered = button && button->property("offered").toBool() && button->height() >= 47.5;
		tapMore(phone, "fastLinesButton");
		phone.settle(300);
		QStringList names;
		QQuickItem *first = nullptr;
		forEachItem(topItem(phone.window), [&](QQuickItem *item) {
			if (item->objectName() != QLatin1String("fastChannel") || !item->isVisible()) return;
			names << item->property("text").toString();
			if (!first) first = item;
		});
		phone.tap(first);
		/* the sheet stays, for another channel */
		const bool stays = phone.object("fastMenu") && phone.object("fastMenu")->property("opened").toBool();
		if (QObject *sheet = phone.object("fastMenu")) QMetaObject::invokeMethod(sheet, "close");
		(void) QTest::qWaitFor([&] { return !phone.object("fastMenu")->property("visible").toBool(); }, 3000);
		const int id = PhoneSession::fastLineId(0, 0);
		const bool line = chart && chart->hasLine(id);
		if (chart) chart->setWindowSeconds(10);
		(void) QTest::qWaitFor([&] {
			const fast::Store *store = session ? session->fastStore(0) : nullptr;
			return store && store->hasTime() && store->size() > 20000;
		}, 10000);
		/* nothing more comes while the bins are compared */
		if (session) session->disconnectLink();
		(void) waitForState(session, PhoneSession::Off, 3000);
		QTest::qWait(300);
		if (chart) chart->setLive(false);
		chartFrame(phone, chart, 3);
		const fast::Store *store = session ? session->fastStore(0) : nullptr;
		const qsizetype records = store ? store->size() : 0;
		const ChartData::Series *s = chart ? chart->series(id) : nullptr;
		ChartData::BinnedLine fresh;
		std::atomic<qint64> counted{ 0 };
		if (s) ChartData::binFast(*s, chart->viewStart(), chart->viewEnd(), chart->columns(), fresh, nullptr, counted);
		const QVector<ChartData::Bin> phoneBins = chart ? chart->bins(id) : QVector<ChartData::Bin>();
		phone.settle(300);
		const QImage image = phone.grab();
		const Seen seen = chart ? colourIn(image, plotInPicture(chart, image, id), chart->lineColour(id), 6,
				areaInPicture(phone, image)) : Seen();
		const QString chipName = laneNames(phone).value(0);
		check(started && loaded && connected && offered && stays && names == QStringList{ QStringLiteral("ADC.I_LOAD (A)"),
						QStringLiteral("ADC.V_BUS (V)") } && line && records > 20000 && s && s->fast
						&& !phoneBins.isEmpty() && sameFastBins(phoneBins, fresh.bins) && seen.pixels > 200 && seen.outside == 0
						&& chipName == QLatin1String("ADC.I_LOAD"),
				QStringLiteral("phone, fast lines: a map with a stream offers Fast lines (%1); a channel chosen switches the "
						"stream on (%2 records from evre_fake_fast), its line binned as the desktop's binFast bins it (%3 "
						"bins against %4) and drawn in its colour inside the plot (%5 pixels, %6 elsewhere in the chart's area)")
						.arg(names.join(QStringLiteral(", "))).arg(records).arg(phoneBins.size()).arg(fresh.bins.size())
						.arg(seen.pixels).arg(seen.outside)
						+ (records > 20000 || !session ? QString() : QStringLiteral(" [the Log: %1]").arg(session->log()->text().right(400))));
		if (session) {
			session->setFastPlot(0, 0, false);
			session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
		}
	}
	fake.kill();
	fake.waitForFinished(3000);
}

/* no line: the plot shows the chart's icon, "No lines yet" and what to do; its button opens the sheet of lines there */
void checkChartEmpty() {
	Phone phone(PORTRAIT);
	showChart(phone);
	QQuickItem *empty = phone.item("chartEmpty");
	const bool shown = empty && empty->isVisible() && phone.item("chartEmptyIcon") && phone.item("chartEmptyIcon")->isVisible()
			&& phone.item("chartEmptyIcon")->property("kind").toString() == QLatin1String("chart");
	const QString title = phone.text("chartEmptyTitle"), text = phone.text("chartEmptyText");
	const bool chartTab = phone.item("screens") && phone.item("screens")->property("currentIndex").toInt() == 1;
	phone.tap(phone.item("chartEmptyButton"));
	const QObject *sheet = phone.object("plotSheet");
	const bool opened = sheet && QTest::qWaitFor([&] { return sheet->property("opened").toBool(); }, 3000);
	const int tab = phone.item("screens") ? phone.item("screens")->property("currentIndex").toInt() : -1;
	check(shown && chartTab && title == QLatin1String("No lines yet")
					&& text == QLatin1String("Choose the registers to draw. A register's own page has Plot too.") && opened && tab == 1,
			QStringLiteral("phone, chart: with no line the plot shows its icon, \"%1\" and \"%2\", and its Choose lines "
					"button opens the sheet of lines over the chart (tab %3)").arg(title, text).arg(tab));
}

/* both themes: a line in the theme's series colour, its chip on the surface with its name in the text colour */
void checkChartLegendThemes() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	QStringList seen;
	bool ok = true;
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		Phone phone(LANDSCAPE);
		ChartItem *chart = showFedChart(phone);
		QVector<double> times, values;
		sine(5, 20, times, values);
		if (chart) {
			chart->setWindowSeconds(10);
			chart->addThemedLine(1, 0, QStringLiteral("SINE"), QStringLiteral("V"));
			chart->appendSamples(1, times, values);
		}
		chartFrame(phone, chart, 3);
		phone.settle(300);
		const ThemeColors colors = Theme::colorsFor(dark);
		const QImage image = phone.grab();
		const Seen line = colourIn(image, plotInPicture(chart, image), colors.series.value(0), 4);
		QQuickItem *sineChip = chip(phone, QStringLiteral("SINE"));
		const QQuickItem *name = within(sineChip, QStringLiteral("chipName"));
		/* the chip's face between its dot and its name's start, in the face's middle (drawn 3 .. 31): its colour */
		const QColor face = sineChip ? Phone::pixel(image, sineChip->mapToScene(QPointF(23, 17))) : QColor();
		const QColor nameColour = name ? name->property("color").value<QColor>() : QColor();
		const bool good = line.pixels > 100 && near(face, colors.surface, 3) && nameColour == colors.text;
		seen << QStringLiteral("%1: line %2 px of %3, chip %4 (%5), name %6").arg(dark ? "dark" : "light")
				.arg(line.pixels).arg(colors.series.value(0).name(), face.name(), colors.surface.name(), nameColour.name());
		ok = ok && good;
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	check(ok, QStringLiteral("phone, chart themes: the line in the theme's first series colour, its chip on the theme's "
			"surface with its name in the text colour, dark and light (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* the chart's pictures for the eye: two plotted registers, a hidden line, Manual Y, the empty state, a chip's menu, six
 * lines (the legend at its start and at its end), a card's menu; both themes and languages, portrait and landscape:
 * <prefix>_<en|ar>_<dark|light>_chart_<case>_<portrait|landscape>.png */
void saveChartPictures(const QString &prefix) {
	const OnePlot one; /* the one plot and its legend; the lanes: saveChartRedesignPictures */
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			for (QSize size : { PORTRAIT, LANDSCAPE }) {
				const QString name = QStringLiteral("%1_%2_%3_chart_").arg(prefix, code, dark ? "dark" : "light");
				const QString orient = size == PORTRAIT ? QStringLiteral("_portrait.png") : QStringLiteral("_landscape.png");
				{
					Phone phone(size);
					showChart(phone);
					phone.grab().save(name + QStringLiteral("empty") + orient);
				}
				Phone phone(size);
				PhoneSession *session = connectFake(phone);
				ChartItem *chart = showChart(phone);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(6000);
				phone.grab().save(name + QStringLiteral("two") + orient);
				const int row = modelRow(session, QStringLiteral("TEMPERATURE"));
				if (chart && session && row >= 0) chart->setLineShown(int(regKey(session->registers()->rows()[row].def)), false);
				phone.settle(500);
				phone.grab().save(name + QStringLiteral("hidden") + orient);
				if (chart) chart->setLineShown(int(regKey(session->registers()->rows()[row].def)), true);
				if (chart) chart->setYRange(0, 30);
				phone.settle(1500); /* the switch's handle slides slowly on a desktop of its own */
				phone.grab().save(name + QStringLiteral("manual") + orient);
				/* a popup's animations run slower on a desktop of its own: waited for, not timed */
				QObject *sheet = phone.object("ySheet");
				if (sheet) QMetaObject::invokeMethod(sheet, "openFor");
				(void) QTest::qWaitFor([&] { return sheet && sheet->property("opened").toBool(); }, 3000);
				phone.settle(300);
				phone.grab().save(name + QStringLiteral("ysheet") + orient);
				if (sheet) QMetaObject::invokeMethod(sheet, "close");
				(void) QTest::qWaitFor([&] { return sheet && !sheet->property("visible").toBool(); }, 3000);
				phone.tap(within(chip(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("chipMore")));
				QObject *menu = phone.object("chipMenu");
				(void) QTest::qWaitFor([&] { return menu && menu->property("opened").toBool(); }, 3000);
				phone.settle(300);
				phone.grab().save(name + QStringLiteral("chipmenu") + orient);
				if (menu) QMetaObject::invokeMethod(menu, "close");
				(void) QTest::qWaitFor([&] { return menu && !menu->property("visible").toBool(); }, 3000);
				/* six lines: whole chips and "+N", then the Lines sheet */
				if (chart) chart->setProperty("yAuto", true);
				for (const char *reg : { "SUPPLY_I", "PRESSURE", "SETPOINT", "MOTOR_SPEED" }) {
					const int more = modelRow(session, QLatin1String(reg));
					if (session && more >= 0) session->setPlot(more, true);
				}
				QTest::qWait(4000);
				phone.grab().save(name + QStringLiteral("six") + orient);
				/* the legend's "+N": every line in the Lines sheet */
				phone.tap(phone.item("legendMore"));
				phone.settle(700);
				phone.grab().save(name + QStringLiteral("sixend") + orient);
				if (QObject *lines = phone.object("linesSheet")) QMetaObject::invokeMethod(lines, "close");
				phone.settle(500);
				/* a plotted register's sheet on the Registers screen: its trend, Take off the chart */
				phone.tap(phone.item("tabRegisters"));
				openSheet(phone, QStringLiteral("SUPPLY_V"));
				phone.settle(300);
				phone.grab().save(name + QStringLiteral("regsheet") + orient);
				closeSheet(phone);
				search(phone, QString());
				if (session) session->disconnectLink();
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* ---- B.4: the cursors and their readouts, the Monitor */

/* a fed sine (and a second line, its double) in a 10 s view, the cursors placed by their button */
ChartItem *chartWithCursors(const Phone &phone, QVector<double> &times, QVector<double> &values) {
	ChartItem *chart = showFedChart(phone);
	sine(5, 20, times, values);
	QVector<double> doubled = values;
	for (double &v : doubled) v *= 2;
	if (chart) {
		chart->setWindowSeconds(10);
		chart->addLine(1, SINE_COLOUR, QStringLiteral("SINE"), QStringLiteral("V"));
		chart->addLine(2, Qt::cyan, QStringLiteral("DOUBLE"), QStringLiteral("A"));
		chart->appendSamples(1, times, values);
		chart->appendSamples(2, times, doubled);
	}
	chartFrame(phone, chart, 3);
	phone.tap(phone.item("cursorsButton"));
	chartFrame(phone, chart, 2);
	return chart;
}

/* a finger on an item's middle, dragged by dx in steps */
void dragItem(const Phone &phone, QQuickItem *on, double dx) {
	static QPointingDevice *finger = QTest::createTouchDevice();
	if (!on) return;
	const QPointF c = on->mapToScene(QPointF(on->width() / 2, on->height() / 2));
	QTest::touchEvent(phone.window, finger).press(0, c.toPoint(), phone.window.data());
	QTest::qWait(20);
	const int steps = 15;
	for (int i = 1; i <= steps; ++i) {
		QTest::touchEvent(phone.window, finger).move(0, (c + QPointF(dx * i / steps, 0)).toPoint(), phone.window.data());
		QTest::qWait(16);
	}
	QTest::touchEvent(phone.window, finger).release(0, (c + QPointF(dx, 0)).toPoint(), phone.window.data());
	QTest::qWait(80);
}

/* the Measure strip's cell of a line, by the line's name and the cell's (measureA, measureB, measureDelta, measureMin,
 * measureMax, measureMean, measureRms, measureStd, measureP2p); null: no such line, or the column is not there */
QQuickItem *stripCell(const Phone &phone, const QString &line, const char *part) {
	int row = -1;
	forEachItem(phone.item("measureStrip"), [&](QQuickItem *item) {
		if (item->objectName() != QLatin1String("measureNameCell")) return;
		const QQuickItem *label = within(item, QStringLiteral("measureName"));
		if (label && label->property("text").toString() == line) row = item->property("index").toInt();
	});
	QQuickItem *found = nullptr;
	forEachItem(phone.item("measureStrip"), [&](QQuickItem *item) {
		if (!found && row >= 0 && item->objectName() == QLatin1String(part) && item->property("index").toInt() == row) found = item;
	});
	return found;
}

/* its text; "": the line has no sample there (its row says so in place of the cells) */
QString stripText(const Phone &phone, const QString &line, const char *part) {
	const QQuickItem *cell = stripCell(phone, line, part);
	return cell && cell->isVisible() ? cell->property("text").toString() : QString();
}

/* a Text's letters in the window: its own width, at the side it is aligned to */
QRectF lettersOf(const QQuickItem *text) {
	if (!text) return QRectF();
	const QRectF r = sceneRect(text);
	const double w = text->property("contentWidth").toDouble();
	const int align = text->property("effectiveHorizontalAlignment").toInt();
	return QRectF(align & Qt::AlignRight ? r.right() - w : r.left(), r.top(), w, r.height());
}

/* the samples of a line (times rising) in [t0, t1]: the first and the last there */
bool spanIn(const QVector<double> &times, double t0, double t1, double &first, double &last) {
	const qsizetype k0 = std::lower_bound(times.begin(), times.end(), t0) - times.begin();
	const qsizetype k1 = std::upper_bound(times.begin(), times.end(), t1) - times.begin() - 1;
	if (k0 > k1) return false;
	first = times[k0];
	last = times[k1];
	return true;
}

/* the Cursors button: A at a quarter and B at three quarters of the samples in view (here the whole view), the view
 * held; both drawn there with their tags in the time axis' row, 48 dp to the touch; the Measure strip opens with them; a
 * second tap takes them off, and the strip */
void checkCursorButtons() {
	Phone phone(LANDSCAPE);
	QVector<double> times, values;
	ChartItem *chart = chartWithCursors(phone, times, values);
	const double t0 = chart ? chart->viewStart() : 0, t1 = chart ? chart->viewEnd() : 0;
	double first = 0, last = 0;
	const bool inView = spanIn(times, t0, t1, first, last);
	const double wantA = first + (last - first) / 4, wantB = first + (last - first) * 3 / 4;
	const bool placed = chart && inView && chart->cursorsOn() && std::fabs(chart->cursorA() - wantA) < 1e-9
			&& std::fabs(chart->cursorB() - wantB) < 1e-9 && !chart->live();
	QQuickItem *lineA = phone.item("cursorA"), *handleA = phone.item("cursorHandleA"), *handleB = phone.item("cursorHandleB");
	const double plotLeft = chart ? chart->mapToScene(chart->plotRect().topLeft()).x() : 0;
	const double plotWidth = chart ? chart->plotRect().width() : 0;
	const double drawnA = lineA ? lineA->mapToScene(QPointF(lineA->width() / 2, 0)).x() : -1;
	const double wantX = t1 > t0 ? plotLeft + plotWidth * (wantA - t0) / (t1 - t0) : 0;
	const bool drawn = lineA && lineA->isVisible() && std::fabs(drawnA - wantX) <= 1;
	/* the tags in the time axis' row, under the plot: over no curve */
	const double plotFoot = chart ? chart->mapToScene(chart->plotRect().bottomLeft()).y() : 0;
	const QQuickItem *faceA = within(handleA, QStringLiteral("cursorFace")), *faceB = within(handleB, QStringLiteral("cursorFace"));
	const bool handles = handleA && handleB && handleA->width() >= 47.5 && handleA->height() >= 47.5
			&& handleB->width() >= 47.5 && handleB->isVisible() && faceA && faceB
			&& sceneRect(faceA).top() >= plotFoot && sceneRect(faceB).top() >= plotFoot
			&& std::fabs(sceneRect(faceA).center().x() - wantX) <= 1;
	const bool panel = phone.item("measureStrip") && phone.item("measureStrip")->isVisible();
	const double a = chart ? chart->cursorA() : 0, b = chart ? chart->cursorB() : 0;
	phone.tap(phone.item("cursorsButton"));
	const bool off = chart && !chart->cursorsOn() && !phone.item("measureStrip")->isVisible();
	check(placed && drawn && handles && panel && off,
			QStringLiteral("phone, cursors: the Cursors button puts A at a quarter and B at three quarters of the samples "
					"in view (%1 s, %2 s; samples %3 .. %4 s) and holds it; A drawn there (x %5, want %6), the handles "
					"48 dp, their tags under the plot; the Measure strip opens with them; a second tap takes them and it off")
					.arg(a, 0, 'f', 3).arg(b, 0, 'f', 3).arg(first, 0, 'f', 2).arg(last, 0, 'f', 2)
					.arg(drawnA, 0, 'f', 1).arg(wantX, 0, 'f', 1));
}

/* lines fed from the test: `count` sines (each its name, unit and colour) at 1 kHz from `from[i]` to `to[i]` s, in a
 * 10 s view, the cursors placed by their button */
ChartItem *chartWithLines(const Phone &phone, int count, const QVector<double> &from, const QVector<double> &to) {
	ChartItem *chart = showFedChart(phone);
	if (!chart) return nullptr;
	static const char *const names[] = { "SINE", "DOUBLE", "THIRD", "FOURTH", "FIFTH", "SIXTH" };
	static const char *const units[] = { "V", "A", "W", "°C", "Hz", "%" };
	static const QColor colours[] = { SINE_COLOUR, Qt::cyan, Qt::magenta, Qt::yellow, Qt::green, Qt::red };
	chart->setWindowSeconds(10);
	for (int i = 0; i < count && i < 6; ++i) {
		QVector<double> times, values;
		for (int k = int(from[i] * 1000); k <= int(to[i] * 1000); ++k) {
			times << k / 1000.0;
			values << (i + 1) * (2.0 + 1.5 * std::sin(2 * M_PI * 0.5 * k / 1000.0));
		}
		chart->addLine(i + 1, colours[i], QString::fromLatin1(names[i]), QString::fromUtf8(units[i]));
		chart->appendSamples(i + 1, times, values);
	}
	chartFrame(phone, chart, 3);
	phone.tap(phone.item("cursorsButton"));
	chartFrame(phone, chart, 2);
	return chart;
}

/* the owner's picture: the data started at 1.3 s of a view from -2.5 s, A sat before it and every A, B - A and the
 * span's min, max and mean read a dash. Two lines that start late in the view (6 s and 7 s of 0 .. 10 s): A and B
 * inside the span both have samples in, and every readout of both lines has a value */
void checkCursorLateData() {
	Phone phone(LANDSCAPE);
	ChartItem *chart = chartWithLines(phone, 2, { 6, 7 }, { 10, 10 });
	QStringList empty;
	for (const QString &name : { QStringLiteral("SINE"), QStringLiteral("DOUBLE") })
		for (const char *part : { "measureA", "measureB", "measureDelta", "measureMin", "measureMax", "measureMean" }) {
			const QString text = stripText(phone, name, part);
			if (text.isEmpty() || text == QStringLiteral("\u2014")) empty << name + QLatin1Char(' ') + QLatin1String(part);
		}
	const double a = chart ? chart->cursorA() : 0, b = chart ? chart->cursorB() : 0;
	const bool inside = chart && chart->cursorsOn() && std::fabs(a - 7.75) < 1e-6 && std::fabs(b - 9.25) < 1e-6
			&& chart->viewStart() < 6;
	check(inside && empty.isEmpty(),
			QStringLiteral("phone, cursors: with the data starting late in the view (%1 .. %2 s; the lines from 6 s and 7 s) "
					"A and B are put where both have samples (A %3 s, B %4 s: a quarter and three quarters of 7 .. 10 s), and "
					"every readout of both lines has a value (without one: %5)")
					.arg(chart ? chart->viewStart() : 0, 0, 'f', 2).arg(chart ? chart->viewEnd() : 0, 0, 'f', 2)
					.arg(a, 0, 'f', 3).arg(b, 0, 'f', 3).arg(empty.isEmpty() ? QStringLiteral("none") : empty.join(QStringLiteral(", "))));
}

/* the strip as a table, upright and across, English and Arabic: a line's name and all its values on one row, the lines
 * under each other; at rest whole columns and whole rows, none cut at the strip's end; each value under its head */
void checkMeasureTable() {
	QStringList seen, bad;
	for (const char *code : { "en", "ar" }) {
		language::apply(*qApp, QLatin1String(code));
		for (QSize size : { QSize(384, 832), PORTRAIT, QSize(760, 354), QSize(844, 390) }) {
			Phone phone(size);
			chartWithLines(phone, 2, { 0, 0 }, { 10, 10 });
			phone.settle(500);
			const QString where = QLatin1String(code) + QLatin1Char(' ') + sizeText(size);
			const QRectF view = sceneRect(phone.item("measureValues"));
			double rowTop[2] = { 0, 0 };
			int whole = 0, line = 0;
			for (const QString &name : { QStringLiteral("SINE"), QStringLiteral("DOUBLE") }) {
				for (const char *part : { "measureA", "measureB", "measureDelta", "measureMin", "measureMax", "measureMean",
							 "measureRms", "measureStd", "measureP2p" }) {
					const QQuickItem *cell = stripCell(phone, name, part);
					const QRectF r = sceneRect(cell);
					if (!cell || !cell->isVisible()) {
						bad << where + QStringLiteral(": no ") + name + QLatin1Char(' ') + QLatin1String(part);
						continue;
					}
					if (qstrcmp(part, "measureA") == 0) rowTop[line] = r.top();
					if (std::fabs(r.top() - rowTop[line]) > 0.5) bad << where + QStringLiteral(": ") + QLatin1String(part) + QStringLiteral(" off its row");
					const bool out = r.right() < view.left() + 0.5 || r.left() > view.right() - 0.5;
					const bool in = r.left() >= view.left() - 0.5 && r.right() <= view.right() + 0.5;
					if (!in && !out) bad << QStringLiteral("%1: %2 cut (%3..%4 in %5..%6)").arg(where, QLatin1String(part)).arg(r.left())
							.arg(r.right()).arg(view.left()).arg(view.right());
					if (in && line == 0) ++whole;
					if (cell->property("contentWidth").toDouble() > r.width() + 0.5) bad << where + QStringLiteral(": a value wider than its column");
				}
				++line;
			}
			if (rowTop[1] < rowTop[0] + 20) bad << where + QStringLiteral(": the lines not on rows of their own");
			/* A, B and B - A at least: what the cursors are for */
			if (whole < (size.width() > size.height() ? 5 : 3)) bad << QStringLiteral("%1: %2 whole columns").arg(where).arg(whole);
			int texts = 0;
			const QStringList outside = textsOutside(phone.window, texts);
			if (!outside.isEmpty()) bad << where + QStringLiteral(": ") + outside.join(QStringLiteral(", "));
			seen << QStringLiteral("%1: %2 columns").arg(where).arg(whole);
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Measure strip: a table, each line's values on its row, whole columns only, "
			"three or more upright and five or more across, no text cut, English and Arabic (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* the cursors where a line has no sample (the owner's phone, after Clear: A and B before the line's first sample): its
 * row is one muted text, "No samples between A and B", not dashes; a line with a sample in the range keeps its
 * values. SINE from 6 s, DOUBLE from 7 s: A, B at 1 s and 3 s (neither has one), then at 1 s and 6.5 s (SINE has) */
void checkCursorNoSamples() {
	Phone phone(LANDSCAPE);
	ChartItem *chart = chartWithLines(phone, 2, { 6, 7 }, { 10, 10 });
	auto state = [&](const QString &name) {
		const QQuickItem *note = nullptr, *a = stripCell(phone, name, "measureA");
		forEachItem(phone.item("measureStrip"), [&](QQuickItem *item) {
			if (item->objectName() != QLatin1String("measureNameCell")) return;
			if (within(item, QStringLiteral("measureName"))->property("text").toString() == name)
				note = within(item, QStringLiteral("measureEmpty"));
		});
		if (!note || !a) return QStringLiteral("missing");
		const bool noteShown = note->isVisible() && note->property("text").toString().contains(QStringLiteral("No samples"));
		const bool pairsShown = a->isVisible();
		return noteShown && !pairsShown ? QStringLiteral("note") : !noteShown && pairsShown ? QStringLiteral("pairs")
																					: QStringLiteral("both or neither");
	};
	if (chart) chart->setCursors(1, 3);
	chartFrame(phone, chart, 2);
	const QString sine1 = state(QStringLiteral("SINE")), double1 = state(QStringLiteral("DOUBLE"));
	if (chart) chart->setCursors(1, 6.5);
	chartFrame(phone, chart, 2);
	const QString sine2 = state(QStringLiteral("SINE")), double2 = state(QStringLiteral("DOUBLE"));
	check(sine1 == QLatin1String("note") && double1 == QLatin1String("note") && sine2 == QLatin1String("pairs")
				  && double2 == QLatin1String("note"),
			QStringLiteral("phone, cursors: a line with no sample at A, at B or between them reads \"No samples between A and "
					"B\" (one muted text, not a dash in each column), a line with one keeps its values (A 1 s, B 3 s: SINE %1, DOUBLE %2; "
					"B at 6.5 s: SINE %3, DOUBLE %4)")
					.arg(sine1, double1, sine2, double2));
}

/* a finger dragging an item's middle by dy, then still until the flick stops */
void dragUp(const Phone &phone, QQuickItem *on, double dy) {
	static QPointingDevice *finger = QTest::createTouchDevice();
	if (!on) return;
	const QPointF c = on->mapToScene(QPointF(on->width() / 2, on->height() / 2));
	QTest::touchEvent(phone.window, finger).press(0, c.toPoint(), phone.window.data());
	QTest::qWait(20);
	const int steps = 15;
	for (int i = 1; i <= steps; ++i) {
		QTest::touchEvent(phone.window, finger).move(0, (c - QPointF(0, dy * i / steps)).toPoint(), phone.window.data());
		QTest::qWait(16);
	}
	QTest::qWait(120); /* still before the finger lifts: no fling */
	QTest::touchEvent(phone.window, finger).release(0, (c - QPointF(0, dy)).toPoint(), phone.window.data());
	(void) QTest::qWaitFor([on] { return !on->property("moving").toBool(); }, 3000);
}

/* the strip's rows never cut: with six lines, across and upright, it shows whole rows (three across, five upright), a slim
 * bar says there are more, a finger scrolls the last row whole into view under the heads, which stay */
void checkCursorPanelScroll() {
	QStringList seen;
	bool ok = true;
	for (QSize size : { LANDSCAPE, QSize(384, 832) }) {
		Phone phone(size);
		const QVector<double> from(6, 0.0), to(6, 10.0);
		ChartItem *chart = chartWithLines(phone, 6, from, to);
		phone.settle(300);
		QQuickItem *view = phone.item("measureRowsView"), *bar = phone.item("measureRowsBar");
		const QRectF room = sceneRect(view);
		const auto rows = [&](QString &names) {
			int whole = 0, cut = 0;
			for (QQuickItem *cell : visibleNamed(view, QStringLiteral("measureNameCell"))) {
				const QRectF r = sceneRect(cell);
				const double top = room.top() + phone.item("measureStrip")->property("headHeight").toDouble();
				if (r.bottom() <= top + 0.5 || r.top() >= room.bottom() - 0.5) continue;
				if (r.top() >= top - 0.5 && r.bottom() <= room.bottom() + 0.5) {
					++whole;
					names += within(cell, QStringLiteral("measureName"))->property("text").toString() + QLatin1Char(' ');
				} else {
					++cut;
				}
			}
			return cut == 0 ? whole : -cut;
		};
		QString before, after;
		const int atFirst = rows(before);
		const bool barShown = bar && bar->isVisible() && bar->height() < room.height() - 20;
		const double barBefore = sceneRect(bar).top();
		const double headBefore = sceneRect(phone.item("measureTitle")).top();
		for (int i = 0; i < 6 && view && !view->property("atYEnd").toBool(); ++i) dragUp(phone, view, room.height() * 0.4);
		phone.settle(400);
		const int atEnd = rows(after);
		const bool headStays = std::fabs(sceneRect(phone.item("measureTitle")).top() - headBefore) < 0.5;
		const int want = size.width() > size.height() ? 3 : 5;
		const bool good = chart && atFirst == want && atEnd == want && before.startsWith(QLatin1String("SINE"))
				&& after.contains(QLatin1String("SIXTH")) && barShown && sceneRect(bar).top() > barBefore + 2 && headStays;
		seen << QStringLiteral("%1: %2 rows (%3), then %4 (%5), bar %6, heads stay %7").arg(sizeText(size)).arg(atFirst)
						.arg(before.trimmed()).arg(atEnd).arg(after.trimmed()).arg(barShown).arg(headStays);
		ok = ok && good;
	}
	check(ok, QStringLiteral("phone, Measure strip: six lines' rows scroll, whole at rest, never cut, a slim bar shown, the "
			"last reached, the heads stay (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* the columns in both languages: the names at the start edge, A's column next to them, then B's, then B - A; a number and
 * its unit left to right in Arabic too; the heads A and B with the cursors' times. A line with no value at B: an em dash,
 * never an en dash (beside "B - A" it read as one more minus) */
void checkCursorPairs() {
	QStringList bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		Phone phone(PORTRAIT);
		/* SINE 1 .. 4 s, DOUBLE 6 .. 9 s: they share no span, so A and B are put over 1 .. 9 s, SINE has no value at B */
		ChartItem *chart = chartWithLines(phone, 2, { 1, 6 }, { 4, 9 });
		phone.settle(300);
		const QString name = QStringLiteral("SINE");
		const auto x = [&](const char *part) { return sceneRect(stripCell(phone, name, part)).center().x(); };
		const double names = sceneRect(phone.item("measureNames")).center().x();
		if (!chart || !stripCell(phone, name, "measureA")) {
			bad << code + QStringLiteral(": no strip");
			continue;
		}
		const double order[] = { names, x("measureA"), x("measureB"), x("measureDelta"), x("measureMin") };
		for (int i = 1; i < 5; ++i)
			if (rtl ? !(order[i] < order[i - 1]) : !(order[i] > order[i - 1]))
				bad << QStringLiteral("%1: column %2 not after the one before it").arg(code).arg(i);
		const QString atB = stripText(phone, name, "measureB"), delta = stripText(phone, name, "measureDelta");
		if (atB != QStringLiteral("\u2014") || delta != QStringLiteral("\u2014"))
			bad << code + QStringLiteral(": no value reads \"%1\", \"%2\"").arg(atB, delta);
		const QString timeA = phone.text("measureTimeA"), timeB = phone.text("measureTimeB");
		if (timeA != chart->cursorAText() || timeB != chart->cursorBText() || timeA.isEmpty())
			bad << code + QStringLiteral(": the heads' times \"%1\", \"%2\"").arg(timeA, timeB);
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Measure strip: the names at the start edge (the right in Arabic), then A, B and "
			"B - A with their times, then the statistics; no value an em dash (%1)")
			.arg(bad.isEmpty() ? QStringLiteral("so in English and Arabic") : bad.join(QStringLiteral("; "))));
}

/* a drag on A's handle moves A by the finger's time (its pixels in the view's seconds), B stays, the view stays */
void checkCursorDrag() {
	Phone phone(LANDSCAPE);
	QVector<double> times, values;
	ChartItem *chart = chartWithCursors(phone, times, values);
	const double aBefore = chart ? chart->cursorA() : 0, bBefore = chart ? chart->cursorB() : 0;
	const double endBefore = chart ? chart->viewEnd() : 0;
	const double perPixel = chart && chart->plotRect().width() > 0 ? chart->windowSeconds() / chart->plotRect().width() : 0;
	dragItem(phone, phone.item("cursorHandleA"), 120);
	chartFrame(phone, chart);
	const double moved = chart ? chart->cursorA() - aBefore : 0, want = 120 * perPixel;
	/* B's handle to the left past A: the cursors may cross (B - A negative) */
	const bool bSame = chart && chart->cursorB() == bBefore;
	const bool viewSame = chart && chart->viewEnd() == endBefore && !chart->live();
	check(chart && std::fabs(moved - want) <= 2 * perPixel && bSame && viewSame,
			QStringLiteral("phone, cursors: a drag of A's handle by 120 px moves A by %1 s (want %2 s: the view's seconds a "
					"pixel), B and the view stay (A %3 -> %4, B %5 -> %6, end %7 -> %8)").arg(moved, 0, 'f', 4).arg(want, 0, 'f', 4)
					.arg(aBefore).arg(chart ? chart->cursorA() : 0).arg(bBefore).arg(chart ? chart->cursorB() : 0)
					.arg(endBefore).arg(chart ? chart->viewEnd() : 0));
}

/* the readouts: each line's values at A and B, B - A, min, max and mean over A..B equal the desktop's statsOf over the
 * span, written as the legend writes a value; the times and the span over them */
void checkCursorReadouts() {
	Phone phone(PORTRAIT);
	QVector<double> times, values;
	ChartItem *chart = chartWithCursors(phone, times, values);
	phone.settle(300);
	bool ok = chart != nullptr;
	QStringList seen;
	for (const auto &[id, name, unit] : { std::tuple{ 1, QStringLiteral("SINE"), QStringLiteral(" V") },
			 std::tuple{ 2, QStringLiteral("DOUBLE"), QStringLiteral(" A") } }) {
		const ChartData::Series *s = chart ? chart->series(id) : nullptr;
		if (!s) {
			ok = false;
			continue;
		}
		const double a = chart->cursorA(), b = chart->cursorB();
		const ChartData::Stats want = ChartData::statsOf(s->times, s->values, std::min(a, b), std::max(a, b), a, b);
		const ChartData::Stats got = chart->cursorStats(id);
		const bool same = want.ok && got.ok && want.atA == got.atA && want.atB == got.atB && want.min == got.min
				&& want.max == got.max && want.mean == got.mean;
		const bool texts = stripText(phone, name, "measureA") == ChartData::number(want.atA) + unit
				&& stripText(phone, name, "measureB") == ChartData::number(want.atB) + unit
				&& stripText(phone, name, "measureDelta") == ChartData::number(want.atB - want.atA) + unit
				&& stripText(phone, name, "measureMin") == ChartData::number(want.min) + unit
				&& stripText(phone, name, "measureMax") == ChartData::number(want.max) + unit
				&& stripText(phone, name, "measureMean") == ChartData::number(want.mean) + unit;
		seen << QStringLiteral("%1: A %2, B %3, min %4, max %5, mean %6").arg(name, stripText(phone, name, "measureA"),
				stripText(phone, name, "measureB"), stripText(phone, name, "measureMin"),
				stripText(phone, name, "measureMax"), stripText(phone, name, "measureMean"));
		ok = ok && same && texts;
	}
	const QString span = phone.text("measureSpan");
	const bool times_ = chart && phone.text("measureTimeA") == chart->cursorAText() && !chart->cursorAText().isEmpty()
			&& span == ChartData::number(chart->cursorB() - chart->cursorA()) + QStringLiteral(" s");
	check(ok && times_, QStringLiteral("phone, cursors: the readouts equal the desktop's statsOf over A..B, as the legend "
			"writes a value (%1; A at %2, B - A %3)").arg(seen.join(QStringLiteral("; ")), phone.text("measureTimeA"), span));
}

/* the Monitor against the fake device: frames arrive (each its time, its direction, its bytes) while the screen shows;
 * Pause holds them (none added, the engine writes none), Resume goes on, Clear empties; another screen stops them */
void checkMonitorFrames() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	phone.tap(phone.item("tabMonitor"));
	FrameLog *frames = session ? session->frames() : nullptr;
	const bool arrived = frames && QTest::qWaitFor([&] { return frames->count() >= 10; }, 4000);
	static const QRegularExpression shape(QStringLiteral("^\\d\\d:\\d\\d:\\d\\d\\.\\d{3}  (TX|RX)  ([0-9A-F]{2} )+[0-9A-F]{2}"));
	const QString first = frames ? frames->line(0) : QString();
	const bool parsed = shape.match(first).hasMatch();
	const bool monitoring = session && session->monitoring();
	phone.tap(phone.item("monitorPause"));
	QTest::qWait(300); /* what was under way comes in */
	const qint64 held = frames ? frames->added() : 0;
	QTest::qWait(1200);
	const bool holds = frames && frames->added() == held && frames->paused() && !session->monitoring()
			&& phone.text("monitorPause") == QLatin1String("Resume");
	/* Clear while paused: nothing comes in after it */
	phone.tap(phone.item("monitorClear"));
	const int afterClear = frames ? frames->count() : -1;
	phone.tap(phone.item("monitorPause"));
	const bool again = frames && QTest::qWaitFor([&] { return frames->added() > held + 5 && frames->count() > 5; }, 4000);
	phone.tap(phone.item("tabLog"));
	QTest::qWait(300);
	const bool stopped = session && !session->monitoring();
	check(arrived && parsed && monitoring && holds && again && afterClear == 0 && stopped,
			QStringLiteral("phone, Monitor: the fake device's frames arrive while the screen shows (\"%1\"), Pause holds "
					"them (none added in 1.2 s, the engine writes none), Clear empties (%2 left), Resume goes on, another "
					"screen stops them").arg(first.left(60)).arg(afterClear));
	if (session) session->disconnectLink();
}

/* The Monitor upright: its bar in one row at 384 dp in both languages, and at 360 dp where the font leaves the chips the room
 * (a phone's does, Linux's wider one not: the buttons then have a row of their own); nothing past the window; a long frame three
 * lines of bytes at most (255 of them filled the screen) with its size said, 16 bytes to a line at 384 dp, all in its sheet */
void checkMonitorUpright() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), QSize(360, 640), QSize(320, 568) }) {
			Phone phone(size);
			PhoneSession *session = connectFake(phone);
			phone.tap(phone.item("tabMonitor"));
			const auto rows = [&] { return visibleNamed(phone.item("monitorList"), QStringLiteral("frameRow")); };
			(void) QTest::qWaitFor([&] { return rows().size() >= 6; }, 4000);
			const QString where = code + QLatin1Char(' ') + sizeText(size);
			const QRectF tx = sceneRect(phone.item("monitorTx")), rx = sceneRect(phone.item("monitorRx"));
			const double chips = std::max(tx.right(), rx.right()) - std::min(tx.left(), rx.left());
			/* the bar's margins, the three buttons as icons and the gaps between */
			const bool room = size.width() >= 384 || chips + 3 * (48 + 4) <= size.width() - 16;
			double top = -1, buttons = -1;
			for (const char *name : { "monitorTx", "monitorRx", "monitorPause", "monitorClear", "monitorTurn" }) {
				const QQuickItem *item = phone.item(name);
				const QRectF at = sceneRect(item);
				if (!item || !item->isVisible() || at.left() < -0.5 || at.right() > size.width() + 0.5 || at.width() < 47.5)
					bad << QStringLiteral("%1: %2 at %3..%4").arg(where, QLatin1String(name)).arg(at.left()).arg(at.right());
				const bool chip = QLatin1String(name) == QLatin1String("monitorTx") || QLatin1String(name) == QLatin1String("monitorRx");
				double &row = chip || room ? top : buttons;
				if (row < 0) row = at.center().y();
				else if (std::fabs(at.center().y() - row) > 4) bad << QStringLiteral("%1: %2 in another row").arg(where, QLatin1String(name));
			}
			/* a frame as long as they come */
			if (session) session->setPolling(false);
			QTest::qWait(500); /* what was under way comes in */
			if (session) session->frames()->add({ QStringLiteral("12:00:00.000  RX  ") + QStringLiteral("7B 01 AB ").repeated(88) + QStringLiteral("7D") }, 0);
			phone.settle(400);
			/* by its size, not as the last: the engine's frames are taken as the window draws, so with polling off a last answer
			 * may wait and come in behind it. The rows by their size where it is not there */
			QQuickItem *longest = nullptr;
			QStringList sizes;
			for (QQuickItem *row : rows()) {
				const QQuickItem *text = within(row, QStringLiteral("frameSize"));
				sizes << (text ? text->property("text").toString() : QString());
				if (sizes.last() == QLatin1String("265 B")) longest = row;
			}
			if (!longest) bad << QStringLiteral("%1: the long frame not in the list (%2)").arg(where, sizes.join(QLatin1String(", ")));
			const QQuickItem *bytes = within(longest, QStringLiteral("frameBytes")), *said = within(longest, QStringLiteral("frameSize"));
			const int lines = bytes ? bytes->property("lineCount").toInt() : 0;
			const QString length = said ? said->property("text").toString() : QString();
			seen << QStringLiteral("%1: %2 lines, %3").arg(where).arg(lines).arg(length);
			if (lines != 3 || length != QLatin1String("265 B") || !bytes->property("truncated").toBool()) bad << seen.last();
			if (session) {
				session->setPolling(true);
				session->disconnectLink();
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Monitor upright: the bar in one row where the font has room, always at 384 dp, a long frame three lines with its size (%1) %2")
								 .arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* the owner's phone: the Monitor's bytes in Roboto ("monospace" is not a family Qt finds on Android), the "1"s narrow
 * and the bytes of the rows out of line. The bytes, the time and the direction in a fixed-pitch family the font
 * database has (PhoneTheme.monoFamily): QFontInfo says fixed pitch, "1111" as wide as "WWWW" */
void checkMonitorMono() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	phone.tap(phone.item("tabMonitor"));
	(void) QTest::qWaitFor([&] { return session && session->frames()->count() >= 3; }, 4000);
	phone.settle(300);
	QStringList seen;
	bool ok = true;
	for (const char *name : { "frameBytes", "frameTime", "frameDirection" }) {
		QQuickItem *text = nullptr;
		forEachItem(phone.item("monitorList"), [&](QQuickItem *item) {
			if (!text && item->objectName() == QLatin1String(name) && item->isVisible()) text = item;
		});
		const QFont font = text ? text->property("font").value<QFont>() : QFont();
		const QFontInfo info(font);
		const QFontMetricsF metrics(font);
		const double ones = metrics.horizontalAdvance(QStringLiteral("1111")), ws = metrics.horizontalAdvance(QStringLiteral("WWWW"));
		const bool good = text && info.fixedPitch() && std::fabs(ones - ws) < 0.5;
		seen << QStringLiteral("%1: %2, fixed %3, 1111 %4 px, WWWW %5 px").arg(QLatin1String(name), info.family())
						.arg(info.fixedPitch()).arg(ones, 0, 'f', 1).arg(ws, 0, 'f', 1);
		ok = ok && good;
	}
	if (session) session->disconnectLink();
	check(ok, QStringLiteral("phone, Monitor: the frames in a fixed-pitch font the phone has (%1; %2)")
			.arg(PhoneTheme::monoFamily(), seen.join(QStringLiteral("; "))));
}

/* not connected: the Monitor says so and offers the drawer */
void checkMonitorEmpty() {
	Phone phone(PORTRAIT);
	phone.tap(phone.item("tabMonitor"));
	const bool shown = phone.item("monitorEmptyState") && phone.item("monitorEmptyState")->isVisible();
	const QString text = phone.text("monitorEmpty");
	phone.tap(phone.item("monitorConnect"));
	(void) QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
	check(shown && text == QLatin1String("Not connected: the frames on the link show here once it is up.")
					&& phone.drawerOpen(),
			QStringLiteral("phone, Monitor: not connected it says \"%1\", and Connect… opens the drawer").arg(text));
}

/* both languages at 412 px, the cursors' readouts and the Monitor's frames: nothing cut; in Arabic the frames and the
 * plot left to right, the readouts' labels translated; both themes: the frames in the text colour on the background */
void checkToolsTexts() {
	QStringList bad, latin, colours;
	int seen = 0;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			Phone phone(PORTRAIT);
			PhoneSession *session = connectFake(phone);
			phone.tap(phone.item("tabMonitor"));
			(void) QTest::qWaitFor([&] { return session && session->frames()->count() >= 10; }, 4000);
			phone.settle(300);
			for (const QString &text : textsOutside(phone.window, seen)) bad << code + QStringLiteral(" Monitor: ") + text;
			if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			/* the newest frame's bytes: left to right, at the left; in the theme's text colour */
			QQuickItem *bytes = nullptr;
			forEachItem(phone.item("monitorList"), [&](QQuickItem *item) {
				if (item->objectName() == QLatin1String("frameBytes") && item->isVisible()) bytes = item;
			});
			const bool ltr = bytes && bytes->mapToScene(QPointF(0, 0)).x() < phone.window->width() / 4.0
					&& bytes->property("effectiveHorizontalAlignment").toInt() == Qt::AlignLeft;
			const QColor colour = bytes ? bytes->property("color").value<QColor>() : QColor();
			const ThemeColors theme = Theme::colorsFor(dark);
			const QImage image = phone.grab();
			/* in the list's left margin (the frames start 16 dp in; the scroll indicator is at the right edge) */
			const QColor background = Phone::pixel(image, QPointF(6, phone.window->height() / 2.0));
			if (!ltr || colour != theme.text || !near(background, theme.bg, 3))
				colours << QStringLiteral("%1 %2: left to right %3, bytes %4, background %5").arg(code, dark ? "dark" : "light")
						.arg(ltr).arg(colour.name(), background.name());
			/* the chart with the cursors: two plotted registers, their readouts */
			for (const char *reg : { "SUPPLY_V", "SUPPLY_I" }) {
				const int row = modelRow(session, QLatin1String(reg));
				if (session && row >= 0) session->setPlot(row, true);
			}
			ChartItem *chart = showChart(phone);
			if (chart) chart->setWindowSeconds(10);
			QTest::qWait(1500);
			phone.tap(phone.item("cursorsButton"));
			phone.settle(500);
			for (const QString &text : textsOutside(phone.window, seen)) bad << code + QStringLiteral(" cursors: ") + text;
			if (code == QLatin1String("ar")) latin << latinTexts(phone.window);
			if (session) session->disconnectLink();
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
	latin.removeDuplicates();
	check(bad.isEmpty() && latin.isEmpty() && colours.isEmpty() && seen > 40,
			QStringLiteral("phone, cursors and Monitor at 412 px, English and Arabic, dark and light: every Text inside its "
					"parent and not cut (%1 seen), every text translated, the frames left to right in the theme's text "
					"colour %2 %3 %4").arg(seen).arg(bad.join(QStringLiteral(" | ")), latin.join(QStringLiteral(" | ")),
					colours.join(QStringLiteral(" | "))));
}

/* the pictures for the eye: the Chart screen with the cursors (two registers; six, and six scrolled to the readouts'
 * end), the Monitor live and paused; both languages and themes, portrait and landscape:
 * <prefix>_<en|ar>_<dark|light>_<cursors|cursors6|cursors6end|monitor|paused>_<orientation>.png */
void saveToolsPictures(const QString &prefix) {
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			for (QSize size : { PORTRAIT, LANDSCAPE }) {
				const QString name = QStringLiteral("%1_%2_%3_").arg(prefix, code, dark ? "dark" : "light");
				const QString orient = size == PORTRAIT ? QStringLiteral("_portrait.png") : QStringLiteral("_landscape.png");
				Phone phone(size);
				PhoneSession *session = connectFake(phone);
				ChartItem *chart = showChart(phone);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(6000);
				phone.tap(phone.item("cursorsButton"));
				phone.settle(800);
				phone.grab().save(name + QStringLiteral("cursors") + orient);
				/* six lines: the readouts scroll (the fade at the foot), then scrolled to their end */
				for (const char *reg : { "SUPPLY_I", "PRESSURE", "SETPOINT", "MOTOR_SPEED" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				phone.tap(phone.item("cursorsButton")); /* off; live again, so the new lines' samples come into view */
				if (chart) chart->setLive(true);
				QTest::qWait(4000);
				phone.tap(phone.item("cursorsButton"));
				phone.settle(800);
				phone.grab().save(name + QStringLiteral("cursors6") + orient);
				if (QQuickItem *flick = phone.item("measureRowsView")) {
					flick->setProperty("contentY", std::max(0.0, flick->property("contentHeight").toDouble() - flick->height()));
					phone.settle(500);
				}
				phone.grab().save(name + QStringLiteral("cursors6end") + orient);
				for (const char *reg : { "SUPPLY_I", "PRESSURE", "SETPOINT", "MOTOR_SPEED" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, false);
				}
				phone.tap(phone.item("tabMonitor"));
				QTest::qWait(1500);
				phone.grab().save(name + QStringLiteral("monitor") + orient);
				phone.tap(phone.item("monitorPause"));
				phone.settle(500);
				phone.grab().save(name + QStringLiteral("paused") + orient);
				if (session) session->disconnectLink();
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* ---- fixes from the review */

/* a fast line's float channel with +inf, -inf and NaN among its values (fast::Store passes them on): the frame is made
 * (the ticks' loop ended), the Y range stays finite, the value axis has its labels */
void checkChartInfinite() {
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	StreamDef def;
	def.name = QStringLiteral("F");
	def.addr = 0xDC00;
	def.size = 1024;
	def.rate = 100;
	def.channels = { StreamChannel{ QStringLiteral("X"), RegType::F32, QStringLiteral("V") } };
	auto store = std::make_shared<fast::Store>(def);
	const int count = 1000;
	QByteArray records(count * 4, '\0');
	for (int i = 0; i < count; ++i) {
		float v = float(std::sin(i / 50.0));
		if (i % 97 == 10) v = std::numeric_limits<float>::infinity();
		if (i % 97 == 40) v = -std::numeric_limits<float>::infinity();
		if (i % 97 == 70) v = std::numeric_limits<float>::quiet_NaN();
		std::memcpy(records.data() + i * 4, &v, 4);
	}
	store->append(0, count, records.constData(), true, 0);
	store->mark(count, 10.0, 0.01); /* records 0 .. 999 at 0.0 .. 9.99 s */
	qint64 polishes = 0;
	if (chart) {
		chart->setClock([] { return 10.0; });
		chart->setWindowSeconds(10);
		chart->addThemedLine(7, 0, QStringLiteral("F.X"), QStringLiteral("V"), store, 0);
		polishes = chart->polishes();
	}
	chartFrame(phone, chart, 3);
	const bool framed = chart && chart->polishes() > polishes;
	const bool finite = chart && std::isfinite(chart->yLow()) && std::isfinite(chart->yHigh()) && chart->yHigh() > chart->yLow();
	const int ticks = chart ? int(chart->valueTicks()->ticks().size()) : 0;
	check(framed && finite && ticks >= 2 && ticks <= 64,
			QStringLiteral("phone, chart: a fast line with +inf, -inf and NaN among its values: the frame is made, Y stays "
					"finite (%1 .. %2), %3 value labels (the window's thread hung in the ticks' loop before)")
					.arg(chart ? chart->yLow() : 0).arg(chart ? chart->yHigh() : 0).arg(ticks));
}

/* the registers' limit leaves room for the fast lines, as the desktop's (MainWindow::updatePlotLimit) */
void checkFastPlotLimit() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	showChart(phone);
	const bool loaded = session && session->loadMap(phone::mapsFolder() + QStringLiteral("/example_fast.json"));
	const int before = session ? session->registers()->plotLimit() : -1;
	if (session) {
		session->setFastPlot(0, 0, true);
		session->setFastPlot(0, 1, true);
	}
	const int withTwo = session ? session->registers()->plotLimit() : -1;
	if (session) session->setFastPlot(0, 1, false);
	const int withOne = session ? session->registers()->plotLimit() : -1;
	if (session) {
		session->setFastPlot(0, 0, false);
		session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
	const int max = RegisterModel::MAX_PLOTTED;
	check(loaded && before == max && withTwo == max - 2 && withOne == max - 1,
			QStringLiteral("phone, fast lines: the registers' limit leaves room for them, as on the desktop (%1 with none, "
					"%2 with two fast lines, %3 with one; at most %4 lines together)").arg(before).arg(withTwo).arg(withOne)
					.arg(max));
}

/* the view's buttons are no toggles: a tap on Live while live, or on 1 min at 60 s, keeps it chosen */
void checkChartButtonsStay() {
	Phone phone(LANDSCAPE);
	ChartItem *chart = showChart(phone);
	QQuickItem *live = phone.item("liveButton");
	QQuickItem *minute = windowItem(phone, 60);
	const bool before = live && live->property("chosen").toBool() && minute && minute->property("checked").toBool();
	phone.tap(minute);
	phone.tap(live);
	minute = windowItem(phone, 60);
	phone.tap(minute);
	minute = windowItem(phone, 60);
	const bool after = live && live->property("chosen").toBool() && minute && minute->property("checked").toBool()
			&& chart && chart->live() && chart->windowSeconds() == 60;
	if (QObject *menu = phone.object("windowMenu")) QMetaObject::invokeMethod(menu, "close");
	phone.settle();
	phone.tap(phone.item("holdButton"));
	const bool holdShown = phone.item("holdButton")->property("chosen").toBool() && !live->property("chosen").toBool();
	phone.tap(phone.item("holdButton"));
	const bool holdStays = phone.item("holdButton")->property("chosen").toBool() && chart && !chart->live();
	check(before && after && holdShown && holdStays,
			QStringLiteral("phone, chart: a tap on the chosen Live, 1 min or Hold keeps it chosen (they were toggles: the "
					"chosen one went unmarked)"));
}

/* ---- B.6: the plot's room in landscape, the legend's scroll, the menus inside the window */

/* `count` lines fed from the test (sines at 1 kHz over 0 .. 10 s, named as chartWithLines names them) in a 10 s view,
 * without the cursors */
ChartItem *chartWithFedLines(const Phone &phone, int count) {
	ChartItem *chart = showFedChart(phone);
	if (!chart) return nullptr;
	static const char *const names[] = { "SINE", "DOUBLE", "THIRD", "FOURTH", "FIFTH", "SIXTH" };
	static const char *const units[] = { "V", "A", "W", "°C", "Hz", "%" };
	static const QColor colours[] = { SINE_COLOUR, Qt::cyan, Qt::magenta, Qt::yellow, Qt::green, Qt::red };
	chart->setWindowSeconds(10);
	for (int i = 0; i < count && i < 6; ++i) {
		QVector<double> times, values;
		for (int k = 0; k <= 10000; ++k) {
			times << k / 1000.0;
			values << (i + 1) * (2.0 + 1.5 * std::sin(2 * M_PI * 0.5 * k / 1000.0));
		}
		chart->addLine(i + 1, colours[i], QString::fromLatin1(names[i]), QString::fromUtf8(units[i]));
		chart->appendSamples(i + 1, times, values);
	}
	chartFrame(phone, chart, 3);
	phone.settle(300);
	return chart;
}

/* an item's rect in the window's logical pixels */
QRectF sceneRect(const QQuickItem *item) {
	return item ? QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height())) : QRectF();
}

/* the bar whole on every phone: at 760 x 384, 844 x 390, 755 x 354 (under the status bar) and 915 x 412 across, and at 384
 * x 832 and 412 x 915 upright, English and Arabic, with a pinch's longest window text: every button shows, inside the
 * window, 48 dp high and 44 wide at least (48 across; 40 where a wide font fills the bar), its word whole, none over another; the view's at the start, the
 * tools at the end. Across the Chart is the whole window (no header nor tab bar, the chart's area at least 75 % of its
 * height, no line saying what a finger does) with Record in the bar and the turn button; upright the header, the tab bar
 * and the line show, and the turn button is over the plot */
void checkChartLandscapeRoom() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		for (QSize size : { QSize(760, 384), QSize(844, 390), QSize(755, 354), LANDSCAPE, QSize(384, 832), PORTRAIT }) {
			QSettings().remove(QStringLiteral("phone/chartHintSeen")); /* an earlier check's drag on the plot saw it */
			const bool across = size.width() > size.height();
			Phone phone(size);
			ChartItem *chart = chartWithFedLines(phone, 2);
			if (chart) chart->setWindowSeconds(290); /* "4.83 min" */
			phone.settle(300);
			const QQuickItem *area = phone.item("chartArea");
			const double share = area && phone.window ? area->height() / phone.window->height() : 0;
			const QString where = QStringLiteral("%1 %2").arg(code, sizeText(size));
			if (!chart || (across && share < 0.75))
				bad << QStringLiteral("%1: the plot %2 % of the height").arg(where).arg(share * 100, 0, 'f', 1);
			for (const char *bar : { "header", "tabBar", "chartHint" })
				if (!phone.item(bar) || phone.item(bar)->isVisible() == across)
					bad << QStringLiteral("%1: %2 shown %3").arg(where, QLatin1String(bar)).arg(across);
			QStringList names{ QStringLiteral("liveButton"), QStringLiteral("holdButton"), QStringLiteral("windowButton"),
				QStringLiteral("lanesButton"), QStringLiteral("cursorsButton"), QStringLiteral("measureButton"),
				QStringLiteral("chartMore") };
			if (across) names = QStringList{ QStringLiteral("barsButton") } + names
					+ QStringList{ QStringLiteral("turnButton"), QStringLiteral("chartRecord") };
			/* upright, a font wider than a phone's (Linux's) takes from the four tools' 44, and only when the bar is full */
			const QRectF last = sceneRect(phone.item("windowButton")), tool = sceneRect(phone.item("lanesButton"));
			const bool full = !across && (rtl ? last.left() - tool.right() : tool.left() - last.right()) < 3;
			const double least = across ? 47.5 : full ? 40 : 43.5;
			QStringList widths;
			double before = rtl ? size.width() : 0;
			for (const QString &name : std::as_const(names)) {
				const QQuickItem *button = phone.item(name.toLatin1().constData());
				const QRectF r = sceneRect(button);
				bool whole = true;
				forEachItem(const_cast<QQuickItem *>(button), [&](QQuickItem *text) {
					if (!text->inherits("QQuickText") || !text->isVisible()) return;
					const QRectF t = lettersOf(text);
					whole = whole && t.left() >= r.left() + 4 && t.right() <= r.right() - 4;
				});
				/* from the start edge on, none over the one before */
				const bool after = rtl ? r.right() <= before + 0.5 : r.left() >= before - 0.5;
				before = rtl ? r.left() : r.right();
				widths << QString::number(r.width(), 'f', 0);
				if (!button || !button->isVisible() || r.width() < least || r.height() < 47.5 || r.left() < -0.5
						|| r.right() > size.width() + 0.5 || !whole || !after)
					bad << QStringLiteral("%1: %2 %3 x %4 at %5 (word whole %6, after the one before %7)").arg(where, name)
							.arg(r.width()).arg(r.height()).arg(r.left()).arg(whole).arg(after);
				/* an icon alone says its name */
				if (button && phone.item(name.toLatin1().constData())->property("text").toString().isEmpty()
						&& button->property("tip").toString().isEmpty())
					bad << where + QStringLiteral(": no name on ") + name;
			}
			/* the tools' faces a gap apart, Record's too */
			double faceEnd = -1;
			for (const QString &name : names.mid(names.indexOf(QStringLiteral("lanesButton")))) {
				const QRectF face = sceneRect(within(phone.item(name.toLatin1().constData()),
						name == QLatin1String("chartRecord") ? QStringLiteral("recordFace") : QStringLiteral("barFace")));
				const double gap = faceEnd < 0 ? 4 : rtl ? faceEnd - face.right() : face.left() - faceEnd;
				if (gap < 3.5) bad << QStringLiteral("%1: %2 %3 dp from the one before").arg(where, name).arg(gap);
				faceEnd = rtl ? face.left() : face.right();
			}
			const QQuickItem *turn = phone.item("turnUpright");
			if (!turn || turn->isVisible() == across) bad << where + QStringLiteral(": the turn button over the plot");
			int texts = 0;
			const QStringList outside = textsOutside(phone.window, texts);
			if (!outside.isEmpty()) bad << where + QStringLiteral(": ") + outside.join(QStringLiteral(", "));
			seen << QStringLiteral("%1: %2 %, %3").arg(where).arg(share * 100, 0, 'f', 0).arg(widths.join(QLatin1Char('+')));
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, the Chart's bar: every button shown whole and 48 dp high, none over another, "
			"across (760 to 915 wide: the whole window, the plot 75 % of its height or more) and upright (384 and 412), "
			"English and Arabic (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* the bars back, discoverably: across, the bars button at the controls' start (four corners in, a tooltip, the link's
 * colour as a dot: grey with no link); a tap shows the rail (the plot narrower), its icon four corners
 * out; a tap again hides them. Android's back in the whole window brings them back too (taken: the app stays); another
 * tab chosen and the Chart again: the whole window again */
void checkChartFullScreen() {
	QStringList bad;
	Phone phone(QSize(760, 384));
	chartWithFedLines(phone, 2);
	const QQuickItem *header = phone.item("header"), *tabs = phone.item("tabBar"), *area = phone.item("chartArea");
	const QQuickItem *rail = phone.item("navRail");
	QQuickItem *bars = phone.item("barsButton");
	QObject *icon = within(bars, QStringLiteral("barIcon"));
	const QQuickItem *dot = phone.item("barsLinkDot");
	const auto full = [&] { return header && tabs && rail && !header->isVisible() && !tabs->isVisible() && !rail->isVisible(); };
	const double fullWidth = area ? area->width() : 0;
	const QString tip = bars ? bars->property("tip").toString() : QString();
	if (!full() || !bars || !bars->isVisible() || !icon || icon->property("kind").toString() != QLatin1String("shrink") || !dot
			|| !dot->isVisible() || !near(dot->property("color").value<QColor>(), themeColor(&ThemeColors::muted), 2))
		bad << QStringLiteral("at the start: not the whole window, or the bars button, its icon or its dot wrong");
	phone.tap(bars);
	const bool shown = rail && rail->isVisible() && area && area->width() < fullWidth - 40
			&& icon && icon->property("kind").toString() == QLatin1String("expand") && dot && !dot->isVisible();
	if (!shown) bad << QStringLiteral("a tap did not bring the rail back (%1 wide, was %2)").arg(area ? area->width() : 0).arg(fullWidth);
	phone.tap(bars);
	if (!full()) bad << QStringLiteral("a second tap did not hide them");
	const bool taken = pressBack(phone);
	if (!taken || full()) bad << QStringLiteral("a back did not bring them back (taken %1)").arg(taken);
	QQuickItem *registers = phone.item("tabRegisters");
	const QRectF at = sceneRect(registers);
	phone.tap(registers);
	const int afterRegisters = phone.object("tabBar")->property("currentIndex").toInt();
	phone.tap(phone.item("tabChart"));
	if (afterRegisters != 0)
		bad << QStringLiteral("Registers' tab at %1,%2 %3x%4 visible %5 did not show the Registers").arg(at.left()).arg(at.top())
				.arg(at.width()).arg(at.height()).arg(registers && registers->isVisible());
	if (!full())
		bad << QStringLiteral("the Chart chosen again is not the whole window (tab %1, bars %2, rail %3)")
				.arg(phone.object("tabBar")->property("currentIndex").toInt()).arg(phone.window->property("chartBars").toBool())
				.arg(rail && rail->isVisible());
	check(bad.isEmpty() && tip == QLatin1String("Show the tabs and the link"),
			QStringLiteral("phone, chart across: the bars button (\"%1\") brings the rail back and hides "
					"them again, a back brings them back, the Chart chosen again is the whole window %2")
					.arg(tip, bad.join(QStringLiteral(" | "))));
}

/* the owner's phone: a card's "..." menu touched the screen's right edge, and its dark face had no edge on the dark
 * page. English and Arabic, dark and light: a card's menu (upright) and a legend chip's (the second of two, across)
 * lie inside the window less 8 dp, under their button; a card's grows toward the middle (its end at the button's end
 * in English, its start at the button's start in Arabic); the face has an edge in the control colour, 3:1 or more to
 * the page, seen in the picture */
void checkMenuInside() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const ThemeColors colors = Theme::colorsFor(dark);
			const QString where = QStringLiteral("%1 %2").arg(code, dark ? "dark" : "light");
			auto inspect = [&](const Phone &phone, const char *menuName, const QQuickItem *button, const QString &what,
								  bool alignEnds) {
				QObject *menu = phone.object(menuName);
				const bool opened = menu && QTest::qWaitFor([&] { return menu->property("opened").toBool(); }, 3000);
				phone.settle(200);
				const QQuickItem *face = menu ? menu->property("background").value<QQuickItem *>() : nullptr;
				const QObject *border = face ? face->property("border").value<QObject *>() : nullptr;
				const QRectF r = sceneRect(face), b = sceneRect(button);
				const QRectF room(8, 8, phone.window->width() - 16, phone.window->height() - 16);
				const bool inside = !r.isEmpty() && room.adjusted(-0.5, -0.5, 0.5, 0.5).contains(r);
				const bool under = r.top() >= b.bottom() - 0.5 || r.bottom() <= b.top() + 0.5;
				const bool side = !alignEnds
						|| (rtl ? std::fabs(r.left() - b.left()) <= 1 : std::fabs(r.right() - b.right()) <= 1);
				const QColor edge = border ? border->property("color").value<QColor>() : QColor();
				const double edgeWidth = border ? border->property("width").toDouble() : 0;
				const QColor drawn = Phone::pixel(phone.grab(), QPointF(r.left() + 0.5, r.center().y()));
				const bool edged = edgeWidth >= 1 && edge == colors.control && contrast(edge, colors.bg) >= 3.0
						&& near(drawn, colors.control, 12);
				seen << QStringLiteral("%1 %2: %3,%4 %5 x %6 (button %7 .. %8), edge %9 drawn %10")
								.arg(where, what).arg(r.left()).arg(r.top()).arg(r.width()).arg(r.height()).arg(b.left())
								.arg(b.right()).arg(edge.name(), drawn.name());
				if (!opened || !inside || !under || !side || !edged)
					bad << QStringLiteral("%1 %2: opened %3, inside %4, under %5, toward the middle %6, edge %7")
								   .arg(where, what).arg(opened).arg(inside).arg(under).arg(side).arg(edged);
				if (menu) QMetaObject::invokeMethod(menu, "close");
				(void) QTest::qWaitFor([&] { return menu && !menu->property("visible").toBool(); }, 3000);
			};
			{
				Phone phone(LANDSCAPE);
				chartWithFedLines(phone, 2);
				/* the last chip's */
				QQuickItem *more = within(chip(phone, QStringLiteral("DOUBLE")), QStringLiteral("chipMore"));
				phone.tap(more);
				inspect(phone, "chipMenu", more, QStringLiteral("chip"), false);
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, menus: a chip's \"▾\" menu inside the window less 8 dp, under the button, "
			"an edge in the control colour drawn on the page, dark and light (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* ---- the design pass (part A): the Registers screen as the desktop's table, a register's sheet, the pill */

/* the cards fully in view at 412 x 915, connected, before the rows (phone_shots_b6: DEVICE_ID to MSG_BUFFER) */
/* rows 48 high, a thin line under each, the groups' headers slim: 11 or more whole in view upright (8 before); the second
 * line only with something to say; the value and its unit together end at one edge in every row, in tabular digits */
void checkRowDensity() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	phone.settle(600);
	QQuickItem *list = phone.item("registerList");
	const QRectF view = sceneRect(list);
	int whole = 0, separated = 0;
	double lowest = 1e9, highest = 0;
	forEachItem(list, [&](QQuickItem *item) {
		if (!item->objectName().startsWith(QLatin1String("row_")) || !item->isVisible()) return;
		const QRectF r = sceneRect(item);
		if (r.top() < view.top() - 0.5 || r.bottom() > view.bottom() + 0.5) return;
		whole++;
		lowest = std::min(lowest, r.height());
		highest = std::max(highest, r.height());
		const QQuickItem *line = within(item, QStringLiteral("rowSeparator"));
		separated += line && line->isVisible() && line->height() <= 1.01;
	});
	const QQuickItem *head = groupHeader(phone, QStringLiteral("Protocol"));
	const double header = head ? head->height() : -1;
	auto second = [&](const char *reg) {
		const QQuickItem *line = within(regRow(phone, QLatin1String(reg)), QStringLiteral("rowSecond"));
		return line && line->isVisible();
	};
	const bool secondLines = !second("DEVICE_ID") && !second("UPTIME") && second("STATUS") && second("CONFIG");
	QStringList edges;
	QVector<double> rights;
	bool tabular = true;
	for (const char *reg : { "DEVICE_ID", "STATUS", "MSG_CNT", "UPTIME", "SUPPLY_V" }) {
		QQuickItem *row = regRow(phone, QLatin1String(reg));
		const QQuickItem *value = within(row, QStringLiteral("regValue")), *unit = within(row, QStringLiteral("regUnit"));
		if (!value || !unit) continue;
		const bool with = !unit->property("text").toString().isEmpty();
		const double right = sceneRect(with ? unit : value).right();
		rights << right;
		edges << QStringLiteral("%1 %2").arg(QLatin1String(reg)).arg(right);
		tabular = tabular && value->property("font").value<QFont>().featureValue(QFont::Tag("tnum")) == 1
				&& (!with || std::fabs(sceneRect(unit).left() - sceneRect(value).right() - 4) <= 0.5);
	}
	const bool lined = rights.size() == 5 && *std::max_element(rights.begin(), rights.end())
			- *std::min_element(rights.begin(), rights.end()) <= 0.5;
	/* a low screen cuts the window (GitHub's Windows: 768 high): a row fewer for each 48 dp */
	const int most = 11 - int(std::ceil(std::max(0, PORTRAIT.height() - phone.window->height()) / 48.0));
	check(whole >= most && lowest == 48 && highest == 48 && header == 40 && separated == whole && secondLines && lined && tabular,
			QStringLiteral("phone, Registers rows: at 412 x %8 connected %1 rows whole in view (8 before, at 915), each 48 high (%2 to "
					"%3) with a thin line under it (%4), the headers %5; a second line only with decoded text (STATUS, CONFIG; "
					"not DEVICE_ID, UPTIME) %6; each value with its unit right after it ends at one edge, in tabular digits (%7)")
					.arg(whole).arg(lowest).arg(highest).arg(separated).arg(header).arg(secondLines)
					.arg(edges.join(QStringLiteral(", "))).arg(phone.window->height()));
	if (session) session->disconnectLink();
}

/* the rows' small live trends: a plain number that moves has one, one that holds still, an enum, a bit field and hex
 * have none; at most a point every 2 dp; the line's pixels in the picture; made again at the values' pace, and only
 * for rows in the list's view */
void checkRowTrends() {
	QStringList bad;
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	RegisterList *registers = session ? session->registerList() : nullptr;
	QQuickItem *list = phone.item("registerList");
	const auto trendOf = [&](const char *reg) {
		return qobject_cast<TrendLine *>(within(regRow(phone, QLatin1String(reg)), QStringLiteral("rowTrend")));
	};
	QTest::qWait(4000);
	const TrendLine *supply = trendOf("SUPPLY_V");
	(void) QTest::qWaitFor([&] { return supply && supply->points().size() >= 8; }, 8000); /* a cold app is busy for seconds */
	const int points = supply ? int(supply->points().size()) : 0;
	if (!supply || !supply->isVisible() || points < 8 || points > supply->width() / TrendLine::STEP + 2)
		bad << QStringLiteral("SUPPLY_V: %1 points").arg(points);
	if (supply) {
		const QRectF room(0, 0, supply->width(), supply->height());
		for (const QPointF &p : supply->points())
			if (!room.contains(p)) bad << QStringLiteral("a point outside at %1,%2").arg(p.x()).arg(p.y());
		const QImage image = phone.grab();
		const QColor under = themeColor(&ThemeColors::surface);
		int inked = 0;
		for (double y = 0.5; y < supply->height(); ++y)
			for (double x = 0.5; x < supply->width(); ++x) inked += distance(Phone::pixel(image, at(supply, x, y)), under) > 60;
		if (inked < 40) bad << QStringLiteral("%1 pixels drawn").arg(inked);
	}
	for (const char *reg : { "DEVICE_ID", "STATUS", "MSG_CNT", "STATE" }) {
		const TrendLine *none = trendOf(reg);
		if (!none || none->isVisible()) bad << QLatin1String(reg) + QStringLiteral(": a trend");
	}
	/* two seconds: made at most once a copy (ValuePace), not at every frame */
	const quint64 samples = registers ? registers->trendCount(modelRow(session, QStringLiteral("SUPPLY_V"))) : 0;
	const int made = supply ? supply->made() : 0;
	QTest::qWait(2000);
	const int again = supply ? supply->made() - made : -1;
	const int values = registers ? int(registers->trendCount(modelRow(session, QStringLiteral("SUPPLY_V"))) - samples) : -1;
	if (again < 5 || again > values + 1) bad << QStringLiteral("made %1 times for %2 values").arg(again).arg(values);
	/* the screen busy for 2.5 s, the values read all the while: no gap in them, so none in the line (at the start neither,
	 * when a cold app is as busy) */
	const auto breaks = [&] {
		return registers ? int(registers->trend(modelRow(session, QStringLiteral("SUPPLY_V"))).value(QStringLiteral("starts")).toList().size()) : -1;
	};
	const int breaksBefore = breaks();
	QThread::msleep(2500);
	QTest::qWait(500);
	if (breaksBefore != 0 || breaks() != 0)
		bad << QStringLiteral("a busy screen: %1 breaks before, %2 after").arg(breaksBefore).arg(breaks());
	/* scrolled away: still made only in view */
	if (list) {
		const double most = list->property("contentHeight").toDouble() - list->height();
		list->setProperty("contentY", list->property("originY").toDouble() + most);
	}
	phone.settle(600);
	const QRectF view = sceneRect(list);
	QHash<TrendLine *, int> before;
	forEachItem(list, [&](QQuickItem *item) {
		if (auto *line = qobject_cast<TrendLine *>(item)) before.insert(line, line->made());
	});
	QTest::qWait(1000);
	int outside = 0, moved = 0;
	for (auto it = before.constBegin(); it != before.constEnd(); ++it) {
		if (it.key()->made() == it.value()) continue;
		const QQuickItem *row = it.key(); /* in view by its row: a row cut by the edge is */
		while (row->parentItem() && !row->objectName().startsWith(QLatin1String("row_"))) row = row->parentItem();
		(sceneRect(row).intersects(view) ? moved : outside)++;
	}
	if (outside > 0 || moved < 1) bad << QStringLiteral("scrolled: %1 made in view, %2 out of it").arg(moved).arg(outside);
	check(bad.isEmpty(), QStringLiteral("phone, the rows' trends: SUPPLY_V's last values as a thin line (%1 points), none for a "
			"value that holds still, a bit field or hex; made again with each value (%2 for %3 in 2 s), only in the list's "
			"view (%4 there, %5 out of it) %6").arg(points).arg(again).arg(values).arg(moved).arg(outside)
			.arg(bad.join(QStringLiteral(" | "))));
	if (session) session->disconnectLink();
}

/* a plotted register's row has a bar at its start in its line's colour, the chart's own for that line, in both themes; its trend
 * keeps its unit's colour, so a voltage and a current are apart whichever is on the chart; taken off, the bar goes */
void checkRowSeries() {
	QStringList bad, seen;
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	auto *theme = phone.engine->singletonInstance<PhoneTheme *>("EVRe.Phone", "PhoneTheme");
	if (session)
		for (const char *reg : { "UPTIME", "SUPPLY_V", "SUPPLY_I" }) session->setPlot(modelRow(session, QLatin1String(reg)), true);
	QTest::qWait(2500);
	revealRow(phone, regRow(phone, QStringLiteral("SUPPLY_I")));
	const auto part = [&](const char *reg, const char *name) { return within(regRow(phone, QLatin1String(reg)), QLatin1String(name)); };
	for (bool dark : { true, false }) {
		if (theme) theme->setDark(dark);
		phone.settle(400);
		const QImage image = phone.grab();
		for (const char *reg : { "SUPPLY_V", "SUPPLY_I" }) {
			const int row = modelRow(session, QLatin1String(reg));
			const QColor line = session && session->chart() && row >= 0
					? session->chart()->lineColour(int(regKey(session->registers()->rows()[row].def))) : QColor();
			const QQuickItem *bar = part(reg, "rowSeriesBar"), *trend = part(reg, "rowTrend");
			const QColor drawn = Phone::pixel(image, at(bar, 2, bar ? bar->height() / 2 : 0));
			seen << QStringLiteral("%1 %2 %3").arg(QLatin1String(reg), dark ? "dark" : "light", drawn.name());
			if (!line.isValid() || !bar || !bar->isVisible() || !near(drawn, line, 6) || !trend || !trend->isVisible()
					|| !theme || trend->property("color").value<QColor>()
							!= theme->unitTones()[QLatin1String(reg) == QLatin1String("SUPPLY_V") ? PhoneTheme::Voltage : PhoneTheme::Current].value<QColor>())
				bad << seen.last() + QStringLiteral(" for the line's ") + line.name();
		}
	}
	if (theme) theme->setDark(true);
	const QString other = seen.value(0).section(QLatin1Char(' '), 2), first = seen.value(1).section(QLatin1Char(' '), 2);
	if (other == first) bad << QStringLiteral("both lines one colour");
	if (session) session->setPlot(modelRow(session, QStringLiteral("SUPPLY_V")), false);
	phone.settle(300);
	const QQuickItem *bar = part("SUPPLY_V", "rowSeriesBar"), *trend = part("SUPPLY_V", "rowTrend");
	if (!bar || bar->isVisible() || !trend || !theme
			|| !near(trend->property("color").value<QColor>(), theme->unitTones()[PhoneTheme::Voltage].value<QColor>(), 2))
		bad << QStringLiteral("taken off, the bar still there or the trend in another colour");
	QSettings().remove(QStringLiteral("ui/dark"));
	check(bad.isEmpty(), QStringLiteral("phone, a row on the chart: a bar at its start in its line's colour, its trend in its unit's, dark "
			"and light (%1), gone when it is taken off %2").arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
	if (session) session->disconnectLink();
}

/* the small lines by their units while not on the chart: volts, amperes and degrees each a colour of their own, the same in the
 * row, the tile and the sheet, dark and light, 3:1 or more to the surface; the units' kinds, with their prefixes */
void checkUnitColours() {
	QStringList bad;
	const std::pair<const char *, int> units[] = { { "V", PhoneTheme::Voltage }, { "mV", PhoneTheme::Voltage }, { "kV", PhoneTheme::Voltage },
		{ "A", PhoneTheme::Current }, { "µA", PhoneTheme::Current }, { "μA", PhoneTheme::Current }, { "mAh", PhoneTheme::Current }, { "W", PhoneTheme::Power },
		{ "kWh", PhoneTheme::Power }, { "Hz", PhoneTheme::Speed }, { "kHz", PhoneTheme::Speed }, { "rpm", PhoneTheme::Speed }, { "°C", PhoneTheme::Temperature },
		{ "K", PhoneTheme::Temperature }, { "%", PhoneTheme::Share }, { "ms", PhoneTheme::Rest }, { "m", PhoneTheme::Rest }, { "min", PhoneTheme::Rest },
		{ "bytes", PhoneTheme::Rest }, { "bar", PhoneTheme::Rest }, { "Ω", PhoneTheme::Rest }, { "", PhoneTheme::Rest } };
	for (const auto &[unit, family] : units)
		if (PhoneTheme::unitFamily(QString::fromUtf8(unit)) != family) bad << QStringLiteral("the unit \"%1\"").arg(QString::fromUtf8(unit));
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	auto *theme = phone.engine->singletonInstance<PhoneTheme *>("EVRe.Phone", "PhoneTheme");
	if (session) {
		session->setPin(modelRow(session, QStringLiteral("SUPPLY_V")), true);
		for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "TEMPERATURE" }) session->setPlot(modelRow(session, QLatin1String(reg)), false);
	}
	QTest::qWait(2500);
	for (bool dark : { true, false }) {
		if (theme) theme->setDark(dark);
		phone.settle(400);
		const QString look = dark ? QStringLiteral("dark ") : QStringLiteral("light ");
		const QVariantList tones = theme ? theme->unitTones() : QVariantList();
		if (tones.size() != PhoneTheme::UnitFamilies) bad << look + QStringLiteral("not a colour for each kind");
		for (int i = 0; i < tones.size(); ++i) {
			if (contrast(tones[i].value<QColor>(), themeColor(&ThemeColors::surface)) < 3) bad << look + tones[i].value<QColor>().name() + QStringLiteral(" too faint");
			for (int k = 0; k < i; ++k)
				if (tones[i] == tones[k]) bad << look + QStringLiteral("two kinds in one colour");
		}
		const std::pair<const char *, int> rows[] = { { "SUPPLY_V", PhoneTheme::Voltage }, { "SUPPLY_I", PhoneTheme::Current }, { "TEMPERATURE", PhoneTheme::Temperature } };
		for (const auto &[reg, family] : rows) {
			revealRow(phone, regRow(phone, QLatin1String(reg)));
			const QQuickItem *trend = within(regRow(phone, QLatin1String(reg)), QStringLiteral("rowTrend")),
							 *bar = within(regRow(phone, QLatin1String(reg)), QStringLiteral("rowSeriesBar"));
			if (!trend || !trend->isVisible() || family >= tones.size() || trend->property("color").value<QColor>() != tones[family].value<QColor>() || !bar || bar->isVisible())
				bad << look + QLatin1String(reg);
		}
		const QQuickItem *tile = within(pinTile(phone, "SUPPLY_V"), QStringLiteral("pinTrend"));
		if (!tile || tones.isEmpty() || tile->property("color").value<QColor>() != tones[PhoneTheme::Voltage].value<QColor>()) bad << look + QStringLiteral("the tile");
		if (const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT"); !prefix.isEmpty()) phone.grab().save(prefix + QStringLiteral("_units_%1.png").arg(dark ? "dark" : "light"));
	}
	if (session) {
		session->setPin(modelRow(session, QStringLiteral("SUPPLY_V")), false);
		session->disconnectLink();
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	check(bad.isEmpty(), QStringLiteral("phone, the small lines by their units: volts, amperes and degrees each in a colour of their own, in the row and the "
			"tile, dark and light, 3:1 to the surface %1").arg(bad.join(QStringLiteral(" | "))));
}

/* an enum's row: the value's name in the value's place, its number after it, no second line; a number the map gives no
 * name shows as it is */
void checkRowEnum() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	search(phone, QStringLiteral("LED_MODE"));
	const int row = modelRow(session, QStringLiteral("LED_MODE"));
	const RegDef def = session && row >= 0 ? session->registers()->rows()[row].def : RegDef();
	const QString wanted = def.enumValues.value(2);
	const auto shows = [&](const QString &value, const QString &number) {
		return QTest::qWaitFor([&] {
			return rowText(phone, QStringLiteral("LED_MODE"), "regValue") == value
					&& rowText(phone, QStringLiteral("LED_MODE"), "regUnit") == number;
		}, 3000);
	};
	if (session) session->write(row, QStringLiteral("2"));
	const bool named = !wanted.isEmpty() && shows(wanted, QStringLiteral("(2)"));
	const QQuickItem *second = within(regRow(phone, QStringLiteral("LED_MODE")), QStringLiteral("rowSecond"));
	const bool once = second && !second->isVisible();
	if (session) session->write(row, QStringLiteral("77"));
	const bool plain = shows(QStringLiteral("77"), def.unit) && second && second->isVisible();
	if (session) session->write(row, QStringLiteral("0"));
	(void) shows(def.enumValues.value(0), QStringLiteral("(0)"));
	check(named && once && plain, QStringLiteral("phone, an enum's row: \"%1 (2)\" in the value's place, not said again under it "
			"(%2, %3); 77, which has no name, as a number with a word under it (%4)").arg(wanted).arg(named).arg(once).arg(plain));
	if (session) session->disconnectLink();
}

/* ---- the pinned registers' tiles */

/* the tiles shown, by their registers' names, in the order they are drawn */
QStringList pinTiles(const Phone &phone) {
	QStringList names;
	for (QQuickItem *text : visibleNamed(phone.item("pinTiles"), QStringLiteral("pinName")))
		names << text->property("text").toString();
	return names;
}

QQuickItem *pinTile(const Phone &phone, const char *reg) {
	return within(phone.item("pinTiles"), QStringLiteral("pin_") + QLatin1String(reg));
}

/* a finger held on an item past a long press */
void holdOn(const Phone &phone, QQuickItem *item) {
	waitStill(phone, [&] { return item; });
	if (item) holdPress(phone, at(item, item->width() / 2, item->height() / 2), 1000, {});
	phone.settle(300);
}

/* Pinning: no pin, no tile and no empty space over the list; a long press on a row, or Pin in its sheet, puts the register
 * in a tile over it, two side by side, in the order they were pinned, the row still in the list; the tile shows the
 * row's value and a tap opens its sheet; they come back at the next start and belong to the map; a long press on the
 * tile, or Unpin, takes it off */
void checkPins() {
	QStringList bad;
	QSettings().setValue(QStringLiteral("phone/pinHintSeen"), true);
	QTemporaryDir folder;
	QFile in(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	QByteArray json = in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
	json.replace("\"device\": \"Example device\"", "\"device\": \"Another device\"");
	const QString otherMap = folder.filePath(QStringLiteral("another.json"));
	QFile out(otherMap);
	if (out.open(QIODevice::WriteOnly)) out.write(json);
	out.close();
	const auto flush = [](const Phone &phone) { /* the first group's header right under the bar */
		const QQuickItem *bar = phone.item("registersBar");
		return std::fabs(sceneRect(groupHeader(phone, QStringLiteral("Protocol"))).top() - sceneRect(bar).bottom()) <= 0.5
				&& std::fabs(sceneRect(bar).top() - sceneRect(phone.item("screens")).top()) <= 0.5;
	};
	QString said, tile;
	FakeSystem system; /* the long press is felt */
	PhoneSession::setSystemBridgeForTests(&system);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		phone.settle(500);
		if (!pinTiles(phone).isEmpty() || !flush(phone)) bad << QStringLiteral("no pin: a tile or an empty space");
		const int buzzes = system.buzzes;
		holdOn(phone, regRow(phone, QStringLiteral("SUPPLY_V")));
		if (system.buzzes != buzzes + 1) bad << QStringLiteral("held: %1 buzzes").arg(system.buzzes - buzzes);
		said = phone.text("registerNoticeText");
		if (pinTiles(phone) != QStringList({ QStringLiteral("SUPPLY_V") }) || sheetOpen(phone))
			bad << QStringLiteral("held: %1, the sheet %2").arg(pinTiles(phone).join(QLatin1Char(','))).arg(sheetOpen(phone));
		const QRectF first = sceneRect(pinTile(phone, "SUPPLY_V")), bar = sceneRect(phone.item("registersBar"));
		if (first.top() < sceneRect(phone.item("screens")).top() || first.bottom() > bar.top() + 0.5)
			bad << QStringLiteral("the tile at %1..%2, the search from %3").arg(first.top()).arg(first.bottom()).arg(bar.top());
		if (!regRow(phone, QStringLiteral("SUPPLY_V"))) bad << QStringLiteral("its row left the list");
		/* in the sheet; two columns */
		openSheet(phone, QStringLiteral("LED_MODE"));
		const QString pin = phone.text("sheetPin");
		phone.tap(phone.item("sheetPin"));
		const QString unpin = phone.text("sheetPin"), done = phone.text("sheetDone");
		closeSheet(phone);
		search(phone, QString());
		pressBack(phone); /* the search field's focus off */
		if (phone.item("registerList")) phone.item("registerList")->forceActiveFocus();
		phone.settle(400);
		const QRectF second = sceneRect(pinTile(phone, "LED_MODE")), again = sceneRect(pinTile(phone, "SUPPLY_V"));
		if (pin != QLatin1String("Pin") || unpin != QLatin1String("Unpin") || done != QLatin1String("LED_MODE pinned at the top")
				|| pinTiles(phone) != QStringList({ QStringLiteral("SUPPLY_V"), QStringLiteral("LED_MODE") })
				|| std::fabs(second.top() - again.top()) > 0.5 || std::fabs(second.width() - again.width()) > 0.5
				|| second.left() < again.right())
			bad << QStringLiteral("the sheet's Pin: %1, %2, \"%3\", tiles %4").arg(pin, unpin, done, pinTiles(phone).join(QLatin1Char(',')));
		/* the row's texts, live */
		const auto same = [&](const char *reg) {
			return within(pinTile(phone, reg), QStringLiteral("pinValue"))->property("text").toString()
					== session->registerList()->value(modelRow(session, QLatin1String(reg)),
							QLatin1String(reg) == QLatin1String("LED_MODE") ? RegisterList::NamedRole : RegisterList::ValueRole).toString();
		};
		const QString was = within(pinTile(phone, "SUPPLY_V"), QStringLiteral("pinValue"))->property("text").toString();
		QTest::qWait(1200);
		tile = within(pinTile(phone, "SUPPLY_V"), QStringLiteral("pinValue"))->property("text").toString();
		const auto *trend = qobject_cast<TrendLine *>(within(pinTile(phone, "SUPPLY_V"), QStringLiteral("pinTrend")));
		if (was == tile || !same("LED_MODE") || !QTest::qWaitFor([&] { return same("SUPPLY_V"); }, 1000) || !trend || !trend->isVisible())
			bad << QStringLiteral("the tile's value: %1 then %2").arg(was, tile);
		phone.tap(pinTile(phone, "SUPPLY_V"));
		if (!QTest::qWaitFor([&] { return sheetOpen(phone); }, 3000) || phone.text("sheetName") != QLatin1String("SUPPLY_V"))
			bad << QStringLiteral("a tap on the tile: \"%1\"").arg(phone.text("sheetName"));
		closeSheet(phone);
		/* another map has its own */
		if (session) {
			session->disconnectLink();
			session->loadMap(otherMap);
			phone.settle(300);
			if (session->pins()->count() != 0 || !pinTiles(phone).isEmpty()) bad << QStringLiteral("another map: the pins stayed");
			session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
		}
	}
	{
		Phone phone(PORTRAIT);
		phone.settle(400);
		const double top = sceneRect(pinTile(phone, "SUPPLY_V")).top() - sceneRect(phone.item("screens")).top();
		if (pinTiles(phone) != QStringList({ QStringLiteral("SUPPLY_V"), QStringLiteral("LED_MODE") }) || std::fabs(top - 10) > 0.5)
			bad << QStringLiteral("the next start: %1, the first at %2").arg(pinTiles(phone).join(QLatin1Char(','))).arg(top);
		holdOn(phone, pinTile(phone, "SUPPLY_V"));
		if (pinTiles(phone) != QStringList({ QStringLiteral("LED_MODE") }))
			bad << QStringLiteral("a tile held: %1, \"%2\", the sheet %3").arg(pinTiles(phone).join(QLatin1Char(',')),
					phone.text("registerNoticeText")).arg(sheetOpen(phone));
		holdOn(phone, pinTile(phone, "LED_MODE"));
		if (!pinTiles(phone).isEmpty() || !flush(phone) || !QSettings().value(QStringLiteral("phone/pins/Example device")).isNull())
			bad << QStringLiteral("the last unpinned: a tile, a space or a setting left");
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/pinHintSeen"));
	check(bad.isEmpty() && said == QLatin1String("SUPPLY_V pinned at the top"),
			QStringLiteral("phone, pins: a long press on a row (\"%1\") or Pin in its sheet makes a tile over the list, two side by "
					"side in the order pinned, live (%2), a tap opens the sheet; kept for the next start and for the map; held "
					"again or Unpin it goes, no empty space without one %3").arg(said, tile, bad.join(QStringLiteral(" | "))));
}

/* The tiles scroll away with the list and the search stops at the top; while a search is typed they make room for it;
 * eight at most, the ninth refused in words; a pin made at the list's top is in sight, one made further down moves no row */
void checkPinsScroll() {
	QStringList bad;
	QSettings().setValue(QStringLiteral("phone/pinHintSeen"), true);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		QQuickItem *list = phone.item("registerList"), *bar = phone.item("registersBar");
		const double top = sceneRect(phone.item("screens")).top();
		QStringList names;
		for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "TEMPERATURE", "PRESSURE", "UPTIME", "STATE", "FAN_SPEED", "SETPOINT" }) {
			names << QLatin1String(reg);
			if (session && !session->setPin(modelRow(session, QLatin1String(reg)), true)) bad << QLatin1String(reg) + QStringLiteral(" refused");
			phone.settle(80);
		}
		phone.settle(400);
		if (pinTiles(phone) != names) bad << QStringLiteral("eight: %1").arg(pinTiles(phone).join(QLatin1Char(',')));
		if (std::fabs(sceneRect(pinTile(phone, "SUPPLY_V")).top() - top - 10) > 0.5)
			bad << QStringLiteral("at the top the first tile at %1").arg(sceneRect(pinTile(phone, "SUPPLY_V")).top() - top);
		const bool refused = session && !session->setPin(modelRow(session, QStringLiteral("COUNTER")), true);
		phone.settle(200);
		if (!refused || phone.text("registerNoticeText") != QLatin1String("At most 8 registers pinned: unpin one first"))
			bad << QStringLiteral("a ninth: \"%1\"").arg(phone.text("registerNoticeText"));
		/* the bar between the tiles and the rows all the way, then at the top; no row is ever over it or between */
		const double first = list ? list->property("originY").toDouble() - list->property("topMargin").toDouble() : 0;
		for (double down = 0; list && down <= 560; down += 70) {
			list->setProperty("contentY", first + down);
			phone.settle(80);
			const QRectF b = sceneRect(bar), last = sceneRect(pinTile(phone, "SETPOINT"));
			const double want = std::max(top, last.bottom());
			if (std::fabs(b.top() - want) > 0.6) bad << QStringLiteral("%1 down: the search at %2, not %3").arg(down).arg(b.top()).arg(want);
			const QQuickItem *head = groupHeader(phone, QStringLiteral("Protocol"));
			if (head && b.top() > top + 0.5 && std::fabs(sceneRect(head).top() - b.bottom()) > 0.6)
				bad << QStringLiteral("%1 down: the rows from %2, the search's foot %3").arg(down).arg(sceneRect(head).top()).arg(b.bottom());
		}
		/* further down: another pin moves no row */
		const auto movesNone = [&](const QString &name, bool on) {
			const double before = sceneRect(regRow(phone, QStringLiteral("UPTIME"))).top();
			if (session) session->setPin(modelRow(session, name), on);
			phone.settle(300);
			const double after = sceneRect(regRow(phone, QStringLiteral("UPTIME"))).top();
			if (before <= top || std::fabs(after - before) > 0.6)
				bad << QStringLiteral("%1 %2: the rows from %3 to %4").arg(name, on ? "pinned" : "unpinned").arg(before).arg(after);
		};
		/* the last tile gone and the first one back too, the list then under the bar and under the tiles again */
		for (int i = int(names.size()) - 1; i >= 0; --i) movesNone(names[i], false);
		for (int i = 0; i + 1 < names.size(); ++i) movesNone(names[i], true);
		/* a search: no tile, the field at the top, its matches right under it */
		search(phone, QStringLiteral("SUPPLY"));
		waitStill(phone, [&] { return regRow(phone, QStringLiteral("SUPPLY_V")); });
		const QQuickItem *power = groupHeader(phone, QStringLiteral("Power & supply"));
		if (!pinTiles(phone).isEmpty() || std::fabs(sceneRect(bar).top() - top) > 0.5 || !power
				|| std::fabs(sceneRect(power).top() - sceneRect(bar).bottom()) > 0.6)
			bad << QStringLiteral("a search: tiles %1, the field at %2, the matches from %3").arg(pinTiles(phone).size())
						   .arg(sceneRect(bar).top()).arg(sceneRect(power).top());
		search(phone, QString());
		phone.settle(400);
		if (pinTiles(phone).size() != 7) bad << QStringLiteral("the search cleared: %1 tiles").arg(pinTiles(phone).size());
		if (session) {
			for (const QString &name : std::as_const(names)) session->setPin(modelRow(session, name), false);
			session->disconnectLink();
		}
	}
	QSettings().remove(QStringLiteral("phone/pinHintSeen"));
	check(bad.isEmpty(), QStringLiteral("phone, pins and the list: eight at most, a ninth refused in words; the tiles scroll away "
			"with the list, the search between them and the rows stops at the top; a search has them make room; a pin made at "
			"the top is in sight, further down it moves no row %1").arg(bad.join(QStringLiteral(" | "))));
}

/* the tiles' look: two columns upright and four across, every text whole inside its tile (a long value shrunk, not cut),
 * in English and Arabic; a plotted one's name in its line's colour (darker on the light theme), 4.5:1 or more in both */
void checkPinTiles() {
	QStringList bad, seen;
	QSettings().setValue(QStringLiteral("phone/pinHintSeen"), true);
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), PORTRAIT, QSize(760, 356) }) {
			const bool across = size.width() > size.height(), rtl = code == QLatin1String("ar");
			const QString where = QStringLiteral("%1 %2").arg(code, sizeText(size));
			Phone phone(size);
			PhoneSession *session = connectFake(phone);
			for (const char *reg : { "UPTIME", "PRESSURE", "STATUS", "LED_MODE" })
				if (session) session->setPin(modelRow(session, QLatin1String(reg)), true);
			if (session) session->setPlot(modelRow(session, QStringLiteral("PRESSURE")), true);
			QTest::qWait(2500);
			const QRectF a = sceneRect(pinTile(phone, "UPTIME")), b = sceneRect(pinTile(phone, "PRESSURE")),
						 c = sceneRect(pinTile(phone, "STATUS"));
			const int columns = std::fabs(a.top() - c.top()) < 1 ? 4 : 2;
			seen << QStringLiteral("%1: %2 columns, %3 x %4").arg(where).arg(columns).arg(a.width(), 0, 'f', 0).arg(a.height());
			if (columns != (across ? 4 : 2) || (rtl ? a.left() < b.right() : a.right() > b.left())) bad << where + QStringLiteral(": the columns");
			int texts = 0;
			for (const QString &text : textsOutside(phone.window, texts)) bad << where + QStringLiteral(": ") + text;
			for (const char *reg : { "UPTIME", "PRESSURE", "STATUS", "LED_MODE" }) {
				const QQuickItem *tile = pinTile(phone, reg);
				const QRectF face = sceneRect(tile).adjusted(8, 4, -8, -4);
				const QQuickItem *value = within(const_cast<QQuickItem *>(tile), QStringLiteral("pinValue"));
				const QQuickItem *unit = within(const_cast<QQuickItem *>(tile), QStringLiteral("pinUnit"));
				const double end = value ? value->mapToScene(QPointF(value->property("contentWidth").toDouble(), 0)).x() : 0;
				if (!value || value->property("truncated").toBool() || !face.contains(QPointF(end, sceneRect(value).center().y()))
						|| (unit && !unit->property("text").toString().isEmpty()
								&& (!face.contains(sceneRect(unit)) || sceneRect(unit).left() < end)))
					bad << QStringLiteral("%1 %2: the value").arg(where, QLatin1String(reg));
			}
			if (session) {
				for (const char *reg : { "UPTIME", "PRESSURE", "STATUS", "LED_MODE" }) session->setPin(modelRow(session, QLatin1String(reg)), false);
				session->disconnectLink();
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	for (bool dark : { true, false }) {
		QSettings().setValue(QStringLiteral("ui/dark"), dark);
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		const QStringList regs{ QStringLiteral("SUPPLY_V"), QStringLiteral("SUPPLY_I"), QStringLiteral("PRESSURE"), QStringLiteral("SETPOINT") };
		for (int i = 0; session && i < regs.size(); ++i) {
			session->setPin(modelRow(session, regs[i]), true);
			if (i < 3) session->setPlot(modelRow(session, regs[i]), true);
		}
		phone.settle(400);
		for (int i = 0; i < regs.size(); ++i) {
			const QColor name = within(pinTile(phone, regs[i].toLatin1().constData()), QStringLiteral("pinName"))->property("color").value<QColor>();
			const int row = modelRow(session, regs[i]);
			const QColor line = i < 3 ? session->chart()->lineColour(int(regKey(session->registers()->rows()[row].def)))
									  : themeColor(&ThemeColors::muted);
			const double ratio = contrast(name, Theme::colorsFor(dark).surface);
			seen << QStringLiteral("%1 %2 %3:1").arg(regs[i], name.name()).arg(ratio, 0, 'f', 1);
			/* the line's own colour, on the light theme a darker one of the same hue; every colour of the palette readable */
			const bool own = dark || i == 3 ? near(name, line, 2) : std::abs(name.hslHue() - line.hslHue()) <= 3 && name.lightness() < line.lightness();
			if (!own || ratio < 4.5) bad << seen.last();
		}
		for (const QColor &colour : Theme::colorsFor(dark).series) {
			const double ratio = contrast(dark ? colour : colour.darker(140), Theme::colorsFor(dark).surface);
			if (ratio < 4.5) bad << QStringLiteral("%1 %2: %3:1").arg(dark ? "dark" : "light", colour.name()).arg(ratio, 0, 'f', 1);
		}
		if (session) {
			for (const QString &reg : regs) session->setPin(modelRow(session, reg), false);
			session->disconnectLink();
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	QSettings().remove(QStringLiteral("phone/pinHintSeen"));
	check(bad.isEmpty(), QStringLiteral("phone, the pins' tiles: two columns upright, four across, every text whole; a plotted one "
			"in its line's colour, both themes (%1) %2").arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* the line about pinning: once, in the first run with values to pin, one quiet line over the rows; gone with the first
 * pin, and not there at the next start */
void checkPinHint() {
	QSettings().remove(QStringLiteral("phone/pinHintSeen"));
	bool offFirst = false, shown = false, slim = false, gone = false, never = false;
	QString text;
	{
		Phone phone(PORTRAIT);
		const QQuickItem *hint = phone.item("pinHint");
		offFirst = hint && !hint->isVisible(); /* nothing to pin yet */
		PhoneSession *session = connectFake(phone);
		phone.settle(400);
		hint = phone.item("pinHint");
		shown = hint && hint->isVisible() && !hint->property("truncated").toBool();
		text = phone.text("pinHint");
		slim = hint && hint->height() <= 28 && sceneRect(hint).top() >= sceneRect(phone.item("registersBar")).bottom() - 0.5;
		if (session) session->setPin(modelRow(session, QStringLiteral("SUPPLY_V")), true);
		phone.settle(300);
		gone = hint && !hint->isVisible();
		if (session) session->setPin(modelRow(session, QStringLiteral("SUPPLY_V")), false);
		if (session) session->disconnectLink();
	}
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		phone.settle(400);
		never = phone.item("pinHint") && !phone.item("pinHint")->isVisible();
		if (session) session->disconnectLink();
	}
	check(offFirst && shown && slim && gone && never && text == QLatin1String("Hold a register to pin it at the top"),
			QStringLiteral("phone, the hint about pinning: \"%1\" on one line over the rows once connected (%2 %3 %4), gone with "
					"the first pin (%5), not there at the next start (%6)").arg(text).arg(offFirst).arg(shown).arg(slim).arg(gone).arg(never));
}

/* a tap on a row opens its sheet: the value large with its unit, the address and group, the decoded text, its trend,
 * Plot and Copy; the write part only for a writable register, the number pad for a number typed with digits */
void checkRowSheet() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	RegisterList *list = session ? session->registerList() : nullptr;
	const int supply = modelRow(session, QStringLiteral("SUPPLY_V"));
	/* a few values read: the trend has a line to draw */
	(void) QTest::qWaitFor([&] { return list && list->trendSize(supply) >= 5; }, 4000);
	openSheet(phone, QStringLiteral("SUPPLY_V"));
	const bool opened = sheetOpen(phone);
	const QString name = phone.text("sheetName"), addr = phone.text("sheetAddr"), unit = phone.text("sheetValueUnit");
	bool number = false;
	phone.text("sheetValue").toDouble(&number);
	const QQuickItem *trend = phone.item("sheetTrend");
	bool lowOk = false, highOk = false;
	const double low = phone.text("sheetTrendMin").toDouble(&lowOk), high = phone.text("sheetTrendMax").toDouble(&highOk);
	const bool trendShown = trend && trend->isVisible() && lowOk && highOk && low <= high
			&& phone.text("sheetTrendSpan").startsWith(QLatin1String("last "));
	const QString lowText = phone.text("sheetTrendMin"), highText = phone.text("sheetTrendMax"),
			span = phone.text("sheetTrendSpan");
	const bool readOnly = phone.item("sheetWriteRow") && !phone.item("sheetWriteRow")->isVisible()
			&& phone.item("sheetPlot")->isVisible() && phone.item("sheetCopy")->isVisible();
	closeSheet(phone);

	openSheet(phone, QStringLiteral("FAN_SPEED"));
	const QQuickItem *field = phone.item("sheetField");
	const int fanHints = field ? field->property("inputMethodHints").toInt() : 0;
	const bool fanPad = field && field->isVisible() && (fanHints & Qt::ImhFormattedNumbersOnly)
			&& phone.item("sheetApply")->isVisible() && phone.text("sheetApply") == QLatin1String("Write");
	closeSheet(phone);
	openSheet(phone, QStringLiteral("CONFIG"));
	const int configHints = field ? field->property("inputMethodHints").toInt() : 0;
	const QString decoded = phone.text("sheetDecoded");
	const bool config = field && field->isVisible() && !(configHints & Qt::ImhFormattedNumbersOnly)
			&& phone.item("sheetDecoded")->isVisible() && decoded == rowText(phone, QStringLiteral("CONFIG"), "regDecoded");
	closeSheet(phone);
	check(opened && name == QLatin1String("SUPPLY_V") && addr == QStringLiteral("0xD004  ·  Power & supply") && number
					&& unit == QLatin1String("V") && trendShown && readOnly && fanPad && config,
			QStringLiteral("phone, sheet: a tap on SUPPLY_V's row opens its sheet (\"%1\", \"%2\", its value with \"%3\"), its "
					"trend from %4 to %5 (%6), Plot and Copy, no write part (read-only); FAN_SPEED's field brings up the "
					"number pad with Write beside it; CONFIG (hex) the letters' keyboard, its fields \"%7\"")
					.arg(name, addr, unit, lowText, highText, span, decoded)
					+ QStringLiteral(" [%1 %2 %3 %4 %5]").arg(trendShown).arg(readOnly).arg(fanPad).arg(config).arg(number));
	if (session) session->disconnectLink();
}

/* the desktop's quick write: the field's Enter writes, the answer, then what the device holds read back */
void checkWriteByEnter() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->setWritesEnabled(true);
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	const QString before = modelValue(session, QStringLiteral("FAN_SPEED"));
	const QString wanted = before == QLatin1String("44") ? QStringLiteral("45") : QStringLiteral("44");
	phone.type("sheetField", wanted);
	focusField(phone, "sheetField");
	QTest::keyClick(phone.window, Qt::Key_Return);
	const bool written = QTest::qWaitFor([&] {
		return modelValue(session, QStringLiteral("FAN_SPEED")) == wanted && phone.text("sheetAnswer") == QLatin1String("FAN_SPEED written")
				&& phone.item("sheetReadBack")->isVisible() && phone.text("sheetReadBack") == QStringLiteral("Read back: %1 %").arg(wanted);
	}, 3000);
	const QString readBack = phone.text("sheetReadBack");
	check(written && readBack == QStringLiteral("Read back: %1 %").arg(wanted)
					&& session->log()->contains(QStringLiteral("written: FAN_SPEED = %1").arg(wanted)),
			QStringLiteral("phone, quick write: %1 typed in FAN_SPEED's field and Enter writes it as Write does: \"%2\", \"%3\"")
					.arg(wanted, phone.text("sheetAnswer"), readBack));
	if (session) session->disconnectLink();
}

/* the trend's ring: at most TREND_POINTS values a register, only a plottable one, started again when the clock goes
 * back (another link) */
void checkTrendBounded() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	RegisterList *list = session ? session->registerList() : nullptr;
	const int supply = modelRow(session, QStringLiteral("SUPPLY_V")), bytes = modelRow(session, QStringLiteral("MSG_BUFFER"));
	if (!list || supply < 0 || bytes < 0) {
		check(false, "phone, trend: the session's registers");
		return;
	}
	for (int i = 0; i < 300; ++i) list->sample(supply, 1000 + i * 10, i);
	const int kept = list->trendSize(supply);
	const QVariantMap trend = list->trend(supply);
	const int points = int(trend.value(QStringLiteral("points")).toList().size());
	const double low = trend.value(QStringLiteral("min")).toDouble(), high = trend.value(QStringLiteral("max")).toDouble();
	const double seconds = trend.value(QStringLiteral("seconds")).toDouble();
	list->sample(supply, 500, 7);
	const int after = list->trendSize(supply);
	list->sample(bytes, 1000, 1);
	const int none = list->trendSize(bytes);
	check(kept == RegisterList::TREND_POINTS && points == kept && low == 300 - kept && high == 299
					&& std::fabs(seconds - (kept - 1) * 0.01) < 1e-9 && after == 1 && none == 0 && list->trend(bytes).isEmpty(),
			QStringLiteral("phone, trend: 300 values of SUPPLY_V keep the last %1 (%2 points, %3 to %4 over %5 s); a value "
					"from an earlier time starts it again (%6); a bytes register keeps none (%7)")
					.arg(kept).arg(points).arg(low).arg(high).arg(seconds).arg(after).arg(none));
}

/* the link's line under the screen's name: a chevron says it opens something, a tap opens the Connect drawer; connected it
 * is the device's name, with the poll rate while polling, as the desktop's status bar */
void checkPill() {
	Phone phone(PORTRAIT);
	const QString off = phone.text("linkPillText");
	phone.tap(phone.item("linkPill"));
	const bool drawer = QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
	phone.closeDrawer();
	PhoneSession *session = connectFake(phone);
	static const QRegularExpression rate(QStringLiteral("^(\\d+(\\.\\d)?) Hz$"));
	QRegularExpressionMatch match;
	const bool rated = QTest::qWaitFor([&] {
		match = rate.match(phone.text("linkPillRate"));
		return match.hasMatch() && session && std::fabs(match.captured(1).toDouble() - session->pollHz()) <= 0.51;
	}, 4000);
	const QString on = phone.text("linkPillText") + QStringLiteral(" · ") + phone.text("linkPillRate");
	const bool named = phone.text("linkPillText") == QLatin1String("Example device");
	if (session) session->setPolling(false);
	const bool plain = QTest::qWaitFor([&] { return phone.text("linkPillRate").isEmpty(); }, 2000)
			&& phone.text("linkPillText") == QLatin1String("Example device");
	const QQuickItem *chevron = phone.item("linkPillChevron");
	check(off == QLatin1String("Not connected") && drawer && rated && named && plain && chevron && chevron->isVisible(),
			QStringLiteral("phone, the link's line: \"%1\" with a chevron, a tap opens the Connect drawer; connected and polling \"%2\" "
					"(the measured %3 polls a second), polling off the name alone")
					.arg(off, on).arg(session ? session->pollHz() : -1));
	if (session) {
		session->setPolling(true);
		session->disconnectLink();
	}
}

/* the header in portrait: the screen's name over the link's line in 56 dp, the targets 48; across the rail alone */
void checkHeaderSlim() {
	QStringList seen;
	bool ok = true;
	for (QSize size : { PORTRAIT, LANDSCAPE }) {
		Phone phone(size);
		const QQuickItem *header = phone.item("header"), *title = phone.item("screenTitle"), *settings = phone.item("settingsButton");
		const QQuickItem *link = phone.item("linkPillText");
		const QQuickItem *screens = phone.item("screens");
		const int pixels = title ? title->property("font").value<QFont>().pixelSize() : 0;
		const bool fine = size == PORTRAIT
				? header && header->isVisible() && header->height() == 56 && pixels == 18 && settings && settings->height() >= 47.5
						&& link && sceneRect(link).top() >= sceneRect(title).bottom() - 0.5 && sceneRect(link).bottom() <= 56
						&& screens && std::fabs(sceneRect(screens).top() - 56) <= 0.5
				: header && !header->isVisible() && settings && settings->height() >= 47.5 && screens
						&& std::fabs(sceneRect(screens).top()) <= 0.5;
		seen << QStringLiteral("%1: header %2, title %3 px, the screens from %4").arg(sizeText(size)).arg(header ? header->height() : -1)
						.arg(pixels).arg(screens ? sceneRect(screens).top() : -1);
		ok = ok && fine;
	}
	check(ok, QStringLiteral("phone, header: 56 high upright, the title at 18 px over the link's line, Settings 48 dp, the screens right "
			"under it; across no header, the screens from the window's top (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* an empty Log: its icon, what comes here, and a button to the Connect drawer */
void checkLogEmpty() {
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	if (session) session->log()->clear();
	phone.tap(phone.item("tabLog"));
	const QQuickItem *icon = phone.item("logEmptyIcon"), *button = phone.item("logEmptyButton");
	const bool shown = icon && icon->isVisible() && icon->property("kind").toString() == QLatin1String("log") && button
			&& button->isVisible() && button->height() >= 47.5;
	const QString title = phone.text("logEmptyTitle"), action = phone.text("logEmptyButton");
	phone.tap(phone.item("logEmptyButton"));
	const bool drawer = QTest::qWaitFor([&] { return phone.drawerOpen(); }, 3000);
	check(shown && title == QLatin1String("Nothing logged yet") && action == QLatin1String("Open the Connect drawer") && drawer,
			QStringLiteral("phone, empty Log: its icon, \"%1\", and \"%2\" opens the Connect drawer").arg(title, action));
}

/* a search that finds nothing: the screen says so with one button, which clears the search */
void checkSearchEmpty() {
	Phone phone(PORTRAIT);
	RegisterList *list = phone.session() ? phone.session()->registerList() : nullptr;
	search(phone, QStringLiteral("zzz"));
	const QString title = phone.text("registersEmptyTitle"), action = phone.text("registersEmptyButton");
	const QQuickItem *button = phone.item("registersEmptyButton");
	const bool shown = button && button->isVisible() && phone.item("registersEmptyIcon")->isVisible();
	phone.tap(phone.item("registersEmptyButton"));
	const bool all = list && list->count() == list->total() && phone.text("registerSearch").isEmpty()
			&& !phone.item("registersEmptyState")->isVisible();
	check(shown && title == QLatin1String("No match") && action == QLatin1String("Clear the search") && all,
			QStringLiteral("phone, search empty: \"%1\" with \"%2\", which shows every register again").arg(title, action));
}

/* the owner's phone: a group's header kept at the view's top lay over the row under it, its value cut. Scrolled down
 * the whole list a step at a time, no group header covers any part of a row in view */
void checkHeadersOverRows() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	phone.settle(600);
	QQuickItem *list = phone.item("registerList");
	RegisterList *rows = session ? session->registerList() : nullptr;
	QStringList covered;
	int steps = 0, pairs = 0;
	if (list && rows) {
		const QRectF view = sceneRect(list);
		const double most = std::max(0.0, list->property("contentHeight").toDouble() - list->height());
		const double first = list->property("originY").toDouble();
		for (double y = first; y <= first + most + 0.5; y += 23) {
			list->setProperty("contentY", y);
			phone.settle(120);
			steps++;
			QList<QRectF> headers;
			forEachItem(list, [&](QQuickItem *item) {
				if (item->objectName() != QLatin1String("regGroup") || !item->isVisible() || !item->parentItem()) return;
				const QRectF r = sceneRect(item->parentItem()).intersected(view);
				if (!r.isEmpty()) headers << r;
			});
			for (int i = 0; i < rows->count(); ++i) {
				QQuickItem *row = nullptr;
				QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, row), Q_ARG(int, i));
				if (!row || !row->isVisible()) continue;
				const QRectF r = sceneRect(row).intersected(view);
				if (r.isEmpty()) continue;
				for (const QRectF &header : headers) {
					pairs++;
					const double overlap = std::min(r.bottom(), header.bottom()) - std::max(r.top(), header.top());
					if (overlap > 0.5)
						covered << QStringLiteral("at %1: %2 under a header by %3").arg(y).arg(row->objectName()).arg(overlap);
				}
			}
		}
	}
	covered.removeDuplicates();
	check(steps > 5 && pairs > 20 && covered.isEmpty(),
			QStringLiteral("phone, Registers headers: scrolled down the list in %1 steps, no group header lies over a row in view "
					"(%2 pairs looked at) %3").arg(steps).arg(pairs).arg(covered.mid(0, 6).join(QStringLiteral(" | "))));
	if (session) session->disconnectLink();
}

/* EVRE_PHONE_SHOT: both languages and themes. Portrait: the start (not connected) and its drawer, connected (the
 * drawer, the Log, the Registers screen, a search, the write sheet after a write, asking first, an enum's list, the
 * sheet and the drawer over a keyboard stood for, drawn grey); landscape: the Registers screen, the drawer, the sheet,
 * the Log and the Chart */
/* ---- part B of the design pass: the lost link on the chart */

/* A stand-in between the phone and the fake device that loses the link at drop() and, on every later link, hands the
 * device's answers over in bunches (all that came in the last BUNCH_MS at once), as a phone's TCP through a port forward
 * did after a reconnect; the requests go on at once. On a thread of its own. */
class BunchingProxy : public QObject {
public:
	static constexpr int BUNCH_MS = 450;
	std::atomic<int> connections{ 0 };
	std::atomic<quint16> port{ 0 };

	void start() {
		auto *server = new QTcpServer(this);
		QObject::connect(server, &QTcpServer::newConnection, this, [this, server] {
			while (QTcpSocket *client = server->nextPendingConnection()) {
				const bool bunched = ++connections > 1;
				clients_ << client;
				client->setSocketOption(QAbstractSocket::LowDelayOption, 1);
				auto *device = new QTcpSocket(client);
				device->connectToHost(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT);
				device->setSocketOption(QAbstractSocket::LowDelayOption, 1);
				QObject::connect(client, &QTcpSocket::readyRead, device, [client, device] { device->write(client->readAll()); });
				if (bunched) {
					auto held = std::make_shared<QByteArray>();
					QObject::connect(device, &QTcpSocket::readyRead, client, [device, held] { *held += device->readAll(); });
					auto *flush = new QTimer(client);
					QObject::connect(flush, &QTimer::timeout, client, [client, held] {
						if (held->isEmpty()) return;
						client->write(*held);
						held->clear();
					});
					flush->start(BUNCH_MS);
				} else {
					QObject::connect(device, &QTcpSocket::readyRead, client, [client, device] { client->write(device->readAll()); });
				}
				QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
			}
		});
		if (server->listen(QHostAddress::LocalHost)) port = server->serverPort();
	}
	void drop() {
		for (const QPointer<QTcpSocket> &client : std::as_const(clients_))
			if (client) client->disconnectFromHost();
		clients_.clear();
	}

private:
	QList<QPointer<QTcpSocket>> clients_;
};

/* the example map with one register left (UPTIME, the fake device's milliseconds: a straight slope), so a poll is one
 * block and four polls can be under way on TCP (a bunched link then answers several at once); written to `dir` */
QString uptimeMap(const QTemporaryDir &dir) {
	QFile in(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	QJsonObject map = in.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(in.readAll()).object() : QJsonObject();
	QJsonArray kept;
	for (const QJsonValue &reg : map.value(QStringLiteral("registers")).toArray())
		if (reg.toObject().value(QStringLiteral("name")).toString() == QLatin1String("UPTIME")) kept << reg;
	map.insert(QStringLiteral("registers"), kept);
	const QString file = dir.filePath(QStringLiteral("uptime.json"));
	QFile out(file);
	if (out.open(QIODevice::WriteOnly)) out.write(QJsonDocument(map).toJson());
	return file;
}

/* The owner's phone: the link dropped (the port forward went) and came back. The polled line bridged the drop with a
 * flat step and a jump, and the slope after the reconnect went up in stairs (the answers came in bunches, each bunch
 * one time). UPTIME plotted through a proxy that drops the link, then bunches the answers: the line has a break at the
 * first sample after the drop (a bin marked as a gap) and none of its colour lies in the picture between the samples
 * around the drop; after the reconnect each sample's value lies on the slope its times give (within 45 ms of it: the
 * fake device's values step every 20 ms), not on stairs */
void checkChartLinkGap() {
	OnThread<BunchingProxy> proxy;
	QTemporaryDir dir;
	const QString file = uptimeMap(dir);
	Phone phone(LANDSCAPE);
	PhoneSession *session = phone.session();
	const bool loaded = session && session->loadMap(file);
	if (session) {
		session->setAutoReconnect(true);
		session->setPolling(true);
		session->setIntervalMs(100);
		session->connectTcp(QStringLiteral("127.0.0.1"), proxy.stand->port, QString());
	}
	const int row = modelRow(session, QStringLiteral("UPTIME"));
	const bool up = waitForState(session, PhoneSession::Connected)
			&& QTest::qWaitFor([&] { return row >= 0 && session->registers()->rows()[row].valid; }, 4000);
	ChartItem *chart = showChart(phone);
	const bool plotted = up && session->setPlot(row, true);
	const int id = row >= 0 ? int(regKey(session->registers()->rows()[row].def)) : -1;
	if (chart) chart->setWindowSeconds(10);
	QTest::qWait(2000);
	proxy.run([](BunchingProxy *stand) { stand->drop(); });
	(void) QTest::qWaitFor([&] { return session->state() != PhoneSession::Connected; }, 3000);
	const bool back = QTest::qWaitFor([&] { return session->state() == PhoneSession::Connected; }, 5000);
	QTest::qWait(4000);
	if (chart) chart->setLive(false);
	chartFrame(phone, chart, 3);

	/* the drop: the widest step between two samples */
	const ChartData::Series *s = chart ? chart->series(id) : nullptr;
	qsizetype after = -1;
	double widest = 0;
	for (qsizetype i = 1; s && i < s->times.size(); ++i)
		if (s->times[i] - s->times[i - 1] > widest) {
			widest = s->times[i] - s->times[i - 1];
			after = i;
		}
	bool marked = false;
	for (const ChartData::Bin &bin : chart ? chart->bins(id) : QVector<ChartData::Bin>())
		marked = marked || (bin.gap && after >= 0 && bin.firstSample == s->dropped + after);
	int across = -1, drawn = 0;
	QString gapText;
	if (s && after > 0 && chart) {
		const QImage image = phone.grab();
		const qreal dpr = image.devicePixelRatio();
		const QRectF plot = plotInPicture(chart, image);
		const auto xOf = [&](double t) {
			return (chart->mapToScene(QPointF(chart->plotRect().left(), 0)).x()
						   + (t - chart->viewStart()) / (chart->viewEnd() - chart->viewStart()) * chart->plotRect().width()) * dpr;
		};
		const double x0 = xOf(s->times[after - 1]) + 4 * dpr, x1 = xOf(s->times[after]) - 4 * dpr;
		if (x1 > x0) across = colourIn(image, QRectF(x0, plot.top(), x1 - x0, plot.height()), chart->lineColour(id)).pixels;
		drawn = colourIn(image, plot, chart->lineColour(id)).pixels;
		gapText = QStringLiteral("%1 s, %2 px").arg(widest, 0, 'f', 2).arg((x1 - x0) / dpr, 0, 'f', 0);
	}
	check(loaded && plotted && back && widest > 0.4 && marked && across == 0 && drawn > 50,
			QStringLiteral("phone, chart: a lost link breaks the polled line: the first sample after it begins a new piece "
					"(its bin a gap: %1), none of the line's colour between the samples around the drop (%2 pixels; the "
					"drop %3; %4 pixels of it in the plot)").arg(marked).arg(across).arg(gapText).arg(drawn));

	/* after the reconnect: the samples' values against a straight line through them (least squares) */
	double worst = -1;
	int count = 0, risers = 0;
	if (s && after > 0) {
		double st = 0, sv = 0, stt = 0, stv = 0;
		const qsizetype first = after + 2; /* the link's first polls apart */
		const double t0 = first < s->times.size() ? s->times[first] : 0; /* times near 0: the sums keep their digits */
		for (qsizetype i = first; i < s->times.size(); ++i, ++count) {
			const double t = s->times[i] - t0;
			st += t;
			sv += s->values[i];
			stt += t * t;
			stv += t * s->values[i];
		}
		const double slope = count > 2 ? (count * stv - st * sv) / (count * stt - st * st) : 0;
		const double offset = count > 0 ? (sv - slope * st) / count : 0;
		for (qsizetype i = first; slope > 0 && i < s->times.size(); ++i) {
			worst = std::max(worst, std::fabs(s->values[i] - (offset + slope * (s->times[i] - t0))) / slope);
			/* a stair's riser: two samples a moment apart, their values far apart on the slope */
			if (i > first && s->times[i] - s->times[i - 1] < 0.005 && (s->values[i] - s->values[i - 1]) / slope > 0.03)
				++risers;
		}
	}
	check(count >= 15 && worst >= 0 && worst <= 0.045 && risers == 0,
			QStringLiteral("phone, chart: after a reconnect through a link that hands the answers over in bunches (every "
					"%1 ms), the polled samples keep their times: each within %2 ms of the slope (at most 45), no stair's "
					"riser (%3: two samples within 5 ms whose values lie over 30 ms apart; %4 samples)")
					.arg(BunchingProxy::BUNCH_MS).arg(worst * 1000, 0, 'f', 1).arg(risers).arg(count));
	if (session) {
		session->disconnectLink();
		session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
}

/* ---- part B of the design pass: the Log's levels, the Monitor's kinds and sheet, motion and the buzz */

/* the visible items named `name` under `root`, in their order */
QList<QQuickItem *> visibleNamed(QQuickItem *root, const QString &name) {
	QList<QQuickItem *> found;
	forEachItem(root, [&](QQuickItem *item) {
		if (item->objectName() == name && item->isVisible()) found << item;
	});
	return found;
}

/* The Log as the desktop's: a line of each level, each with its level's icon (info, warn, error: three shapes) in its
 * colour (the accent, amber, red) and its text in the desktop's colour (the text colour, amber, red); the times in the
 * fixed-pitch family; a filter chip per level with its count. Info's chip off: its lines go (the list the warnings and
 * errors), the chip struck through, the choice kept (phone/logLevels) and back in a new window; Copy then puts the
 * lines shown with their levels (WARN, ERROR); every level off: "No line of the levels chosen" and Show all levels */
/* the Chart's gesture line upright until a finger has used the plot: shown at first; a drag on the plot takes it away
 * (the plot taller by its row) and it stays away in a new window; a double tap alone does it too */
void checkChartHintOnce() {
	const QString key = QStringLiteral("phone/chartHintSeen");
	QSettings().remove(key);
	bool first = false, gone = false, taller = false, kept = false, byTap = false;
	double before = 0, after = 0;
	{
		Phone phone(PORTRAIT);
		ChartItem *chart = chartWithFedLines(phone, 2);
		PhoneSession *session = phone.session();
		const QQuickItem *hint = phone.item("chartHint");
		QQuickItem *area = phone.item("chartArea");
		first = hint && hint->isVisible() && session && !session->chartHintSeen();
		before = area ? area->height() : 0;
		if (area) dragBy(phone, area, 120);
		chartFrame(phone, chart);
		phone.settle();
		after = area ? area->height() : 0;
		gone = hint && !hint->isVisible() && session && session->chartHintSeen();
		taller = after > before + 0.5;
	}
	{
		Phone again(PORTRAIT);
		chartWithFedLines(again, 1);
		const QQuickItem *hint = again.item("chartHint");
		kept = hint && !hint->isVisible();
	}
	QSettings().remove(key);
	{
		Phone tapped(PORTRAIT);
		chartWithFedLines(tapped, 1);
		if (QQuickItem *area = tapped.item("chartArea")) doubleTap(tapped, area);
		const QQuickItem *hint = tapped.item("chartHint");
		byTap = tapped.session() && tapped.session()->chartHintSeen() && hint && !hint->isVisible();
	}
	QSettings().remove(key);
	check(first && gone && taller && kept && byTap,
			QStringLiteral("phone, chart: the gesture line shows upright until a finger has used the plot: shown at first "
					"(%1), gone after a drag (%2; the plot %3 -> %4 high), still gone in a new window (%5), a double tap "
					"alone takes it away too (%6)")
					.arg(first).arg(gone).arg(before).arg(after).arg(kept).arg(byTap));
}

/* the Log's bar: the levels' chips and Copy and Clear on one row when they fit (always across); when not (upright in
 * Arabic), the three chips on a row of their own and Copy and Clear under them at its end (one flow left "Errors"
 * alone on a second row upright), English and Arabic */
void checkLogBar() {
	QStringList seen;
	bool ok = true;
	for (const char *code : { "en", "ar" }) {
		language::apply(*qApp, QLatin1String(code));
		for (QSize size : { PORTRAIT, LANDSCAPE }) {
			Phone phone(size);
			if (QObject *tabs = phone.object("tabBar")) tabs->setProperty("currentIndex", 3);
			phone.settle();
			QRectF chip[3];
			bool shown = true;
			for (int i = 0; i < 3; ++i) {
				const QQuickItem *item = phone.item(QStringLiteral("logLevel%1").arg(i).toLatin1().constData());
				shown = shown && item && item->isVisible();
				chip[i] = item ? sceneRect(item) : QRectF();
			}
			const QQuickItem *actions = phone.item("logActions"), *bar = phone.item("logBar");
			const QRectF a = actions ? sceneRect(actions) : QRectF(), b = bar ? sceneRect(bar) : QRectF();
			const bool chipsOneRow = std::fabs(chip[0].top() - chip[1].top()) <= 0.5 && std::fabs(chip[0].top() - chip[2].top()) <= 0.5;
			/* the end edge: the one the chips do not start from */
			const bool rtl = chip[0].left() > chip[2].left();
			const bool atEnd = rtl ? std::fabs(a.left() - b.left()) <= 1 : std::fabs(a.right() - b.right()) <= 1;
			const bool oneRow = bar && bar->property("oneRow").toBool();
			const bool rows = oneRow ? std::fabs(a.top() - chip[0].top()) <= 8 : a.top() >= chip[0].bottom() - 0.5;
			const bool fine = shown && actions && bar && chipsOneRow && atEnd && rows && (oneRow || size == PORTRAIT);
			seen << QStringLiteral("%1 %2: %11, chips at %3, %4, %5; Copy and Clear at %6 (%7 .. %8 of %9 .. %10)")
							.arg(QLatin1String(code), sizeText(size)).arg(chip[0].top()).arg(chip[1].top()).arg(chip[2].top())
							.arg(a.top()).arg(a.left()).arg(a.right()).arg(b.left()).arg(b.right())
							.arg(oneRow ? QStringLiteral("one row") : QStringLiteral("two rows"));
			ok = ok && fine;
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(ok, QStringLiteral("phone, Log: the three level chips on one row, Copy and Clear beside them when they fit "
			"(always across), else on the row under them at its end, English and Arabic (%1)").arg(seen.join(QStringLiteral("; "))));
}

void checkLogLevels() {
	QSettings().remove(QStringLiteral("phone/logLevels"));
	QStringList bad;
	QString copied;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		LogModel *log = session ? session->log() : nullptr;
		if (log) {
			log->clear();
			log->add(LogModel::Info, QStringLiteral("connected: 127.0.0.1:1210"));
			log->add(LogModel::Warning, QStringLiteral("the map is for device 0x1002, this is 0x1001"));
			log->add(LogModel::Error, QStringLiteral("connection lost: closed by 127.0.0.1:1210"));
			log->add(LogModel::Info, QStringLiteral("disconnected"));
		}
		phone.tap(phone.item("tabLog"));
		QQuickItem *list = phone.item("logList");
		/* in the list's order (top to bottom), not the delegates' */
		const auto byTop = [](QList<QQuickItem *> items) {
			std::sort(items.begin(), items.end(), [](QQuickItem *a, QQuickItem *b) { return sceneRect(a).top() < sceneRect(b).top(); });
			return items;
		};
		const QList<QQuickItem *> icons = byTop(visibleNamed(list, QStringLiteral("logIcon")));
		const QList<QQuickItem *> texts = byTop(visibleNamed(list, QStringLiteral("logText")));
		const QList<QQuickItem *> times = byTop(visibleNamed(list, QStringLiteral("logTime")));
		const char *kinds[] = { "info", "warn", "error", "info" };
		const QColor tones[] = { themeColor(&ThemeColors::accent), themeColor(&ThemeColors::warn), themeColor(&ThemeColors::bad),
			themeColor(&ThemeColors::accent) };
		const QColor textTones[] = { themeColor(&ThemeColors::text), themeColor(&ThemeColors::warn), themeColor(&ThemeColors::bad),
			themeColor(&ThemeColors::text) };
		if (icons.size() != 4 || texts.size() != 4 || times.size() != 4) bad << QStringLiteral("%1 icons, %2 texts, %3 times")
					.arg(icons.size()).arg(texts.size()).arg(times.size());
		for (int i = 0; i < 4 && i < icons.size() && i < texts.size(); ++i)
			if (icons[i]->property("kind").toString() != QLatin1String(kinds[i])
					|| !near(icons[i]->property("color").value<QColor>(), tones[i], 2)
					|| !near(texts[i]->property("color").value<QColor>(), textTones[i], 2))
				bad << QStringLiteral("line %1: icon %2 in %3, text in %4").arg(i).arg(icons[i]->property("kind").toString())
						.arg(icons[i]->property("color").value<QColor>().name(), texts[i]->property("color").value<QColor>().name());
		/* the time beside the text, not over it, and in the fixed-pitch family */
		if (!times.isEmpty() && !texts.isEmpty()) {
			const QFontInfo info(times.first()->property("font").value<QFont>());
			if (!info.fixedPitch()) bad << QStringLiteral("the time in %1, not fixed pitch").arg(info.family());
			if (sceneRect(times.first()).right() > sceneRect(texts.first()).left() + 0.5
					|| std::fabs(sceneRect(times.first()).center().y() - sceneRect(texts.first()).top()
							- sceneRect(texts.first()).height() / 2) > sceneRect(texts.first()).height())
				bad << QStringLiteral("the time not beside the text");
		}
		QQuickItem *info = phone.item("logLevel0"), *warn = phone.item("logLevel1"), *error = phone.item("logLevel2");
		const auto countOf = [](QQuickItem *chip) { return chip ? chip->property("count").toInt() : -1; };
		if (!info || !warn || !error || countOf(info) != 2 || countOf(warn) != 1 || countOf(error) != 1
				|| !info->property("checked").toBool() || sceneRect(info).height() < 47.5)
			bad << QStringLiteral("the chips: %1 %2 %3").arg(countOf(info)).arg(countOf(warn)).arg(countOf(error));
		phone.tap(info);
		const int shown = list ? list->property("count").toInt() : -1;
		const QQuickItem *name = within(info, QStringLiteral("filterChipName"));
		if (shown != 2 || info->property("checked").toBool() || !name || !name->property("font").value<QFont>().strikeOut())
			bad << QStringLiteral("Info off: %1 lines shown").arg(shown);
		if (QGuiApplication::clipboard()) QGuiApplication::clipboard()->clear();
		phone.tap(phone.item("logCopy"));
		copied = QGuiApplication::clipboard() ? QGuiApplication::clipboard()->text() : QString();
		if (copied.count(QLatin1Char('\n')) != 1 || !copied.contains(QLatin1String("  WARN   the map is for"))
				|| !copied.contains(QLatin1String("  ERROR  connection lost")))
			bad << QStringLiteral("Copy: \"%1\"").arg(copied);
		if (QSettings().value(QStringLiteral("phone/logLevels")).toString() != QLatin1String("1,2"))
			bad << QStringLiteral("not saved");
		phone.tap(warn);
		phone.tap(error);
		const QQuickItem *filtered = phone.item("logFilteredState");
		if (!filtered || !filtered->isVisible() || list->property("count").toInt() != 0)
			bad << QStringLiteral("every level off: no word of it");
		phone.tap(phone.item("logFilteredButton"));
		if (list->property("count").toInt() != 4) bad << QStringLiteral("Show all levels: %1 lines").arg(list->property("count").toInt());
		phone.tap(info);
	}
	{
		/* the choice back in a new window */
		Phone phone(PORTRAIT);
		phone.tap(phone.item("tabLog"));
		const QQuickItem *info = phone.item("logLevel0"), *warn = phone.item("logLevel1");
		if (!info || info->property("checked").toBool() || !warn || !warn->property("checked").toBool())
			bad << QStringLiteral("the choice not back in a new window");
	}
	QSettings().remove(QStringLiteral("phone/logLevels"));
	check(bad.isEmpty(), QStringLiteral("phone, Log: each line its level's icon and colour, the time in the fixed-pitch "
			"family beside the text; a chip per level with its count, Info off hides its lines and is kept, Copy the lines "
			"shown with their levels, every level off says so and Show all levels %1").arg(bad.join(QStringLiteral(" | "))));
}

/* The Monitor's frames labelled by their function, coloured by its kind (READ asked in the accent, READ_RESP in
 * green) on its soft tone; TX and RX filter chips with their counts: TX off leaves the received frames only, RX off too
 * says so; kept in phone/monitorSides */
void checkMonitorKinds() {
	QSettings().remove(QStringLiteral("phone/monitorSides"));
	QStringList bad;
	Phone phone(LANDSCAPE);
	PhoneSession *session = connectFake(phone);
	phone.tap(phone.item("tabMonitor"));
	FrameLog *frames = session ? session->frames() : nullptr;
	(void) QTest::qWaitFor([&] { return frames && frames->sentCount() >= 6 && frames->receivedCount() >= 6; }, 4000);
	phone.tap(phone.item("monitorPause"));
	phone.settle(300);
	QQuickItem *list = phone.item("monitorList");
	const QList<QQuickItem *> types = visibleNamed(list, QStringLiteral("frameType"));
	QSet<QString> named;
	for (QQuickItem *type : types) {
		const QString text = type->property("text").toString();
		named << text;
		const QColor colour = type->property("color").value<QColor>();
		const QColor want = text == QLatin1String("READ") ? themeColor(&ThemeColors::accent)
				: text == QLatin1String("READ_RESP") ? themeColor(&ThemeColors::good) : QColor();
		if (!near(colour, want, 2)) bad << QStringLiteral("%1 in %2").arg(text, colour.name());
	}
	if (!named.contains(QStringLiteral("READ")) || !named.contains(QStringLiteral("READ_RESP")))
		bad << QStringLiteral("labels: %1").arg(QStringList(named.begin(), named.end()).join(QLatin1Char(',')));
	/* a long frame's bytes wrap before the chevron, never under it */
	for (QQuickItem *row : visibleNamed(list, QStringLiteral("frameRow"))) {
		const QQuickItem *bytes = within(row, QStringLiteral("frameBytes")), *chevron = within(row, QStringLiteral("frameChevron"));
		if (bytes && chevron && chevron->isVisible() && sceneRect(bytes).right() > sceneRect(chevron).left() + 0.5)
			bad << QStringLiteral("bytes to %1 under the chevron at %2").arg(sceneRect(bytes).right()).arg(sceneRect(chevron).left());
	}
	QQuickItem *tx = phone.item("monitorTx"), *rx = phone.item("monitorRx");
	const int sent = frames ? frames->sentCount() : 0, received = frames ? frames->receivedCount() : 0;
	if (!tx || !rx || tx->property("count").toInt() != sent || rx->property("count").toInt() != received || sent == 0)
		bad << QStringLiteral("the chips' counts (%1, %2)").arg(sent).arg(received);
	phone.tap(tx);
	phone.settle(200);
	bool onlyReceived = list && list->property("count").toInt() == received;
	for (QQuickItem *direction : visibleNamed(list, QStringLiteral("frameDirection")))
		onlyReceived = onlyReceived && direction->property("text").toString() == QLatin1String("RX");
	if (!onlyReceived) bad << QStringLiteral("TX off: %1 rows (want %2)").arg(list ? list->property("count").toInt() : -1).arg(received);
	if (QSettings().value(QStringLiteral("phone/monitorSides")).toString() != QLatin1String("1,2")) bad << QStringLiteral("TX off not saved");
	phone.tap(rx);
	const QString empty = phone.text("monitorEmpty");
	if (empty != QLatin1String("TX and RX both off: turn one on to see its frames."))
		bad << QStringLiteral("both off: \"%1\"").arg(empty);
	phone.tap(tx);
	phone.tap(rx);
	if (session) session->disconnectLink();
	/* the counts run on: a count of six digits leaves both chips where they were (the owner saw them move) */
	if (tx && rx) {
		const qreal txWidth = tx->width(), rxLeft = sceneRect(rx).left();
		tx->setProperty("count", 123456);
		phone.settle(100);
		if (!qFuzzyCompare(tx->width(), txWidth) || qAbs(sceneRect(rx).left() - rxLeft) > 0.5)
			bad << QStringLiteral("a six-digit count moved the chips (TX %1 -> %2 wide, RX at %3 -> %4)")
					.arg(txWidth).arg(tx->width()).arg(rxLeft).arg(sceneRect(rx).left());
	}
	QSettings().remove(QStringLiteral("phone/monitorSides"));
	check(bad.isEmpty(), QStringLiteral("phone, Monitor: each frame's function a label in its kind's colour (%1), the bytes "
			"clear of the chevron, TX and RX chips with their counts filter the frames and are kept and stay still as the "
			"counts grow, both off it says so %2")
			.arg(QStringList(named.begin(), named.end()).join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* A frame tapped: its sheet slides up with the frame field by field as the desktop's Dump spells it: the eight fields
 * in the wire's order, FUNCTION READ_RESP, OFFSET naming the map's register, CRC OK, the Dump's words under each; back
 * closes it. FrameLog.decode against built frames: an ERROR_RESP's code named, a request's CRC computed, a frame with a
 * wrong CRC not spelled out */
void checkFrameSheet() {
	QStringList bad;
	Phone phone(LANDSCAPE);
	PhoneSession *session = connectFake(phone);
	phone.tap(phone.item("tabMonitor"));
	FrameLog *frames = session ? session->frames() : nullptr;
	(void) QTest::qWaitFor([&] { return frames && frames->receivedCount() >= 4; }, 4000);
	phone.tap(phone.item("monitorPause"));
	phone.settle(300);
	QQuickItem *answer = nullptr;
	for (QQuickItem *row : visibleNamed(phone.item("monitorList"), QStringLiteral("frameRow"))) {
		const QQuickItem *type = within(row, QStringLiteral("frameType"));
		if (type && type->property("text").toString() == QLatin1String("READ_RESP") && sceneRect(row).bottom() < phone.window->height())
			answer = row;
	}
	phone.tap(answer);
	(void) QTest::qWaitFor([&] { return phone.object("frameSheet") && phone.object("frameSheet")->property("opened").toBool(); }, 3000);
	QQuickItem *sheet = phone.item("frameSheetFlick");
	QStringList names, meanings;
	int words = 0;
	for (QQuickItem *field : visibleNamed(sheet, QStringLiteral("frameField"))) {
		const QQuickItem *name = within(field, QStringLiteral("frameFieldName"));
		const QQuickItem *meaning = within(field, QStringLiteral("frameFieldMeaning"));
		const QQuickItem *said = within(field, QStringLiteral("frameFieldWords"));
		names << (name ? name->property("text").toString() : QString());
		meanings << (meaning ? meaning->property("text").toString() : QString());
		words += said && !said->property("text").toString().isEmpty();
	}
	const QString want = QStringLiteral("START,SLAVE,FUNCTION,OFFSET,COUNT,DATA,CRC,END");
	if (names.join(QLatin1Char(',')) != want || words != 8 || meanings.value(2) != QLatin1String("READ_RESP")
			|| !meanings.value(3).contains(QStringLiteral(" · ")) || meanings.value(6) != QLatin1String("OK")
			|| phone.text("frameSheetType") != QLatin1String("READ_RESP"))
		bad << QStringLiteral("fields %1, meanings %2, %3 words").arg(names.join(QLatin1Char(',')), meanings.join(QLatin1Char('|'))).arg(words);
	const bool closed = pressBack(phone) && QTest::qWaitFor([&] { return !phone.object("frameSheet")->property("visible").toBool(); }, 3000);
	if (!closed) bad << QStringLiteral("back did not close it");
	/* the decoder alone */
	const auto rowsOf = [&](const QByteArray &raw, const char *direction) {
		return frames ? frames->decode(evre::hex(raw), QLatin1String(direction)) : QVariantList();
	};
	const QVariantList error = rowsOf(evre::build(1, evre::ERROR_RESP, 0xD0F0, 1, QByteArray(1, char(4))), "RX");
	const QString errorText = error.size() == 8 ? error[5].toMap().value(QStringLiteral("meaning")).toString() : QString();
	if (errorText != QLatin1String("ERROR 4 offset out of range")) bad << QStringLiteral("ERROR_RESP: \"%1\"").arg(errorText);
	const QVariantList request = rowsOf(evre::build(1, evre::READ, 0xD000, 4), "TX");
	const QString crcWords = request.size() == 8 ? request[6].toMap().value(QStringLiteral("words")).toString() : QString();
	const QString offset = request.size() == 8 ? request[3].toMap().value(QStringLiteral("meaning")).toString() : QString();
	if (!crcWords.endsWith(QLatin1String("the Studio computed it")) || offset != QStringLiteral("0xD000 · UPTIME"))
		bad << QStringLiteral("READ: \"%1\", \"%2\"").arg(offset, crcWords);
	QByteArray broken = evre::build(1, evre::READ, 0xD000, 4);
	broken[broken.size() - 2] = char(broken.at(broken.size() - 2) ^ 0x55);
	if (!rowsOf(broken, "TX").isEmpty()) bad << QStringLiteral("a wrong CRC spelled out");
	if (session) session->disconnectLink();
	check(bad.isEmpty(), QStringLiteral("phone, Monitor: a tap on a frame opens its sheet, the frame field by field as the "
			"Dump spells it (%1), back closes it; an error answer's code, a request's CRC and its register named, a wrong "
			"CRC not spelled out %2").arg(names.join(QLatin1Char(' ')), bad.join(QStringLiteral(" | "))));
}

/* Motion: a tab's screen comes in with a short fade and slide (under way a moment after the tap, done after); the
 * register sheet slides up. Android's animations removed (the animator scale 0): the session's motion off, the screen
 * there at once, the sheet open at once */
void checkMotion() {
	QStringList seen;
	bool ok = true;
	FakeSystem system;
	for (double scale : { 1.0, 0.0 }) {
		system.scale = scale;
		PhoneSession::setSystemBridgeForTests(&system);
		{
			Phone phone(PORTRAIT);
			PhoneSession *session = phone.session();
			QObject *tabs = phone.object("tabBar");
			QObject *motion = phone.object("tabMotion");
			const QQuickItem *log = phone.item("screenLog");
			if (tabs) tabs->setProperty("currentIndex", 3);
			QTest::qWait(40);
			const bool running = motion && motion->property("running").toBool();
			const double opacity = log ? log->opacity() : -1;
			phone.settle(500);
			const bool done = log && log->opacity() == 1 && motion && !motion->property("running").toBool()
					&& phone.object("screens")->property("shift").toDouble() == 0;
			if (tabs) tabs->setProperty("currentIndex", 0);
			phone.settle(500);
			/* the register sheet: under way, or open at once */
			QObject *sheet = phone.object("registerSheet");
			if (sheet) QMetaObject::invokeMethod(sheet, "openFor", Q_ARG(QVariant, 0));
			QTest::qWait(40);
			const double position = sheet ? sheet->property("position").toDouble() : -1;
			phone.settle(600);
			if (sheet) QMetaObject::invokeMethod(sheet, "close");
			phone.settle(600);
			const bool on = scale > 0;
			const bool right = session && session->motion() == on && done
					&& (on ? running && opacity < 0.99 && position < 0.99 : !running && opacity == 1 && position > 0.99);
			ok = ok && right;
			seen << QStringLiteral("scale %1: motion %2, the tab's motion %3 (opacity %4 at 40 ms), the sheet at %5 at 40 ms")
							.arg(scale).arg(session && session->motion()).arg(running).arg(opacity, 0, 'f', 2).arg(position, 0, 'f', 2);
		}
		PhoneSession::setSystemBridgeForTests(nullptr);
	}
	check(ok, QStringLiteral("phone, motion: a tab's screen fades and slides in, the sheet slides up; with Android's "
			"animations removed both are there at once (%1)").arg(seen.join(QStringLiteral("; "))));
}

/* the buzz (Android's haptic feedback): once when the link comes up, once when the device takes a write; none for a
 * write the app did not send (writes off) */
void checkHaptics() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	int afterConnect = -1, afterWrite = -1, afterRefused = -1;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		afterConnect = system.buzzes;
		const int row = modelRow(session, QStringLiteral("FAN_SPEED"));
		bool answered = false;
		QMetaObject::Connection watch;
		if (session) {
			watch = QObject::connect(session, &PhoneSession::writeAnswered, session, [&](int, bool good, const QString &) {
				answered = answered || good;
			});
			session->setWritesEnabled(true);
			session->write(row, QStringLiteral("37"));
		}
		(void) QTest::qWaitFor([&] { return answered; }, 3000);
		afterWrite = system.buzzes;
		if (session) {
			session->setWritesEnabled(false);
			session->write(row, QStringLiteral("38"));
		}
		phone.settle(300);
		afterRefused = system.buzzes;
		QObject::disconnect(watch);
		if (session) session->disconnectLink();
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
	check(afterConnect == 1 && afterWrite == 2 && afterRefused == 2,
			QStringLiteral("phone, haptics: a short buzz when the link comes up (%1) and when the device takes a write (%2), "
					"none for a write not sent (%3)").arg(afterConnect).arg(afterWrite).arg(afterRefused));
}

/* part B's pictures for the eye (not checks): <prefix>_<en|ar>_<dark|light>_<name>.png. At the owner's phone across
 * (760 x 384): registers760 (the rail, one-line rows), sheet760 (FAN_SPEED's sheet in two columns), chart760_two (two
 * registers, live, the whole window), chart760_bars (the bars back), chart760_window (the
 * window's menu), chart760_ysheet, chart760_six (six lines), chart760_cursors, chart760_gap (a lost link: the break, then
 * the slope after the reconnect), monitor760, monitor760_rx (TX off), frame760 (a READ_RESP's sheet); upright:
 * chart_portrait, log_levels, log_filtered (Info off), frame_portrait (a READ's sheet). EVRE_PHONE_ONLY=partb saves
 * only these */
void savePartBPictures(const QString &prefix) {
	const QSize phoneAcross(760, 384);
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const QString name = QStringLiteral("%1_%2_%3_").arg(prefix, code, dark ? "dark" : "light");
			{
				Phone phone(phoneAcross);
				PhoneSession *session = connectFake(phone);
				if (session) session->setWritesEnabled(true);
				QTest::qWait(1500);
				phone.grab().save(name + QStringLiteral("registers760.png"));
				openSheet(phone, QStringLiteral("FAN_SPEED"));
				phone.settle(500);
				phone.grab().save(name + QStringLiteral("sheet760.png"));
				closeSheet(phone);
				ChartItem *chart = showChart(phone);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(6000);
				phone.grab().save(name + QStringLiteral("chart760_two.png"));
				phone.tap(phone.item("barsButton"));
				phone.settle(400);
				phone.grab().save(name + QStringLiteral("chart760_bars.png"));
				phone.tap(phone.item("barsButton"));
				phone.tap(phone.item("windowButton"));
				phone.settle(400);
				phone.grab().save(name + QStringLiteral("chart760_window.png"));
				if (QObject *menu = phone.object("windowMenu")) QMetaObject::invokeMethod(menu, "close");
				phone.settle(400);
				phone.tap(phone.item("yButton"));
				phone.settle(500);
				phone.grab().save(name + QStringLiteral("chart760_ysheet.png"));
				if (QObject *sheet = phone.object("ySheet")) QMetaObject::invokeMethod(sheet, "close");
				phone.settle(400);
				for (const char *reg : { "SUPPLY_I", "PRESSURE", "SETPOINT", "MOTOR_SPEED" }) {
					const int more = modelRow(session, QLatin1String(reg));
					if (session && more >= 0) session->setPlot(more, true);
				}
				QTest::qWait(4000);
				phone.grab().save(name + QStringLiteral("chart760_six.png"));
				phone.tap(phone.item("cursorsButton"));
				phone.settle(800);
				phone.grab().save(name + QStringLiteral("chart760_cursors.png"));
				phone.tap(phone.item("cursorsButton"));
				phone.tap(phone.item("tabMonitor"));
				QTest::qWait(1500);
				phone.tap(phone.item("monitorPause"));
				phone.settle(400);
				phone.grab().save(name + QStringLiteral("monitor760.png"));
				phone.tap(phone.item("monitorTx"));
				phone.settle(400);
				phone.grab().save(name + QStringLiteral("monitor760_rx.png"));
				QQuickItem *answer = nullptr;
				for (QQuickItem *row : visibleNamed(phone.item("monitorList"), QStringLiteral("frameRow")))
					if (!answer && sceneRect(row).top() > 60) answer = row;
				phone.tap(answer);
				phone.settle(700);
				phone.grab().save(name + QStringLiteral("frame760.png"));
				pressBack(phone);
				phone.tap(phone.item("monitorTx"));
				if (session) session->disconnectLink();
			}
			{
				/* the lost link and the reconnect through the bunching proxy */
				OnThread<BunchingProxy> proxy;
				QTemporaryDir dir;
				Phone phone(phoneAcross);
				PhoneSession *session = phone.session();
				if (session) {
					session->loadMap(uptimeMap(dir));
					session->setAutoReconnect(true);
					session->setPolling(true);
					session->setIntervalMs(100);
					session->connectTcp(QStringLiteral("127.0.0.1"), proxy.stand->port, QString());
				}
				const int row = modelRow(session, QStringLiteral("UPTIME"));
				(void) QTest::qWaitFor([&] { return session && row >= 0 && session->registers()->rows()[row].valid; }, 4000);
				ChartItem *chart = showChart(phone);
				if (session && row >= 0) session->setPlot(row, true);
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(3000);
				proxy.run([](BunchingProxy *stand) { stand->drop(); });
				(void) QTest::qWaitFor([&] { return session->state() != PhoneSession::Connected; }, 3000);
				(void) QTest::qWaitFor([&] { return session->state() == PhoneSession::Connected; }, 5000);
				QTest::qWait(4000);
				phone.grab().save(name + QStringLiteral("chart760_gap.png"));
				if (session) {
					session->disconnectLink();
					session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
				}
			}
			{
				Phone phone(PORTRAIT);
				PhoneSession *session = connectFake(phone);
				ChartItem *chart = showChart(phone);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(5000);
				phone.grab().save(name + QStringLiteral("chart_portrait.png"));
				phone.tap(phone.item("tabMonitor"));
				QTest::qWait(1200);
				phone.tap(phone.item("monitorPause"));
				phone.settle(400);
				QQuickItem *request = nullptr;
				for (QQuickItem *row : visibleNamed(phone.item("monitorList"), QStringLiteral("frameRow"))) {
					const QQuickItem *type = within(row, QStringLiteral("frameType"));
					if (!request && type && type->property("text").toString() == QLatin1String("READ") && sceneRect(row).top() > 120
							&& sceneRect(row).bottom() < phone.window->height() - 80)
						request = row;
				}
				phone.tap(request);
				phone.settle(700);
				phone.grab().save(name + QStringLiteral("frame_portrait.png"));
				pressBack(phone);
				if (LogModel *log = session ? session->log() : nullptr) {
					log->add(LogModel::Warning, QStringLiteral("the map is for device 0x1002, this is 0x1001"));
					log->add(LogModel::Error, QStringLiteral("write refused: NOWHERE = 1 (01 at 0xD0F0): offset out of range"));
					log->add(LogModel::Info, QStringLiteral("written: FAN_SPEED = 42"));
				}
				phone.tap(phone.item("tabLog"));
				phone.settle(500);
				phone.grab().save(name + QStringLiteral("log_levels.png"));
				phone.tap(phone.item("logLevel0"));
				phone.settle(400);
				phone.grab().save(name + QStringLiteral("log_filtered.png"));
				phone.tap(phone.item("logLevel0"));
				if (session) session->disconnectLink();
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	QSettings().remove(QStringLiteral("phone/logLevels"));
	QSettings().remove(QStringLiteral("phone/monitorSides"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* ---- the coordinator's review of part A's pictures: landscape's height, the sheet across, numbers with units */

/* Across, every tab: the bottom tab bar and the header give way to a rail at the start edge (the right in Arabic): the
 * link's state, the four tabs (each 48 dp or more, the chosen one marked), Record and Settings; the screens beside it from
 * the window's top. At 760 x 384, connected, the Registers screen shows 5 rows or more whole (4 before the rail, 7 with
 * the groups' 20 dp headers before they became 48 dp fold buttons, part D), each one line
 * and at least 42 high; a tap on the rail's Log shows the Log, its link opens the drawer */
void checkLandscapeRail() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		Phone phone(QSize(760, 384));
		PhoneSession *session = connectFake(phone);
		phone.settle(600);
		const bool rtl = code == QLatin1String("ar");
		const QQuickItem *rail = phone.item("navRail"), *header = phone.item("header"), *tabs = phone.item("tabBar");
		const QQuickItem *screens = phone.item("screens");
		const QRectF railAt = sceneRect(rail), screensAt = sceneRect(screens);
		if (!rail || !rail->isVisible() || (header && header->isVisible()) || (tabs && tabs->isVisible()))
			bad << code + QStringLiteral(": the rail hidden, or the header or the tab bar shown");
		if (rtl ? std::fabs(railAt.right() - 760) > 0.5 : std::fabs(railAt.left()) > 0.5)
			bad << code + QStringLiteral(": the rail not at the start edge (%1..%2)").arg(railAt.left()).arg(railAt.right());
		if (screensAt.intersected(railAt).width() > 0.5 || std::fabs(screensAt.top()) > 0.5 || screensAt.height() < 383.5)
			bad << code + QStringLiteral(": the screens %1,%2 %3x%4").arg(screensAt.left()).arg(screensAt.top())
					.arg(screensAt.width()).arg(screensAt.height());
		for (const char *name : { "linkPill", "tabRegisters", "tabChart", "tabMonitor", "tabLog", "recordButton", "settingsButton" }) {
			const QQuickItem *item = phone.item(name);
			const QRectF r = sceneRect(item);
			if (!item || !item->isVisible() || r.width() < 47.5 || r.height() < 47.5 || !railAt.adjusted(-0.5, -0.5, 0.5, 0.5).contains(r))
				bad << QStringLiteral("%1: %2 %3x%4 at %5,%6").arg(code, QLatin1String(name)).arg(r.width()).arg(r.height())
						.arg(r.left()).arg(r.top());
		}
		/* the Registers' rows whole in view */
		QQuickItem *list = phone.item("registerList");
		const QRectF view = sceneRect(list);
		int whole = 0;
		double lowest = 1e9;
		forEachItem(list, [&](QQuickItem *item) {
			if (!item->objectName().startsWith(QLatin1String("row_")) || !item->isVisible()) return;
			const QRectF r = sceneRect(item);
			if (r.top() < view.top() - 0.5 || r.bottom() > view.bottom() + 0.5) return;
			++whole;
			lowest = std::min(lowest, r.height());
			const QQuickItem *second = within(item, QStringLiteral("rowSecond"));
			if (second && second->isVisible()) bad << code + QStringLiteral(": a second line across");
		});
		if (whole < 5 || lowest < 41.5) bad << QStringLiteral("%1: %2 rows whole, the lowest %3").arg(code).arg(whole).arg(lowest);
		/* STATUS's decoded text on its one line */
		const QQuickItem *inline_ = within(regRow(phone, QStringLiteral("STATUS")), QStringLiteral("regDecodedInline"));
		if (!inline_ || !inline_->isVisible() || inline_->property("text").toString().isEmpty())
			bad << code + QStringLiteral(": STATUS's decoded text not on its line");
		const QString linkText = phone.text("railLinkText");
		phone.tap(phone.item("tabLog"));
		QObject *bar = phone.object("tabBar");
		if (!bar || bar->property("currentIndex").toInt() != 3) bad << code + QStringLiteral(": the rail's Log did not show the Log");
		phone.openDrawer();
		if (!phone.drawerOpen()) bad << code + QStringLiteral(": the rail's link did not open the drawer");
		phone.closeDrawer();
		seen << QStringLiteral("%1: the rail %2..%3, %4 rows whole (lowest %5), the link \"%6\"").arg(code).arg(railAt.left())
						.arg(railAt.right()).arg(whole).arg(lowest).arg(linkText);
		if (session) session->disconnectLink();
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, across: a rail at the start edge (the link's state, the four tabs, Record, Settings, "
			"each 48 dp or more), no header nor tab bar, the screens beside it; at 760 x 384 the Registers show 5 rows or "
			"more, each one line (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* The register sheet across (the owner's picture: Write and its field cut at the foot): at 760 x 384, English and
 * Arabic, FAN_SPEED's sheet in two columns (the register, its value and trend; Plot, Copy and the write), all of it
 * inside the window with nothing to scroll: the name, the value, the trend, Plot, Copy, the limits, the field and Write
 * whole in view, no text cut */
void checkSheetAcross() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		Phone phone(QSize(760, 384));
		PhoneSession *session = connectFake(phone);
		if (session) session->setWritesEnabled(true);
		QTest::qWait(1500); /* a few values for the trend */
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		phone.settle(400);
		const QQuickItem *flick = phone.item("sheetFlick");
		const QRectF viewport = sceneRect(flick).intersected(QRectF(0, 0, 760, 384));
		const double contentHeight = flick ? flick->property("contentHeight").toDouble() : 1e9;
		if (!flick || contentHeight > flick->height() + 0.5)
			bad << QStringLiteral("%1: %2 of content in %3").arg(code).arg(contentHeight).arg(flick ? flick->height() : 0);
		const QRectF about = sceneRect(phone.item("sheetAbout")), actions = sceneRect(phone.item("sheetActions"));
		/* side by side: apart across, level with each other (the actions under the corner's close cross) */
		if (about.isEmpty() || actions.isEmpty() || about.intersected(actions).width() > 0.5 || actions.top() >= about.bottom()
				|| about.top() >= actions.bottom())
			bad << code + QStringLiteral(": not two columns side by side");
		for (const char *name : { "sheetName", "sheetValue", "sheetTrend", "sheetPlot", "sheetCopy", "sheetLimits",
					 "sheetField", "sheetApply", "sheetClose" }) {
			const QQuickItem *item = phone.item(name);
			const QRectF r = sceneRect(item);
			if (!item || !item->isVisible() || !viewport.adjusted(-0.5, -0.5, 0.5, 0.5).contains(r))
				bad << QStringLiteral("%1: %2 at %3,%4 %5x%6 (the view %7..%8)").arg(code, QLatin1String(name)).arg(r.left())
						.arg(r.top()).arg(r.width()).arg(r.height()).arg(viewport.top()).arg(viewport.bottom());
		}
		int texts = 0;
		const QStringList outside = textsOutside(phone.window, texts);
		if (!outside.isEmpty()) bad << code + QStringLiteral(": ") + outside.join(QStringLiteral(", "));
		seen << QStringLiteral("%1: content %2 in %3").arg(code).arg(contentHeight).arg(flick ? flick->height() : 0);
		closeSheet(phone);
		if (session) session->disconnectLink();
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, the register sheet across: at 760 x 384 in two columns, every part in view "
			"with nothing to scroll, no text cut (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Arabic: a number and its unit one left-to-right run (between U+2066 and U+2069), not "% 100": the sheet's limits
 * ("100 %"), its trend's span ("3 s"), the link line's rate upright (a text of its own) and the rail's across */
void checkArabicRuns() {
	language::apply(*qApp, QStringLiteral("ar"));
	const QChar lri(0x2066), pdi(0x2069);
	QStringList bad, seen;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		if (session) session->setWritesEnabled(true);
		QTest::qWait(2500);
		/* the rate a text of its own on the line: its letters make it a left-to-right one */
		const QString pill = phone.text("linkPillRate");
		static const QRegularExpression rate(QStringLiteral("^[0-9.]+ Hz$"));
		if (!rate.match(pill).hasMatch()) bad << QStringLiteral("the pill \"%1\"").arg(pill);
		openSheet(phone, QStringLiteral("FAN_SPEED"));
		phone.settle(400);
		const QString limits = phone.text("sheetLimits"), span = phone.text("sheetTrendSpan");
		if (!limits.contains(lri + QStringLiteral("100 %") + pdi)) bad << QStringLiteral("the limits \"%1\"").arg(limits);
		static const QRegularExpression seconds(QStringLiteral("\\x{2066}[0-9]+ s\\x{2069}"));
		if (!seconds.match(span).hasMatch()) bad << QStringLiteral("the trend's span \"%1\"").arg(span);
		seen << pill << limits << span;
		closeSheet(phone);
		if (session) session->disconnectLink();
	}
	{
		Phone phone(QSize(760, 384));
		PhoneSession *session = connectFake(phone);
		QTest::qWait(2500);
		const QString rail = phone.text("railLinkText");
		static const QRegularExpression rate(QStringLiteral("^\\x{2066}[0-9.]+ Hz\\x{2069}$"));
		if (!rate.match(rail).hasMatch()) bad << QStringLiteral("the rail \"%1\"").arg(rail);
		seen << rail;
		if (session) session->disconnectLink();
	}
	language::apply(*qApp, QStringLiteral("en"));
	QString shown = seen.join(QStringLiteral(" | "));
	shown.replace(lri, QStringLiteral("[")).replace(pdi, QStringLiteral("]"));
	check(bad.isEmpty(), QStringLiteral("phone, Arabic: a number and its unit one left-to-right run (isolated): the sheet's "
			"limits keep \"100 %\", the trend's span, the link line's and the rail's rate (%1) %2").arg(shown, bad.join(QStringLiteral(" | "))));
}

void savePictures(const QString &prefix) {
	/* the window as drawn, the keyboard stood for drawn over its part */
	auto save = [](const Phone &phone, const QString &file, double keyboard = 0) {
		QImage image = phone.grab();
		if (keyboard > 0) {
			/* the painter takes the picture's dpr itself: logical pixels */
			QPainter painter(&image);
			painter.fillRect(QRectF(0, phone.window->height() - keyboard, phone.window->width(), keyboard), QColor(0x80, 0x84, 0x8C));
		}
		image.save(file);
	};
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const QString name = QStringLiteral("%1_%2_%3_").arg(prefix, code, dark ? "dark" : "light");
			{
				Phone phone(PORTRAIT);
				save(phone, name + QStringLiteral("portrait.png"));
				phone.openDrawer();
				save(phone, name + QStringLiteral("drawer.png"));
				phone.closeDrawer();
				/* the Help: its topics, then the phone's own page, at its top, a screen further and at its end */
				openHelp(phone);
				save(phone, name + QStringLiteral("help.png"));
				if (QObject *help = phone.object("helpScreen")) QMetaObject::invokeMethod(help, "show", Q_ARG(QVariant, 0));
				phone.settle(200);
				save(phone, name + QStringLiteral("helppage.png"));
				if (QQuickItem *page = phone.item("helpPage")) {
					const double end = std::max(0.0, page->property("contentHeight").toDouble() - page->height());
					page->setProperty("contentY", std::min(end, page->height() - 40));
					phone.settle(150);
					save(phone, name + QStringLiteral("helppage2.png"));
					page->setProperty("contentY", end);
					phone.settle(150);
					save(phone, name + QStringLiteral("helppage_end.png"));
				}
			}
			{
				/* connected to the fake device: the drawer, then the Log */
				Phone phone(PORTRAIT);
				if (PhoneSession *session = phone.session()) {
					session->connectTcp(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT, QString());
					(void) QTest::qWaitFor([&] { return session->deviceId() >= 0; }, 3000);
				}
				phone.openDrawer();
				save(phone, name + QStringLiteral("connected.png"));
				phone.closeDrawer();
				phone.tap(phone.item("tabLog"));
				save(phone, name + QStringLiteral("log.png"));
			}
			{
				/* the Registers screen live, a search, a write's sheet answered, then asking first, an enum, the keyboard */
				Phone phone(PORTRAIT);
				PhoneSession *session = connectFake(phone);
				if (session) session->setWritesEnabled(true);
				phone.settle(800);
				save(phone, name + QStringLiteral("registers.png"));
				search(phone, QStringLiteral("0xd08"));
				phone.settle(300);
				save(phone, name + QStringLiteral("search.png"));
				openSheet(phone, QStringLiteral("FAN_SPEED"));
				phone.type("sheetField", QStringLiteral("60"));
				phone.tap(phone.item("sheetApply"));
				(void) QTest::qWaitFor([&] { return !phone.object("registerSheet")->property("waiting").toBool(); }, 3000);
				phone.settle(600);
				save(phone, name + QStringLiteral("sheet.png"));
				phone.type("sheetField", QStringLiteral("150"));
				phone.tap(phone.item("sheetApply"));
				save(phone, name + QStringLiteral("question.png"));
				closeSheet(phone);
				openSheet(phone, QStringLiteral("FAN_SPEED"));
				focusField(phone, "sheetField");
				fakeKeyboard(phone, 330);
				save(phone, name + QStringLiteral("keyboard.png"), 330);
				fakeKeyboard(phone, 0);
				closeSheet(phone);
				openSheet(phone, QStringLiteral("LED_MODE"));
				save(phone, name + QStringLiteral("enum.png"));
				closeSheet(phone);
				if (session) session->disconnectLink();
			}
			{
				Phone phone(LANDSCAPE);
				PhoneSession *session = connectFake(phone);
				if (session) session->setWritesEnabled(true);
				phone.settle(800);
				save(phone, name + QStringLiteral("land_registers.png"));
				openSheet(phone, QStringLiteral("FAN_SPEED"));
				save(phone, name + QStringLiteral("land_sheet.png"));
				closeSheet(phone);
				search(phone, QString());
				phone.openDrawer();
				save(phone, name + QStringLiteral("land_drawer.png"));
				phone.closeDrawer();
				phone.tap(phone.item("tabLog"));
				save(phone, name + QStringLiteral("land_log.png"));
				phone.tap(phone.item("tabChart"));
				save(phone, name + QStringLiteral("landscape.png"));
				if (session) session->disconnectLink();
			}
			/* the chart's test feed, 12 s in, at both sizes */
			for (QSize size : { LANDSCAPE, PORTRAIT }) {
				Phone phone(size, false, false, true);
				QTest::qWait(12000);
				phone.grab().save(name + (size == LANDSCAPE ? QStringLiteral("chartdemo.png") : QStringLiteral("chartdemo_portrait.png")));
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* ---- part C of the design pass: the legend over the plot, Measure, the link's health, clock times */

/* the legend's chips shown (whole chips only: the others are not drawn), left to right */
QList<QQuickItem *> shownChips(const Phone &phone) {
	QList<QQuickItem *> chips = visibleNamed(phone.item("legendStrip"), QStringLiteral("legendChip"));
	std::sort(chips.begin(), chips.end(), [](QQuickItem *a, QQuickItem *b) { return sceneRect(a).left() < sceneRect(b).left(); });
	return chips;
}

/* the owner's phone: the second chip read "TEMPERAT" across, and with six lines one and a half chips showed. The legend
 * is over the plot now, as the desktop's: at 760 x 384 and 384 x 832, in English and Arabic, with two and six lines,
 * its row lies inside the chart's area, under the controls and over the plot's top (the plot starts under it); every
 * chip shown lies whole inside the row, its name and value whole; the chips that do not fit are not drawn and a "+N"
 * chip says how many (N the lines not shown), inside the row too; the "▾" of each chip 48 x 48 to the touch; the
 * chart's area at least 75 % of the window's height across; no text cut anywhere */
void checkChartLegendOverPlot() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(760, 384), QSize(384, 832) }) {
			for (int count : { 2, 6 }) {
				Phone phone(size);
				ChartItem *chart = chartWithFedLines(phone, count);
				phone.settle(300);
				const QString where = QStringLiteral("%1 %2, %3 lines").arg(code, sizeText(size)).arg(count);
				const QRectF strip = sceneRect(phone.item("legendStrip")), area = sceneRect(phone.item("chartArea"));
				const QRectF top = sceneRect(phone.item("chartTop"));
				const QRectF plot = chart ? QRectF(chart->mapToScene(chart->plotRect().topLeft()), chart->plotRect().size()) : QRectF();
				if (strip.isEmpty() || !area.adjusted(-0.5, -0.5, 0.5, 0.5).contains(strip) || strip.top() < top.bottom() - 0.5
						|| strip.bottom() > plot.top() + 0.5)
					bad << QStringLiteral("%1: the legend's row %2,%3 %4x%5 not between the controls (foot %6) and the plot (top %7)")
								   .arg(where).arg(strip.left()).arg(strip.top()).arg(strip.width()).arg(strip.height())
								   .arg(top.bottom()).arg(plot.top());
				const QList<QQuickItem *> chips = shownChips(phone);
				for (QQuickItem *chip : chips) {
					const QRectF r = sceneRect(chip);
					if (r.left() < strip.left() - 0.5 || r.right() > strip.right() + 0.5)
						bad << QStringLiteral("%1: a chip at %2..%3 past the row %4..%5").arg(where).arg(r.left()).arg(r.right())
									   .arg(strip.left()).arg(strip.right());
					const QQuickItem *more = within(chip, QStringLiteral("chipMore"));
					if (!more || more->width() < 47.5 || more->height() < 47.5)
						bad << QStringLiteral("%1: a chip's menu under 48 x 48").arg(where);
				}
				QQuickItem *moreChip = phone.item("legendMore");
				const bool moreShown = moreChip && moreChip->isVisible();
				const QString moreText = phone.text("legendMoreText");
				const int notShown = count - int(chips.size());
				if (chips.isEmpty() || (notShown > 0) != moreShown || (moreShown && moreText != QStringLiteral("+%1").arg(notShown)))
					bad << QStringLiteral("%1: %2 chips shown, \"+N\" shown %3 saying \"%4\"").arg(where).arg(chips.size())
								   .arg(moreShown).arg(moreText);
				if (moreShown) {
					const QRectF r = sceneRect(moreChip);
					if (r.left() < strip.left() - 0.5 || r.right() > strip.right() + 0.5 || r.width() < 47.5 || r.height() < 47.5)
						bad << QStringLiteral("%1: the \"+N\" chip at %2..%3 (%4 x %5)").arg(where).arg(r.left()).arg(r.right())
									   .arg(r.width()).arg(r.height());
				}
				if (count == 2 && size.width() == 760 && moreShown) bad << QStringLiteral("%1: two lines did not both fit").arg(where);
				int texts = 0;
				const QStringList outside = textsOutside(phone.window, texts);
				if (!outside.isEmpty()) bad << where + QStringLiteral(": ") + outside.join(QStringLiteral(", "));
				const double share = phone.window ? area.height() / phone.window->height() : 0;
				const double plotShare = phone.window ? plot.height() / phone.window->height() : 0;
				if (size.width() > size.height() && share < 0.75)
					bad << QStringLiteral("%1: the chart's area %2 % of the height").arg(where).arg(share * 100, 0, 'f', 1);
				seen << QStringLiteral("%1: %2 whole%3, area %4 %, plot %5 %").arg(where).arg(chips.size())
								.arg(moreShown ? QStringLiteral(" and ") + moreText : QString()).arg(share * 100, 0, 'f', 0)
								.arg(plotShare * 100, 0, 'f', 0);
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, legend over the plot: its row between the controls and the plot, whole chips "
			"only and \"+N\" for the rest, a chip's menu 48 dp to the touch, no text cut, the chart's area 75 % across (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* "+N" opens the Lines sheet: every line in order with its colour, name and the legend's value; its switch hides a line
 * (and shows it again), its "▾" opens the chip's menu; Android's back closes the sheet */
void checkChartLinesSheet() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	Phone phone(QSize(760, 384));
	ChartItem *chart = chartWithFedLines(phone, 6);
	phone.tap(phone.item("legendMore"));
	QObject *sheet = phone.object("linesSheet");
	const bool opened = sheet && QTest::qWaitFor([&] { return sheet->property("opened").toBool(); }, 3000);
	phone.settle(200);
	const QList<QQuickItem *> rows = visibleNamed(topItem(phone.window), QStringLiteral("linesSheetRow"));
	QStringList names, values;
	for (QQuickItem *row : rows) {
		names << within(row, QStringLiteral("linesSheetName"))->property("text").toString();
		values << within(row, QStringLiteral("linesSheetValue"))->property("text").toString();
	}
	QStringList legendValues;
	if (chart)
		for (const ChartLines::Entry &entry : chart->legend()->entries()) legendValues << entry.value;
	const bool listed = names == QStringList{ QStringLiteral("SINE"), QStringLiteral("DOUBLE"), QStringLiteral("THIRD"),
		QStringLiteral("FOURTH"), QStringLiteral("FIFTH"), QStringLiteral("SIXTH") } && values == legendValues;
	QQuickItem *third = rows.size() > 2 ? within(rows[2], QStringLiteral("linesSheetShown")) : nullptr;
	phone.tap(third);
	const bool hidden = chart && !chart->lineShown(3);
	phone.tap(third);
	const bool again = chart && chart->lineShown(3);
	QQuickItem *firstMore = rows.isEmpty() ? nullptr : within(rows[0], QStringLiteral("linesSheetMore"));
	phone.tap(firstMore);
	QObject *menu = phone.object("chipMenu");
	const bool menuOpen = menu && QTest::qWaitFor([&] { return menu->property("opened").toBool(); }, 3000);
	if (menu) QMetaObject::invokeMethod(menu, "close");
	phone.settle(300);
	const bool taken = pressBack(phone);
	const bool closed = sheet && QTest::qWaitFor([&] { return !sheet->property("visible").toBool(); }, 3000);
	check(opened && listed && hidden && again && menuOpen && taken && closed,
			QStringLiteral("phone, Lines sheet: \"+N\" opens it, every line listed with the legend's value (%1: %2), its switch "
					"hides and shows a line (%3, %4), its menu opens (%5), a back closes it (%6)")
					.arg(names.join(QLatin1Char(',')), values.join(QLatin1Char(','))).arg(hidden).arg(again).arg(menuOpen).arg(closed));
}

/* the desktop's statistics of a line over t0..t1, written as the Measure sheet writes them */
QStringList desktopMeasure(const ChartItem *chart, int id, double t0, double t1, double a, double b) {
	const ChartData::Series *s = chart ? chart->series(id) : nullptr;
	if (!s || s->times.isEmpty()) return {};
	const ChartData::Stats st = ChartData::statsOf(s->times, s->values, t0, t1, a, b);
	const QString unit = QLatin1Char(' ') + s->unit;
	QStringList out;
	for (double v : { st.min, st.max, st.mean, st.rms, st.std, st.p2p }) out << ChartData::number(v) + unit;
	return out;
}

/* the Measure strip's statistics of a line, by its name: min, max, mean, RMS, std dev, peak-peak */
QStringList sheetMeasure(const Phone &phone, const QString &name) {
	QStringList out;
	for (const char *cell : { "measureMin", "measureMax", "measureMean", "measureRms", "measureStd", "measureP2p" })
		out << stripText(phone, name, cell);
	return out.join(QString()).isEmpty() ? QStringList() : out;
}

/* the polling interval typed (the owner: 10 typed over 100 kept polling at 100 until another button was pressed): in
 * the drawer, connected, "4" then "40" typed into the interval's field at once (as a keyboard would, the field's focus
 * kept): nothing taken 300 ms later (not 4 on the way), 40 taken by itself once the typing rests; a text that is not
 * a number leaves it as it was */
void checkIntervalTyped() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	phone.openSettings();
	QQuickItem *box = phone.item("intervalBox");
	QQuickItem *field = box ? box->property("contentItem").value<QQuickItem *>() : nullptr;
	const int before = session ? session->intervalMs() : -1;
	if (field) {
		phone.reveal(box);
		field->forceActiveFocus();
		field->setProperty("text", QStringLiteral("4"));
		QTest::qWait(100);
		field->setProperty("text", QStringLiteral("40"));
	}
	QTest::qWait(300);
	const int midway = session ? session->intervalMs() : -1;
	const bool taken = session && QTest::qWaitFor([&] { return session->intervalMs() == 40; }, 2000);
	const bool focusKept = field && field->hasActiveFocus();
	if (field) field->setProperty("text", QStringLiteral("4x"));
	QTest::qWait(1000);
	const int afterJunk = session ? session->intervalMs() : -1;
	check(field && before == 100 && midway == 100 && taken && focusKept && afterJunk == 40,
			QStringLiteral("phone, interval typed: \"4\" then \"40\" in the drawer's interval field, its focus kept: still "
					"%1 ms 300 ms later (want 100, not 4 on the way), %2 once the typing rests (no other button), focus "
					"kept %3; \"4x\" leaves %4 (want 40)")
					.arg(midway).arg(session ? session->intervalMs() : -1).arg(focusKept).arg(afterJunk));
	if (session) {
		session->setIntervalMs(100);
		session->disconnectLink();
	}
}

/* the lanes in view: their value labels, by lane (a label belongs to the lane whose plot holds its middle) */
QVector<int> labelsPerLane(const Phone &phone, const ChartItem *chart, QStringList &bad) {
	QVector<int> counts(chart->laneModel()->rows().size(), 0);
	const QRectF view = QRectF(chart->mapToScene(chart->plotRect().topLeft()), chart->plotRect().size());
	QList<QRectF> letters;
	for (const QQuickItem *label : visibleNamed(phone.item("chartArea"), QStringLiteral("valueLabel"))) {
		const QRectF r = sceneRect(label);
		if (r.bottom() <= view.top() || r.top() >= view.bottom()) continue; /* scrolled out of view: clipped away */
		letters << r;
		for (int i = 0; i < counts.size(); ++i) {
			const ChartLanes::Row &row = chart->laneModel()->rows()[i];
			const double top = chart->mapToScene(QPointF(0, row.plotY)).y();
			if (r.center().y() >= top && r.center().y() <= top + row.plotHeight) ++counts[i];
		}
	}
	for (int i = 0; i < letters.size(); ++i)
		for (int k = i + 1; k < letters.size(); ++k)
			if (letters[i].intersected(letters[k]).height() > 2) bad << QStringLiteral("two value labels over each other at %1").arg(letters[i].top());
	return counts;
}

/* Measure under the plot, not over it (its sheet covered the plot's live end): at 760 x 384 and 384 x 832, lanes and one
 * plot, English and Arabic, live: the strip open, the plot keeps its width and its newest sample in view, the strip is
 * under it from edge to edge and over nothing, the legend's chips shown are the same; the plot has its height back when
 * the button closes it; Android's back closes it too and leaves the Chart */
void checkMeasureUnderPlot() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(755, 354), QSize(760, 384), QSize(384, 832) }) {
			for (bool lanes : { true, false }) {
				const OnePlot kept(lanes);
				Phone phone(size);
				ChartItem *chart = chartWithFedLines(phone, 3);
				if (!chart) continue;
				const QString where = QStringLiteral("%1 %2 %3").arg(code, sizeText(size), lanes ? "lanes" : "one plot");
				const QRectF before = chart->plotRect();
				const int chipsBefore = int(shownChips(phone).size());
				phone.tap(phone.item("measureButton"));
				chartFrame(phone, chart, 3);
				const QRectF strip = sceneRect(phone.item("measureStrip")), area = sceneRect(phone.item("chartArea"));
				const QRectF after = chart->plotRect();
				const double newest = chart->lineAxes(1).x(10.0); /* the lines end at 10 s, now */
				if (!phone.item("measureStrip")->isVisible() || strip.top() < area.bottom() - 0.5 || strip.left() > 0.5
						|| strip.right() < size.width() - 0.5)
					bad << QStringLiteral("%1: the strip %2,%3 %4 x %5, the plot's area to %6").arg(where).arg(strip.left())
							.arg(strip.top()).arg(strip.width()).arg(strip.height()).arg(area.bottom());
				if (std::fabs(after.width() - before.width()) > 0.5 || after.height() > before.height() - 40 || !chart->live()
						|| newest < after.right() - 2 || newest > after.right() + 1)
					bad << QStringLiteral("%1: the plot %2 x %3 -> %4 x %5, the newest sample at %6 of %7").arg(where)
							.arg(before.width()).arg(before.height()).arg(after.width()).arg(after.height()).arg(newest).arg(after.right());
				if (int(shownChips(phone).size()) != chipsBefore) bad << where + QStringLiteral(": other chips");
				/* the owner's phone across: the third lane was scrolled away while the strip listed its line */
				if (lanes) {
					const QVector<int> labels = labelsPerLane(phone, chart, bad);
					if (chart->lanesOverflow() || labels.size() != 3 || *std::min_element(labels.cbegin(), labels.cend()) < 2)
						bad << where + QStringLiteral(": the three lanes not whole in view, or without two value labels");
				}
				if (after.height() < size.height() * 0.3) bad << QStringLiteral("%1: the plot %2 high").arg(where).arg(after.height());
				phone.tap(phone.item("measureButton"));
				const bool closed = !phone.item("measureStrip")->isVisible() && chart->plotRect() == before;
				phone.tap(phone.item("measureButton"));
				const bool taken = pressBack(phone);
				const bool byBack = taken && !phone.item("measureStrip")->isVisible()
						&& phone.object("tabBar")->property("currentIndex").toInt() == 1;
				if (!closed || !byBack) bad << QStringLiteral("%1: closed by its button %2, by a back %3").arg(where).arg(closed).arg(byBack);
				seen << QStringLiteral("%1: %2 -> %3 high, the strip %4").arg(where).arg(before.height()).arg(after.height()).arg(strip.height());
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Measure under the plot: the plot lower, as wide, its live end in view, the strip "
			"over nothing, lanes and one plot; its button and a back close it (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Measure, as the desktop's table: the button opens its strip, its head says the view and its length; per line min, max,
 * mean, RMS, std dev and peak-peak equal to the desktop's statsOf over the view. The cursors placed: the head says A to B,
 * the values are statsOf over A..B, with the values at A, at B and B - A before them; the strip stays when the cursors go
 * (it was open before them). Closed: no more measuring */
void checkChartMeasure() {
	QStringList bad;
	Phone phone(PORTRAIT);
	ChartItem *chart = chartWithFedLines(phone, 2);
	if (chart) chart->setLive(false);
	chartFrame(phone, chart, 3);
	phone.tap(phone.item("measureButton"));
	const QQuickItem *strip = phone.item("measureStrip");
	const bool opened = strip && strip->isVisible();
	QTest::qWait(400);
	const QString viewTitle = phone.text("measureTitle");
	const QStringList viewSine = sheetMeasure(phone, QStringLiteral("SINE")), viewDouble = sheetMeasure(phone, QStringLiteral("DOUBLE"));
	const QStringList wantSine = chart ? desktopMeasure(chart, 1, chart->viewStart(), chart->viewEnd(), chart->viewStart(), chart->viewEnd()) : QStringList();
	const QStringList wantDouble = chart ? desktopMeasure(chart, 2, chart->viewStart(), chart->viewEnd(), chart->viewStart(), chart->viewEnd()) : QStringList();
	if (!opened || !chart || !chart->measuring()) bad << QStringLiteral("the strip did not open");
	if (!viewTitle.contains(QLatin1String("In view")) || !viewTitle.contains(QLatin1String("10 s")))
		bad << QStringLiteral("title \"%1\"").arg(viewTitle);
	if (viewSine.isEmpty() || viewSine != wantSine || viewDouble != wantDouble)
		bad << QStringLiteral("the view: SINE %1 (want %2), DOUBLE %3 (want %4)").arg(viewSine.join(QLatin1Char(',')),
				wantSine.join(QLatin1Char(',')), viewDouble.join(QLatin1Char(',')), wantDouble.join(QLatin1Char(',')));
	const QString viewText = viewSine.join(QStringLiteral(", "));
	if (stripCell(phone, QStringLiteral("SINE"), "measureA")) bad << QStringLiteral("a column at A without the cursors");
	if (chart) chart->setCursors(2.0, 7.0);
	QTest::qWait(600);
	const QString cursorTitle = phone.text("measureTitle");
	const QStringList abSine = sheetMeasure(phone, QStringLiteral("SINE"));
	const QStringList wantAb = chart ? desktopMeasure(chart, 1, 2.0, 7.0, 2.0, 7.0) : QStringList();
	if (cursorTitle != QLatin1String("A to B") || phone.text("measureSpan") != QLatin1String("5.00 s"))
		bad << QStringLiteral("title with the cursors \"%1\"").arg(cursorTitle);
	if (abSine.isEmpty() || abSine != wantAb)
		bad << QStringLiteral("A to B: SINE %1 (want %2)").arg(abSine.join(QLatin1Char(',')), wantAb.join(QLatin1Char(',')));
	if (chart) chart->clearCursors();
	phone.settle(300);
	if (!strip || !strip->isVisible() || !phone.text("measureTitle").contains(QLatin1String("In view")))
		bad << QStringLiteral("the strip went with the cursors, which had not opened it");
	phone.tap(phone.item("measureButton"));
	const bool closed = strip && !strip->isVisible();
	if (!closed || (chart && chart->measuring())) bad << QStringLiteral("its button did not close it, or it still measures");
	check(bad.isEmpty(), QStringLiteral("phone, Measure: its strip, per line min, max, mean, RMS, std dev and "
			"peak-peak as the desktop's statsOf over the view (\"%1\": %2), then over A to B with the cursors (\"%3\": %4); "
			"its button closes it %5").arg(viewTitle, viewText, cursorTitle, abSine.join(QStringLiteral(", ")),
			bad.join(QStringLiteral(" | "))));
}

/* a live chart's measurements at most four times a second: polled from the fake device, two seconds open take the rows
 * 9 times or fewer (and they change: the view moves), none once it is closed */
void checkChartMeasureRate() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	ChartItem *chart = showChart(phone);
	const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
	if (session && row >= 0) session->setPlot(row, true);
	if (chart) chart->setWindowSeconds(10);
	QTest::qWait(1500);
	phone.tap(phone.item("measureButton"));
	const qint64 before = chart ? chart->measureCount() : 0;
	QStringList seen;
	QElapsedTimer clock;
	clock.start();
	while (clock.elapsed() < 2000) {
		const QString mean = sheetMeasure(phone, QStringLiteral("SUPPLY_V")).value(2);
		if (seen.isEmpty() || seen.last() != mean) seen << mean;
		QTest::qWait(20);
	}
	const qint64 taken = chart ? chart->measureCount() - before : 0;
	const double rate = taken / (clock.elapsed() / 1000.0);
	phone.tap(phone.item("measureButton"));
	const qint64 closedAt = chart ? chart->measureCount() : 0;
	QTest::qWait(800);
	const qint64 afterClose = chart ? chart->measureCount() - closedAt : -1;
	check(taken >= 5 && rate <= 4.6 && seen.size() >= 2 && afterClose == 0,
			QStringLiteral("phone, Measure live: the rows taken %1 times in 2 s (%2 a second: at most 4), the mean changing "
					"(%3), none after closing (%4)").arg(taken).arg(rate, 0, 'f', 1).arg(seen.join(QStringLiteral(" -> ")))
					.arg(afterClose));
	if (session) session->disconnectLink();
}

/* the strip's columns that do not fit: a finger swipes them sideways, upright (384 dp) and across with the cursors on,
 * English and Arabic: the names stay where they are, a slim bar stays shown and moves (rounded, 4 dp high, not Material's
 * grey square one), the last column (peak-peak) is reached whole, at rest no column is cut, and the chart beside stays as
 * it was (live, not panned) */
void checkChartMeasureColumns() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
			Phone phone(size);
			ChartItem *chart = chartWithFedLines(phone, 2);
			phone.tap(phone.item("cursorsButton"));
			phone.tap(phone.item("liveButton"));
			phone.settle(500);
			const QString where = code + QLatin1Char(' ') + sizeText(size);
			QQuickItem *values = phone.item("measureValues"), *bar = phone.item("measureColumnsBar");
			const QList<QQuickItem *> names = visibleNamed(phone.item("measureStrip"), QStringLiteral("measureName"));
			const QRectF view = sceneRect(values);
			const QRectF nameBefore = names.isEmpty() ? QRectF() : sceneRect(names.first());
			const bool barShown = bar && bar->isVisible() && std::fabs(bar->height() - 4) < 0.01
					&& bar->property("radius").toDouble() > 0 && bar->width() < view.width() - 20;
			const QRectF barBefore = sceneRect(bar);
			const bool startsAtA = !sceneRect(stripCell(phone, QStringLiteral("SINE"), "measureA")).intersected(view).isEmpty();
			const auto cut = [&] {
				QStringList found;
				for (const QQuickItem *column : visibleNamed(values, QStringLiteral("measureColumn"))) {
					const QRectF r = sceneRect(column);
					if (r.right() > view.left() + 0.5 && r.left() < view.right() - 0.5
							&& (r.left() < view.left() - 0.5 || r.right() > view.right() + 0.5))
						found << QStringLiteral("%1..%2").arg(r.left()).arg(r.right());
				}
				return found;
			};
			/* as many swipes as it takes: on a slow machine one ends without momentum */
			const auto atEnd = [&] {
				return rtl ? std::fabs(sceneRect(bar).left() - view.left()) < 2 : std::fabs(sceneRect(bar).right() - view.right()) < 2;
			};
			for (int i = 0; i < 10 && values && (i < 4 || !atEnd()); ++i) {
				dragBy(phone, values, (rtl ? 1 : -1) * view.width() * 0.45);
				(void) QTest::qWaitFor([&] { return !values->property("moving").toBool(); }, 3000);
				phone.settle(100);
				if (!cut().isEmpty()) bad << QStringLiteral("%1: at rest a column cut (%2)").arg(where, cut().join(QLatin1Char(' ')));
			}
			const QRectF last = sceneRect(stripCell(phone, QStringLiteral("SINE"), "measureP2p"));
			const bool lastWhole = !last.isEmpty() && last.left() >= view.left() - 0.5 && last.right() <= view.right() + 0.5;
			const QRectF nameAfter = names.isEmpty() ? QRectF() : sceneRect(names.first());
			const bool barMoved = rtl ? sceneRect(bar).left() < barBefore.left() - 5 : sceneRect(bar).left() > barBefore.left() + 5;
			const bool barAtEnd = atEnd();
			if (!barShown || !startsAtA || !lastWhole || !barMoved || !barAtEnd || nameBefore.isEmpty() || nameBefore != nameAfter
					|| !chart || !chart->live())
				bad << QStringLiteral("%1: bar %2 moved %3 to the end %4, starts at A %5, the last whole %6, the names stay %7, live %8")
						.arg(where).arg(barShown).arg(barMoved).arg(barAtEnd).arg(startsAtA).arg(lastWhole).arg(nameBefore == nameAfter)
						.arg(chart && chart->live());
			seen << QStringLiteral("%1: %2 dp of columns in %3").arg(where)
							.arg(values ? values->property("contentWidth").toDouble() : 0, 0, 'f', 0).arg(view.width(), 0, 'f', 0);
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Measure's columns: a finger swipes them under the names, which stay, whole at "
			"rest, the last reached, a slim rounded bar shown; the chart stays live (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* ---- the Chart in lanes (the redesign): a lane per unit, their scroll, ranges and header lines; the cursors' tags */

/* `count` slow sines (0.3 Hz over 0 .. 10 s) in a 10 s view, line i (from 1) in unit i of V, A, bar, °C, rpm, %, Hz, W, of
 * its own size, named as registers */
ChartItem *chartWithUnits(const Phone &phone, int count, bool twoInFirst) {
	ChartItem *chart = showFedChart(phone);
	if (!chart) return nullptr;
	static const char *const names[] = { "SUPPLY_V", "SUPPLY_I", "PRESSURE", "TEMPERATURE", "MOTOR_SPEED", "HUMIDITY", "GRID_F", "POWER" };
	static const char *const units[] = { "V", "A", "bar", "°C", "rpm", "%", "Hz", "W" };
	chart->setWindowSeconds(10);
	const auto feed = [&](int id, int colour, const QString &name, const QString &unit, double size) {
		QVector<double> times, values;
		for (int k = 0; k <= 2000; ++k) {
			times << k / 200.0;
			values << size * (2.0 + 1.5 * std::sin(2 * M_PI * 0.3 * k / 200.0 + id));
		}
		chart->addThemedLine(id, colour, name, unit);
		chart->appendSamples(id, times, values);
	};
	for (int i = 0; i < count && i < 8; ++i)
		feed(i + 1, i, QString::fromLatin1(names[i]), QString::fromUtf8(units[i]), std::pow(3.0, i));
	if (twoInFirst) feed(20, 7, QStringLiteral("BUS_V"), QStringLiteral("V"), 1);
	chartFrame(phone, chart, 3);
	phone.settle(300);
	return chart;
}

/* Lanes, on from the start: four lines of three units give three lanes in the units' order, of equal height, a line
 * between two; each header line has its lines' names and values as the legend writes them, over its plot; each line is
 * drawn in its own lane alone, across its height (its own Y range), and nothing of a curve is under the header line's
 * letters; two value labels or more in each. The Lanes button makes them one plot with the legend's chips, kept in a new
 * window (phone/chartLanes); a second tap brings them back. Upright and across, dark and light */
void checkLanes() {
	QStringList seen, bad;
	QSettings().remove(QStringLiteral("phone/chartLanes"));
	for (QSize size : { QSize(384, 832), QSize(844, 390) })
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const ThemeColors colors = Theme::colorsFor(dark);
			Phone phone(size);
			ChartItem *chart = chartWithUnits(phone, 3, true);
			if (!chart) continue;
			const QString where = QStringLiteral("%1 %2").arg(sizeText(size), dark ? "dark" : "light");
			const QVector<ChartLanes::Row> rows = chart->laneModel()->rows();
			QStringList units;
			for (const ChartLanes::Row &row : rows) units << row.unit;
			if (units != QStringList{ QStringLiteral("V"), QStringLiteral("A"), QStringLiteral("bar") })
				bad << where + QStringLiteral(": lanes ") + units.join(QLatin1Char(','));
			/* whole lines only: with a wide font (Linux's) at 384 the first lane has one and "+1" */
			const bool both = visibleNamed(phone.item("chartArea"), QStringLiteral("laneMoreText")).isEmpty();
			QStringList names{ QStringLiteral("SUPPLY_V"), QStringLiteral("BUS_V"), QStringLiteral("SUPPLY_I"), QStringLiteral("PRESSURE") };
			if (!both) names.removeAt(1);
			if (laneNames(phone) != names || (!both && size.width() > 400))
				bad << where + QStringLiteral(": header lines ") + laneNames(phone).join(QLatin1Char(','));
			QStringList values, want;
			for (const QQuickItem *value : visibleNamed(phone.item("chartArea"), QStringLiteral("laneValue")))
				values << value->property("text").toString();
			for (int id : both ? QList<int>{ 1, 20, 2, 3 } : QList<int>{ 1, 2, 3 })
				for (const ChartLines::Entry &entry : chart->legend()->entries())
					if (entry.id == id) want << entry.value;
			if (values != want || values.contains(QString())) bad << where + QStringLiteral(": values ") + values.join(QLatin1Char(','));
			const QImage image = phone.grab();
			const qreal dpr = image.devicePixelRatio();
			QStringList heights;
			for (int i = 0; i < rows.size(); ++i) {
				heights << QString::number(rows[i].height);
				if (std::fabs(rows[i].height - rows[0].height) > 1.01) bad << where + QStringLiteral(": lanes of other heights");
				if (i > 0 && std::fabs(rows[i].y - rows[i - 1].y - rows[i - 1].height) > 0.01) bad << where + QStringLiteral(": a gap between lanes");
				/* the line between two lanes, in a control's colour: at the lane's foot, in the labels' room too */
				if (i + 1 < rows.size()) {
					const QPointF foot = chart->mapToScene(QPointF(20, rows[i].y + rows[i].height));
					bool found = false;
					for (int dy = -3; dy <= 1; ++dy)
						found = found || near(image.pixelColor(int(foot.x() * dpr), int(foot.y() * dpr) + dy), colors.control, 6);
					if (!found) bad << QStringLiteral("%1: no line under lane %2").arg(where).arg(i);
				}
			}
			/* each line's colour in its own lane's plot, over most of its height, and in no other */
			for (int id : { 1, 2, 3 }) {
				const QRectF own = plotInPicture(chart, image, id);
				const Seen in = colourIn(image, own, chart->lineColour(id), 6);
				if (in.pixels < 200 || in.bottom - in.top < own.height() * 0.8)
					bad << QStringLiteral("%1: line %2: %3 pixels, %4 of %5 rows").arg(where).arg(id).arg(in.pixels).arg(in.bottom - in.top).arg(own.height());
				for (int other : { 1, 2, 3 })
					if (other != id && colourIn(image, plotInPicture(chart, image, other), chart->lineColour(id), 6).pixels > 0)
						bad << QStringLiteral("%1: line %2 in line %3's lane").arg(where).arg(id).arg(other);
			}
			/* the header lines over the plots: their letters end where the plot starts */
			for (const QQuickItem *name : visibleNamed(phone.item("chartArea"), QStringLiteral("laneName")))
				for (const ChartLanes::Row &row : rows) {
					const double top = chart->mapToScene(QPointF(0, row.plotY)).y();
					const QRectF r = sceneRect(name);
					if (r.bottom() > top + 0.5 && r.top() < top + row.plotHeight - 0.5) bad << where + QStringLiteral(": a name over a plot");
				}
			const QVector<int> labels = labelsPerLane(phone, chart, bad);
			for (int n : labels)
				if (n < 2) bad << QStringLiteral("%1: %2 value labels in a lane").arg(where).arg(n);
			seen << QStringLiteral("%1: %2 high").arg(where, heights.join(QLatin1Char('+')));
			if (size.width() > size.height() || !dark) continue;
			/* one plot, kept, and back */
			phone.tap(phone.item("lanesButton"));
			chartFrame(phone, chart, 2);
			phone.settle(300);
			const bool one = !chart->lanesShown() && laneNames(phone).isEmpty() && chipCount(phone) == 4 && shownChips(phone).size() >= 1
					&& chart->linePlot(1) == chart->plotRect() && chart->linePlot(3) == chart->plotRect();
			Phone again(size);
			ChartItem *second = chartWithUnits(again, 2);
			const bool kept = second && !second->lanesShown();
			again.tap(again.item("lanesButton"));
			chartFrame(again, second, 2);
			again.settle(300);
			const bool back = second && second->lanesShown() && laneNames(again).size() == 2;
			if (!one || !kept || !back) bad << QStringLiteral("the Lanes button: one plot %1, kept %2, back %3").arg(one).arg(kept).arg(back);
		}
	QSettings().remove(QStringLiteral("ui/dark"));
	QSettings().remove(QStringLiteral("phone/chartLanes"));
	check(bad.isEmpty(), QStringLiteral("phone, lanes: a lane per unit in the units' order, its lines' names and values over its "
			"plot, each line in its own lane across its height, a line between two lanes, two value labels or more in each; the "
			"Lanes button makes one plot, kept, and back (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* a finger on the plot's middle dragged by (0, dy), still before it lifts */
void dragLanes(const Phone &phone, const ChartItem *chart, double dy) {
	static QPointingDevice *finger = QTest::createTouchDevice();
	const QPointF c = chart->mapToScene(chart->plotRect().center());
	QTest::touchEvent(phone.window, finger).press(0, c.toPoint(), phone.window.data());
	QTest::qWait(20);
	for (int i = 1; i <= 15; ++i) {
		QTest::touchEvent(phone.window, finger).move(0, (c + QPointF(0, dy * i / 15)).toPoint(), phone.window.data());
		QTest::qWait(16);
	}
	QTest::touchEvent(phone.window, finger).release(0, (c + QPointF(0, dy)).toPoint(), phone.window.data());
	phone.settle(500);
}

/* more lanes than fit: eight units at 760 x 354 and, Measure open, at 384 x 832: no lane under LANE_MIN, two value labels
 * in each in view, whole lanes at rest; a slim bar at the end; a finger dragged up scrolls and comes to rest at a lane's top,
 * the last lane reached whole, a drag down goes back to the first; the view stays live meanwhile; a drag sideways still
 * looks back and leaves the lanes where they are. Three units upright: nothing scrolls, no bar */
void checkLanesScroll() {
	QStringList seen, bad;
	for (QSize size : { QSize(760, 354), QSize(384, 832) }) {
		Phone phone(size);
		ChartItem *chart = chartWithUnits(phone, 8);
		if (!chart) continue;
		if (size.height() > size.width()) phone.tap(phone.item("measureButton"));
		chartFrame(phone, chart, 2);
		const QString where = sizeText(size);
		const auto look = [&](const char *when) {
			const QVector<int> labels = labelsPerLane(phone, chart, bad);
			const QVector<ChartLanes::Row> &rows = chart->laneModel()->rows();
			const double top = chart->plotRect().top(), foot = chart->plotRect().bottom();
			QStringList whole;
			for (int i = 0; i < rows.size(); ++i) {
				const ChartLanes::Row &row = rows[i];
				if (row.height < ChartItem::LANE_MIN - 0.5) bad << QStringLiteral("%1: a lane %2 high").arg(where).arg(row.height);
				const bool in = row.y >= top - 1 && row.y + row.height <= foot + 1;
				if (!in && row.y + row.height > top + 1 && row.y < foot - 1)
					bad << QStringLiteral("%1, %2: lane %3 cut").arg(where, QLatin1String(when)).arg(row.unit);
				if (in && labels[i] < 2) bad << QStringLiteral("%1, %2: %3 value labels in lane %4").arg(where, QLatin1String(when)).arg(labels[i]).arg(row.unit);
				if (in) whole << row.unit;
			}
			return whole;
		};
		const QStringList first = look("at first");
		const QQuickItem *bar = phone.item("laneBar");
		const bool barShown = bar && bar->isVisible() && std::fabs(bar->width() - 4) < 0.01 && chart->lanesOverflow();
		const double barTop = bar ? bar->y() : 0;
		/* a third of a lane up: to the next lane's top */
		dragLanes(phone, chart, -chart->laneModel()->rows()[0].height * 0.6);
		const QStringList second = look("one on");
		for (int i = 0; i < 8; ++i) dragLanes(phone, chart, -chart->plotRect().height() * 0.45);
		const QStringList last = look("at the end");
		const bool barMoved = bar && bar->y() > barTop + 10;
		const bool live = chart->live();
		const double held = chart->laneScroll();
		dragBy(phone, phone.item("chartArea"), 120);
		const bool pans = !chart->live() && chart->laneScroll() == held;
		chart->setLive(true);
		for (int i = 0; i < 8; ++i) dragLanes(phone, chart, chart->plotRect().height() * 0.45);
		const QStringList again = look("back");
		if (!barShown || !barMoved || !live || !pans || first.value(0) != QLatin1String("V") || second.value(0) != QLatin1String("A")
				|| last.last() != QLatin1String("W") || again != first || first.size() < 2)
			bad << QStringLiteral("%1: bar %2 moved %3, live %4, sideways looks back %5").arg(where).arg(barShown).arg(barMoved).arg(live).arg(pans);
		seen << QStringLiteral("%1: %2, then %3, at the end %4").arg(where, first.join(QLatin1Char(' ')), second.join(QLatin1Char(' ')), last.join(QLatin1Char(' ')));
	}
	Phone few(QSize(384, 832));
	ChartItem *chart = chartWithUnits(few, 3);
	if (!chart || chart->lanesOverflow() || few.item("laneBar")->isVisible()) bad << QStringLiteral("three lanes upright scroll");
	check(bad.isEmpty(), QStringLiteral("phone, lanes that do not fit: at least %1 dp high with two value labels, whole at rest; a "
			"drag up scrolls them a lane at a time to the last, down back to the first, the view still live, a slim bar at the "
			"end; a drag sideways looks back (%2) %3").arg(ChartItem::LANE_MIN).arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* a lane's own Y range, by a tap on its line's name: the menu says it (Auto), its Y range opens the sheet at that lane,
 * chosen among the units; 0 to 10 held there leaves the other lanes automatic; the lane then says "Manual", a tap on that
 * opens the sheet at it again, whose Auto lets go; the same from the more menu, the lane chosen there */
void checkLaneRange() {
	QStringList bad;
	Phone phone(QSize(384, 832));
	ChartItem *chart = chartWithUnits(phone, 3);
	if (!chart) return;
	const auto spans = [&](int id) { /* the values of line id and a twentieth of their span each side */
		const double size = std::pow(3.0, id - 1);
		const ChartData::Axes axes = chart->lineAxes(id);
		return std::fabs(axes.lo - size * (0.5 - 0.15)) < size * 0.05 && std::fabs(axes.hi - size * (3.5 + 0.15)) < size * 0.05;
	};
	if (!spans(1) || !spans(2) || !spans(3)) bad << QStringLiteral("a lane's automatic range is not its own line's");
	const auto tapName = [&](const char *name) {
		for (QQuickItem *line : visibleNamed(phone.item("chartArea"), QStringLiteral("laneLine")))
			if (within(line, QStringLiteral("laneName"))->property("text").toString() == QLatin1String(name)) {
				const QQuickItem *label = within(line, QStringLiteral("laneName"));
				phone.tap(sceneRect(label).center());
			}
		phone.settle(300);
	};
	const auto chosen = [&] {
		QString unit;
		for (QQuickItem *lane : visibleNamed(topItem(phone.window), QStringLiteral("ySheetLane")))
			if (lane->property("chosen").toBool()) unit += lane->property("text").toString();
		return unit;
	};
	tapName("SUPPLY_I");
	const QString autoText = rowSays(phone, "chipMenuRange");
	phone.tap(phone.item("chipMenuRange"));
	phone.settle(400);
	const QString lane = chosen();
	phone.type("yMinField", QStringLiteral("0"));
	phone.type("yMaxField", QStringLiteral("10"));
	phone.tap(phone.item("ySheetApply"));
	chartFrame(phone, chart, 3);
	phone.settle(400);
	const bool held = !chart->laneAuto(QStringLiteral("A")) && chart->lineAxes(2).lo == 0 && chart->lineAxes(2).hi == 10
			&& spans(1) && spans(3);
	if (autoText != QLatin1String("Y range: Auto") || lane != QLatin1String("A") || !held)
		bad << QStringLiteral("the menu \"%1\", the sheet's lane \"%2\", held %3").arg(autoText, lane).arg(held);
	QList<QQuickItem *> tags = visibleNamed(phone.item("chartArea"), QStringLiteral("laneManual"));
	tapName("SUPPLY_I");
	if (tags.size() != 1 || rowSays(phone, "chipMenuRange") != QLatin1String("Y range: 0 to 10"))
		bad << QStringLiteral("%1 lanes marked Manual, the menu \"%2\"").arg(tags.size()).arg(rowSays(phone, "chipMenuRange"));
	pressBack(phone);
	if (QObject *menu = phone.object("chipMenu")) QMetaObject::invokeMethod(menu, "close");
	phone.settle(400);
	if (!tags.isEmpty()) phone.tap(tags.first());
	phone.settle(400);
	const QString again = chosen();
	phone.tap(phone.item("ySheetAuto"));
	chartFrame(phone, chart, 3);
	phone.settle(400);
	if (again != QLatin1String("A") || !chart->laneAuto(QStringLiteral("A")) || !spans(2)
			|| !visibleNamed(phone.item("chartArea"), QStringLiteral("laneManual")).isEmpty())
		bad << QStringLiteral("the tag's sheet at \"%1\", Auto %2").arg(again).arg(chart->laneAuto(QStringLiteral("A")));
	tapMore(phone, "yButton");
	phone.settle(400);
	const QString firstLane = chosen();
	for (QQuickItem *choice : visibleNamed(topItem(phone.window), QStringLiteral("ySheetLane")))
		if (choice->property("text").toString() == QLatin1String("bar")) phone.tap(choice);
	phone.type("yMinField", QStringLiteral("-5"));
	phone.type("yMaxField", QStringLiteral("50"));
	phone.tap(phone.item("ySheetApply"));
	chartFrame(phone, chart, 3);
	if (firstLane != QLatin1String("V") || chart->lineAxes(3).lo != -5 || chart->lineAxes(3).hi != 50 || !spans(1))
		bad << QStringLiteral("from the more menu: first \"%1\", bar's %2 to %3").arg(firstLane).arg(chart->lineAxes(3).lo).arg(chart->lineAxes(3).hi);
	check(bad.isEmpty(), QStringLiteral("phone, a lane's Y range: its own values until one is held from its line's menu or the "
			"more menu, the other lanes' untouched; it then says Manual, a tap there opens the sheet, Auto lets go %1")
			.arg(bad.join(QStringLiteral(" | "))));
}

/* a line hidden from its name's menu: its lane is its header line alone (44 dp: a touch target), its name struck through,
 * the other lanes taller; Show from the same place brings it back; Take off the chart takes the register and its lane off */
void checkLaneHide() {
	QStringList bad;
	Phone phone(QSize(384, 832));
	PhoneSession *session = phone.session();
	ChartItem *chart = showChart(phone);
	const int volt = modelRow(session, QStringLiteral("SUPPLY_V")), amp = modelRow(session, QStringLiteral("SUPPLY_I"));
	if (!session || !chart || volt < 0 || amp < 0) return;
	session->setPlot(volt, true);
	session->setPlot(amp, true);
	phone.settle(400);
	const double before = chart->laneModel()->rows().value(1).height;
	const auto menu = [&](const char *item) {
		phone.tap(phone.item("laneLine"));
		phone.settle(300);
		phone.tap(phone.item(item));
		phone.settle(500);
	};
	menu("chipMenuShow");
	QVector<ChartLanes::Row> rows = chart->laneModel()->rows();
	const QQuickItem *name = phone.item("laneName");
	if (rows.size() != 2 || !rows[0].folded || rows[0].height != ChartItem::LANE_FOLDED || rows[1].height < before + 100 || !name
			|| !name->property("font").value<QFont>().strikeOut())
		bad << QStringLiteral("hidden: %1 lanes, %2 and %3 high (was %4)").arg(rows.size()).arg(rows.value(0).height)
				.arg(rows.value(1).height).arg(before);
	menu("chipMenuShow");
	rows = chart->laneModel()->rows();
	if (rows.size() != 2 || rows[0].folded || std::fabs(rows[1].height - before) > 1.01) bad << QStringLiteral("shown again: folded still");
	menu("chipMenuUnplot");
	rows = chart->laneModel()->rows();
	if (session->registers()->rows()[volt].plot || rows.size() != 1 || rows[0].unit != QLatin1String("A") || laneNames(phone) != QStringList{ QStringLiteral("SUPPLY_I") })
		bad << QStringLiteral("off the chart: %1 lanes").arg(rows.size());
	session->setPlot(amp, false);
	check(bad.isEmpty(), QStringLiteral("phone, a lane's line: a tap on its name opens its menu: Hide folds the lane to its header "
			"line and gives the others its room, Show brings it back, Take off the chart takes the lane off %1").arg(bad.join(QStringLiteral(" | "))));
}

/* the header lines on every width, English and Arabic: the lines of one unit (four, and one with a long name) side by side
 * from the plot's left edge, left to right, whole; those that do not fit counted by "+N", which opens the Lines sheet; none
 * under the turn button or past the plot; a value that grows and shrinks moves no name; every name's touch 48 dp high */
void checkLaneHeaders() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), PORTRAIT, QSize(760, 384) }) {
			Phone phone(size);
			ChartItem *chart = showFedChart(phone);
			if (!chart) continue;
			chart->setWindowSeconds(10);
			static const char *const names[] = { "SUPPLY_V", "BUS_V", "A_REGISTER_WITH_A_VERY_LONG_NAME_OF_ITS_OWN", "CELL_V" };
			for (int i = 0; i < 4; ++i) {
				chart->addThemedLine(i + 1, i, QString::fromLatin1(names[i]), QStringLiteral("V"));
				chart->appendSamples(i + 1, { 0, 5, 10 }, { 1, 2, 3 });
			}
			chart->addThemedLine(9, 5, QString::fromLatin1(names[2]) + QStringLiteral("_TOO"), QStringLiteral("A"));
			chart->appendSamples(9, { 0, 5, 10 }, { 1, 2, 3 });
			chartFrame(phone, chart, 3);
			phone.settle(500);
			const QString where = code + QLatin1Char(' ') + sizeText(size);
			const auto places = [&] {
				QStringList out;
				for (const QQuickItem *name : visibleNamed(phone.item("chartArea"), QStringLiteral("laneName")))
					out << QStringLiteral("%1@%2").arg(name->property("text").toString()).arg(sceneRect(name).left(), 0, 'f', 1);
				return out.join(QLatin1Char(' '));
			};
			const QRectF plot(chart->mapToScene(chart->plotRect().topLeft()), chart->plotRect().size());
			const QQuickItem *turn = phone.item("turnUpright");
			const QList<QQuickItem *> headers = visibleNamed(phone.item("chartArea"), QStringLiteral("laneHeader"));
			int shown = 0;
			for (int h = 0; h < headers.size(); ++h) {
				double end = plot.left();
				for (const QQuickItem *line : visibleNamed(headers[h], QStringLiteral("laneLine"))) {
					const QRectF r = sceneRect(line);
					if (h == 0) ++shown;
					if (r.left() < end - 0.5 || r.right() > plot.right() + 0.5 || r.height() < 47.5)
						bad << QStringLiteral("%1: a line at %2..%3, %4 high").arg(where).arg(r.left()).arg(r.right()).arg(r.height());
					if (h == 0 && turn->isVisible() && r.right() > sceneRect(turn).left() + 14) bad << where + QStringLiteral(": under the turn button");
					if (h == 0 && r.right() > sceneRect(phone.item("addLinesFace")).left()) bad << where + QStringLiteral(": under the Lines button");
					end = r.right();
				}
			}
			const QQuickItem *more = phone.item("laneMore");
			if (headers.size() != 2 || shown < 1 || shown > 3 || !more->isVisible() || phone.text("laneMoreText") != QStringLiteral("+%1").arg(4 - shown))
				bad << QStringLiteral("%1: %2 of 4 lines, \"%3\"").arg(where).arg(shown).arg(phone.text("laneMoreText"));
			int texts = 0;
			const QStringList outside = textsOutside(phone.window, texts);
			if (!outside.isEmpty()) bad << where + QStringLiteral(": ") + outside.join(QStringLiteral(", "));
			/* the widest a value was has its room from then on */
			chart->appendSamples(1, { 10.1 }, { -12345 });
			chartFrame(phone, chart, 2);
			phone.settle(500);
			const QString at = places();
			for (double v : { 0.0, -12345.0, 5.0 }) {
				chart->appendSamples(1, { chart->viewEnd() + 0.1 }, { v });
				chartFrame(phone, chart, 2);
				phone.settle(350);
				if (places() != at) bad << QStringLiteral("%1: the names moved (%2, was %3)").arg(where, places(), at);
			}
			seen << QStringLiteral("%1: %2 of 4 and %3").arg(where).arg(shown).arg(phone.text("laneMoreText"));
			phone.tap(QPointF(sceneRect(more).center().x(), sceneRect(more).top() + 11));
			const QObject *sheet = phone.object("linesSheet");
			if (!sheet || !QTest::qWaitFor([&] { return sheet->property("opened").toBool(); }, 3000)) bad << where + QStringLiteral(": \"+N\" opened no sheet");
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, a lane's header line: whole lines from the plot's left edge, left to right in Arabic "
			"too, \"+N\" for the rest opens the Lines sheet, clear of the turn button, still while a value changes (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* a register's row in the Chart's sheet of lines, by its name */
QQuickItem *plotRow(const Phone &phone, const QString &reg) {
	for (QQuickItem *row : visibleNamed(phone.item("plotSheetList"), QStringLiteral("plotRow")))
		if (row->property("name").toString() == reg) return row;
	return nullptr;
}

/* Lines chosen on the Chart itself. The Lines button: whole in the window, 48 dp to the touch, clear of every name, value,
 * chip, "+N" and the turn button, over no plot; upright, across and on a narrow phone, in lanes and in one plot, both
 * languages. Its sheet: the registers that can be drawn in their groups, the protocol's last, none that cannot (bytes, a
 * fixed value); their values live; a line on the chart ticked in its colour; a tap puts one on or takes it off, the sheet
 * stays. Its search is its own, a search with no match says so. At the limit of lines the tap ticks nothing and the sheet
 * says what Plot says */
void checkPlotSheet() {
	QStringList bad;
	const auto say = [&](const QString &what) { bad << what; };
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (const bool lanes : { true, false }) {
			const OnePlot kind(lanes);
			for (QSize size : { QSize(384, 832), QSize(760, 384), QSize(320, 568) }) {
				Phone phone(size);
				ChartItem *chart = chartWithUnits(phone, 3, true);
				if (!chart) continue;
				phone.settle(300);
				const QString where = QStringLiteral("%1 %2 %3").arg(code, sizeText(size), lanes ? QStringLiteral("lanes") : QStringLiteral("one plot"));
				const QRectF touch = sceneRect(phone.item("addLines")), face = sceneRect(phone.item("addLinesFace"));
				const QRectF window(QPointF(0, 0), QSizeF(size)), area = sceneRect(phone.item("chartArea"));
				const double plotTop = chart->mapToScene(chart->plotRect().topLeft()).y() + (lanes ? 22 : 0);
				if (!phone.item("addLines") || !phone.item("addLines")->isVisible() || touch.width() < 48 || touch.height() < 48
						|| !window.contains(face) || face.top() < area.top() || face.bottom() > plotTop + 2)
					say(QStringLiteral("%1: the button's face %2..%3 x %4..%5, the plot from %6").arg(where).arg(face.left()).arg(face.right())
									.arg(face.top()).arg(face.bottom()).arg(plotTop));
				for (const char *name : { "laneName", "laneValue", "laneMore", "legendChip", "legendMore" })
					for (const QQuickItem *item : visibleNamed(phone.item("chartArea"), QString::fromLatin1(name)))
						if (sceneRect(item).adjusted(0.5, 0.5, -0.5, -0.5).intersects(face)) say(where + QStringLiteral(": over a ") + QLatin1String(name));
				const QQuickItem *turn = phone.item("turnUpright");
				if (turn->isVisible() && face.right() > sceneRect(turn).left() + 14) say(where + QStringLiteral(": over the turn button"));
				if (visibleNamed(phone.item("chartArea"), lanes ? QStringLiteral("laneName") : QStringLiteral("legendChip")).isEmpty())
					say(where + QStringLiteral(": no name left beside it"));
				phone.tap(phone.item("addLines"));
				const QObject *sheet = phone.object("plotSheet");
				if (!sheet || !QTest::qWaitFor([&] { return sheet->property("opened").toBool(); }, 3000)) say(where + QStringLiteral(": no sheet"));
				phone.settle(300);
				int texts = 0;
				const QStringList outside = textsOutside(phone.window, texts);
				if (!outside.isEmpty()) say(where + QStringLiteral(": ") + outside.join(QStringLiteral(", ")));
				if (code == QLatin1String("ar")) {
					const QStringList latin = latinTexts(phone.window);
					if (!latin.isEmpty()) say(where + QStringLiteral(": in English: ") + latin.join(QStringLiteral(", ")));
				}
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	{
		Phone phone(QSize(384, 832));
		PhoneSession *session = connectFake(phone);
		ChartItem *chart = showChart(phone);
		const int volt = modelRow(session, QStringLiteral("SUPPLY_V")), amp = modelRow(session, QStringLiteral("SUPPLY_I"));
		if (session) session->setPlot(volt, true);
		phone.settle(300);
		phone.tap(phone.item("addLines"));
		const QObject *sheet = phone.object("plotSheet");
		(void) QTest::qWaitFor([&] { return sheet && sheet->property("opened").toBool(); }, 3000);
		phone.settle(400);
		const auto isOpen = [&] { return sheet && sheet->property("opened").toBool(); };
		const auto tick = [&](const QString &reg) {
			const QQuickItem *box = within(plotRow(phone, reg), QStringLiteral("plotTick"));
			return box ? box->property("color").value<QColor>() : QColor();
		};
		const auto lineColour = [&](int row) { return chart && session ? chart->lineColour(int(regKey(session->registers()->rows()[row].def))) : QColor(); };
		/* what it lists */
		const RegisterList *list = session ? session->plotList() : nullptr;
		QStringList names, groups;
		for (int i = 0; list && i < list->count(); ++i) {
			names << list->data(list->index(i), RegisterList::NameRole).toString();
			const QString group = list->data(list->index(i), RegisterList::GroupRole).toString();
			if (groups.isEmpty() || groups.last() != group) groups << group;
		}
		if (names.contains(QStringLiteral("MSG_BUFFER")) || names.contains(QStringLiteral("DEVICE_ID")) || !names.contains(QStringLiteral("SUPPLY_I"))
				|| groups.size() != 5 || groups.last() != QLatin1String("Protocol"))
			say(QStringLiteral("it lists %1 (%2)").arg(names.join(QLatin1Char(' ')), groups.join(QStringLiteral(", "))));
		if (!near(tick(QStringLiteral("SUPPLY_V")), lineColour(volt)) || tick(QStringLiteral("SUPPLY_I")).alpha() != 0)
			say(QStringLiteral("the ticks: SUPPLY_V %1, SUPPLY_I %2").arg(tick(QStringLiteral("SUPPLY_V")).name(), tick(QStringLiteral("SUPPLY_I")).name(QColor::HexArgb)));
		/* live */
		const auto value = [&] {
			const QQuickItem *text = within(plotRow(phone, QStringLiteral("SUPPLY_V")), QStringLiteral("plotRowValue"));
			return text ? text->property("text").toString() : QString();
		};
		const QString before = value();
		if (before.isEmpty() || !QTest::qWaitFor([&] { return value() != before; }, 3000)) say(QStringLiteral("SUPPLY_V's value stands at ") + before);
		/* on and off, the sheet open */
		phone.tap(plotRow(phone, QStringLiteral("SUPPLY_I")));
		if (!session || !session->registers()->rows()[amp].plot || !chart || chart->lineCount() != 2 || !isOpen() || !near(tick(QStringLiteral("SUPPLY_I")), lineColour(amp)))
			say(QStringLiteral("a tap: %1 lines, the sheet open %2").arg(chart ? chart->lineCount() : -1).arg(isOpen()));
		phone.tap(plotRow(phone, QStringLiteral("SUPPLY_I")));
		if (!session || session->registers()->rows()[amp].plot || !chart || chart->lineCount() != 1 || !isOpen())
			say(QStringLiteral("a second tap: %1 lines").arg(chart ? chart->lineCount() : -1));
		/* the limit */
		if (session) session->registers()->setPlotLimit(1);
		phone.tap(plotRow(phone, QStringLiteral("SUPPLY_I")));
		if (!session || session->registers()->rows()[amp].plot || !phone.text("plotSaidText").startsWith(QLatin1String("At most ")) || !phone.item("plotSaid")->isVisible())
			say(QStringLiteral("at the limit: \"%1\"").arg(phone.text("plotSaidText")));
		if (session) session->registers()->setPlotLimit(RegisterModel::MAX_PLOTTED);
		/* its own search */
		phone.type("plotSearch", QStringLiteral("press"));
		phone.settle(300);
		if (!plotRow(phone, QStringLiteral("PRESSURE")) || list->count() != 1 || !phone.text("registerSearch").isEmpty()
				|| session->registerList()->count() != session->registerList()->total())
			say(QStringLiteral("the search finds %1, the Registers show %2").arg(list->count()).arg(session->registerList()->count()));
		phone.type("plotSearch", QStringLiteral("no such register"));
		phone.settle(300);
		const QQuickItem *clear = phone.item("plotSheetEmptyButton");
		const bool said = phone.text("plotSheetEmptyTitle") == QLatin1String("No match") && clear && clear->isVisible();
		phone.tap(clear);
		if (!said || list->count() != names.size() || !phone.text("plotSearch").isEmpty()) say(QStringLiteral("no match: said %1, %2 rows after").arg(said).arg(list->count()));
		phone.tap(phone.item("plotSheetClose"));
		if (!QTest::qWaitFor([&] { return sheet && !sheet->property("visible").toBool(); }, 3000)) say(QStringLiteral("its cross does not close it"));
		if (session) {
			session->setPlot(volt, false);
			session->disconnectLink();
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, Lines on the Chart: the button clear of the names, the plot and the turn button at every "
			"size, in lanes and one plot; its sheet has the registers that can be drawn, live, ticked in their lines' colours; a tap "
			"on and off, the limit said, a search of its own %1").arg(bad.join(QStringLiteral(" | "))));
}

/* the cursors in lanes: a line in each lane's plot, none over a header line; their tags in the time axis' row under every
 * plot, 6 dp or more from a time label and never over each other: apart, 5 px apart and crossed; each is dragged by its own tag then too */
void checkCursorTags() {
	QStringList bad;
	for (QSize size : { QSize(384, 832), QSize(844, 390) }) {
		Phone phone(size);
		ChartItem *chart = chartWithUnits(phone, 3);
		if (!chart) continue;
		phone.tap(phone.item("cursorsButton"));
		chartFrame(phone, chart, 2);
		const QString where = sizeText(size);
		const double perPixel = 10.0 / chart->plotRect().width();
		const auto look = [&](const char *when) {
			chartFrame(phone, chart, 2);
			phone.settle(200);
			const QRectF a = sceneRect(within(phone.item("cursorHandleA"), QStringLiteral("cursorFace")));
			const QRectF b = sceneRect(within(phone.item("cursorHandleB"), QStringLiteral("cursorFace")));
			const double foot = chart->mapToScene(chart->plotRect().bottomLeft()).y();
			if (a.top() < foot || b.top() < foot || a.intersected(b).width() > 0.5 || a.left() < 0 || b.right() > size.width())
				bad << QStringLiteral("%1 %2: the tags at %3,%4 and %5,%6 (the plots end at %7)").arg(where, QLatin1String(when))
						.arg(a.left()).arg(a.top()).arg(b.left()).arg(b.top()).arg(foot);
			for (const QQuickItem *label : visibleNamed(phone.item("chartArea"), QStringLiteral("timeLabel")))
				if (sceneRect(label).adjusted(-5.9, 0, 5.9, 0).intersected(a).width() > 0
						|| sceneRect(label).adjusted(-5.9, 0, 5.9, 0).intersected(b).width() > 0)
					bad << QStringLiteral("%1 %2: a tag over, or closer than 6 dp to, \"%3\"").arg(where, QLatin1String(when), label->property("text").toString());
			for (const char *cursor : { "cursorA", "cursorB" }) {
				const QList<QQuickItem *> lines = visibleNamed(phone.item(cursor), QStringLiteral("cursorLine"));
				if (lines.size() != 3) bad << QStringLiteral("%1 %2: %3 lines").arg(where, QLatin1String(when)).arg(lines.size());
				for (int i = 0; i < lines.size() && i < 3; ++i) {
					const ChartLanes::Row &row = chart->laneModel()->rows()[i];
					if (std::fabs(lines[i]->y() - row.plotY) > 0.5 || std::fabs(lines[i]->height() - row.plotHeight) > 0.5)
						bad << QStringLiteral("%1 %2: a cursor's line past its lane's plot").arg(where, QLatin1String(when));
				}
			}
		};
		look("placed");
		/* a cursor through every time of the view: on each time label once */
		for (double t = 0.2; t < 10; t += 1.1) {
			chart->setCursors(t, 9.9);
			look("moved");
		}
		for (double side : { 1.0, -1.0 }) {
			chart->setCursors(5 - side * 2.5 * perPixel, 5 + side * 2.5 * perPixel);
			look(side > 0 ? "5 px apart" : "crossed");
			const double a = chart->cursorA(), b = chart->cursorB();
			/* each by the outer half of its own tag's touch */
			const QRectF tagA = sceneRect(within(phone.item("cursorHandleA"), QStringLiteral("cursorFace")));
			static QPointingDevice *finger = QTest::createTouchDevice();
			const QPointF from = tagA.center(), by(side > 0 ? -60 : 60, 0);
			QTest::touchEvent(phone.window, finger).press(0, from.toPoint(), phone.window.data());
			for (int i = 1; i <= 12; ++i) {
				QTest::touchEvent(phone.window, finger).move(0, (from + by * i / 12).toPoint(), phone.window.data());
				QTest::qWait(16);
			}
			QTest::touchEvent(phone.window, finger).release(0, (from + by).toPoint(), phone.window.data());
			phone.settle(200);
			if (chart->cursorB() != b || std::fabs(chart->cursorA() - a - by.x() * perPixel) > 3 * perPixel)
				bad << QStringLiteral("%1: close, A's tag moved A by %2 s (want %3), B by %4").arg(where).arg(chart->cursorA() - a)
						.arg(by.x() * perPixel).arg(chart->cursorB() - b);
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, the cursors in lanes: a line in each lane's plot and none over a header line, the "
			"tags under the plots, 6 dp or more from a time label and never over each other, close and crossed too, each dragged by its own %1")
			.arg(bad.join(QStringLiteral(" | "))));
}

/* Record in the Chart's bar across, where the header is away: off while not connected; connected, a tap records, the button
 * shows the time so far, a second tap stops */
void checkChartRecord() {
	Phone phone(QSize(760, 384));
	QObject *off = phone.item("chartRecord");
	showChart(phone);
	const bool offAtFirst = off && !off->property("enabled").toBool();
	PhoneSession *session = connectFake(phone);
	showChart(phone);
	phone.window->setProperty("chartBars", false);
	phone.settle(300);
	QQuickItem *record = phone.item("chartRecord");
	const QString before = record ? record->property("text").toString() : QString();
	phone.tap(record);
	const bool runs = QTest::qWaitFor([&] { return session && session->recording(); }, 3000);
	const QString during = record ? record->property("text").toString() : QString();
	phone.tap(record);
	const bool stopped = QTest::qWaitFor([&] { return session && !session->recording(); }, 3000);
	check(offAtFirst && before == QLatin1String("Record") && runs && during.contains(QLatin1Char(':')) && stopped,
			QStringLiteral("phone, Record across: in the Chart's bar, off while not connected (%1), a tap records (%2: \"%3\" -> "
					"\"%4\"), a second stops (%5)").arg(offAtFirst).arg(runs).arg(before, during).arg(stopped));
	if (session) session->disconnectLink();
}

/* A stand-in between the phone and the fake device that passes the bytes both ways, and while `stall` is on keeps the
 * requests from the device (every one of them times out), as a board busy or a cable that loses frames would. On a
 * thread of its own. */
class StallingProxy : public QObject {
public:
	std::atomic<bool> stall{ false };
	std::atomic<quint16> port{ 0 };

	void start() {
		auto *server = new QTcpServer(this);
		QObject::connect(server, &QTcpServer::newConnection, this, [this, server] {
			while (QTcpSocket *client = server->nextPendingConnection()) {
				auto *device = new QTcpSocket(client);
				device->connectToHost(QStringLiteral("127.0.0.1"), FAKE_DEVICE_PORT);
				QObject::connect(client, &QTcpSocket::readyRead, device, [this, client, device] {
					const QByteArray bytes = client->readAll();
					if (!stall) device->write(bytes);
				});
				QObject::connect(device, &QTcpSocket::readyRead, client, [client, device] { client->write(device->readAll()); });
				QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
			}
		});
		if (server->listen(QHostAddress::LocalHost)) port = server->serverPort();
	}
};

/* the link's health in the Connect drawer, as the desktop's status bar: under the state, live, "Latency 0.8 ms · TX 271
 * · RX 271 · Timeouts 0 · Errors 0 · Bad frames 0" from the engine's counters (TX growing as it polls); the pill green */
void checkLinkHealth() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	QTest::qWait(1200);
	phone.openDrawer();
	const QQuickItem *health = phone.item("linkHealth");
	const QString first = phone.text("linkHealth");
	QTest::qWait(1200);
	const QString later = phone.text("linkHealth");
	static const QRegularExpression form(QStringLiteral(
			"^Latency \\d+\\.\\d ms · TX (\\d+) · RX (\\d+) · Timeouts 0 · Errors 0 · Bad frames 0$"));
	const QRegularExpressionMatch a = form.match(first), b = form.match(later);
	const bool grows = a.hasMatch() && b.hasMatch() && b.captured(1).toLongLong() > a.captured(1).toLongLong()
			&& b.captured(2).toLongLong() > 0;
	const QQuickItem *state = phone.item("linkText");
	const bool under = health && state && sceneRect(health).top() >= sceneRect(state).bottom() - 0.5;
	/* its parts wrap whole: a dot shown only between two parts on one line, never at a line's start or end */
	const QList<QQuickItem *> parts = visibleNamed(const_cast<QQuickItem *>(health), QStringLiteral("linkHealthPart"));
	QStringList dots;
	int lines = parts.isEmpty() ? 0 : 1;
	for (int i = 0; i < parts.size(); ++i) {
		const QQuickItem *dot = within(parts[i], QStringLiteral("linkHealthDot"));
		const bool shown = dot && dot->opacity() > 0.5;
		const bool sameLine = i + 1 < parts.size() && std::fabs(parts[i + 1]->y() - parts[i]->y()) < 0.5;
		if (i + 1 < parts.size() && !sameLine) ++lines;
		if (shown != sameLine) dots << QStringLiteral("part %1: dot %2, next on the same line %3").arg(i).arg(shown).arg(sameLine);
	}
	const bool wrapsWhole = parts.size() == 6 && dots.isEmpty();
	const QQuickItem *trouble = phone.item("linkTroubleRow");
	const bool calm = trouble && !trouble->isVisible() && session && !session->linkTroubled()
			&& phone.window->property("linkTone").toString() == QLatin1String("good");
	phone.closeDrawer();
	if (session) session->disconnectLink();
	(void) waitForState(session, PhoneSession::Off, 3000);
	phone.openDrawer();
	const bool goneOff = health && !health->isVisible();
	phone.closeDrawer();
	check(grows && under && wrapsWhole && calm && goneOff,
			QStringLiteral("phone, link health: the drawer's line under the state as the desktop's status bar, live (\"%1\" "
					"then \"%2\"), its parts wrapped whole on %3 lines with a dot only between two on one line %4, the pill "
					"green with nothing rising, gone when not connected (%5)").arg(first, later).arg(lines)
					.arg(dots.join(QStringLiteral(", "))).arg(goneOff));
}

/* timeouts rising: the pill in the warning's colour and the drawer saying why ("Timeouts +n in the last 5 s", amber, its
 * mark); after a quiet period (QUIET_MS) green again, the line gone */
void checkLinkTrouble() {
	OnThread<StallingProxy> proxy;
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone, proxy.stand->port);
	QTest::qWait(1000);
	const bool goodFirst = session && !session->linkTroubled() && phone.window->property("linkTone").toString() == QLatin1String("good");
	proxy.stand->stall = true;
	const bool troubled = QTest::qWaitFor([&] { return session && session->linkTroubled(); }, 4000);
	proxy.stand->stall = false;
	const QString tone = phone.window->property("linkTone").toString();
	const QQuickItem *pillDot = phone.item("linkPillDot");
	const bool amberDot = pillDot && near(pillDot->property("color").value<QColor>(), themeColor(&ThemeColors::warn), 2);
	phone.openDrawer();
	const QQuickItem *row = phone.item("linkTroubleRow");
	const QString why = phone.text("linkTrouble");
	const bool said = row && row->isVisible() && why.startsWith(QLatin1String("The link is struggling: Timeouts +"))
			&& why.endsWith(QLatin1String("in the last 5 s"));
	const QQuickItem *state = phone.item("linkText");
	const bool stateAmber = state && near(state->property("color").value<QColor>(), themeColor(&ThemeColors::warn), 2);
	phone.closeDrawer();
	QElapsedTimer quiet;
	quiet.start();
	const bool well = QTest::qWaitFor([&] { return session && !session->linkTroubled(); }, 9000);
	const qint64 tookMs = quiet.elapsed();
	const QString toneAfter = phone.window->property("linkTone").toString();
	phone.openDrawer();
	const bool lineGone = row && !row->isVisible();
	phone.closeDrawer();
	check(goodFirst && troubled && tone == QLatin1String("busy") && amberDot && said && stateAmber && well
					&& toneAfter == QLatin1String("good") && lineGone && session && session->connected(),
			QStringLiteral("phone, link trouble: requests kept from the device turn the pill amber (%1, its dot %2) and the "
					"drawer says why (\"%3\", the state amber %4); %5 ms after they pass again it is green (%6), the line gone %7")
					.arg(tone).arg(amberDot).arg(why).arg(stateAmber).arg(tookMs).arg(toneAfter).arg(lineGone));
	if (session) session->disconnectLink();
}

/* the time axis in clock times, as the desktop's (17:50:50): each label is the clock time of its grid line (the chart's
 * epoch plus its time), at 10 s, 1 min and 5 min, across and upright; labels never overlap (a gap of 8 dp or more
 * between two), and a narrower plot has fewer of them; the cursors' readouts say clock times too */
void checkChartClockTimes() {
	QStringList seen, bad;
	static const QRegularExpression clockForm(QStringLiteral("^\\d\\d:\\d\\d:\\d\\d(\\.\\d{1,3})?$"));
	QMap<QString, int> counts;
	for (QSize size : { QSize(760, 384), QSize(384, 832), QSize(320, 640) }) {
		Phone phone(size);
		ChartItem *chart = chartWithFedLines(phone, 2);
		for (double window : { 10.0, 60.0, 300.0 }) {
			if (chart) chart->setWindowSeconds(window);
			chartFrame(phone, chart, 3);
			phone.settle(200);
			QList<QQuickItem *> labels = visibleNamed(phone.item("chartArea"), QStringLiteral("timeLabel"));
			std::sort(labels.begin(), labels.end(), [](QQuickItem *a, QQuickItem *b) { return sceneRect(a).left() < sceneRect(b).left(); });
			const QString where = QStringLiteral("%1 %2 s").arg(sizeText(size)).arg(window);
			for (int i = 0; i < labels.size(); ++i) {
				const QString text = labels[i]->property("text").toString();
				const double at = labels[i]->x() + labels[i]->width() / 2;
				const double t = chart->viewStart() + (at - chart->plotRect().left()) / chart->plotRect().width()
						* (chart->viewEnd() - chart->viewStart());
				const QDateTime want = QDateTime::fromMSecsSinceEpoch(chart->epochMs() + qint64(std::llround(t * 1000)));
				const QDateTime got = QDateTime(want.date(), QTime::fromString(text.left(8), QStringLiteral("HH:mm:ss")));
				if (!clockForm.match(text).hasMatch() || std::llabs(got.msecsTo(want)) > 1500)
					bad << QStringLiteral("%1: \"%2\" at %3 (want about %4)").arg(where, text).arg(at)
								   .arg(want.toString(QStringLiteral("HH:mm:ss.zzz")));
				if (i > 0 && sceneRect(labels[i]).left() < sceneRect(labels[i - 1]).right() + 8)
					bad << QStringLiteral("%1: \"%2\" and \"%3\" closer than 8 dp").arg(where, labels[i - 1]->property("text").toString(), text);
			}
			if (labels.size() < (size.width() >= 384 ? 2 : 1)) bad << QStringLiteral("%1: %2 labels").arg(where).arg(labels.size());
			counts[QStringLiteral("%1/%2").arg(size.width()).arg(window)] = int(labels.size());
			seen << QStringLiteral("%1: %2 (%3)").arg(where).arg(labels.size())
							.arg(labels.isEmpty() ? QString() : labels.first()->property("text").toString());
		}
		if (chart && size.width() == 760) {
			chart->setWindowSeconds(10);
			chart->setCursors(2.25, 7.5);
			phone.settle(300);
			const QString a = chart->cursorAText();
			const QString wantA = QDateTime::fromMSecsSinceEpoch(chart->epochMs() + 2250).toString(QStringLiteral("HH:mm:ss.zzz")).chopped(1);
			if (a != wantA) bad << QStringLiteral("cursor A \"%1\", want \"%2\"").arg(a, wantA);
			seen << QStringLiteral("A %1").arg(a);
		}
	}
	for (double window : { 10.0, 60.0, 300.0 })
		if (counts.value(QStringLiteral("320/%1").arg(window)) > counts.value(QStringLiteral("760/%1").arg(window)))
			bad << QStringLiteral("%1 s: more labels at 320 dp than at 760").arg(window);
	check(bad.isEmpty(), QStringLiteral("phone, chart's time: clock times as the desktop's on the axis and in the cursors' "
			"readouts, labels never closer than 8 dp, fewer on a narrower plot (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* part C's pictures for the eye (not checks): <prefix>_<en|ar>_<dark|light>_<name>.png, at the owner's phone across
 * (760 x 384) and upright (384 x 832): c9_two_<across|upright> (two registers polled), c9_six_* (six: whole chips and
 * "+N"), c9_lines_* (the Lines sheet), c9_measure_* (Measure over the view), c9_measureab_* (over A to B), c9_health
 * (the drawer, the link well), c9_trouble (requests kept from the device: the pill amber, the drawer saying why).
 * EVRE_PHONE_ONLY=partc saves only these */
void savePartCPictures(const QString &prefix) {
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const QString name = QStringLiteral("%1_%2_%3_").arg(prefix, code, dark ? "dark" : "light");
			for (QSize size : { QSize(760, 384), QSize(384, 832) }) {
				const QString form = size.width() > size.height() ? QStringLiteral("across") : QStringLiteral("upright");
				Phone phone(size);
				PhoneSession *session = connectFake(phone);
				ChartItem *chart = showChart(phone);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(6000);
				phone.grab().save(name + QStringLiteral("c9_two_%1.png").arg(form));
				for (const char *reg : { "SUPPLY_I", "PRESSURE", "SETPOINT", "MOTOR_SPEED" }) {
					const int more = modelRow(session, QLatin1String(reg));
					if (session && more >= 0) session->setPlot(more, true);
				}
				QTest::qWait(3000);
				phone.grab().save(name + QStringLiteral("c9_six_%1.png").arg(form));
				if (QObject *sheet = phone.object("linesSheet")) QMetaObject::invokeMethod(sheet, "open");
				phone.settle(700);
				phone.grab().save(name + QStringLiteral("c9_lines_%1.png").arg(form));
				pressBack(phone);
				phone.settle(500);
				phone.tap(phone.item("measureButton"));
				QTest::qWait(1200);
				phone.grab().save(name + QStringLiteral("c9_measure_%1.png").arg(form));
				phone.tap(phone.item("cursorsButton"));
				QTest::qWait(1000);
				phone.grab().save(name + QStringLiteral("c9_measureab_%1.png").arg(form));
				pressBack(phone);
				phone.settle(500);
				phone.tap(phone.item("cursorsButton"));
				if (form == QLatin1String("upright")) {
					phone.openDrawer();
					phone.reveal(phone.item("linkHealth"));
					phone.settle(300);
					phone.grab().save(name + QStringLiteral("c9_health.png"));
					phone.closeDrawer();
				}
				if (session) session->disconnectLink();
			}
			{
				OnThread<StallingProxy> proxy;
				Phone phone(QSize(384, 832));
				PhoneSession *session = connectFake(phone, proxy.stand->port);
				QTest::qWait(1000);
				proxy.stand->stall = true;
				(void) QTest::qWaitFor([&] { return session && session->linkTroubled(); }, 4000);
				QTest::qWait(1500);
				proxy.stand->stall = false;
				phone.openDrawer();
				phone.reveal(phone.item("linkTroubleRow"));
				phone.settle(300);
				phone.grab().save(name + QStringLiteral("c9_trouble.png"));
				phone.closeDrawer();
				if (session) session->disconnectLink();
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* ---- part D of the design pass: shapes (rounded squares, no pills or circles), the press without a ripple, the drawer */

/* a finger held on `at` for `ms`, `during` called while it is down (then lifted) */
void holdPress(const Phone &phone, QPointF at, int ms, const std::function<void()> &during) {
	static QPointingDevice *finger = QTest::createTouchDevice();
	QTest::touchEvent(phone.window, finger).press(0, at.toPoint(), phone.window.data());
	QTest::qWait(ms);
	if (during) during();
	QTest::touchEvent(phone.window, finger).release(0, at.toPoint(), phone.window.data());
	phone.settle();
}

/* a ComboBox's popup closed (the language list) */
void closeComboPopup(QObject *box) {
	if (!box) return;
	if (QObject *popup = box->property("popup").value<QObject *>()) QMetaObject::invokeMethod(popup, "close");
}

/* an item's name for a check's text: its objectName, else its nearest named parent's with its class */
QString itemName(const QQuickItem *item) {
	for (const QQuickItem *up = item; up; up = up->parentItem())
		if (!up->objectName().isEmpty())
			return up == item ? up->objectName()
							  : QStringLiteral("%1 in %2").arg(QLatin1String(item->metaObject()->className()), up->objectName());
	return QLatin1String(item->metaObject()->className());
}

/* the item's opacity as drawn: its own times its parents' */
double drawnOpacity(const QQuickItem *item) {
	double opacity = 1;
	for (const QQuickItem *up = item; up; up = up->parentItem()) opacity *= up->opacity();
	return opacity;
}

/* The Rectangles drawn as a pill or a circle: a corner's radius half the smaller side or more. Not counted: what stays
 * round on purpose (a Switch's track and thumb and the busy indicator, Material's; a drawn icon's strokes, whose round
 * ends are a line's ends, and its magnifier's lens),
 * lines under 4 dp, and what draws nothing (no fill, no edge) */
QStringList roundShapes(QQuickWindow *window, int &seen) {
	static const QStringList kept{ QStringLiteral("iconStroke"), QStringLiteral("iconLens") };
	QStringList found;
	const QRectF view(0, 0, window->width(), window->height());
	forEachItem(topItem(window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickRectangle") || !item->isVisible() || drawnOpacity(item) < 0.02) return;
		const double w = item->width(), h = item->height();
		if (w <= 0 || h <= 0 || !view.intersects(sceneRect(item))) return;
		const QColor fill = item->property("color").value<QColor>();
		const QObject *border = item->property("border").value<QObject *>();
		const bool edged = border && border->property("width").toDouble() > 0
				&& border->property("color").value<QColor>().alpha() > 0;
		if (fill.alpha() == 0 && !edged && !item->property("gradient").isValid()) return;
		++seen;
		double radius = item->property("radius").toDouble();
		for (const char *corner : { "topLeftRadius", "topRightRadius", "bottomLeftRadius", "bottomRightRadius" })
			radius = std::max(radius, item->property(corner).toDouble());
		const double smaller = std::min(w, h);
		if (smaller < 4 || radius < smaller / 2 - 0.01) return;
		for (const QQuickItem *up = item; up; up = up->parentItem())
			if (up->inherits("QQuickSwitch") || up->inherits("QQuickBusyIndicator") || kept.contains(up->objectName())) return;
		found << QStringLiteral("%1 (%2 x %3, radius %4)").arg(itemName(item)).arg(w).arg(h).arg(radius);
	});
	found.removeDuplicates();
	return found;
}

/* Every pill and circle a rounded square (the owner, 2026-11-16: "square with rounded corners is much better"): on
 * every screen (the Registers, connected with a line on the chart and not connected, a register's sheet and an enum's,
 * the Chart with six lines and the cursors on, the Lines and Measure sheets, a chip's menu, the window's menu, the
 * Monitor and a frame's sheet, the Log, the drawer at its top and its foot, the language list, the Help) upright and
 * across, no Rectangle drawn has a corner's radius of half its smaller side or more but for those kept round (a
 * Switch's parts, the busy indicator, an icon's strokes and lens); Material's controls' corners small
 * (the window's Material.roundedScale SmallScale) */
void checkShapes() {
	QStringList seen, bad;
	int scale = -1;
	for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
		const QString form = size.width() > size.height() ? QStringLiteral("across") : QStringLiteral("upright");
		Phone phone(size);
		if (scale < 0) {
			const QQmlProperty rounded(phone.window, QStringLiteral("Material.roundedScale"), qmlContext(phone.window));
			scale = rounded.isValid() ? rounded.read().toInt() : -2;
		}
		auto walk = [&](const QString &what) {
			int rectangles = 0;
			const QStringList round = roundShapes(phone.window, rectangles);
			seen << QStringLiteral("%1 %2: %3").arg(form, what).arg(rectangles);
			for (const QString &r : round) bad << QStringLiteral("%1 %2: %3").arg(form, what, r);
		};
		PhoneSession *session = connectFake(phone);
		if (session) session->setWritesEnabled(true);
		const int supply = modelRow(session, QStringLiteral("SUPPLY_V"));
		if (session && supply >= 0) session->setPlot(supply, true);
		QTest::qWait(1200);
		walk(QStringLiteral("registers"));
		openSheet(phone, QStringLiteral("SUPPLY_V"));
		phone.settle(800);
		walk(QStringLiteral("a register's sheet"));
		closeSheet(phone);
		openSheet(phone, QStringLiteral("LED_MODE"));
		walk(QStringLiteral("an enum's sheet"));
		closeSheet(phone);
		search(phone, QString());
		ChartItem *chart = showChart(phone);
		for (const char *reg : { "TEMPERATURE", "PRESSURE", "SUPPLY_I", "SETPOINT", "MOTOR_SPEED" }) {
			const int row = modelRow(session, QLatin1String(reg));
			if (session && row >= 0) session->setPlot(row, true);
		}
		if (chart) chart->setWindowSeconds(10);
		QTest::qWait(2500);
		phone.tap(phone.item("cursorsButton"));
		phone.settle(600);
		walk(QStringLiteral("chart, cursors on"));
		phone.tap(phone.item("chartMore"));
		phone.settle(500);
		walk(QStringLiteral("chart, the more menu"));
		if (QObject *menu = phone.object("moreMenu")) QMetaObject::invokeMethod(menu, "close");
		phone.settle(400);
		if (QObject *sheet = phone.object("linesSheet")) QMetaObject::invokeMethod(sheet, "open");
		phone.settle(600);
		walk(QStringLiteral("Lines sheet"));
		pressBack(phone);
		phone.tap(phone.item("laneLine"));
		phone.settle(500);
		walk(QStringLiteral("a line's menu"));
		if (QObject *menu = phone.object("chipMenu")) QMetaObject::invokeMethod(menu, "close");
		phone.settle(400);
		phone.tap(phone.item("cursorsButton"));
		phone.tap(phone.item("windowButton"));
		phone.settle(500);
		walk(QStringLiteral("the window's menu"));
		if (QObject *menu = phone.object("windowMenu")) QMetaObject::invokeMethod(menu, "close");
		phone.settle(400);
		phone.tap(phone.item("tabMonitor"));
		QTest::qWait(1200);
		phone.tap(phone.item("monitorPause"));
		phone.settle(300);
		walk(QStringLiteral("Monitor"));
		QQuickItem *frame = nullptr;
		for (QQuickItem *row : visibleNamed(phone.item("monitorList"), QStringLiteral("frameRow")))
			if (!frame && sceneRect(row).top() > 120 && sceneRect(row).bottom() < phone.window->height() - 80) frame = row;
		phone.tap(frame);
		phone.settle(700);
		walk(QStringLiteral("a frame's sheet"));
		pressBack(phone);
		phone.tap(phone.item("monitorPause"));
		if (LogModel *log = session ? session->log() : nullptr) {
			log->add(LogModel::Warning, QStringLiteral("the map is for device 0x1002, this is 0x1001"));
			log->add(LogModel::Error, QStringLiteral("write refused: NOWHERE = 1 (01 at 0xD0F0): offset out of range"));
		}
		phone.tap(phone.item("tabLog"));
		phone.settle(400);
		walk(QStringLiteral("Log"));
		phone.tap(phone.item("tabRegisters"));
		phone.openDrawer();
		walk(QStringLiteral("Connect"));
		phone.closeDrawer();
		phone.openSettings();
		phone.reveal(phone.item("keepScreenSwitch"));
		phone.settle(300);
		walk(QStringLiteral("Settings"));
		phone.tap(phone.item("languageBox"));
		phone.settle(500);
		walk(QStringLiteral("the language list"));
		closeComboPopup(phone.object("languageBox"));
		phone.settle(300);
		phone.closeSettings();
		if (session) session->disconnectLink();
		phone.settle(500);
		walk(QStringLiteral("registers, not connected"));
		phone.openDrawer();
		walk(QStringLiteral("Connect, not connected"));
		phone.closeDrawer();
		openHelp(phone);
		walk(QStringLiteral("Help"));
		pressBack(phone);
	}
	check(bad.isEmpty() && scale == 8,
			QStringLiteral("phone, shapes: no pill or circle on any screen, upright and across (rounded squares; kept "
						   "round: a Switch's parts, the busy indicator, an icon's strokes and lens, the radio); the "
						   "window's Material.roundedScale %1 (SmallScale 8) [Rectangles drawn: %2] %3")
					.arg(scale).arg(seen.join(QStringLiteral(", ")), bad.join(QStringLiteral(" | "))));
}

/* the Ripples drawn as a growing circle now: Material's press (pressed), or a Switch's halo (active) */
QStringList ripplesPressed(QQuickWindow *window, int &count) {
	QStringList found;
	forEachItem(topItem(window), [&](QQuickItem *item) {
		if (!item->inherits("QQuickMaterialRipple")) return;
		++count;
		if (!item->isVisible()) return;
		const QQuickItem *indicator = item->parentItem();
		const bool halo = indicator && indicator->parentItem() && indicator->parentItem()->inherits("QQuickSwitch");
		if (item->property("pressed").toBool() || (halo && item->property("active").toBool())) found << itemName(item);
	});
	return found;
}

/* pixels of `after` that differ from `before` (by more than `tolerance` in a channel) outside `keep` (logical) */
int changedOutside(const QImage &before, const QImage &after, const QRectF &keep, int tolerance = 24) {
	if (before.size() != after.size()) return -1;
	const qreal dpr = after.devicePixelRatio();
	const QRect inner = QRectF(keep.x() * dpr, keep.y() * dpr, keep.width() * dpr, keep.height() * dpr).toAlignedRect();
	int changed = 0;
	for (int y = 0; y < after.height(); ++y)
		for (int x = 0; x < after.width(); ++x) {
			if (inner.contains(x, y)) continue;
			const QColor a = before.pixelColor(x, y), b = after.pixelColor(x, y);
			if (std::abs(a.red() - b.red()) > tolerance || std::abs(a.green() - b.green()) > tolerance
					|| std::abs(a.blue() - b.blue()) > tolerance)
				++changed;
		}
	return changed;
}

/* A press without a circle (the owner, on the real phone: a long press on the Registers list drew a grey circle three
 * rows high over the rows around, a section's header and the gaps: the row's Ripple, unclipped). A finger held 1 s on
 * each kind of item: a register's row, a group's header, a Button, a ToolButton, a tab, a filter chip, a Switch, a
 * ComboBox, a menu's item, a sheet's Plot. While it is down no Ripple runs its wave (none pressed, no Switch's halo)
 * and nothing is drawn outside the pressed item's rectangle; the row's tint is at its far corner at once (60 ms: a
 * circle from the finger would be small yet), and gone 600 ms after the finger lifts */
void checkPressShape() {
	QStringList seen, bad;
	int ripples = 0;
	auto hold = [&](const Phone &phone, QQuickItem *item, const QString &what, bool still, int most = 5000) {
		if (!item || !item->isVisible()) {
			bad << QStringLiteral("%1: not found").arg(what);
			return;
		}
		phone.reveal(item);
		const QRectF r = sceneRect(item);
		/* the pointer over the item first: a desktop's hover (a tap's leftover on the button that opened a menu) moved
		 * by the press is no press drawn outside */
		QTest::mouseMove(phone.window, r.center().toPoint());
		phone.settle(500);
		const QImage before = phone.grab();
		QStringList pressed;
		int outside = 0;
		/* looked at four times while it is held: a ripple's circle grows from the press and, past a long press,
		 * fades (the owner's "fading circle") */
		static QPointingDevice *finger = QTest::createTouchDevice();
		QTest::touchEvent(phone.window, finger).press(0, r.center().toPoint(), phone.window.data());
		QElapsedTimer held;
		held.start();
		for (int step = 0; step < 4 && (step == 0 || held.elapsed() < most); ++step) {
			QTest::qWait(step == 0 ? 150 : 280);
			pressed << ripplesPressed(phone.window, ripples);
			if (still) outside = std::max(outside, changedOutside(before, phone.grab(), r.adjusted(-3, -3, 3, 3)));
		}
		QTest::touchEvent(phone.window, finger).release(0, r.center().toPoint(), phone.window.data());
		phone.settle();
		pressed.removeDuplicates();
		seen << QStringLiteral("%1 (%2 changed outside)").arg(what).arg(still ? QString::number(outside) : QStringLiteral("-"));
		if (!pressed.isEmpty() || outside != 0)
			bad << QStringLiteral("%1: ripples pressed %2, pixels changed outside %3").arg(what, pressed.join(QLatin1Char(',')))
						   .arg(outside);
	};
	{
		Phone phone(QSize(384, 832));
		phone.settle(500);
		while (PhoneSession *session = phone.session()) { /* the strip as with no device yet: its button opens Connect */
			if (session->recents().isEmpty()) break;
			session->forgetRecent(0);
		}
		/* a long press pins the row's register: a little down the list the new tile moves no row */
		if (QQuickItem *list = phone.item("registerList")) list->setProperty("contentY", list->property("originY").toDouble() + 20);
		phone.settle(200);
		const auto unpin = [&] {
			PhoneSession *session = phone.session();
			if (session) session->setPin(modelRow(session, QStringLiteral("DEVICE_ID")), false);
			phone.settle(300);
		};
		/* the owner's case: the row tinted at once to its far corner, nothing outside, gone after */
		QQuickItem *row = regRow(phone, QStringLiteral("DEVICE_ID"));
		if (row) {
			const QRectF r = sceneRect(row);
			const QPointF corner(r.left() + 3, r.top() + 3);
			const QPoint finger = at(row, row->width() * 0.6, row->height() / 2).toPoint();
			const QImage before = phone.grab();
			/* held past a long press (no tap: the sheet stays closed), looked at 60 ms in */
			static QPointingDevice *touch = QTest::createTouchDevice();
			QTest::touchEvent(phone.window, touch).press(0, finger, phone.window.data());
			QTest::qWait(60);
			const QColor early = Phone::pixel(phone.grab(), corner);
			QTest::qWait(940);
			QTest::touchEvent(phone.window, touch).release(0, finger, phone.window.data());
			QTest::qWait(600);
			const QColor rest = Phone::pixel(before, corner), after = Phone::pixel(phone.grab(), corner);
			if (sheetOpen(phone)) closeSheet(phone);
			const bool atOnce = distance(early, rest) >= 8, gone = distance(after, rest) <= 3;
			seen << QStringLiteral("row's corner %1 at rest, %2 at 60 ms, %3 600 ms after").arg(rest.name(), early.name(), after.name());
			if (!atOnce || !gone) bad << QStringLiteral("row's tint: at once %1, gone %2").arg(atOnce).arg(gone);
		}
		unpin();
		phone.settle(4500); /* what was pinned, said at the screen's foot, gone */
		/* looked at before the long press pins it: the tile and the word at the foot are no press drawn outside */
		hold(phone, regRow(phone, QStringLiteral("DEVICE_ID")), QStringLiteral("a register's row"), true, 400);
		if (sheetOpen(phone)) closeSheet(phone);
		/* on a slow machine the hold was a long press after all: its tile and its word gone before the next */
		if (PhoneSession *session = phone.session(); session && session->pins()->rowCount() > 0) {
			unpin();
			phone.settle(4500);
		}
		hold(phone, groupHeader(phone, QStringLiteral("System")), QStringLiteral("a group's header"), true);
		hold(phone, phone.item("registersConnect"), QStringLiteral("a Button (Connect…)"), true);
		pressBack(phone);
		hold(phone, phone.item("settingsButton"), QStringLiteral("a ToolButton (Settings)"), true);
		pressBack(phone);
		hold(phone, phone.item("tabLog"), QStringLiteral("a tab (Log)"), true);
		phone.settle(600); /* the Log's screen in: its fade ended */
		hold(phone, phone.item("logLevel0"), QStringLiteral("a filter chip (Info)"), true);
		phone.tap(phone.item("logLevel0"));
		phone.tap(phone.item("tabRegisters"));
		phone.openSettings();
		hold(phone, phone.item("reconnectSwitch"), QStringLiteral("a Switch (Reconnect)"), true);
		phone.tap(phone.item("reconnectSwitch"));
		hold(phone, phone.item("languageBox"), QStringLiteral("a ComboBox (Language)"), true);
		closeComboPopup(phone.object("languageBox"));
		phone.settle(300);
		phone.closeSettings();
		openSheet(phone, QStringLiteral("SUPPLY_I"));
		hold(phone, phone.item("sheetPlot"), QStringLiteral("a sheet's Plot"), true);
		closeSheet(phone);
		search(phone, QString());
		showChart(phone);
		/* held: the time axis still */
		phone.tap(phone.item("holdButton"));
		phone.tap(phone.item("windowButton"));
		phone.settle(500);
		hold(phone, phone.item("window60"), QStringLiteral("a menu's item (1 min)"), true);
		phone.settle(300);
	}
	check(bad.isEmpty() && ripples > 0,
			QStringLiteral("phone, a press: no circle (a finger held 1 s on each kind of item: no Ripple's wave, no Switch's "
						   "halo, nothing drawn outside the item; the row's tint at its far corner at once and gone after "
						   "the release; %1 Ripples met) (%2) %3")
					.arg(ripples).arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Settings' switch rows never cut their name: across (760 x 384) and upright, English and Arabic, "Keep the screen
 * on while connected" wraps to a second line rather than end in "...", inside its row, the switch at the end in the
 * middle of the two lines */
void checkSwitchRowsWrap() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(760, 384), QSize(384, 832) }) {
			Phone phone(size);
			phone.openSettings();
			phone.reveal(phone.item("keepScreenSwitch"));
			phone.settle(300);
			for (QQuickItem *name : visibleNamed(phone.item("settingsFlick"), QStringLiteral("switchRowName"))) {
				const QQuickItem *toggle = nullptr;
				for (QQuickItem *sibling : name->parentItem()->childItems())
					if (sibling->inherits("QQuickSwitch")) toggle = sibling;
				const QRectF n = sceneRect(name), t = sceneRect(toggle);
				const bool cut = name->property("truncated").toBool();
				const int lines = name->property("lineCount").toInt();
				const bool inside = name->property("contentHeight").toDouble() <= name->height() + 1
						&& name->property("contentWidth").toDouble() <= name->width() + 1;
				const bool middle = toggle && std::fabs(n.center().y() - t.center().y()) <= 1.5;
				seen << QStringLiteral("%1 %2 x %3 \"%4\": %5 lines").arg(code).arg(size.width()).arg(size.height())
								.arg(name->property("text").toString().left(20)).arg(lines);
				if (cut || !inside || !middle || lines > 2 || n.height() < 47.5)
					bad << QStringLiteral("%1 %2 \"%3\": cut %4, inside %5, the switch in its middle %6, lines %7, high %8")
								   .arg(code).arg(size.width()).arg(name->property("text").toString()).arg(cut).arg(inside)
								   .arg(middle).arg(lines).arg(n.height());
			}
			int texts = 0;
			for (const QString &t : textsOutside(phone.window, texts)) bad << code + QStringLiteral(" text: ") + t;
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty() && seen.size() >= 16,
			QStringLiteral("phone, Settings: a switch's name wraps to two lines rather than end in \"...\" (Keep the screen on "
						   "while connected across), the switch in the middle of them, both languages (%1) %2")
					.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Settings opens at its top every time, however far down it was left; Connect too, its first group in sight */
void checkDrawerOpensAtTop() {
	QStringList seen, bad;
	Phone phone(QSize(384, 600));
	for (const bool connect : { true, false }) {
		const char *name = connect ? "drawerFlick" : "settingsFlick";
		const auto open = [&] { connect ? phone.openDrawer() : phone.openSettings(); };
		const auto close = [&] { connect ? phone.closeDrawer() : phone.closeSettings(); };
		open();
		QQuickItem *flick = phone.item(name);
		const double most = flick ? flick->property("contentHeight").toDouble() - flick->height() : 0;
		if (flick) flick->setProperty("contentY", most);
		phone.settle(200);
		close();
		open();
		const double again = flick ? flick->property("contentY").toDouble() : -1;
		close();
		seen << QStringLiteral("%1 left %2 dp down, again at %3").arg(QLatin1String(name)).arg(most).arg(again);
		if (most < 50 && !connect) bad << QStringLiteral("nothing to scroll");
		if (again != 0) bad << QLatin1String(name);
	}
	check(bad.isEmpty(), QStringLiteral("phone, drawers: Connect and Settings open at their top each time (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(", "))));
}

/* the text's rectangle of a MenuItem (its IconLabel's Text), in the window */
QRectF menuItemText(QQuickItem *menuItem) {
	QRectF found;
	forEachItem(menuItem, [&](QQuickItem *item) {
		if (found.isEmpty() && item->inherits("QQuickText") && !item->property("text").toString().isEmpty()) {
			const double w = item->property("contentWidth").toDouble();
			const QRectF r = sceneRect(item);
			/* the text as laid out in its item: at its right with right alignment */
			const int side = item->property("effectiveHorizontalAlignment").toInt();
			found = QRectF((side & Qt::AlignRight) != 0 ? r.right() - w : (side & Qt::AlignHCenter) != 0 ? r.center().x() - w / 2 : r.left(),
					r.top(), w, r.height());
		}
	});
	return found;
}

/* In Arabic every list's popup reads from the right, as the drawer and the screens do: the ComboBoxes' (baud rate,
 * map, language) and the Chart's menus (the window's, a chip's); each item's text nearer its right edge than its left,
 * in English nearer its left */
void checkPopupsMirrored() {
	QStringList seen, bad;
	FakeUsbBridge bridge; /* a device plugged in: the baud rate's list shows with it */
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		Phone phone(PORTRAIT);
		auto inspect = [&](const QString &what, QObject *popup) {
			const bool opened = popup && QTest::qWaitFor([&] { return popup->property("opened").toBool(); }, 3000);
			phone.settle(200);
			int items = 0, wrong = 0;
			forEachItem(topItem(phone.window), [&](QQuickItem *item) {
				if (!item->inherits("QQuickMenuItem") || !item->isVisible()) return;
				const QRectF r = sceneRect(item);
				QRectF t = menuItemText(item);
				if (t.isEmpty()) return;
				++items;
				/* a square of a few side by side: its words in its middle */
				if (std::fabs((t.left() - r.left()) - (r.right() - t.right())) <= 2 && r.width() < 130) return;
				/* its icon is a part of it: from the icon's edge */
				if (const QQuickItem *icon = within(item, QStringLiteral("menuRowIcon")); icon && icon->isVisible()) t = t.united(sceneRect(icon));
				const double left = t.left() - r.left(), right = r.right() - t.right();
				if (rtl ? right >= left : left >= right) ++wrong;
			});
			seen << QStringLiteral("%1 %2: %3 items").arg(code, what).arg(items);
			if (!opened || items == 0 || wrong > 0)
				bad << QStringLiteral("%1 %2: opened %3, %4 items, %5 at the wrong side").arg(code, what).arg(opened).arg(items)
							   .arg(wrong);
			if (popup) {
				QMetaObject::invokeMethod(popup, "close");
				(void) QTest::qWaitFor([&] { return !popup->property("visible").toBool(); }, 3000); /* it would take the next tap */
			}
			phone.settle(300);
		};
		phone.openDrawer();
		for (const char *name : { "baudBox", "mapBox", "languageBox" }) {
			if (QLatin1String(name) == QLatin1String("languageBox")) {
				phone.closeDrawer();
				phone.openSettings();
			}
			QObject *box = phone.object(name);
			phone.tap(phone.item(name));
			inspect(QLatin1String(name), box ? box->property("popup").value<QObject *>() : nullptr);
		}
		phone.closeSettings();
		chartWithFedLines(phone, 2);
		phone.tap(phone.item("windowButton"));
		inspect(QStringLiteral("window menu"), phone.object("windowMenu"));
		phone.tap(phone.item("laneLine"));
		inspect(QStringLiteral("line menu"), phone.object("chipMenu"));
		phone.tap(phone.item("chartMore"));
		inspect(QStringLiteral("more menu"), phone.object("moreMenu"));
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, popups: in Arabic the ComboBoxes' lists and the menus read from the right, in "
										"English from the left (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* The menus' look (the owner: icons, and small separate lines between the rows): a line's menu says which line it is (its
 * colour, its name, its value as the header writes it) and that line is lit while the menu is open; every row has an icon
 * and is 48 dp or more, a thin line from edge to edge over each but a menu's first; what takes the line off is red; the
 * time shown is three squares side by side, one lit, the first at the reading side. A list of choices is a sheet at the
 * window's foot: one choice ticked on its soft tone, a thin line over each, a map's file under its name and Open a file
 * as the last row; the baud rates in squares, all in view upright. English and Arabic, dark and light, upright, across and
 * on a small phone; no text cut */
void checkMenuLook() {
	QStringList bad;
	int menus = 0;
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		for (QSize size : { QSize(384, 832), QSize(760, 356), QSize(320, 640) }) {
			for (const bool dark : { (size.height() == 356) == rtl }) { /* each look in both languages, each size in both looks */
				QSettings().setValue(QStringLiteral("ui/dark"), dark);
				const ThemeColors colors = Theme::colorsFor(dark);
				QImage picture; /* the menu open now */
				const QString where = QStringLiteral("%1 %2 %3").arg(code, dark ? QStringLiteral("dark") : QStringLiteral("light"), sizeText(size));
				Phone phone(size);
				const auto wrong = [&](const QString &what) { bad << where + QStringLiteral(": ") + what; };
				const auto opened = [&](QObject *popup) {
					const bool open = popup && QTest::qWaitFor([&] { return popup->property("opened").toBool(); }, 3000);
					phone.settle(200);
					++menus;
					picture = phone.grab();
					return open;
				};
				const auto closeIt = [&](QObject *popup) {
					if (!popup) return;
					QMetaObject::invokeMethod(popup, "close");
					(void) QTest::qWaitFor([&] { return !popup->property("visible").toBool(); }, 3000);
				};
				const auto cut = [&](const QString &what) {
					int seen = 0;
					const QStringList out = textsOutside(phone.window, seen);
					if (!out.isEmpty()) wrong(what + QStringLiteral(" cut: ") + out.join(QLatin1Char(' ')));
				};
				/* a thin line over the row, as wide as it, seen in the picture against the row's face */
				const auto lined = [&](QQuickItem *row, const QString &what, bool wanted) {
					const QQuickItem *line = within(row, QStringLiteral("menuLine"));
					const bool drawn = line && line->isVisible();
					if (drawn != wanted) return wrong(what + (wanted ? QStringLiteral(": no line over it") : QStringLiteral(": a line over the first")));
					if (!wanted) return;
					const QRectF l = sceneRect(line), r = sceneRect(row);
					const QColor on = Phone::pixel(picture, QPointF(l.center().x(), l.top() + 0.5));
					const QColor under = Phone::pixel(picture, QPointF(l.center().x(), l.top() + 5));
					if (std::fabs(l.left() - r.left()) > 1 || std::fabs(l.right() - r.right()) > 1 || std::fabs(l.top() - r.top()) > 1
							|| l.height() > 1.01 || contrast(on, under) < 1.25)
						wrong(what + QStringLiteral(": its line %1 on %2, %3 of %4 wide").arg(on.name(), under.name()).arg(l.width()).arg(r.width()));
				};
				const auto rows = [&](const QStringList &names) {
					for (int i = 0; i < names.size(); ++i) {
						QQuickItem *row = phone.item(names[i].toLatin1().constData());
						if (!row || !row->isVisible()) { wrong(names[i] + QStringLiteral(" not shown")); continue; }
						const QQuickItem *icon = within(row, QStringLiteral("menuRowIcon"));
						if (row->height() < 47.5 || !icon || !icon->isVisible()) wrong(names[i] + QStringLiteral(": low, or no icon"));
						lined(row, names[i], !row->property("first").toBool());
					}
				};
				chartWithFedLines(phone, 2);
				QQuickItem *lane = phone.item("laneLine");
				phone.tap(lane);
				if (!opened(phone.object("chipMenu"))) wrong(QStringLiteral("a line's menu did not open"));
				rows({ QStringLiteral("chipMenuShow"), QStringLiteral("chipMenuRange"), QStringLiteral("chipMenuUnplot") });
				if (!lane || phone.text("chipMenuName") != lane->property("name").toString() || phone.text("chipMenuValue").isEmpty()
						|| phone.text("chipMenuValue") != lane->property("value").toString()
						|| phone.item("chipMenuDot")->property("color").value<QColor>() != lane->property("colour").value<QColor>())
					wrong(QStringLiteral("the menu's head \"%1 %2\"").arg(phone.text("chipMenuName"), phone.text("chipMenuValue")));
				const QObject *header = phone.item("laneHeader");
				if (!header || header->property("menuLine").toInt() != lane->property("lineId").toInt()) wrong(QStringLiteral("the line is not lit"));
				const QQuickItem *off = within(phone.item("chipMenuUnplot"), QStringLiteral("menuRowText"));
				if (!off || off->property("color").value<QColor>() != colors.bad) wrong(QStringLiteral("Take off the chart is not red"));
				cut(QStringLiteral("a line's menu"));
				closeIt(phone.object("chipMenu"));
				if (header && header->property("menuLine").toInt() != -1) wrong(QStringLiteral("the line stays lit"));

				phone.tap(phone.item("chartMore"));
				if (!opened(phone.object("moreMenu"))) wrong(QStringLiteral("the more menu did not open"));
				rows({ QStringLiteral("yButton"), QStringLiteral("chartClear") });
				cut(QStringLiteral("the more menu"));
				closeIt(phone.object("moreMenu"));

				phone.tap(phone.item("windowButton"));
				if (!opened(phone.object("windowMenu"))) wrong(QStringLiteral("the time's menu did not open"));
				const QRectF ten = sceneRect(phone.item("window10")), one = sceneRect(phone.item("window60")), five = sceneRect(phone.item("window300"));
				const bool order = rtl ? ten.left() >= one.right() && one.left() >= five.right() : ten.right() <= one.left() && one.right() <= five.left();
				int lit = 0;
				for (const char *name : { "window10", "window60", "window300" }) {
					const QQuickItem *face = within(phone.item(name), QStringLiteral("menuRowFace"));
					lit += face && face->property("color").value<QColor>().alpha() > 0;
				}
				const QRectF face = sceneRect(phone.object("windowMenu")->property("background").value<QQuickItem *>());
				if (!order || lit > 1 || ten.height() < 47.5 || !face.contains(ten) || !face.contains(five) || std::fabs(ten.top() - five.top()) > 0.5)
					wrong(QStringLiteral("the time's squares: order %1, %2 lit, %3..%4 in %5..%6").arg(order).arg(lit).arg(std::min(ten.left(), five.left()))
									.arg(std::max(ten.right(), five.right())).arg(face.left()).arg(face.right()));
				cut(QStringLiteral("the time's menu"));
				closeIt(phone.object("windowMenu"));

				const auto list = [&](const char *name, int choices, bool tiles) {
					phone.reveal(phone.item(name));
					phone.tap(phone.item(name));
					QObject *box = phone.object(name);
					QObject *popup = box ? box->property("popup").value<QObject *>() : nullptr;
					const QString what = QLatin1String(name);
					if (!opened(popup)) return wrong(what + QStringLiteral(" did not open"));
					const QRectF sheet = sceneRect(popup->property("background").value<QQuickItem *>());
					if (std::fabs(sheet.bottom() - phone.window->height()) > 1 || sheet.top() < 20)
						wrong(what + QStringLiteral(": the sheet %1..%2").arg(sheet.top()).arg(sheet.bottom()));
					int seen = 0, picked = 0;
					for (QQuickItem *choice : visibleNamed(topItem(phone.window), QStringLiteral("choiceItem"))) {
						++seen;
						const QQuickItem *onIt = within(choice, QStringLiteral("choiceFace")), *tick = within(choice, QStringLiteral("choiceTick"));
						if (onIt && onIt->property("color").value<QColor>().alpha() > 0) picked += tiles || (tick && tick->isVisible());
						if (choice->height() < 47.5) wrong(what + QStringLiteral(": a low row"));
						if (!tiles && sceneRect(choice).bottom() < sheet.bottom() - 60) lined(choice, what, true);
					}
					/* a list longer than a low window scrolls: the ones out of view are not made */
					if (picked != 1 || (size.height() > 600 ? seen != choices : seen < 2)) wrong(what + QStringLiteral(": %1 choices, %2 picked").arg(seen).arg(picked));
					cut(what);
					if (what == QLatin1String("mapBox")) {
						const QQuickItem *foot = phone.item("choiceFoot");
						const QString file = visibleNamed(topItem(phone.window), QStringLiteral("choiceNote")).isEmpty() ? QString()
								: visibleNamed(topItem(phone.window), QStringLiteral("choiceNote")).first()->property("text").toString();
						if (!foot || !file.endsWith(QLatin1String(".json")) || file.contains(QLatin1Char('/')))
							wrong(QStringLiteral("the maps' file \"%1\"").arg(file));
					}
					closeIt(popup);
				};
				phone.window->setProperty("chartBars", true); /* across, the chart alone hides the rail and its way to Connect */
				phone.settle(300);
				phone.openDrawer();
				list("mapBox", int(phone.session()->mapNames().size()), false);
				list("baudBox", int(phone.session()->baudRates().size()), true);
				phone.closeDrawer();
				phone.openSettings();
				list("languageBox", 3, false);
				phone.closeSettings();
			}
		}
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, the menus' look: an icon and a thin line per row, a line's menu says its line, the "
			"time in squares, the lists of choices as sheets at the foot (%1 opened) %2").arg(menus).arg(bad.mid(0, 12).join(QStringLiteral(" | "))));
}

/* pictures of every menu, for the eye (EVRE_PHONE_SHOT with EVRE_PHONE_ONLY=menus) */
void saveMenuPictures(const QString &prefix) {
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	for (const QString &code : qEnvironmentVariable("EVRE_SHOT_CODES", QStringLiteral("en,ar")).split(QLatin1Char(','))) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			for (QSize size : { QSize(384, 832), QSize(760, 356) }) {
				Phone phone(size);
				PhoneSession *session = connectFake(phone);
				const auto save = [&](const char *what, QObject *popup) {
					(void) QTest::qWaitFor([&] { return popup && popup->property("opened").toBool(); }, 3000);
					phone.settle(300);
					phone.grab().save(QStringLiteral("%1_%2_%3_%4_%5.png").arg(prefix, code, dark ? "dark" : "light",
							size.width() > 500 ? "across" : "up", QLatin1String(what)));
					if (popup) QMetaObject::invokeMethod(popup, "close");
					(void) QTest::qWaitFor([&] { return !popup || !popup->property("visible").toBool(); }, 3000);
					phone.settle(200);
				};
				showChart(phone);
				for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "PRESSURE" }) session->setPlot(modelRow(session, QLatin1String(reg)), true);
				QTest::qWait(3000);
				phone.tap(phone.item("laneLine"));
				save("line", phone.object("chipMenu"));
				phone.tap(phone.item("windowButton"));
				save("time", phone.object("windowMenu"));
				phone.tap(phone.item("chartMore"));
				save("more", phone.object("moreMenu"));
				session->loadMap(phone::mapsFolder() + QStringLiteral("/example_fast.json"));
				session->setFastPlot(0, 0, true);
				phone.settle(300);
				tapMore(phone, "fastLinesButton");
				save("fast", phone.object("fastMenu"));
				session->setFastPlot(0, 0, false);
				session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
				session->disconnectLink();
				(void) waitForState(session, PhoneSession::Off, 3000);
				phone.window->setProperty("chartBars", true);
				phone.settle(300);
				phone.openDrawer();
				for (const char *name : { "mapBox", "baudBox" }) {
					phone.reveal(phone.item(name));
					phone.tap(phone.item(name));
					save(name, phone.object(name)->property("popup").value<QObject *>());
				}
				phone.closeDrawer();
				phone.openSettings();
				phone.reveal(phone.item("languageBox"));
				phone.tap(phone.item("languageBox"));
				save("language", phone.object("languageBox")->property("popup").value<QObject *>());
				phone.closeSettings();
			}
		}
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
}

/* pictures of 1.8.0's five changes, for the eye (EVRE_PHONE_SHOT with EVRE_PHONE_ONLY=chosen), upright (384 x 832), across
 * (760 x 356) and on a narrow phone (320 x 568), as <prefix>_<en|ar>_<dark|light>_<up|across|small>_<name>.png: strip (the last
 * device), registers (connected, the protocol folded), blocked and allowed (FAN_SPEED's sheet with writes off, then
 * allowed), empty (the Chart), lanes and oneplot (the Lines button), lines (its sheet), limit (its words), display (Settings'
 * Theme on System), token and unplugged (Connect at the last device) */
void saveChosenPictures(const QString &prefix) {
	const QString folds = QStringLiteral("phone/foldedGroups/Example device"), recents = QStringLiteral("phone/recents");
	PhoneSession::setFirstFoldsForTests(true);
	QSettings().remove(QStringLiteral("ui/dark"));
	for (const QString &code : qEnvironmentVariable("EVRE_SHOT_CODES", QStringLiteral("en,ar")).split(QLatin1Char(','))) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			PhoneTheme::setSystemDarkForTests(dark); /* the look by System, as a new install has it */
			for (QSize size : { QSize(384, 832), QSize(760, 356), QSize(320, 568) }) {
				const QString name = QStringLiteral("%1_%2_%3_%4_").arg(prefix, code, dark ? "dark" : "light",
						size.width() > 500 ? "across" : size.width() < 350 ? "small" : "up");
				const auto opened = [](const Phone &phone, const char *popup) {
					const QObject *object = phone.object(popup);
					(void) QTest::qWaitFor([&] { return object && object->property("opened").toBool(); }, 3000);
					phone.settle(400);
				};
				QSettings().remove(folds);
				leaveRecent(recentTcp(FAKE_DEVICE_PORT));
				{
					Phone phone(size);
					const auto save = [&](const char *what) { phone.grab().save(name + QLatin1String(what) + QStringLiteral(".png")); };
					phone.settle(300);
					save("strip");
					PhoneSession *session = connectFake(phone);
					if (!session) continue;
					QTest::qWait(3000);
					save("registers");
					openSheet(phone, QStringLiteral("FAN_SPEED"));
					save("blocked");
					phone.tap(phone.item("sheetConnect"));
					phone.settle(400);
					save("allowed");
					closeSheet(phone);
					search(phone, QString());
					showChart(phone);
					phone.settle(400);
					save("empty");
					for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "PRESSURE" }) session->setPlot(modelRow(session, QLatin1String(reg)), true);
					QTest::qWait(3000);
					save("lanes");
					phone.tap(phone.item("addLines"));
					opened(phone, "plotSheet");
					save("lines");
					session->registers()->setPlotLimit(3);
					phone.tap(plotRow(phone, QStringLiteral("TEMPERATURE")));
					save("limit");
					session->registers()->setPlotLimit(RegisterModel::MAX_PLOTTED);
					phone.tap(phone.item("plotSheetClose"));
					phone.settle(400);
					session->setChartLanes(false);
					phone.settle(400);
					save("oneplot");
					session->setChartLanes(true);
					phone.tap(phone.item("tabRegisters"));
					phone.openSettings();
					phone.reveal(phone.item("themeRow"));
					phone.settle(200);
					save("display");
					session->disconnectLink();
				}
				for (const bool token : { true, false }) {
					if (token) leaveRecent(recentTcp(FAKE_DEVICE_PORT, true));
					else QSettings().setValue(recents, QStringLiteral("[{\"usb\":true,\"name\":\"Example device\",\"vid\":1155,\"pid\":22336,\"baud\":57600}]"));
					Phone phone(size);
					phone.tap(phone.item("registersConnect"));
					opened(phone, "connectDrawer");
					phone.grab().save(name + (token ? QStringLiteral("token.png") : QStringLiteral("unplugged.png")));
				}
			}
		}
	}
	PhoneTheme::setSystemDarkForTests(true);
	PhoneSession::setFirstFoldsForTests(false);
	QSettings().remove(folds);
	QSettings().remove(recents);
	language::apply(*qApp, QStringLiteral("en"));
}

/* An Arabic sentence that begins with a register's name reads from the right all the same: a value refused before it is sent
 * ("FAN_SPEED: ..."), in the Log and as the app's other words are made (PhoneTheme::breakable); an English one, a name and an
 * Arabic one that begins in Arabic stay as they are */
void checkArabicFromTheRight() {
	QStringList bad;
	QString line;
	language::apply(*qApp, QStringLiteral("ar"));
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		session->setWritesEnabled(true);
		session->log()->clear();
		session->write(modelRow(session, QStringLiteral("FAN_SPEED")), QStringLiteral("300"));
		phone.tap(phone.item("tabLog"));
		phone.settle(400);
		for (QQuickItem *text : visibleNamed(phone.item("logList"), QStringLiteral("logText"))) {
			const QString said = text->property("text").toString();
			if (said.contains(QStringLiteral("FAN_SPEED:"))) line = said;
		}
		if (line.isEmpty() || !line.isRightToLeft()) bad << QStringLiteral("the Log's line \"%1\"").arg(line);
	}
	language::apply(*qApp, QStringLiteral("en"));
	for (const QString &same : { QStringLiteral("FAN_SPEED: 300 not written"), QStringLiteral("SUPPLY_V"), QString(),
				 QStringLiteral("لم يُكتب FAN_SPEED") })
		if (PhoneTheme::breakable(same) != same) bad << QStringLiteral("\"%1\" changed").arg(same);
	check(bad.isEmpty(), QStringLiteral("phone, Arabic: a sentence that begins with a register's name reads from the right (\"%1\") %2")
			.arg(line, bad.join(QStringLiteral(" | "))));
}

/* The Monitor's "paused" whole or not at all: upright the TX and RX chips (six digits' room) leave it too little and it
 * read "paus…"; there it is not drawn (Resume, lit, says it), across it shows whole; English and Arabic */
void checkMonitorPausedWhole() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
			Phone phone(size);
			PhoneSession *session = connectFake(phone);
			phone.tap(phone.item("tabMonitor"));
			QTest::qWait(800);
			phone.tap(phone.item("monitorPause"));
			phone.settle(300);
			const QQuickItem *label = phone.item("monitorCount");
			const double need = label ? label->implicitWidth() : 0, room = label ? label->width() : 0;
			const double opacity = label ? label->opacity() : -1;
			const bool whole = need <= room + 0.5;
			const bool lit = phone.object("monitorPause") && phone.object("monitorPause")->property("highlighted").toBool();
			seen << QStringLiteral("%1 %2: needs %3 of %4, drawn %5").arg(code).arg(size.width()).arg(need).arg(room).arg(opacity);
			if (!label || !lit || (whole ? opacity != 1 : opacity != 0) || (size.width() > size.height() && !whole))
				bad << QStringLiteral("%1 %2: whole %3, drawn %4, Resume lit %5").arg(code).arg(size.width()).arg(whole)
							   .arg(opacity).arg(lit);
			phone.tap(phone.item("monitorPause"));
			if (session) session->disconnectLink();
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Monitor: \"paused\" drawn whole or not at all, Resume lit (%1) %2")
								 .arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* The Lines sheet's names at the start edge by their dots: in Arabic at the right (a Latin name with no value yet sat
 * at the left of its room, in the row's middle), in English at the left */
void checkLinesSheetNamesAtStart() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		Phone phone(PORTRAIT);
		chartWithFedLines(phone, 3);
		if (QObject *sheet = phone.object("linesSheet")) QMetaObject::invokeMethod(sheet, "open");
		phone.settle(600);
		const QList<QQuickItem *> names = visibleNamed(phone.item("linesFlick"), QStringLiteral("linesSheetName"));
		const QList<QQuickItem *> dots = visibleNamed(phone.item("linesFlick"), QStringLiteral("linesSheetDot"));
		for (int i = 0; i < names.size() && i < dots.size(); ++i) {
			const QRectF n = sceneRect(names[i]), d = sceneRect(dots[i]);
			const double w = names[i]->property("contentWidth").toDouble();
			const bool right = (names[i]->property("effectiveHorizontalAlignment").toInt() & Qt::AlignRight) != 0;
			const QRectF text(right ? n.right() - w : n.left(), n.top(), w, n.height());
			/* the gap from the dot to the text's near end: the row's spacing (10), not the room left over */
			const double gap = rtl ? d.left() - text.right() : text.left() - d.right();
			seen << QStringLiteral("%1 %2: %3").arg(code, names[i]->property("text").toString()).arg(gap);
			if (gap < 0 || gap > 14) bad << QStringLiteral("%1 %2: %3 dp from its dot").arg(code, names[i]->property("text").toString()).arg(gap);
		}
		if (names.size() != 3) bad << QStringLiteral("%1: %2 names").arg(code).arg(names.size());
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Lines sheet: each name by its dot at the start edge, the right in Arabic "
										"(%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* Connect opens with nothing to scroll for: across in the 356 dp a phone has there (two columns: the devices, the new
 * address with its button), upright one column, with a device plugged in and two recent ones; every row, field and
 * button whole in view, no text cut, in English and Arabic */
void checkConnectInSight() {
	QStringList seen, bad;
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QStringLiteral("STM32 Virtual ComPort") } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	QSettings().setValue(QStringLiteral("phone/recents"),
			QStringLiteral("[{\"name\":\"Example device\",\"host\":\"192.0.2.20\",\"port\":1210},"
						   "{\"name\":\"Example device\",\"host\":\"192.0.2.31\",\"port\":1210,\"token\":true}]"));
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(760, 356), QSize(384, 832), PORTRAIT }) {
			const bool across = size.width() > size.height();
			const QString where = QStringLiteral("%1 %2").arg(code, sizeText(size));
			Phone phone(size);
			phone.openDrawer();
			const QRectF view = sceneRect(phone.item("drawerFlick"));
			const QRectF row = sceneRect(phone.item("portRow")), button = sceneRect(phone.item("connectButton"));
			const bool beside = across == (std::max(row.left(), button.left()) >= std::min(row.right(), button.right()) - 0.5);
			for (const char *name : { "portRow", "baudBox", "recentRow", "hostField", "portField", "tokenField", "mapBox",
						 "connectButton" }) {
				/* across the third row may be under the foot: the first Recent is what is asked */
				const QRectF r = sceneRect(phone.item(name));
				if (r.isEmpty() || !view.adjusted(-0.5, -0.5, 0.5, 0.5).contains(r) || r.height() < 47.5)
					bad << QStringLiteral("%1 %2: %3..%4 in %5..%6").arg(where, QLatin1String(name)).arg(r.top()).arg(r.bottom())
								   .arg(view.top()).arg(view.bottom());
			}
			if (!beside) bad << where + QStringLiteral(": the columns");
			int texts = 0;
			for (const QString &text : textsOutside(phone.window, texts)) bad << where + QStringLiteral(": ") + text;
			seen << QStringLiteral("%1: Connect to %2 of %3").arg(where).arg(button.bottom()).arg(view.bottom());
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, Connect in sight: a device plugged in, Recent, the new address and its button "
			"without a scroll, two columns across, both languages (%1) %2")
			.arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* The legend holds still while values change (the owner's phone across: four chips, then three and "+1" as a value's
 * text grew, and back): across and upright, four lines, one of them alternating between a short text and a long one
 * ("0 V" and "-12345 V"); the chips shown, their places and widths stay the same through every change */
void checkChipsStill() {
	const OnePlot one; /* Lanes off: the legend's chips are the one plot's */
	QStringList seen, bad;
	for (QSize size : { QSize(760, 384), QSize(384, 832) }) {
		Phone phone(size);
		ChartItem *chart = showFedChart(phone);
		if (!chart) {
			bad << QStringLiteral("%1: no chart").arg(size.width());
			continue;
		}
		static const char *const names[] = { "SUPPLY_V", "SUPPLY_I", "TEMPERATURE", "PRESSURE" };
		static const char *const units[] = { "V", "A", "°C", "bar" };
		chart->setWindowSeconds(10);
		for (int i = 0; i < 4; ++i) {
			QVector<double> times, values;
			for (int k = 0; k <= 100; ++k) {
				times << k / 10.0;
				values << 5.0 + i;
			}
			chart->addLine(i + 1, SINE_COLOUR, QString::fromLatin1(names[i]), QString::fromUtf8(units[i]));
			chart->appendSamples(i + 1, times, values);
		}
		chartFrame(phone, chart, 3);
		phone.settle(600);
		QString first;
		QStringList texts;
		for (int step = 0; step < 6; ++step) {
			const double t = 10.0 + 0.1 * (step + 1);
			for (int i = 0; i < 4; ++i)
				chart->appendSamples(i + 1, { t }, { i == 0 ? (step % 2 ? -12345.0 : 0.0) : 5.0 + i });
			chartFrame(phone, chart, 2);
			phone.settle(400);
			QStringList layout;
			QString value;
			for (QQuickItem *chipItem : visibleNamed(phone.item("legendRow"), QStringLiteral("legendChip"))) {
				const QRectF r = sceneRect(chipItem);
				layout << QStringLiteral("%1@%2+%3").arg(within(chipItem, QStringLiteral("chipName"))->property("text").toString())
								  .arg(r.x(), 0, 'f', 1).arg(r.width(), 0, 'f', 1);
				if (within(chipItem, QStringLiteral("chipName"))->property("text").toString() == QLatin1String("SUPPLY_V"))
					value = within(chipItem, QStringLiteral("chipValue"))->property("text").toString();
			}
			const QQuickItem *more = phone.item("legendMore");
			layout << QStringLiteral("+N %1").arg(more && more->isVisible() ? more->property("x").toDouble() : -1);
			texts << value;
			if (step == 0) first = layout.join(QLatin1Char(' '));
			else if (layout.join(QLatin1Char(' ')) != first)
				bad << QStringLiteral("%1, \"%2\": %3 (first %4)").arg(size.width()).arg(value, layout.join(QLatin1Char(' ')), first);
		}
		texts.removeDuplicates();
		seen << QStringLiteral("%1 x %2: values %3, %4").arg(size.width()).arg(size.height()).arg(texts.join(QLatin1Char('/')), first);
		if (texts.size() < 2) bad << QStringLiteral("%1: the value did not change (%2)").arg(size.width()).arg(texts.join(QLatin1Char('/')));
	}
	check(bad.isEmpty(), QStringLiteral("phone, legend: the chips shown, their places and widths stay as a value's text "
										"grows and shrinks (%1) %2").arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* a group's header on the Registers screen, by its name */
QQuickItem *groupHeader(const Phone &phone, const QString &group) {
	for (QQuickItem *head : visibleNamed(phone.item("registerList"), QStringLiteral("groupHeader")))
		if (within(head, QStringLiteral("regGroup"))->property("text").toString() == group) return head;
	return nullptr;
}

/* a register's row shown: there and with its height (a folded group's rows have none) */
bool rowShown(const Phone &phone, const QString &reg) {
	const QQuickItem *row = regRow(phone, reg);
	return row && row->isVisible() && row->height() > 1;
}

/* Each group folds (the owner: "a foldable section for each category"), upright and across, English and Arabic: its
 * header 48 dp with a drawn chevron at its end ("down" open; folded "next", "back" in Arabic); a tap folds it (its rows
 * go, the header says "· 3", the header stays where it was) and opens it again; the folds kept for the map (a new
 * window, as after a restart, has them; a folded group's registers still polled); a search finds a folded group's
 * register and the fold comes back when it is cleared */
/* a row through a fold or an opening, sampled every few ms for 700 ms: a step where it is shown while cut (its height
 * between none and its full one, its content not faded out) is a fault; so is no step between (nothing moved) */
void foldWatch(const Phone &phone, const QString &name, const QString &where, QStringList &bad) {
	QElapsedTimer since;
	since.start();
	int between = 0, cut = 0;
	QString first;
	while (since.elapsed() < 700) {
		QQuickItem *row = regRow(phone, name);
		const QQuickItem *panel = within(row, QStringLiteral("rowPanel"));
		if (row && panel) {
			const double full = row->implicitHeight(), h = row->height(), o = panel->opacity();
			const bool partHigh = h > 0.5 && h < full - 0.5;
			if (partHigh || (o > 0.02 && o < 0.98)) ++between;
			if (partHigh && o > 0.02 && !cut++)
				first = QStringLiteral("%1 px of %2 at opacity %3 (%4 ms)").arg(h, 0, 'f', 1).arg(full, 0, 'f', 1)
								.arg(o, 0, 'f', 2).arg(since.elapsed());
		}
		QTest::qWait(4);
	}
	if (cut || !between)
		bad << QStringLiteral("%1: %2 shown while cut %3 times (first %4), %5 steps between").arg(where, name).arg(cut)
					   .arg(first.isEmpty() ? QStringLiteral("none") : first).arg(between);
}

void checkGroupFolds() {
	QStringList seen, bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool rtl = code == QLatin1String("ar");
		for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
			const QString where = QStringLiteral("%1 %2").arg(code).arg(size.width());
			/* a header in view: upright System's (three registers, under Protocol's), across Protocol's (five) */
			const bool across = size.width() > size.height();
			const QString group = across ? QStringLiteral("Protocol") : QStringLiteral("System");
			const QString first = across ? QStringLiteral("DEVICE_ID") : QStringLiteral("UPTIME");
			const QString last = across ? QStringLiteral("MSG_CNT") : QStringLiteral("COUNTER");
			const QString size_ = across ? QStringLiteral("5") : QStringLiteral("3");
			{
				Phone phone(size);
				phone.settle(500);
				QQuickItem *head = groupHeader(phone, group);
				if (!head) {
					bad << where + QStringLiteral(": no %1 header").arg(group);
					continue;
				}
				const double y0 = sceneRect(head).top();
				const QQuickItem *chevron = within(head, QStringLiteral("groupChevron"));
				const bool open = chevron && chevron->isVisible() && chevron->property("kind").toString() == QLatin1String("down")
						&& head->height() >= (across ? 35.5 : 39.5) && rowShown(phone, first);
				/* a tap without the settling after it, then the fold watched to its end, every few ms (the owner's phone:
				 * every row shrinking at once showed thin slices of each, cut through the letters): the first row never
				 * shown while cut (a height between none and its full one with its content not faded out), and moving
				 * (a step between). Not at fixed times: a slow machine's animations run ahead of its timers */
				{
					static QPointingDevice *finger = QTest::createTouchDevice();
					const QPoint c = head->mapToScene(QPointF(head->width() / 2, head->height() / 2)).toPoint();
					QTest::touchEvent(phone.window, finger).press(0, c, phone.window.data());
					QTest::qWait(30);
					QTest::touchEvent(phone.window, finger).release(0, c, phone.window.data());
				}
				foldWatch(phone, first, where + QStringLiteral(" folding"), bad);
				phone.settle(400);
				const QQuickItem *count = within(head, QStringLiteral("regGroupCount"));
				const QString countText = count && count->isVisible() ? count->property("text").toString() : QString();
				const bool folded = !rowShown(phone, first) && !rowShown(phone, last)
						&& chevron->property("kind").toString() == QLatin1String(rtl ? "back" : "next")
						&& countText == size_;
				const double y1 = sceneRect(head).top();
				/* opening the other way round, watched the same way */
				{
					static QPointingDevice *finger = QTest::createTouchDevice();
					const QPoint c = head->mapToScene(QPointF(head->width() / 2, head->height() / 2)).toPoint();
					QTest::touchEvent(phone.window, finger).press(0, c, phone.window.data());
					QTest::qWait(30);
					QTest::touchEvent(phone.window, finger).release(0, c, phone.window.data());
				}
				foldWatch(phone, first, where + QStringLiteral(" opening"), bad);
				phone.settle(500);
				const bool openAgain = rowShown(phone, first) && count && count->isVisible();
				seen << QStringLiteral("%1: header %2 dp at %3, folded at %4 (\"%5\")").arg(where).arg(head->height()).arg(y0)
								.arg(y1).arg(countText);
				if (!open || !folded || std::fabs(y1 - y0) > 1 || !openAgain)
					bad << QStringLiteral("%1: open %2, folded %3, in place %4 (%5 to %6), open again %7").arg(where).arg(open)
								   .arg(folded).arg(std::fabs(y1 - y0) <= 1).arg(y0).arg(y1).arg(openAgain);
				/* two folded for the next window: this one by its header, the other as its header would */
				phone.tap(head);
				if (PhoneSession *session = phone.session())
					session->setGroupFolded(across ? QStringLiteral("System") : QStringLiteral("Protocol"), true);
			}
			{
				Phone phone(size);
				PhoneSession *session = connectFake(phone);
				phone.settle(500);
				const QStringList folds = session ? session->foldedGroups() : QStringList();
				const bool kept = folds.contains(QStringLiteral("System")) && folds.contains(QStringLiteral("Protocol"))
						&& !rowShown(phone, QStringLiteral("DEVICE_ID")) && !rowShown(phone, QStringLiteral("UPTIME"));
				/* polled while folded: UPTIME's value moves */
				const QString before = modelValue(session, QStringLiteral("UPTIME"));
				QTest::qWait(1200);
				const bool polled = modelValue(session, QStringLiteral("UPTIME")) != before;
				search(phone, QStringLiteral("UPTIME"));
				waitStill(phone, [&] { return regRow(phone, QStringLiteral("UPTIME")); });
				const bool found = rowShown(phone, QStringLiteral("UPTIME"));
				search(phone, QString());
				phone.settle(300);
				const bool back = !rowShown(phone, QStringLiteral("DEVICE_ID")) && session
						&& session->foldedGroups().contains(QStringLiteral("System"));
				if (!kept || !polled || !found || !back)
					bad << QStringLiteral("%1: kept %2, polled %3, found by a search %4, folded again %5").arg(where).arg(kept)
								   .arg(polled).arg(found).arg(back);
				if (session) {
					session->setGroupFolded(QStringLiteral("System"), false);
					session->setGroupFolded(QStringLiteral("Protocol"), false);
					session->disconnectLink();
				}
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, Registers: a group's header (slim, its count and its chevron) folds it and opens it, in "
										"place, its rows faded out before their room closes and faded in once it is open (never cut through their letters); kept for the map in a new window, still polled; a "
										"search finds a folded group's register (%1) %2")
								 .arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* every group folded (a grey bar seen at the owner's phone's right edge was Samsung's Edge panel handle, not the
 * list's; this guards the list's own): folded in a window, then a new window opened with the folds kept, as the app starts. Each time
 * the list is still, its content the headers and the foot (no estimate of rows it does not show), its scroll
 * indicator not active and sized by that content; upright and across */
void checkFoldedFits() {
	QStringList seen, bad;
	static const char *const groups[] = { "Protocol", "System", "Power & supply", "Sensors", "Settings" };
	for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
		for (bool fresh : { false, true }) {
			Phone phone(size);
			PhoneSession *session = phone.session();
			phone.settle(500);
			if (session && !fresh)
				for (const char *group : groups) session->setGroupFolded(QLatin1String(group), true);
			phone.settle(1500);
			QQuickItem *list = phone.item("registerList");
			QQuickItem *indicator = nullptr;
			forEachItem(list, [&](QQuickItem *item) {
				if (!indicator && item->inherits("QQuickScrollIndicator")) indicator = item;
			});
			const double content = list ? list->property("contentHeight").toDouble() : -1;
			const double view = list ? list->height() : 0;
			const bool moving = list && list->property("moving").toBool();
			const bool active = indicator && indicator->property("active").toBool();
			const double sized = indicator ? indicator->property("size").toDouble() : -1;
			const double want = content > 0 ? std::min(1.0, view / content) : 1;
			/* five headers of 40 dp and the foot: no more than 400 px */
			seen << QStringLiteral("%1 %2: content %3 of %4 px, moving %5, indicator active %6 size %7 (want %8)")
							.arg(size.width()).arg(fresh ? QStringLiteral("new window") : QStringLiteral("folded"))
							.arg(content, 0, 'f', 1).arg(view, 0, 'f', 1).arg(moving).arg(active).arg(sized, 0, 'f', 2)
							.arg(want, 0, 'f', 2);
			if (!list || !indicator || content > 400 || moving || active || std::fabs(sized - want) > 0.02)
				bad << seen.last();
			if (session && fresh)
				for (const char *group : groups) session->setGroupFolded(QLatin1String(group), false);
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, Registers: every group folded, in the window and in a new one: the list still, "
										"its content the headers and the foot, no scroll indicator shown, sized by it (%1) %2")
								 .arg(seen.join(QStringLiteral("; ")), bad.join(QStringLiteral(" | "))));
}

/* A map opened for the first time has the protocol's own registers folded, the rest open; a search finds one of them.
 * Opened by hand it stays open at the next start, with nothing else folded either; folds left before this rule win. A map
 * that has no other registers starts open */
void checkProtocolFolded() {
	const QString key = QStringLiteral("phone/foldedGroups/Example device"), bareKey = QStringLiteral("phone/foldedGroups/Bare device");
	const QString example = phone::mapsFolder() + QStringLiteral("/example_device.json"), protocol = QStringLiteral("Protocol");
	const QString idReg = QStringLiteral("DEVICE_ID"), upReg = QStringLiteral("UPTIME");
	QStringList bad;
	PhoneSession::setFirstFoldsForTests(true);
	QSettings().remove(key);
	for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
		const QString where = QString::number(size.width());
		{
			Phone phone(size);
			phone.settle(300);
			QQuickItem *head = groupHeader(phone, protocol);
			const QQuickItem *chevron = within(head, QStringLiteral("groupChevron")), *count = within(head, QStringLiteral("regGroupCount"));
			if (!head || rowShown(phone, idReg) || !rowShown(phone, upReg) || !chevron || chevron->property("kind").toString() != QLatin1String("next")
					|| !count || count->property("text").toString() != QLatin1String("5"))
				bad << where + QStringLiteral(": not folded at first");
			search(phone, idReg);
			waitStill(phone, [&] { return regRow(phone, idReg); });
			if (!rowShown(phone, idReg)) bad << where + QStringLiteral(": not found by a search");
			search(phone, QString());
			phone.settle(300);
			if (QSettings().contains(key)) bad << where + QStringLiteral(": saved before a tap");
			phone.tap(groupHeader(phone, protocol));
			phone.settle(500);
			if (!rowShown(phone, idReg)) bad << where + QStringLiteral(": a tap does not open it");
		}
		{
			Phone phone(size);
			phone.settle(300);
			if (!rowShown(phone, idReg)) bad << where + QStringLiteral(": folded again at the next start");
		}
		QSettings().remove(key);
	}
	QSettings().setValue(key, QStringList{ QStringLiteral("System") });
	{
		Phone phone(PORTRAIT);
		phone.settle(300);
		if (!rowShown(phone, idReg) || rowShown(phone, upReg)) bad << QStringLiteral("the folds left before do not win");
	}
	/* the example's registers of the protocol's bank alone, under another name */
	QFile in(example);
	QJsonObject bare = in.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(in.readAll()).object() : QJsonObject();
	QJsonArray own;
	for (const QJsonValue &reg : bare.value(QLatin1String("registers")).toArray())
		if (reg.toObject().value(QLatin1String("group")).toString() == protocol) own << reg;
	bare.insert(QStringLiteral("registers"), own);
	bare.insert(QStringLiteral("device"), QStringLiteral("Bare device"));
	QTemporaryDir dir;
	const QString file = dir.filePath(QStringLiteral("bare.json"));
	QFile out(file);
	if (out.open(QIODevice::WriteOnly)) out.write(QJsonDocument(bare).toJson());
	out.close();
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (!session || !session->loadMap(file) || session->registers()->rows().size() != 5) bad << QStringLiteral("the bare map not loaded");
		phone.settle(300);
		if (!rowShown(phone, idReg)) bad << QStringLiteral("a map of nothing else starts folded");
		if (session) session->loadMap(example);
	}
	PhoneSession::setFirstFoldsForTests(false);
	QSettings().remove(key);
	QSettings().remove(bareKey);
	check(bad.isEmpty(), QStringLiteral("phone, Registers: the protocol's own group starts folded, a search finds its registers, opened it "
			"stays open; folds left before win, and a map with nothing else starts open %1").arg(bad.join(QStringLiteral(" | "))));
}

/* part D's pictures for the eye (not checks): <prefix>_<en|ar>_<dark|light>_d11_<name>_<upright|across>.png at the
 * owner's phone upright (384 x 832) and across (760 x 384): registers (not connected), hold (a finger held 1 s on a
 * row), folds (Protocol and System folded, connected), drawer (its top), display (its Display section, another language chosen: the note and Restart now), language
 * (the language list open), connected, sheet (FAN_SPEED's), enum (LED_MODE's choices), chart (three lines, the cursors
 * on), lines (six: the Lines sheet), measure, chipmenu, monitor, frame (a frame's sheet), log, help. The same code at
 * the commit before gives the before pictures. EVRE_PHONE_ONLY=partd saves only these */
void savePartDPictures(const QString &prefix) {
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const QString name = QStringLiteral("%1_%2_%3_d11_").arg(prefix, code, dark ? "dark" : "light");
			for (QSize size : { QSize(384, 832), QSize(760, 384) }) {
				const QString form = size.width() > size.height() ? QStringLiteral("across") : QStringLiteral("upright");
				auto save = [&](const Phone &phone, const char *what) {
					phone.grab().save(name + QStringLiteral("%1_%2.png").arg(QLatin1String(what), form));
				};
				Phone phone(size);
				PhoneSession *session = phone.session();
				phone.settle(600);
				save(phone, "registers");
				if (QQuickItem *row = regRow(phone, QStringLiteral("SUPPLY_V")))
					holdPress(phone, at(row, row->width() * 0.6, row->height() / 2), 1000, [&] { save(phone, "hold"); });
				phone.openDrawer();
				save(phone, "drawer");
				phone.closeDrawer();
				phone.openSettings();
				QObject *box = phone.object("languageBox");
				if (box) {
					const int other = code == QLatin1String("ar") ? 1 : 2;
					box->setProperty("currentIndex", other);
					QMetaObject::invokeMethod(box, "activated", Q_ARG(int, other));
				}
				phone.reveal(phone.item("keepScreenSwitch"));
				phone.settle(300);
				save(phone, "display");
				phone.tap(phone.item("languageBox"));
				phone.settle(500);
				save(phone, "language");
				closeComboPopup(box);
				phone.settle(300);
				if (box) {
					const int same = code == QLatin1String("ar") ? 2 : 1;
					box->setProperty("currentIndex", same);
					QMetaObject::invokeMethod(box, "activated", Q_ARG(int, same));
				}
				QSettings().remove(QStringLiteral("ui/language"));
				phone.closeSettings();
				session = connectFake(phone);
				if (session) session->setWritesEnabled(true);
				QTest::qWait(1500);
				save(phone, "connected");
				if (session) {
					session->setGroupFolded(QStringLiteral("Protocol"), true);
					session->setGroupFolded(QStringLiteral("System"), true);
				}
				phone.settle(500);
				save(phone, "folds");
				if (session) {
					session->setGroupFolded(QStringLiteral("Protocol"), false);
					session->setGroupFolded(QStringLiteral("System"), false);
				}
				phone.settle(300);
				openSheet(phone, QStringLiteral("FAN_SPEED"));
				phone.settle(1500);
				save(phone, "sheet");
				closeSheet(phone);
				openSheet(phone, QStringLiteral("LED_MODE"));
				phone.settle(500);
				save(phone, "enum");
				closeSheet(phone);
				search(phone, QString());
				ChartItem *chart = showChart(phone);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE", "PRESSURE" }) {
					const int row = modelRow(session, QLatin1String(reg));
					if (session && row >= 0) session->setPlot(row, true);
				}
				if (chart) chart->setWindowSeconds(10);
				QTest::qWait(5000);
				phone.tap(phone.item("cursorsButton"));
				phone.settle(800);
				save(phone, "chart");
				phone.tap(phone.item("cursorsButton"));
				for (const char *reg : { "SUPPLY_I", "SETPOINT", "MOTOR_SPEED" }) {
					const int more = modelRow(session, QLatin1String(reg));
					if (session && more >= 0) session->setPlot(more, true);
				}
				QTest::qWait(2500);
				if (QObject *sheet = phone.object("linesSheet")) QMetaObject::invokeMethod(sheet, "open");
				phone.settle(700);
				save(phone, "lines");
				pressBack(phone);
				phone.settle(500);
				phone.tap(phone.item("measureButton"));
				QTest::qWait(1200);
				save(phone, "measure");
				pressBack(phone);
				phone.settle(500);
				phone.tap(phone.item("laneLine"));
				phone.settle(500);
				save(phone, "chipmenu");
				if (QObject *menu = phone.object("chipMenu")) QMetaObject::invokeMethod(menu, "close");
				phone.settle(400);
				phone.tap(phone.item("tabMonitor"));
				QTest::qWait(1500);
				phone.tap(phone.item("monitorPause"));
				phone.settle(400);
				save(phone, "monitor");
				QQuickItem *frame = nullptr;
				for (QQuickItem *row : visibleNamed(phone.item("monitorList"), QStringLiteral("frameRow")))
					if (!frame && sceneRect(row).top() > 120 && sceneRect(row).bottom() < phone.window->height() - 80) frame = row;
				phone.tap(frame);
				phone.settle(700);
				save(phone, "frame");
				pressBack(phone);
				phone.tap(phone.item("monitorPause"));
				if (LogModel *log = session ? session->log() : nullptr) {
					log->add(LogModel::Warning, QStringLiteral("the map is for device 0x1002, this is 0x1001"));
					log->add(LogModel::Error, QStringLiteral("write refused: NOWHERE = 1 (01 at 0xD0F0): offset out of range"));
				}
				phone.tap(phone.item("tabLog"));
				phone.settle(500);
				save(phone, "log");
				phone.tap(phone.item("tabRegisters"));
				if (session) session->disconnectLink();
				phone.settle(300);
				openHelp(phone);
				save(phone, "help");
				pressBack(phone);
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	QSettings().remove(QStringLiteral("ui/language"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* the header's, Connect's, Settings' and the Registers' pictures for the eye (not checks):
 * <prefix>_<en|ar>_<dark|light>_s12_<name>_<upright|across>.png at 412 x 915 and at 760 x 356 (a phone across under its
 * status bar). EVRE_PHONE_ONLY=screens saves only these */
void saveScreenPictures(const QString &prefix) {
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const QString name = QStringLiteral("%1_%2_%3_s12_").arg(prefix, code, dark ? "dark" : "light");
			for (QSize size : { PORTRAIT, QSize(760, 356) }) {
				const QString form = size.width() > size.height() ? QStringLiteral("across") : QStringLiteral("upright");
				auto save = [&](const Phone &phone, const char *what) {
					phone.grab().save(name + QStringLiteral("%1_%2.png").arg(QLatin1String(what), form));
				};
				FakeUsbBridge bridge;
				bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QStringLiteral("STM32 Virtual ComPort") } };
				PhoneSession::setUsbBridgeForTests(&bridge);
				QSettings().setValue(QStringLiteral("phone/recents"),
						QStringLiteral("[{\"name\":\"Example device\",\"host\":\"192.0.2.20\",\"port\":1210,\"token\":true},"
									   "{\"usb\":true,\"name\":\"Example device\",\"vid\":6790,\"pid\":29987}]"));
				Phone phone(size);
				save(phone, "off");
				phone.openDrawer();
				save(phone, "connect");
				phone.tap(phone.item("recentRow"));
				phone.settle(300);
				save(phone, "token");
				phone.closeDrawer();
				phone.openSettings();
				save(phone, "settings");
				phone.closeSettings();
				PhoneSession *session = connectFake(phone);
				for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "PRESSURE" })
					if (session) session->setPlot(modelRow(session, QLatin1String(reg)), true);
				QTest::qWait(6000);
				save(phone, "registers");
				phone.openDrawer();
				save(phone, "connected");
				phone.closeDrawer();
				for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "TEMPERATURE", "LED_MODE" })
					if (session) session->setPin(modelRow(session, QLatin1String(reg)), true);
				phone.settle(500);
				save(phone, "pins");
				if (QQuickItem *list = phone.item("registerList"))
					list->setProperty("contentY", list->property("originY").toDouble() - list->property("topMargin").toDouble() + 150);
				phone.settle(400);
				save(phone, "pinsdown");
				for (const char *reg : { "SUPPLY_V", "SUPPLY_I", "TEMPERATURE", "LED_MODE" })
					if (session) session->setPin(modelRow(session, QLatin1String(reg)), false);
				phone.settle(300);
				openSheet(phone, QStringLiteral("SUPPLY_V"));
				save(phone, "sheet");
				closeSheet(phone);
				search(phone, QString());
				if (session) session->startRecord();
				QTest::qWait(1500);
				save(phone, "recording");
				if (session) session->stopRecord();
				(void) QTest::qWaitFor([&] { return session && !session->recording(); }, 3000);
				if (session) QFile::remove(session->recordFile());
				if (session) session->disconnectLink();
				PhoneSession::setUsbBridgeForTests(nullptr);
			}
		}
	}
	QSettings().remove(QStringLiteral("phone/recents"));
}

/* the redesigned Chart's pictures for the eye (not checks): <prefix>_<en|ar>_<dark|light>_r_<name>_<w>x<h>.png:
 * lanes (three registers), cursors (with the Measure strip), columns (its last columns), view (Measure over the view),
 * more, chipmenu, six, sixend (scrolled to the last lane), manual (a lane held), ysheet, plot (Lanes off), plotcursors,
 * empty. EVRE_PHONE_ONLY=partr saves only these */
void saveChartRedesignPictures(const QString &prefix) {
	const QString codes = qEnvironmentVariable("EVRE_SHOT_CODES", QStringLiteral("en,ar"));
	for (const QString &code : codes.split(QLatin1Char(','))) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			const QString name = QStringLiteral("%1_%2_%3_r_").arg(prefix, code, dark ? "dark" : "light");
			for (QSize size : { QSize(384, 832), QSize(412, 915), QSize(760, 354), QSize(844, 390) }) {
				Phone phone(size);
				const auto save = [&](const char *what) {
					phone.grab().save(name + QStringLiteral("%1_%2x%3.png").arg(QLatin1String(what)).arg(size.width()).arg(size.height()));
				};
				const auto closeMenu = [&](const char *menuName) {
					QObject *menu = phone.object(menuName);
					if (menu) QMetaObject::invokeMethod(menu, "close");
					(void) QTest::qWaitFor([&] { return menu && !menu->property("visible").toBool(); }, 3000);
					phone.settle(200);
				};
				ChartItem *chart = showChart(phone);
				phone.settle(400);
				save("empty");
				PhoneSession *session = connectFake(phone);
				if (session) session->setChartLanes(true);
				chart = showChart(phone);
				phone.window->setProperty("chartBars", false);
				if (chart) chart->setWindowSeconds(10);
				const auto plot = [&](std::initializer_list<const char *> regs) {
					for (const char *reg : regs) {
						const int row = modelRow(session, QLatin1String(reg));
						if (session && row >= 0) session->setPlot(row, true);
					}
				};
				plot({ "SUPPLY_V", "SUPPLY_I", "PRESSURE" });
				QTest::qWait(9000);
				save("lanes");
				phone.tap(phone.item("cursorsButton"));
				phone.settle(600);
				save("cursors");
				if (QQuickItem *columns = phone.item("measureValues")) QMetaObject::invokeMethod(columns, "positionViewAtEnd");
				phone.settle(300);
				save("columns");
				phone.tap(phone.item("cursorsButton"));
				phone.tap(phone.item("liveButton"));
				phone.tap(phone.item("measureButton"));
				phone.settle(900);
				save("view");
				phone.tap(phone.item("measureButton"));
				phone.tap(phone.item("chartMore"));
				phone.settle(400);
				save("more");
				closeMenu("moreMenu");
				phone.tap(phone.item("laneName"));
				phone.settle(400);
				save("chipmenu");
				closeMenu("chipMenu");
				plot({ "TEMPERATURE", "SETPOINT", "MOTOR_SPEED" });
				if (chart) (void) chart->setLaneRange(QStringLiteral("V"), 0, 30);
				QTest::qWait(3000);
				save("six");
				if (chart) chart->setLaneScroll(1e6);
				phone.settle(300);
				save("sixend");
				if (chart) chart->setLaneScroll(0);
				phone.tap(phone.item("laneManual"));
				phone.settle(700);
				save("ysheet");
				closeMenu("ySheet");
				if (session) session->setChartLanes(false);
				phone.settle(500);
				save("plot");
				phone.tap(phone.item("cursorsButton"));
				phone.settle(600);
				save("plotcursors");
				if (session) {
					session->setChartLanes(true);
					session->disconnectLink();
				}
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* A map of long names and extreme values on the smallest phone and one across, both languages: what the look at every
 * screen found. The sheet says a long name, long choices and 32 bytes whole, clear of its close cross; the bytes are
 * edited, copied and written whole; a pinned tile and a row keep a number's exponent; no Help page slides sideways; no
 * map without a name is offered */
void checkLongTexts() {
	const QString longName = QStringLiteral("OPERATING_MODE_OF_THE_TRACTION_INVERTER_ON_THE_REAR_AXLE");
	QTemporaryDir dir;
	const QString file = dir.filePath(QStringLiteral("long.json"));
	QFile out(file);
	if (out.open(QIODevice::WriteOnly))
		out.write(QStringLiteral("{ \"format\": \"evre-map/1\", \"device\": \"Long names\", \"device_id\": \"0x1001\", \"slave\": 1, "
				"\"login\": { \"addr\": \"0xF000\", \"size\": 16 }, \"registers\": [ "
				"{ \"name\": \"DEVICE_ID\", \"addr\": \"0xA000\", \"type\": \"u16\", \"access\": \"ro\", \"format\": \"hex\" }, "
				"{ \"name\": \"SERIAL\", \"addr\": \"0xA007\", \"type\": \"bytes\", \"size\": 32, \"access\": \"rw\" }, "
				"{ \"name\": \"OFFSET\", \"addr\": \"0xD080\", \"type\": \"f32\", \"unit\": \"µV/√Hz\", \"access\": \"rw\" }, "
				"{ \"name\": \"%1\", \"addr\": \"0xD085\", \"type\": \"u8\", \"access\": \"rw\", \"enum\": { \"0\": \"off\", "
				"\"1\": \"standby, waiting for the pre-charge relay to close\", \"2\": \"regenerative braking with current limit\" } } ] }")
						  .arg(longName).toUtf8());
	out.close();
	QByteArray bytes(32, '\0');
	for (int i = 0; i < 32; i++) bytes[i] = char(0xC0 + i);
	const QString hex = QString::fromLatin1(bytes.toHex(' ').toUpper());
	QStringList bad;
	for (const bool across : { false, true }) {
		const QString code = across ? QStringLiteral("ar") : QStringLiteral("en");
		language::apply(*qApp, code);
		{
			const QSize size = across ? QSize(760, 356) : QSize(360, 640);
			const QString where = QStringLiteral("%1 %2").arg(code, sizeText(size));
			Phone phone(size);
			PhoneSession *session = phone.session();
			if (!session || !session->loadMap(file)) {
				bad << where + QStringLiteral(": the map");
				continue;
			}
			for (const QString &name : session->mapNames())
				if (name.isEmpty()) bad << where + QStringLiteral(": a map without a name in the list");
			session = connectFake(phone);
			session->setWritesEnabled(true);

			/* the long name's sheet: whole, before the cross; each choice in its row */
			openSheet(phone, longName);
			const QQuickItem *title = phone.item("sheetName"), *cross = phone.item("sheetClose");
			const QRectF t = sceneRect(title), c = sceneRect(cross);
			if (!title || !cross || title->property("truncated").toBool() || t.intersects(c)
					|| QString(title->property("text").toString()).remove(QChar(0x200B)) != longName)
				bad << QStringLiteral("%1: the name at %2..%3, the cross from %4").arg(where).arg(t.left()).arg(t.right()).arg(c.left());
			for (int i = 0; i < 3; i++) {
				QQuickItem *row = phone.item(QByteArray("sheetChoice_" + QByteArray::number(i)).constData());
				const QList<QQuickItem *> texts = row ? row->childItems() : QList<QQuickItem *>();
				bool said = false;
				for (const QQuickItem *text : texts) {
					if (!text->inherits("QQuickText")) continue;
					said = text->property("contentHeight").toDouble() <= row->height() - 6 && !text->property("truncated").toBool();
				}
				if (!said) bad << QStringLiteral("%1: choice %2 out of its row").arg(where).arg(i);
			}
			closeSheet(phone);

			/* 32 bytes: written whole, then the box, the copy and the sheet's value hold them all */
			openSheet(phone, QStringLiteral("SERIAL"));
			phone.type("sheetField", hex);
			phone.tap(phone.item("sheetApply"));
			const bool sent = QTest::qWaitFor([&] {
				const QObject *sheet = phone.object("registerSheet");
				return sheet && sheet->property("answerOk").toBool() && !sheet->property("waiting").toBool();
			}, 3000);
			phone.settle(400);
			closeSheet(phone);
			openSheet(phone, QStringLiteral("SERIAL"));
			const QString box = phone.text("sheetField"), copied = session->registerList()->copy(1);
			if (!sent || box != hex || copied != QStringLiteral("SERIAL = ") + hex)
				bad << QStringLiteral("%1: bytes sent %2, the box \"%3\", copied \"%4\"").arg(where).arg(sent).arg(box, copied);
			closeSheet(phone);

			/* a number of a long exponent, in its row and pinned */
			openSheet(phone, QStringLiteral("OFFSET"));
			phone.type("sheetField", QStringLiteral("-1.234568e30"));
			phone.tap(phone.item("sheetApply"));
			phone.settle(700);
			phone.tap(phone.item("sheetPin"));
			closeSheet(phone);
			search(phone, QString());
			phone.settle(600);
			const QQuickItem *tile = within(pinTile(phone, "OFFSET"), QStringLiteral("pinValue"));
			const QQuickItem *row = within(regRow(phone, QStringLiteral("OFFSET")), QStringLiteral("regValue"));
			for (const QQuickItem *value : { tile, row }) {
				if (!value) {
					if (value == tile) bad << where + QStringLiteral(": no pinned tile");
					continue; /* across the row may be under the foot */
				}
				if (!value->property("text").toString().endsWith(QLatin1String("e+30"))
						|| (value->property("truncated").toBool() && value->property("elide").toInt() != Qt::ElideMiddle))
					bad << QStringLiteral("%1: \"%2\" loses its exponent").arg(where, value->property("text").toString());
			}
			openSheet(phone, QStringLiteral("OFFSET"));
			phone.tap(phone.item("sheetPin")); /* off again */
			phone.type("sheetField", QStringLiteral("25"));
			phone.tap(phone.item("sheetApply"));
			phone.settle(500);
			closeSheet(phone);

			/* every Help page as wide as the phone */
			QObject *help = phone.object("helpScreen");
			if (help) QMetaObject::invokeMethod(help, "open");
			for (int i = 0; help && i < help::phoneTopicCount(); i++) {
				QMetaObject::invokeMethod(help, "show", Q_ARG(QVariant, i));
				phone.settle(60);
				const QQuickItem *page = phone.item("helpPage");
				if (page && page->property("contentWidth").toDouble() > page->width() + 0.5)
					bad << QStringLiteral("%1: Help %2 is %3 wide in %4").arg(where).arg(i)
									.arg(page->property("contentWidth").toDouble()).arg(page->width());
			}
			if (help) QMetaObject::invokeMethod(help, "close");
			phone.settle(200);
			session->disconnectLink();
			session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, long names and extreme values, 360x640 and in Arabic 760x356: the sheet's name, "
			"choices and bytes whole and clear of the cross, an exponent never cut, Help never wider than the phone %1")
								 .arg(bad.join(QStringLiteral(" | "))));
}

/* The smallest phones (568x320 and 640x360 across, 320x568 upright), both languages: the buttons of the Chart's bar, of the
 * rail and of the Monitor's bar beside each other, none over another nor past the window (the window's length lay under
 * Lanes, Record over the last tab, Clear off the screen); the Y range's buttons in view with its error shown */
void checkSmallPhones() {
	QStringList bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (const QSize size : { QSize(568, 320), QSize(640, 360), QSize(320, 568) }) {
			const QString where = QStringLiteral("%1 %2").arg(code, sizeText(size));
			const bool across = size.width() > size.height();
			Phone phone(size);
			ChartItem *chart = chartWithUnits(phone, 4);
			if (!chart) {
				bad << where + QStringLiteral(": no chart");
				continue;
			}
			const auto apart = [&](const QString &what, const QStringList &names) {
				QList<QPair<QString, QRectF>> seen;
				for (const QString &name : names) {
					const QQuickItem *item = phone.item(name.toLatin1().constData());
					if (!item || !item->isVisible()) continue;
					const QRectF r = sceneRect(item);
					if (r.left() < -0.5 || r.top() < -0.5 || r.right() > size.width() + 0.5 || r.bottom() > size.height() + 0.5)
						bad << QStringLiteral("%1 %2: %3 past the window (%4..%5, %6..%7)").arg(where, what, name).arg(r.left())
										.arg(r.right()).arg(r.top()).arg(r.bottom());
					for (const auto &other : std::as_const(seen)) {
						const QRectF both = other.second.intersected(r);
						if (both.width() > 1 && both.height() > 1)
							bad << QStringLiteral("%1 %2: %3 over %4 by %5x%6").arg(where, what, name, other.first).arg(both.width())
											.arg(both.height());
					}
					seen << qMakePair(name, r);
				}
				if (seen.size() < 2) bad << QStringLiteral("%1 %2: only %3 shown").arg(where, what).arg(seen.size());
			};
			const QStringList bar{ QStringLiteral("barsButton"), QStringLiteral("liveButton"), QStringLiteral("holdButton"),
				QStringLiteral("windowButton"), QStringLiteral("lanesButton"), QStringLiteral("cursorsButton"),
				QStringLiteral("measureButton"), QStringLiteral("chartMore"), QStringLiteral("turnButton"),
				QStringLiteral("chartRecord") };
			chart->setProperty("windowSeconds", 290.0); /* a pinch's length: the widest text of the window's button */
			phone.settle(200);
			apart(QStringLiteral("the chart's bar"), bar);
			if (across) {
				phone.window->setProperty("chartBars", true);
				phone.settle(300);
				apart(QStringLiteral("the chart's bar by the rail"), bar);
				apart(QStringLiteral("the rail"), { QStringLiteral("linkPill"), QStringLiteral("tabRegisters"), QStringLiteral("tabChart"),
						QStringLiteral("tabMonitor"), QStringLiteral("tabLog"), QStringLiteral("recordButton"), QStringLiteral("settingsButton") });
				if (!phone.item("recordButton")->isVisible()) bad << where + QStringLiteral(": no Record on the rail");
			}
			phone.tap(phone.item("chartMore"));
			phone.tap(phone.item("yButton"));
			phone.type("yMinField", QStringLiteral("9"));
			phone.type("yMaxField", QStringLiteral("1"));
			phone.tap(phone.item("ySheetApply"));
			phone.settle(200);
			apart(QStringLiteral("the Y range"), { QStringLiteral("ySheetAuto"), QStringLiteral("ySheetCancel"), QStringLiteral("ySheetApply"),
					QStringLiteral("ySheetError") });
			phone.tap(phone.item("ySheetCancel"));
			phone.tap(phone.item("tabMonitor"));
			phone.settle(300);
			apart(QStringLiteral("the Monitor's bar"), { QStringLiteral("monitorTx"), QStringLiteral("monitorRx"),
					QStringLiteral("monitorPause"), QStringLiteral("monitorClear") });
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, the smallest phones: the Chart's bar, the rail, the Y range and the Monitor's bar, no "
			"button over another nor past the window, both languages %1").arg(bad.join(QStringLiteral(" | "))));
}

/* the seamless part's pictures for the eye (not checks): <prefix>_<en|ar>_<dark|light>_q_<name>_<w>x<h>.png: token (the
 * start's Connect), notthere (the start's try, the strip), lost and lostfoot (the values kept, the strip over the foot),
 * back (the trends broken), lostsheet, lostchart, backchart, fastoff, settings, notice. EVRE_PHONE_ONLY=seam saves only these */
void saveSeamlessPictures(const QString &prefix) {
	OnThread<Gateway> gate;
	for (const QString &code : qEnvironmentVariable("EVRE_SHOT_CODES", QStringLiteral("en,ar")).split(QLatin1Char(','))) {
		language::apply(*qApp, code);
		for (bool dark : { true, false }) {
			QSettings().setValue(QStringLiteral("ui/dark"), dark);
			for (QSize size : { QSize(384, 832), QSize(760, 356) }) {
				const auto save = [&](const Phone &phone, const char *what) {
					phone.grab().save(QStringLiteral("%1_%2_%3_q_%4_%5x%6.png").arg(prefix, code, dark ? "dark" : "light", QLatin1String(what))
											  .arg(size.width()).arg(size.height()));
				};
				{
					const AsLeft left;
					leaveRecent(recentTcp(NOBODY_PORT, true));
					Phone phone(size);
					phone.settle(700);
					save(phone, "token");
				}
				{
					const AsLeft left;
					leaveRecent(recentTcp(NOBODY_PORT));
					Phone phone(size);
					phone.settle(6000);
					save(phone, "notthere");
				}
				Phone phone(size);
				PhoneSession *session = connectFake(phone, gate.stand->port);
				session->setWritesEnabled(true);
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) {
					session->setPin(modelRow(session, QLatin1String(reg)), true);
					session->setPlot(modelRow(session, QLatin1String(reg)), true);
				}
				QTest::qWait(6000);
				gate.run([](Gateway *stand) { stand->become(Gateway::Closes, true); });
				phone.settle(4500);
				save(phone, "lost");
				QMetaObject::invokeMethod(phone.object("screenRegisters"), "showNotice", Q_ARG(QVariant, QStringLiteral("SUPPLY_V")));
				phone.settle(400);
				save(phone, "notice");
				QMetaObject::invokeMethod(phone.object("registerList"), "positionViewAtEnd");
				phone.settle(4500);
				save(phone, "lostfoot");
				gate.run([](Gateway *stand) { stand->become(Gateway::Pass, false); });
				(void) waitForState(session, PhoneSession::Connected, 6000);
				QMetaObject::invokeMethod(phone.object("registerList"), "toTop");
				phone.settle(4000);
				save(phone, "back");
				openSheet(phone, QStringLiteral("FAN_SPEED"));
				phone.type("sheetField", QStringLiteral("37"));
				gate.run([](Gateway *stand) { stand->become(Gateway::Refuses, true); });
				phone.settle(3000);
				save(phone, "lostsheet");
				closeSheet(phone);
				search(phone, QString());
				ChartItem *chart = showChart(phone);
				chart->setWindowSeconds(40);
				phone.settle(600);
				save(phone, "lostchart");
				gate.run([](Gateway *stand) { stand->become(Gateway::Pass, false); });
				(void) waitForState(session, PhoneSession::Connected, 6000);
				phone.settle(4000);
				save(phone, "backchart");
				phone.tap(phone.item("tabRegisters"));
				phone.openSettings();
				save(phone, "settings");
				phone.closeSettings();
				for (const char *reg : { "SUPPLY_V", "TEMPERATURE" }) session->setPin(modelRow(session, QLatin1String(reg)), false);
				session->disconnectLink();
				/* fast lines as a start brings them back */
				QSettings().setValue(QStringLiteral("phone/plotted/") + session->mapName(), QStringList());
				session->loadMap(phone::mapsFolder() + QStringLiteral("/example_fast.json"));
				QSettings().setValue(QStringLiteral("phone/plotted/") + session->mapName(),
						QStringList{ QStringLiteral("ADC.V_BUS:0"), QStringLiteral("ADC.I_LOAD:1") });
				session->loadMap(phone::mapsFolder() + QStringLiteral("/example_fast.json"));
				showChart(phone);
				phone.settle(600);
				save(phone, "fastoff");
				session->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
			}
		}
	}
	QSettings().remove(QStringLiteral("ui/dark"));
	language::apply(*qApp, QStringLiteral("en"));
}

/* how many of the Log's lines hold this text */
int logLines(PhoneSession *session, const QString &part) {
	return session ? int(session->log()->text().split(QLatin1Char('\n')).filter(part).size()) : 0;
}

/* The keyboard's Send tapped twice before the device answers: one write goes out, as the Write button, off until the
 * answer, sends one. The device is stalled, so neither can be answered between the two; each write sent would end in a
 * line of its own in the Log. Answering again, Enter writes again */
void checkWriteOnce() {
	OnThread<StallingProxy> proxy;
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone, proxy.stand->port);
	if (session) session->setWritesEnabled(true);
	openSheet(phone, QStringLiteral("FAN_SPEED"));
	phone.type("sheetField", QStringLiteral("44"));
	focusField(phone, "sheetField");
	proxy.stand->stall = true;
	QTest::keyClick(phone.window, Qt::Key_Return);
	QTest::keyClick(phone.window, Qt::Key_Return);
	const QString refused = QStringLiteral("write refused: FAN_SPEED = 44");
	const bool ended = QTest::qWaitFor([&] { return logLines(session, refused) > 0; }, 8000);
	QTest::qWait(4000); /* a second one's end */
	const int sent = logLines(session, refused);
	proxy.stand->stall = false;
	(void) QTest::qWaitFor([&] { return session && !session->silent(); }, 5000);
	QTest::keyClick(phone.window, Qt::Key_Return);
	const bool again = QTest::qWaitFor([&] { return logLines(session, QStringLiteral("written: FAN_SPEED = 44")) == 1; }, 8000);
	check(ended && sent == 1 && again,
			QStringLiteral("phone, Enter twice before the answer: one write goes to the device (%1 sent), and Enter writes "
					"again once it has ended (%2)").arg(sent).arg(again));
	if (session) session->disconnectLink();
}

/* Another map chosen while a recording runs (Connect offers the map with the link up). The columns are the map's before,
 * known by their addresses: the file went on with the new map's register at an address under the old one's name. The
 * recording ends with its map, and says so; the same map chosen again leaves it running */
void checkRecordMapChange() {
	QTemporaryDir dir;
	const QString example = phone::mapsFolder() + QStringLiteral("/example_device.json");
	QFile in(example);
	QByteArray json = in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
	json.replace("\"name\": \"FAN_SPEED\"", "\"name\": \"VALVE\"");
	const QString other = dir.filePath(QStringLiteral("other.json"));
	QFile out(other);
	if (out.open(QIODevice::WriteOnly)) out.write(json);
	out.close();
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	if (session) session->startRecord();
	const bool started = QTest::qWaitFor([&] { return session && session->recording(); }, 3000);
	QTest::qWait(500);
	if (session) session->loadMap(example);
	QTest::qWait(500);
	const bool goesOn = session && session->recording();
	const bool loaded = session && session->loadMap(other) && modelRow(session, QStringLiteral("VALVE")) >= 0;
	const bool ended = QTest::qWaitFor([&] { return session && !session->recording(); }, 2000);
	const QString said = session ? session->recordText() : QString();
	QTest::qWait(500);
	if (session && !ended) {
		session->stopRecord();
		(void) QTest::qWaitFor([&] { return !session->recording(); }, 3000);
	}
	/* what the file's last row has under FAN_SPEED, a register the map of that moment does not have */
	QFile csv(session ? session->recordFile() : QString());
	const QStringList lines = csv.open(QIODevice::ReadOnly)
			? QString::fromUtf8(csv.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts) : QStringList();
	csv.close();
	const qsizetype column = lines.isEmpty() ? -1 : lines.first().split(QLatin1Char(',')).indexOf(QStringLiteral("FAN_SPEED [%]"));
	const QString last = column < 0 ? QString() : lines.last().split(QLatin1Char(',')).value(column);
	check(started && goesOn && loaded && column > 0 && lines.size() > 2 && ended && said.startsWith(QLatin1String("Saved evre_")),
			QStringLiteral("phone, another map while recording: the recording ends with its map (%1, \"%2\"; else VALVE's values "
					"went on under FAN_SPEED: \"%3\" in the last of %4 lines), the same map again leaves it running (%5)")
					.arg(ended).arg(said, last).arg(lines.size()).arg(goesOn));
	if (session) {
		QFile::remove(session->recordFile());
		session->disconnectLink();
		session->loadMap(example);
	}
}

/* a file with no registers chosen as the map (a bus of the desktop's): refused with a reason, the map and its registers
 * stay, at the next start too. It opened as a map of nothing: every row and line gone, and no word why */
void checkMapWithoutRegisters() {
	const QString bus = phone::mapsFolder() + QStringLiteral("/example_bus.json");
	bool refused = false, kept = false, next = false;
	QString said;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		const QString map = session ? session->mapFile() : QString();
		const qsizetype rows = session ? session->registers()->rows().size() : 0;
		refused = session && QFile::exists(bus) && !session->loadMap(bus);
		said = session ? session->mapError() : QString();
		kept = session && rows > 0 && session->registers()->rows().size() == rows && session->mapFile() == map;
	}
	{
		Phone phone(PORTRAIT);
		next = phone.session() && phone.session()->registers()->rows().size() > 0;
		if (phone.session()) phone.session()->loadMap(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	}
	check(refused && kept && next && said.contains(QLatin1String("no registers in it")),
			QStringLiteral("phone, a file with no registers as the map: refused (%1, \"%2\"), the registers stay (%3), at the next "
					"start too (%4)").arg(refused).arg(said).arg(kept).arg(next));
}

/* Two boards of the same kind on a hub (the same USB IDs), connected to the first: unplugged, the app must not go on
 * with the second by itself, writes and all. The first plugged in again, under a new name, is connected to */
void checkUsbOtherBoard() {
	const QString other = QStringLiteral("/dev/bus/usb/001/003"), back = QStringLiteral("/dev/bus/usb/001/004");
	FakeUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() }, { other, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (session) {
			session->setAutoReconnect(true);
			session->connectUsb(USB_DEVICE, 115200);
		}
		(void) QTest::qWaitFor([&] { return bridge.opens == 1 && bridge.sink; }, 3000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		const bool up = waitForState(session, PhoneSession::Connected, 3000);
		bridge.list = { { other, 0x0483, 0x5740, QString() } };
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbGone(); });
		const bool tried = QTest::qWaitFor([&] { return bridge.opens == 2 && bridge.sink; }, 3000);
		const QString after = bridge.lastOpened();
		bridge.list = { { other, 0x0483, 0x5740, QString() }, { back, 0x0483, 0x5740, QString() } };
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbFailed(QStringLiteral("not plugged in")); });
		(void) QTest::qWaitFor([&] { return bridge.opens == 3; }, 4000);
		const QString then = bridge.lastOpened();
		check(up && tried && after == USB_DEVICE && then == back,
				QStringLiteral("phone, two boards alike: the one connected to unplugged, the other is not taken for it (opened "
						"%1); back under a new name, it is (%2)").arg(after, then));
		if (session) session->disconnectLink();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
}

/* a board on USB that refuses every request with "permission denied", as one whose map has a login */
class RefusingUsbBridge : public FakeUsbBridge {
public:
	void send(const QByteArray &bytes) override {
		parser.feed(bytes);
		evre::Frame frame;
		while (parser.next(frame))
			if (Sink *to = sink) to->usbBytes(evre::build(frame.slave, evre::ERROR_RESP, frame.addr, frame.cnt, QByteArray(1, char(3))));
	}
};

/* A token goes with a TCP link alone. A USB device in Recent that refused once was marked as wanting one: a tap on its
 * row then asked for a token and Connect sent it to the host in the fields, another device. Its row opens the board */
void checkUsbTokenNotAsked() {
	RefusingUsbBridge bridge;
	bridge.list = { { USB_DEVICE, 0x0483, 0x5740, QString() } };
	PhoneSession::setUsbBridgeForTests(&bridge);
	QSettings().setValue(QStringLiteral("phone/recents"),
			QStringLiteral("[{\"usb\":true,\"name\":\"Example device\",\"vid\":1155,\"pid\":22336,\"baud\":115200}]"));
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		phone.openDrawer();
		phone.tap(phone.item("recentRow"));
		(void) QTest::qWaitFor([&] { return bridge.opens == 1 && bridge.sink; }, 3000);
		bridge.fromJava([](evre::UsbBridge::Sink *sink) { sink->usbOpened(); });
		const bool wants = QTest::qWaitFor([&] { return logLines(session, QStringLiteral("the device wants a login")) > 0; }, 3000);
		if (session) session->disconnectLink();
		phone.settle(1500); /* a page that closed itself on the link */
		if (!phone.drawerOpen()) phone.openDrawer();
		phone.tap(phone.item("recentRow"));
		const bool opened = QTest::qWaitFor([&] { return bridge.opens == 2; }, 3000);
		const QQuickItem *asked = phone.item("tokenAsked");
		const bool asks = asked && asked->isVisible();
		check(wants && opened && !asks,
				QStringLiteral("phone, a USB board that refuses for want of a login: a tap on its Recent row opens it again (%1), no "
						"token asked for that would go to the host in the fields (%2)").arg(opened).arg(asks));
		if (session) session->disconnectLink();
	}
	PhoneSession::setUsbBridgeForTests(nullptr);
	QSettings().remove(QStringLiteral("phone/recents"));
}

/* Android 12 and newer refuse a foreground service started from the background (a device that came while the app was
 * away), and nothing says so here: the app in front again asks for it again while a link is up, and only then */
void checkServiceHeldAgain() {
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	{
		Phone phone(PORTRAIT);
		emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
		const int before = system.holds; /* no link: nothing to hold */
		PhoneSession *session = connectFake(phone);
		const QString text = system.text;
		system.serviceUp = false; /* refused */
		const int asked = system.holds;
		emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
		const bool again = system.serviceUp && system.holds == asked + 1 && system.text == text;
		if (session) session->disconnectLink();
		emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
		check(before == 0 && asked > 0 && again && !system.serviceUp,
				QStringLiteral("phone, the service refused in the background: asked for again as the app comes to the front with a "
						"link (%1, \"%2\"), not without one (%3, %4)").arg(again).arg(text).arg(before).arg(system.serviceUp));
	}
	PhoneSession::setSystemBridgeForTests(nullptr);
}

/* a recording stopped and another started in the same second: the second has a file of its own, the first keeps its
 * rows (the names are the time in seconds, and a file that is there was written over) */
void checkRecordNames() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	QString first, second;
	qint64 rows = 0;
	bool sameSecond = false;
	const auto record = [&](bool on) {
		if (!session) return false;
		if (on) session->startRecord();
		else session->stopRecord();
		return QTest::qWaitFor([&] { return session->recording() == on; }, 3000);
	};
	for (int tries = 0; session && !sameSecond && tries < 10; ++tries) {
		(void) QTest::qWaitFor([] { return QTime::currentTime().msec() < 60; }, 3000);
		const int at = QTime::currentTime().second();
		(void) record(true);
		first = session->recordFile();
		QTest::qWait(300);
		(void) record(false);
		rows = QFileInfo(first).size();
		(void) record(true);
		second = session->recordFile();
		sameSecond = QTime::currentTime().second() == at;
		(void) record(false);
		if (!sameSecond) {
			QFile::remove(first);
			QFile::remove(second);
		}
	}
	const bool kept = first != second && QFileInfo(first).size() == rows && QFileInfo::exists(second);
	check(sameSecond && rows > 0 && kept,
			QStringLiteral("phone, two recordings in one second (%1): a file each, the first one's %2 bytes kept: %3, %4")
					.arg(sameSecond).arg(rows).arg(QFileInfo(first).fileName(), QFileInfo(second).fileName()));
	QFile::remove(first);
	QFile::remove(second);
	if (session) session->disconnectLink();
}

/* A recording the engine ends for a full disk: the notice and the Log say why, not "Saved" with rows the file may not
 * hold; the next one, stopped by hand, is saved as ever */
void checkRecordDiskFull() {
	Phone phone(PORTRAIT);
	PhoneSession *session = connectFake(phone);
	QString said, saved;
	bool logged = false;
	if (session) {
		QSignalSpy notices(session, &PhoneSession::notice);
		const auto recording = [&](bool on) { return QTest::qWaitFor([&] { return session->recording() == on; }, 3000); };
		session->startRecord();
		(void) recording(true);
		QTest::qWait(300);
		session->failRecordForTests(QStringLiteral("No space left on device"));
		if (recording(false) && !notices.isEmpty()) said = notices.last().value(0).toString();
		logged = session->log()->contains(QStringLiteral("No space left on device"))
				&& !session->log()->contains(QStringLiteral("CSV recording stopped"));
		QFile::remove(session->recordFile());
		session->startRecord();
		(void) recording(true);
		session->stopRecord();
		if (recording(false)) saved = session->recordText();
		QFile::remove(session->recordFile());
		session->disconnectLink();
	}
	check(said.startsWith(QLatin1String("Recording ended: evre_")) && said.endsWith(QLatin1String("takes no more: No space left on device"))
					&& logged && saved.startsWith(QLatin1String("Saved evre_")),
			QStringLiteral("phone, a recording ended by a full disk: the notice and the Log say why (\"%1\", %2); the next one is saved (\"%3\")")
					.arg(said).arg(logged).arg(saved));
}

/* A number as an Arabic keyboard writes it has its own decimal point (U+066B, Arabic digits around it), in a register's
 * sheet; and the Y range takes the digits, the point and the comma the sheet takes (it asked for "a number") */
void checkArabicPoint() {
	QString said;
	bool written = false;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		if (session) session->setWritesEnabled(true);
		openSheet(phone, QStringLiteral("SETPOINT"));
		phone.type("sheetField", QStringLiteral("٢٫٥"));
		phone.tap(phone.item("sheetApply"));
		written = QTest::qWaitFor([&] { return modelValue(session, QStringLiteral("SETPOINT")) == QLatin1String("2.5"); }, 3000);
		said = phone.text("sheetAnswer");
		if (session) session->disconnectLink();
	}
	const OnePlot one;
	Phone phone(LANDSCAPE);
	ChartItem *chart = showFedChart(phone);
	if (chart) chart->addLine(1, QColor(Qt::red), QStringLiteral("LINE"), QStringLiteral("V"));
	phone.settle(200);
	tapMore(phone, "yButton");
	phone.type("yMinField", QStringLiteral("٠"));
	phone.type("yMaxField", QStringLiteral("١٢٫٥"));
	phone.tap(phone.item("ySheetApply"));
	phone.settle(300);
	const double low = chart ? chart->yLow() : -1, high = chart ? chart->yHigh() : -1;
	check(written && chart && !chart->yAuto() && low == 0 && high == 12.5,
			QStringLiteral("phone, the Arabic decimal point: SETPOINT written as 2.5 (%1, \"%2\"); the Y range typed in Arabic digits "
					"holds %3 to %4 (\"%5\")").arg(written).arg(said).arg(low).arg(high).arg(phone.text("ySheetError")));
}

/* An enum on a register with a scale: choosing "blink" (raw 2 at 0.1) writes the raw 2, not the 20 its number read as a shown
 * value gives; and where the names are numbers themselves (raw 0 is called "2") the raw 2 again, not that name's 0. The
 * sheet opened again has the row of the value now ticked */
void checkEnumScaled() {
	const QString example = phone::mapsFolder() + QStringLiteral("/example_device.json");
	QFile in(example);
	const QByteArray json = in.open(QIODevice::ReadOnly) ? in.readAll() : QByteArray();
	QTemporaryDir dir;
	QStringList bad;
	for (const bool scaled : { true, false }) {
		QByteArray changed = json;
		if (scaled) changed.replace("\"name\": \"LED_MODE\",", "\"name\": \"LED_MODE\", \"scale\": 0.1,");
		else changed.replace("\"0\": \"off\"", "\"0\": \"2\"");
		const QString file = dir.filePath(scaled ? QStringLiteral("scaled.json") : QStringLiteral("named.json"));
		QFile out(file);
		if (changed == json || !out.open(QIODevice::WriteOnly) || out.write(changed) != changed.size()) bad << QStringLiteral("no map");
		out.close();
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (!session || !session->loadMap(file)) bad << QStringLiteral("the map not loaded");
		connectFake(phone);
		if (session) session->setWritesEnabled(true);
		const QString where = scaled ? QStringLiteral("scale 0.1") : QStringLiteral("a name \"2\"");
		const auto says = [](QQuickItem *choice) {
			QString text;
			forEachItem(choice, [&](QQuickItem *item) { if (item->inherits("QQuickText")) text += item->property("text").toString(); });
			return text;
		};
		const auto choose = [&](const QString &name, const QString &bytes) {
			openSheet(phone, QStringLiteral("LED_MODE"));
			QQuickItem *row = nullptr;
			forEachItem(phone.item("sheetChoices"), [&](QQuickItem *item) {
				if (item->objectName().startsWith(QLatin1String("sheetChoice_"))
						&& says(item).startsWith(name)) row = item;
			});
			phone.tap(row);
			phone.tap(phone.item("sheetApply"));
			const QString said = QStringLiteral("(%1 at 0xD085)").arg(bytes);
			const bool written = QTest::qWaitFor([&] { return session && session->log()->contains(said); }, 3000);
			phone.settle(600); /* read back */
			closeSheet(phone);
			openSheet(phone, QStringLiteral("LED_MODE"));
			QStringList ticked;
			forEachItem(phone.item("sheetChoices"), [&](QQuickItem *item) {
				if (item->objectName().startsWith(QLatin1String("sheetChoice_")) && item->property("picked").toBool())
					ticked << says(item);
			});
			closeSheet(phone);
			if (!written || ticked.size() != 1 || !ticked.first().startsWith(name))
				bad << QStringLiteral("%1, %2: written as %3 %4, ticked \"%5\"").arg(where, name, bytes).arg(written).arg(ticked.join(QLatin1Char('+')));
		};
		choose(QStringLiteral("blink"), QStringLiteral("02"));
		choose(QStringLiteral("on"), QStringLiteral("01"));
		if (session) {
			session->disconnectLink();
			session->loadMap(example);
		}
	}
	check(bad.isEmpty(), QStringLiteral("phone, an enum on a register with a scale, or with numbers for names: the value chosen writes its "
			"own raw number, and its row is the one ticked %1").arg(bad.join(QStringLiteral(" | "))));
}

/* The recordings: Settings says how many, a tap lists them newest first with when, how long and how big; Share hands the file
 * itself to the phone's share sheet; the bin asks in the row, a back or Cancel keeps it, Delete removes the file and its notes
 * alone; the one being written has neither; ended, the bar at the foot says so with Share, and a tap on it opens the list */
void checkRecordings() {
	QStringList bad;
	const auto want = [&](bool ok, const char *what) { if (!ok) bad << QLatin1String(what); };
	const QDate day(2026, 12, 25);
	want(RecordingList::lengthText(151) == QLatin1String("02:31") && RecordingList::lengthText(3751) == QLatin1String("1:02:31"), "a length's text");
	want(RecordingList::sizeText(640) == QLatin1String("640 B") && RecordingList::sizeText(12340) == QLatin1String("12 KB")
					&& RecordingList::sizeText(2700000) == QLatin1String("2.7 MB"), "a size's text");
	want(RecordingList::whenText(QDateTime(day, QTime(16, 28)), day) == QLatin1String("Today 16:28")
					&& RecordingList::whenText(QDateTime(day.addDays(-1), QTime(9, 5)), day) == QLatin1String("Yesterday 09:05")
					&& RecordingList::whenText(QDateTime(day.addDays(-3), QTime(18, 55)), day) == QLatin1String("2026-12-22 18:55"), "a time's text");
	const QString folder = PhoneSession::recordingsFolder();
	QDir(folder).removeRecursively();
	QDir().mkpath(folder);
	const auto file = [&](const QString &name, int seconds) {
		QFile out(folder + QLatin1Char('/') + name);
		if (!out.open(QIODevice::WriteOnly)) return;
		out.write("time_s,datetime,SUPPLY_V [V]\n");
		for (int i = 0; i <= seconds * 2; ++i)
			out.write(QStringLiteral("%1,2026-12-22T18:55:%2.000,12.5\n").arg(i / 2.0, 0, 'f', 6).arg(i / 2 % 60, 2, 10, QLatin1Char('0')).toLatin1());
	};
	file(QStringLiteral("evre_20261222_185530.csv"), 90);
	file(QStringLiteral("evre_20261220_080000.csv"), 5);
	QFile notes(folder + QStringLiteral("/evre_20261220_080000.csv.notes.json"));
	if (notes.open(QIODevice::WriteOnly)) notes.write("{}");
	notes.close();
	FakeSystem system;
	PhoneSession::setSystemBridgeForTests(&system);
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		const auto row = [&](int i, const char *name) {
			const QList<QQuickItem *> rows = visibleNamed(phone.item("recordingsList"), QStringLiteral("recordingRow"));
			for (QQuickItem *item : rows)
				if (item->property("index").toInt() == i) return within(item, QLatin1String(name));
			return static_cast<QQuickItem *>(nullptr);
		};
		const auto textOf = [&](int i, const char *name) { const QQuickItem *item = row(i, name); return item ? item->property("text").toString().remove(QChar(0x200B)) : QString(); };
		const auto opened = [&] { const QObject *sheet = phone.object("recordingsSheet"); return sheet && sheet->property("visible").toBool(); };
		phone.openSettings();
		want(phone.text("recordingsCount") == QLatin1String("2"), "Settings' count");
		phone.tap(phone.item("recordingsRow"));
		want(opened() && textOf(0, "recordingName") == QLatin1String("evre_20261222_185530.csv") && textOf(0, "recordingDetail").startsWith(QStringLiteral("2026-12-22 18:55 · 01:30 · "))
						&& textOf(1, "recordingName") == QLatin1String("evre_20261220_080000.csv"), "the list");
		phone.tap(row(1, "recordingShare"));
		want(system.shared == QStringList{ QFileInfo(folder + QStringLiteral("/evre_20261220_080000.csv")).absoluteFilePath() + QStringLiteral(" text/csv") }, "Share");
		phone.tap(row(1, "recordingDelete"));
		want(row(1, "recordingQuestion") && row(1, "recordingQuestion")->isVisible() && textOf(1, "recordingQuestion").contains(QLatin1String("evre_20261220_080000.csv")), "not asked");
		want(pressBack(phone) && opened() && session->recordings()->count() == 2, "a back does not keep it");
		phone.settle();
		phone.tap(row(1, "recordingDelete"));
		phone.tap(row(1, "recordingDeleteNow"));
		want(session->recordings()->count() == 1 && !QFile::exists(folder + QStringLiteral("/evre_20261220_080000.csv"))
						&& !QFile::exists(notes.fileName()) && QFile::exists(folder + QStringLiteral("/evre_20261222_185530.csv")), "Delete");
		want(pressBack(phone), "the back not taken");
		phone.settle();
		want(!opened(), "a back does not close it");
		phone.closeSettings();
		/* one being written */
		phone.tap(phone.item("recordButton"));
		want(QTest::qWaitFor([&] { return session->recording(); }, 4000), "no recording");
		const QString running = QFileInfo(session->recordFile()).fileName();
		phone.openSettings();
		phone.tap(phone.item("recordingsRow"));
		want(textOf(0, "recordingName") == running && textOf(0, "recordingDetail").endsWith(QLatin1String("recording now"))
						&& !row(0, "recordingShare")->isVisible() && !row(0, "recordingDelete")->isVisible() && !session->recordings()->remove(0), "the one being written");
		pressBack(phone);
		phone.settle();
		phone.closeSettings();
		QTest::qWait(1200);
		phone.tap(phone.item("tabLog"));
		phone.tap(phone.item("recordButton"));
		const QQuickItem *bar = phone.item("savedBar");
		want(QTest::qWaitFor([&] { return bar && bar->property("opacity").toDouble() > 0.95; }, 4000)
						&& phone.text("savedText").startsWith(QStringLiteral("Saved · 00:0")) && phone.text("savedName").remove(QChar(0x200B)) == running, "not said, on the Log");
		language::apply(*qApp, QStringLiteral("ar")); /* another language while it shows */
		phone.engine->retranslate();
		want(!phone.text("savedText").contains(QLatin1String("Saved")) && phone.text("savedText").contains(QLatin1String("00:0")), "the bar keeps the old language");
		language::apply(*qApp, QStringLiteral("en"));
		phone.engine->retranslate();
		phone.tap(phone.item("savedShare"));
		want(system.shared.size() == 2 && system.shared.constLast().contains(running) && !opened(), "the bar's Share");
		phone.settle(300);
		want(!bar->isVisible(), "the bar stays");
		session->disconnectLink();
	}
	/* whole on small and low windows, both languages, the question too */
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), QSize(320, 568), QSize(760, 384) }) {
			Phone phone(size);
			QMetaObject::invokeMethod(phone.object("recordingsSheet"), "open");
			phone.settle(500);
			const auto fits = [&](const char *name) {
				for (QQuickItem *item : visibleNamed(phone.item("recordingsList"), QLatin1String(name))) {
					const QRectF at = sceneRect(item);
					if (at.left() < -0.5 || at.right() > size.width() + 0.5 || item->property("truncated").toBool() || (item->property("clicked").isValid() && at.height() < 47.5))
						bad << QStringLiteral("%1 %2: %3").arg(code, sizeText(size), QLatin1String(name));
				}
			};
			for (const char *name : { "recordingName", "recordingDetail", "recordingShare", "recordingDelete" }) fits(name);
			if (code == QLatin1String("ar")) /* from the right in every row, the size and the date not turned around */
				for (const QQuickItem *item : visibleNamed(phone.item("recordingsList"), QStringLiteral("recordingDetail"))) {
					static const QRegularExpression bytes(QStringLiteral("\u2066[\\d.]+ [KMG]?B\u2069$"));
					const QString text = item->property("text").toString();
					if (!text.startsWith(QChar(0x200F)) || !bytes.match(text).hasMatch()) bad << QStringLiteral("the order in ") + text;
				}
			if (QObject *sheet = phone.object("recordingsSheet")) sheet->setProperty("asking", 0);
			phone.settle(200);
			for (const char *name : { "recordingQuestion", "recordingKeep", "recordingDeleteNow" }) fits(name);
			if (const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT"); !prefix.isEmpty())
				phone.grab().save(prefix + QStringLiteral("_recordings_%1_%2.png").arg(code).arg(size.width()));
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	PhoneSession::setSystemBridgeForTests(nullptr);
	QDir(folder).removeRecursively();
	check(bad.isEmpty(), QStringLiteral("phone, the recordings: counted in Settings, listed newest first, shared, deleted once asked, the one being written "
			"left alone; the bar when one ends with Share; whole on small windows in both languages %1").arg(bad.join(QStringLiteral(" | "))));
}

/* A recording opened from the list: the whole of it in view, longer than the live chart's longest window; the columns that move
 * drawn, others ticked in the sheet and found by its search; a pinch zooms around the middle, a drag stops at the ends, a double
 * tap and All show it whole; the live chart keeps its lines; a back goes to the list; a file that is no recording says why */
void checkRecordingView() {
	QStringList bad;
	const auto want = [&](bool ok, const char *what) { if (!ok) bad << QLatin1String(what); };
	const QString folder = PhoneSession::recordingsFolder();
	QDir(folder).removeRecursively();
	QDir().mkpath(folder);
	QFile out(folder + QStringLiteral("/evre_20261222_185530.csv")), broken(folder + QStringLiteral("/evre_20261201_120000.csv"));
	const QDateTime begun(QDate(2026, 12, 22), QTime(18, 55, 30));
	if (out.open(QIODevice::WriteOnly)) {
		out.write("time_s,datetime,CLOCK [ms],SUPPLY_V [V],SUPPLY_I [A],MCU_TEMP [°C]\n");
		for (int i = 0; i <= 4000; ++i)
			out.write(QStringLiteral("%1,%2,%6,%3,%4,%5\n").arg(i / 10.0, 0, 'f', 6).arg(begun.addMSecs(i * 100).toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss.zzz")))
							  .arg(12 + std::sin(i / 50.0)).arg(2 + std::cos(i / 50.0)).arg(40 + i / 1000.0).arg(i * 100).toUtf8());
	}
	out.close();
	if (broken.open(QIODevice::WriteOnly)) broken.write("no recording at all\n");
	broken.close();
	for (QSize size : { PORTRAIT, QSize(760, 384), QSize(320, 568) }) {
		Phone phone(size);
		PhoneSession *session = phone.session();
		ChartItem *live = session ? session->chart() : nullptr;
		const int liveLines = live ? live->lineCount() : -1;
		QMetaObject::invokeMethod(phone.object("recordingsSheet"), "open");
		phone.settle(500);
		const QList<QQuickItem *> rows = visibleNamed(phone.item("recordingsList"), QStringLiteral("recordingOpen"));
		phone.tap(rows.value(0));
		RecordingView *viewer = session ? session->viewer() : nullptr;
		want(viewer && QTest::qWaitFor([&] { return viewer->ready() && viewer->chart(); }, 8000), "not opened");
		if (!viewer || !viewer->chart()) continue;
		phone.settle(400);
		ChartItem *chart = viewer->chart();
		const auto close = [](double a, double b, double by = 0.01) { return std::fabs(a - b) <= by; };
		const auto whole = [&] { return close(chart->windowSeconds(), 400) && close(chart->viewEnd(), 400) && chart->allShown(); };
		want(chart != live && whole() && !chart->live() && viewer->detail() == QLatin1String("06:40"), "not whole in view");
		want(chart->lineCount() == 2 && chart->hasLine(2) && chart->hasLine(3) && !chart->hasLine(1), "not the lines that go up and down");
		const QQuickItem *all = phone.item("recordingLoader") ? within(phone.item("recordingLoader"), QStringLiteral("allButton")) : nullptr;
		for (const char *name : { "liveButton", "holdButton", "chartRecord" })
			if (const QQuickItem *item = within(phone.item("recordingLoader"), QLatin1String(name)); item && item->isVisible()) bad << QLatin1String(name) + QStringLiteral(" shown");
		for (const char *name : { "allButton", "windowButton", "lanesButton", "cursorsButton", "measureButton", "chartMore" }) {
			const QRectF at = sceneRect(within(phone.item("recordingLoader"), QLatin1String(name)));
			if (at.width() < 30 || at.left() < -0.5 || at.right() > size.width() + 0.5) bad << sizeText(size) + QLatin1Char(' ') + QLatin1String(name);
		}
		want(sceneRect(all).right() <= sceneRect(within(phone.item("recordingLoader"), QStringLiteral("lanesButton"))).left() + 0.5, "the bar's buttons over each other");
		chart->zoomTime(4);
		phone.settle(200);
		want(close(chart->windowSeconds(), 100) && close(chart->viewEnd(), 250), "a pinch not around the middle");
		chart->panPixels(-100000);
		phone.settle(100);
		want(close(chart->viewEnd(), 400), "a drag past the end");
		chart->panPixels(100000);
		phone.settle(100);
		want(close(chart->viewEnd(), 100), "a drag past the start");
		phone.tap(all);
		want(whole(), "All");
		chart->zoomTime(2);
		chart->setLive(true);
		phone.settle(100);
		want(whole() && !chart->live(), "a double tap");
		QMetaObject::invokeMethod(phone.object("columnsSheet"), "open");
		phone.settle(400);
		want(viewer->rowCount() == 4, "the columns");
		for (int i = 0; i < viewer->rowCount(); ++i) /* the ticks as the chart has them */
			want(viewer->data(viewer->index(i), RecordingView::PlottedRole).toBool() == (i == 1 || i == 2), "a line on the chart not ticked");
		for (QQuickItem *item : visibleNamed(phone.item("columnList"), QStringLiteral("columnRow")))
			want(item->property("plotted").toBool() == chart->hasLine(item->property("column").toInt() + 1), "a row's tick");
		viewer->setSearch(QStringLiteral("clo"));
		phone.settle(200);
		const QList<QQuickItem *> found = visibleNamed(phone.item("columnList"), QStringLiteral("columnRow"));
		want(found.size() == 1, "the search");
		phone.tap(found.value(0));
		want(chart->lineCount() == 3 && chart->hasLine(1), "a column ticked");
		want(viewer->setPlotted(1, false) && chart->lineCount() == 2 && !chart->hasLine(2), "a column taken off");
		want(!live || live->lineCount() == liveLines, "the live chart changed");
		if (const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT"); !prefix.isEmpty()) {
			phone.grab().save(prefix + QStringLiteral("_viewer_columns_%1.png").arg(size.width()));
			pressBack(phone);
			phone.settle(400);
			phone.grab().save(prefix + QStringLiteral("_viewer_%1.png").arg(size.width()));
		} else pressBack(phone);
		phone.settle(400);
		const QObject *page = phone.object("recordingScreen"), *sheet = phone.object("recordingsSheet");
		want(page && page->property("visible").toBool(), "a back closed more than the sheet");
		pressBack(phone);
		phone.settle(400);
		want(page && !page->property("visible").toBool() && sheet && sheet->property("visible").toBool() && viewer->rowCount() == 0, "a back does not go to the list");
		phone.tap(visibleNamed(phone.item("recordingsList"), QStringLiteral("recordingOpen")).value(1));
		want(QTest::qWaitFor([&] { return !viewer->loading() && !viewer->error().isEmpty(); }, 4000) && phone.text("recordingState").startsWith(QLatin1String("Not opened: ")), "a broken file says nothing");
		if (!phone.warnings.isEmpty()) bad << phone.warnings.constFirst();
	}
	QDir(folder).removeRecursively();
	check(bad.isEmpty(), QStringLiteral("phone, a recording in the chart: whole in view, the lines that move, columns ticked and found; zoomed, dragged to its ends, "
			"whole again; the live chart as it was; a back to the list; a broken file says why %1").arg(bad.join(QStringLiteral(" | "))));
}

/* A link that goes while the token is under way, again and again (a weak Wi-Fi): no refusal, so it is tried until the device
 * is there; a token whose bytes were lost on a link that stays up is sent again */
void checkLoginCutOff() {
	OnThread<Gateway> gate;
	MemoryVault vault; /* the token is kept only once the device took it */
	TokenVault::setForTests(&vault);
	QStringList bad;
	const auto want = [&](bool ok, const char *what) { if (!ok) bad << QLatin1String(what); };
	for (const Gateway::Mode mode : { Gateway::Cuts, Gateway::Swallows }) {
		const bool cuts = mode == Gateway::Cuts;
		gate.run([mode](Gateway *stand) { stand->become(mode, true); });
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		if (!session) break;
		const int before = gate.stand->connections;
		session->setAutoReconnect(true);
		session->connectTcp(QStringLiteral("127.0.0.1"), gate.stand->port, QStringLiteral("example-token"), true);
		if (cuts) {
			want(QTest::qWaitFor([&] { return gate.stand->connections >= before + 3; }, 8000) && session->wantConnected(), "cut off, not tried on");
			gate.run([](Gateway *stand) { stand->become(Gateway::Pass, true); });
		}
		want(QTest::qWaitFor([&] { return session->state() == PhoneSession::Connected && session->deviceId() >= 0; }, 8000),
				cuts ? "not connected once the device is there" : "the token lost, not sent again");
		want(QTest::qWaitFor([&] { return vault.kept.size() == 1; }, 3000), cuts ? "the token not taken in the end" : "the token lost, not taken later");
		if (!cuts) want(gate.stand->connections == before + 1, "the token lost, another link");
		vault.kept.clear();
		want(!session->log()->contains(QStringLiteral("token refused")) && !session->log()->contains(QStringLiteral("not reconnecting")), "a refusal in the Log");
		session->disconnectLink();
		phone.settle(300);
	}
	QSettings().remove(QStringLiteral("phone/recents"));
	TokenVault::setForTests(nullptr);
	check(bad.isEmpty(), QStringLiteral("phone, the link gone while the token is under way: tried on until the device is there, no refusal; a token "
			"lost on a link that stays is sent again %1").arg(bad.join(QStringLiteral(" | "))));
}

/* The chart while the link is away: silent but open, a short window stands on the last values (it slid past them and was
 * empty) and a note at its foot says since when; cut, it says that it tries again; back, the note goes and the view is at
 * now. Not for a drop shorter than a second, not after a Disconnect; whole in the plot on small windows, both languages */
void checkChartLinkNote() {
	OnThread<Gateway> gate;
	QStringList bad;
	const auto want = [&](bool ok, const QString &what) { if (!ok) bad << what; };
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		const bool english = code == QLatin1String("en");
		Phone phone(english ? PORTRAIT : QSize(320, 568));
		PhoneSession *session = connectFake(phone, gate.stand->port);
		ChartItem *chart = showChart(phone);
		if (!session || !chart) {
			bad << QStringLiteral("no chart");
			break;
		}
		const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
		session->setPlot(row, true);
		chart->setWindowSeconds(5);
		QTest::qWait(2500);
		const QQuickItem *note = phone.item("chartLinkNote");
		want(note && !note->isVisible(), code + QStringLiteral(": a note with the link up"));
		gate.run([](Gateway *stand) { stand->become(Gateway::Silent, false); });
		want(QTest::qWaitFor([&] { return note && note->isVisible(); }, 8000) && session->silent(), code + QStringLiteral(": silent, no note"));
		QTest::qWait(4000); /* longer than the window */
		const ChartData::Series *s = chart->series(int(regKey(session->registers()->rows()[row].def)));
		const double last = s && !s->times.isEmpty() ? s->times.last() : -1;
		want(last > 0 && std::fabs(chart->viewEnd() - last) < 0.2 && chart->live(), code + QStringLiteral(": the view %1 s past the last value").arg(chart->viewEnd() - last));
		if (english) want(phone.text("chartLinkNoteText") == QStringLiteral("No answer since ") + chart->stoppedText() && chart->stoppedText().size() == 8, phone.text("chartLinkNoteText"));
		const QRectF at = sceneRect(note), plot = chart->mapRectToScene(chart->plotRect());
		want(plot.contains(at) && !phone.item("chartLinkNoteText")->property("truncated").toBool(), code + QStringLiteral(": the note not whole in the plot"));
		if (const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT"); !prefix.isEmpty()) phone.grab().save(prefix + QStringLiteral("_link_note_%1.png").arg(code));
		gate.run([](Gateway *stand) { stand->become(Gateway::Refuses, true); });
		(void) waitForState(session, PhoneSession::Reconnecting, 4000);
		phone.settle(1300);
		want(note->isVisible() && (!english || phone.text("chartLinkNoteText").startsWith(QLatin1String("Link lost at "))), code + QStringLiteral(": cut, \"%1\"").arg(phone.text("chartLinkNoteText")));
		want(std::fabs(chart->viewEnd() - last) < 0.2, code + QStringLiteral(": cut, the view moved"));
		gate.run([](Gateway *stand) { stand->become(Gateway::Pass, false); });
		(void) waitForState(session, PhoneSession::Connected, 8000);
		QTest::qWait(1500);
		want(!note->isVisible() && chart->viewEnd() > last + 3 && chart->stoppedText().isEmpty(), code + QStringLiteral(": back, the note or the old view stays"));
		session->disconnectLink();
		phone.settle(1500);
		want(!note->isVisible(), code + QStringLiteral(": a note after Disconnect"));
		/* a device that is not there at all: nothing was lost */
		gate.run([](Gateway *stand) { stand->become(Gateway::Refuses, true); });
		session->connectTcp(QStringLiteral("127.0.0.1"), gate.stand->port, QString());
		(void) waitForState(session, PhoneSession::Reconnecting, 6000);
		(void) QTest::qWaitFor([&] { return note->isVisible(); }, 4000);
		want(note->isVisible() && phone.text("chartLinkNoteText") == session->pillText() && !session->wasUp()
						&& (!english || session->pillText() == QStringLiteral("Not reached, trying again…")),
				code + QStringLiteral(": never reached, \"%1\"").arg(phone.text("chartLinkNoteText")));
		session->disconnectLink();
		gate.run([](Gateway *stand) { stand->become(Gateway::Pass, false); });
		session->setPlot(row, false);
	}
	language::apply(*qApp, QStringLiteral("en"));
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, the chart while the link is away: it stands on the last values, silent too, a note says since when and that "
			"it tries again, gone when the link is back and not there after Disconnect %1").arg(bad.join(QStringLiteral(" | "))));
}

/* Math lines: made in the sheet with the names offered and the signs beside the keyboard, checked as they are typed; drawn at
 * once with their past, the product of its registers at each poll, also of a register that is on no line; off and on, changed
 * by the line's menu, deleted at the second tap, there again at the next start; one the map does not know says so */
void checkMathLines() {
	QStringList bad;
	const auto want = [&](bool ok, const char *what) { if (!ok) bad << QLatin1String(what); };
	QSettings().remove(QStringLiteral("chart/math"));
	const int id = MathLines::FIRST_CHART_KEY;
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone);
		ChartItem *chart = showChart(phone);
		if (!session || !chart) {
			check(false, QStringLiteral("phone, math lines: a chart"));
			return;
		}
		MathBook *book = session->math();
		const int volts = modelRow(session, QStringLiteral("SUPPLY_V")), amps = modelRow(session, QStringLiteral("SUPPLY_I"));
		session->setPlot(volts, true);
		session->setPlot(amps, true);
		QTest::qWait(2500);
		/* what is offered and what a tap does with it */
		const auto names = [&](const QString &formula, int cursor) {
			QStringList list;
			for (const QVariant &one : book->suggest(formula, cursor)) list << one.toMap().value(QStringLiteral("name")).toString();
			return list;
		};
		want(names(QString(), 0) == QStringList{ QStringLiteral("SUPPLY_V"), QStringLiteral("SUPPLY_I") }, "at first the registers on the chart");
		want(names(QStringLiteral("SUPPLY_V * i"), 12).contains(QStringLiteral("SUPPLY_I")) && names(QStringLiteral("sq"), 2).value(0) == QLatin1String("sqrt")
						&& names(QStringLiteral("12"), 2).size() == 2, "the names that fit");
		const auto taken = [&](const QString &formula, int cursor, const char *name) {
			const QVariantMap map = book->take(formula, cursor, QLatin1String(name));
			return map.value(QStringLiteral("text")).toString() + QLatin1Char('|') + map.value(QStringLiteral("cursor")).toString();
		};
		want(taken(QStringLiteral("2 * supp"), 8, "SUPPLY_V") == QLatin1String("2 * SUPPLY_V|12") && taken(QStringLiteral("sq"), 2, "sqrt") == QLatin1String("sqrt()|5")
						&& taken(QStringLiteral("SUPPLY_V"), 3, "SUPPLY_I") == QLatin1String("SUPPLY_I|8"), "a name put in");
		/* the form, by taps */
		QMetaObject::invokeMethod(phone.object("mathSheet"), "openList");
		phone.settle(400);
		want(phone.text("mathTitle") == QLatin1String("New math line") && phone.text("mathNameField") == QLatin1String("P")
						&& phone.text("mathUnitField") == QLatin1String("W") && !phone.item("mathSave")->isEnabled(), "the empty form");
		const auto nameButton = [&](const char *name) -> QQuickItem * {
			for (QQuickItem *item : visibleNamed(phone.item("mathNames"), QStringLiteral("mathSuggestion")))
				if (item->property("text").toString() == QLatin1String(name)) return item;
			return nullptr;
		};
		const auto signButton = [&](const char *sign) -> QQuickItem * {
			for (QQuickItem *item : visibleNamed(phone.item("mathFlick"), QStringLiteral("mathSign")))
				if (item->property("text").toString() == QLatin1String(sign)) return item;
			return nullptr;
		};
		phone.type("mathFormulaField", QStringLiteral("FOO * 2"));
		phone.settle(100);
		want(phone.text("mathState").contains(QLatin1String("FOO")) && !phone.item("mathSave")->isEnabled(), "a wrong name taken");
		phone.type("mathFormulaField", QStringLiteral("2 * 3"));
		phone.settle(100);
		want(!phone.item("mathSave")->isEnabled(), "a formula of numbers taken");
		phone.type("mathFormulaField", QStringLiteral("sq"));
		phone.settle(100);
		phone.tap(nameButton("sqrt"));
		phone.tap(signButton("-"));
		want(phone.text("mathFormulaField") == QLatin1String("sqrt(-)"), "the cursor not between a function's brackets");
		phone.type("mathFormulaField", QString());
		phone.settle(100);
		phone.tap(nameButton("SUPPLY_V"));
		phone.tap(signButton("*"));
		want(!phone.item("mathFormulaField")->hasActiveFocus(), "a sign brings the keyboard");
		phone.tap(nameButton("SUPPLY_I"));
		want(phone.text("mathFormulaField") == QLatin1String("SUPPLY_V*SUPPLY_I") && phone.text("mathState").startsWith(QLatin1String("OK: reads SUPPLY_V"))
						&& phone.item("mathSave")->isEnabled(), "the formula by taps");
		phone.tap(phone.item("mathSave"));
		phone.settle(300);
		const auto product = [&] { /* each point of P the product at its time */
			const ChartData::Series *p = chart->series(id), *v = chart->series(int(regKey(session->registers()->rows()[volts].def))),
								   *i = chart->series(int(regKey(session->registers()->rows()[amps].def)));
			if (!p || !v || !i || p->times.size() < 10) return false;
			int same = 0;
			for (qsizetype k = 0; k < p->times.size(); ++k) {
				/* each at its own place: the one plotted first may have a poll more */
				const auto at = std::lower_bound(v->times.begin(), v->times.end(), p->times[k]) - v->times.begin(),
						   ai = std::lower_bound(i->times.begin(), i->times.end(), p->times[k]) - i->times.begin();
				if (at < v->times.size() && ai < i->times.size() && v->times[at] == p->times[k] && i->times[ai] == p->times[k]) {
					if (std::fabs(p->values[k] - v->values[at] * i->values[ai]) > 1e-6 * std::max(1.0, std::fabs(p->values[k]))) return false;
					++same;
				}
			}
			return same >= 10;
		};
		const ChartData::Series *line = chart->series(id);
		want(line && line->name == QStringLiteral("ƒ P") && line->unit == QLatin1String("W") && product(), "not drawn with its past, or not the product");
		want(session->mathIndex(id) == 0 && session->mathIndex(5) == -1, "a line's place");
		/* a register it reads taken off the chart: still sampled */
		session->setPlot(amps, false);
		QTest::qWait(400);
		const double before = line && !line->times.isEmpty() ? line->times.last() : 0;
		QTest::qWait(1200);
		line = chart->series(id);
		want(line && !line->times.isEmpty() && line->times.last() > before + 0.5, "stands still without its register's line");
		const qsizetype points = line ? line->times.size() : 0;
		book->setOn(0, false);
		want(!chart->hasLine(id) && book->count() == 1, "off");
		book->setOn(0, true);
		session->unplotLine(id);
		want(!chart->hasLine(id) && book->count() == 1 && !book->lines().lines()[0].on, "taken off the chart");
		book->setOn(0, true);
		/* a register it reads is on no line: what is drawn stays when the lines are made anew for a second one */
		(void) QTest::qWaitFor([&] { return chart->hasLine(id) && chart->series(id)->times.size() >= 5; }, 4000);
		const double first = chart->hasLine(id) && !chart->series(id)->times.isEmpty() ? chart->series(id)->times.first() : 0;
		want(book->save(-1, QStringLiteral("R"), QStringLiteral("Ω"), QStringLiteral("SUPPLY_V / SUPPLY_I")) && chart->hasLine(id + 1) && points > 0, "a second one");
		want(first > 0 && chart->hasLine(id) && chart->series(id)->times.value(0) == first, "the past lost when a second one is made");
		want(!book->save(-1, QStringLiteral("  "), QString(), QStringLiteral("SUPPLY_V")) && book->freeName() == QLatin1String("P2"), "one without a name");
		/* the first changed and the list */
		QMetaObject::invokeMethod(phone.object("mathSheet"), "openList");
		phone.settle(400);
		want(phone.text("mathTitle") == QLatin1String("Math lines") && visibleNamed(phone.item("mathList"), QStringLiteral("mathRow")).size() == 2, "the list");
		phone.tap(visibleNamed(phone.item("mathList"), QStringLiteral("mathOpen")).value(1));
		want(phone.text("mathFormulaField") == QLatin1String("SUPPLY_V / SUPPLY_I"), "a line opened");
		phone.tap(phone.item("mathDelete"));
		want(book->count() == 2, "deleted at the first tap");
		phone.tap(phone.item("mathDelete"));
		want(book->count() == 1 && phone.text("mathTitle") == QLatin1String("Math lines"), "not deleted, or not back at the list");
		phone.tap(visibleNamed(phone.item("mathList"), QStringLiteral("mathOpen")).value(0));
		want(pressBack(phone) && phone.text("mathTitle") == QLatin1String("Math lines"), "a back from the form");
		phone.settle(200);
		want(pressBack(phone), "a back from the list");
		phone.settle(400);
		want(!phone.object("mathSheet")->property("visible").toBool(), "the sheet stays");
		if (!phone.warnings.isEmpty()) bad << phone.warnings.constFirst();
		session->disconnectLink();
	}
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		ChartItem *chart = showChart(phone);
		want(session && session->math()->count() == 1 && chart && chart->hasLine(id), "not there at the next start");
		QStringList kept = QSettings().value(QStringLiteral("chart/math")).toStringList();
		QSettings().setValue(QStringLiteral("chart/math"), kept << QStringLiteral("X\t\tNOT_HERE * 2\t1"));
	}
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), QSize(320, 568), QSize(760, 384) }) {
			Phone phone(size);
			ChartItem *chart = showChart(phone);
			want(chart && !chart->hasLine(id + 1), "a line the map does not know drawn");
			QMetaObject::invokeMethod(phone.object("mathSheet"), "openList");
			phone.settle(400);
			const QList<QQuickItem *> said = visibleNamed(phone.item("mathList"), QStringLiteral("mathFormula"));
			want(said.size() == 2 && said[1]->property("text").toString().contains(QLatin1String("NOT_HERE")), "why it is not drawn");
			const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT");
			if (!prefix.isEmpty()) phone.grab().save(prefix + QStringLiteral("_math_list_%1_%2.png").arg(code).arg(size.width()));
			phone.tap(visibleNamed(phone.item("mathList"), QStringLiteral("mathOpen")).value(0));
			phone.settle(200);
			QQuickItem *flick = phone.item("mathFlick"), *save = phone.item("mathSave");
			for (const char *name : { "mathNameField", "mathUnitField", "mathFormulaField", "mathState", "mathDelete", "mathSave" }) {
				const QRectF at = sceneRect(phone.item(name));
				if (at.left() < 0 || at.right() > size.width() + 0.5 || at.width() < 48) bad << QStringLiteral("%1 %2: %3").arg(code, sizeText(size), QLatin1String(name));
			}
			const QList<QQuickItem *> signs = visibleNamed(flick, QStringLiteral("mathSign"));
			for (QQuickItem *sign : signs)
				if (sign->width() < 32 || sign->height() < 47.5 || std::fabs(sign->width() - signs[0]->width()) > 1) bad << QStringLiteral("%1 %2: a sign's button").arg(code, sizeText(size));
			if (flick) flick->setProperty("contentY", std::max(0.0, flick->property("contentHeight").toDouble() - flick->height()));
			phone.settle(100);
			if (sceneRect(save).bottom() > size.height() + 0.5) bad << QStringLiteral("%1 %2: Save out of reach").arg(code, sizeText(size));
			if (!prefix.isEmpty()) phone.grab().save(prefix + QStringLiteral("_math_form_%1_%2.png").arg(code).arg(size.width()));
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	QSettings().remove(QStringLiteral("chart/math"));
	check(bad.isEmpty(), QStringLiteral("phone, math lines: made by taps with the names offered, checked as typed, the product at each poll with its past and of "
			"registers on no line; off, on, changed, deleted, there at the next start; whole on small windows in both languages %1").arg(bad.join(QStringLiteral(" | "))));
}

/* Auto send, on evre_fake_fast (it offers it): off at the start; on, the values and the chart come from the device's own frames,
 * also with the polls off, at the rate chosen, which the header says; another rate is written at once; Disconnect clears it
 * in the device, and it is not on again after the next connect; a device that does not offer it says so, the switch off */
void checkAutoSend() {
	QStringList bad;
	const auto want = [&](bool ok, const QString &what) { if (!ok) bad << what; };
	const QString map = phone::mapsFolder() + QStringLiteral("/example_device.json"), token = QStringLiteral("t");
	QProcess fake;
	fake.start(QCoreApplication::applicationDirPath() + QStringLiteral("/evre_fake_fast"), { QString::number(FAKE_FAST_PORT), map, token });
	want(fake.waitForStarted(3000) && QTest::qWaitFor([&] {
		QTcpSocket probe;
		probe.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		return probe.waitForConnected(200);
	}, 5000), QStringLiteral("no device"));
	/* CONFIG as the device holds it, read over a link of its own */
	const auto config = [] {
		QTcpSocket link;
		link.connectToHost(QStringLiteral("127.0.0.1"), FAKE_FAST_PORT);
		if (!link.waitForConnected(2000)) return -1;
		link.write(evre::build(1, evre::READ, 0xA004, 2, QByteArray()));
		evre::Parser parser;
		for (int i = 0; i < 40 && link.waitForReadyRead(200); ++i) {
			parser.feed(link.readAll());
			evre::Frame frame;
			while (parser.next(frame))
				if (frame.fn == evre::READ_RESP && frame.addr == 0xA004 && frame.data.size() >= 2)
					return int(quint8(frame.data[0])) | int(quint8(frame.data[1])) << 8;
		}
		return -1;
	};
	QSettings().remove(QStringLiteral("phone/autoSendHz"));
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = connectFake(phone, FAKE_FAST_PORT);
		if (!session) {
			check(false, QStringLiteral("phone, Auto send: a link"));
			return;
		}
		want(QTest::qWaitFor([&] { return session->autoSendOffered(); }, 5000) && !session->autoSend() && session->autoSendHz() == 100, QStringLiteral("not offered, or on by itself"));
		want((config() & 8) == 0, QStringLiteral("on in the device before the tap"));
		ChartItem *chart = showChart(phone);
		const int row = modelRow(session, QStringLiteral("SUPPLY_V"));
		session->setPlot(row, true);
		session->setIntervalMs(500);
		phone.openSettings();
		phone.reveal(phone.item("autoSendSwitch"));
		phone.tap(phone.item("autoSendSwitch"));
		want(session->autoSend() && QTest::qWaitFor([&] { return session->shownHz() > 60; }, 6000), QStringLiteral("no frames: %1 a second, \"%2\"").arg(session->shownHz()).arg(session->autoSendText()));
		const int written = config();
		want((written & 8) && (written >> 8) == 79, QStringLiteral("CONFIG %1").arg(written, 4, 16, QLatin1Char('0')));
		const auto points = [&] {
			const ChartData::Series *s = chart ? chart->series(int(regKey(session->registers()->rows()[row].def))) : nullptr;
			return s ? s->dropped + s->times.size() : 0;
		};
		session->setPolling(false);
		QTest::qWait(300);
		const auto before = points();
		QTest::qWait(1500);
		const auto came = points() - before;
		want(came > 75, QStringLiteral("the chart: %1 points in 1.5 s with the polls off").arg(came));
		QTest::qWait(2000);
		want(session->autoSendText().contains(QLatin1String("100")) && phone.text("autoSendText") == session->autoSendText(), session->autoSendText());
		session->setPolling(true);
		session->setAutoSendHz(50);
		want(QTest::qWaitFor([&] { return (config() >> 8) == 159; }, 4000), QStringLiteral("another rate not written"));
		if (const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT"); !prefix.isEmpty()) phone.grab().save(prefix + QStringLiteral("_auto_send.png"));
		phone.closeSettings();
		session->disconnectLink();
		want(!session->autoSend() && QTest::qWaitFor([&] { return (config() & 8) == 0; }, 3000), QStringLiteral("still on in the device after Disconnect"));
		connectFake(phone, FAKE_FAST_PORT);
		QTest::qWait(1200);
		want(!session->autoSend() && (config() & 8) == 0, QStringLiteral("on again by itself"));
		session->setPlot(row, false);
		session->disconnectLink();
	}
	fake.kill();
	fake.waitForFinished(3000);
	{
		Phone phone(PORTRAIT); /* with no link: the switch off, and why */
		PhoneSession *session = phone.session();
		phone.openSettings();
		const QQuickItem *toggle = phone.item("autoSendSwitch");
		want(session && !session->autoSendOffered() && toggle && !toggle->isEnabled() && phone.text("autoSendText").size() > 10, QStringLiteral("offered with no link"));
		session->setAutoSend(true);
		want(!session->autoSend(), QStringLiteral("on with no link"));
		session->setIntervalMs(100);
	}
	QSettings().remove(QStringLiteral("phone/autoSendHz"));
	QSettings().remove(QStringLiteral("phone/recents"));
	check(bad.isEmpty(), QStringLiteral("phone, Auto send: off until it is tapped; the device's own frames at the rate chosen feed the values and the chart, polls off "
			"too; another rate at once; Disconnect clears it in the device, not on again; not offered without a link %1").arg(bad.join(QStringLiteral(" | "))));
}

/* a map as Android's side leaves it (EvreOpen.java): the bytes, then the name the other app gives it */
QString inboxFolder() { return PhoneSession::ownFolder() + QStringLiteral("/incoming"); }
void handOver(const QString &name, const QByteArray &bytes) {
	QDir().mkpath(inboxFolder());
	QFile named(inboxFolder() + QStringLiteral("/map.name")), map(inboxFolder() + QStringLiteral("/map.json"));
	if (named.open(QIODevice::WriteOnly)) named.write(name.toUtf8());
	if (map.open(QIODevice::WriteOnly)) map.write(bytes);
}
/* the example's map under another device name */
QByteArray mapNamed(const QString &device) {
	QFile in(phone::mapsFolder() + QStringLiteral("/example_device.json"));
	if (!in.open(QIODevice::ReadOnly)) return {};
	QJsonObject root = QJsonDocument::fromJson(in.readAll()).object();
	root.insert(QStringLiteral("device"), device);
	return QJsonDocument(root).toJson();
}
/* the maps handed over before gone, and the example open again */
struct NoMapsKept {
	NoMapsKept() { clear(); }
	~NoMapsKept() {
		clear();
		QSettings().remove(QStringLiteral("phone/map"));
	}
	static void clear() {
		QDir(inboxFolder()).removeRecursively();
		QDir(PhoneSession::ownFolder() + QStringLiteral("/maps")).removeRecursively();
	}
	static QStringList files() { return QDir(PhoneSession::ownFolder() + QStringLiteral("/maps")).entryList(QDir::Files, QDir::Name); }
};

/* A map tapped in another app: asked about at the start and when the app comes back to the front, nothing changed before
 * Use this map; then kept in the app's folder, open, in the list, and open again at the next start. A newer copy of it takes
 * its place, another device's map of the same file name does not; a name that is a path leads nowhere */
void checkMapHandedOver() {
	const NoMapsKept none;
	QStringList bad;
	const auto want = [&](bool ok, const char *what) { if (!ok) bad << QLatin1String(what); };
	const auto comesBack = [](Phone &phone) {
		emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
		phone.settle();
	};
	const auto asks = [](const Phone &phone) {
		const QObject *sheet = phone.object("mapSheet");
		return sheet && sheet->property("opened").toBool();
	};
	handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Test board")));
	{
		Phone phone(PORTRAIT);
		PhoneSession *session = phone.session();
		const QString before = session ? session->mapFile() : QString();
		want(asks(phone) && phone.text("mapSheetDevice") == QLatin1String("Test board")
						&& phone.text("mapSheetCount") == QLatin1String("registers: 16") && phone.text("mapSheetFile").contains(QLatin1String("board")),
				"not asked at the start");
		phone.tap(phone.item("mapSheetNo"));
		want(!asks(phone) && session && session->mapFile() == before && NoMapsKept::files().isEmpty() && !QFile::exists(inboxFolder() + QStringLiteral("/map.json")),
				"Not now changed something");
		handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Test board")));
		comesBack(phone);
		want(asks(phone), "not asked when the app comes back");
		want(pressBack(phone), "the back not taken");
		phone.settle();
		want(!asks(phone) && session && session->mapFile() == before && NoMapsKept::files().isEmpty(), "a back is not Not now");

		/* connected and recording, on another screen: both are said, the recording ends, the link stays */
		connectFake(phone);
		phone.tap(phone.item("tabLog"));
		if (session) session->startRecord();
		want(session && QTest::qWaitFor([&] { return session->recording(); }, 4000), "no recording");
		handOver(QStringLiteral("../../board.json"), mapNamed(QStringLiteral("Test board")));
		comesBack(phone);
		const auto shown = [&](const char *name) { const QQuickItem *item = phone.item(name); return item && item->isVisible(); };
		want(asks(phone) && shown("mapSheetRecording") && shown("mapSheetConnected") && !shown("mapSheetReplaces"), "what it does not said");
		want(session && session->recording() && session->mapFile() == before, "changed before the answer");
		phone.tap(phone.item("mapSheetUse"));
		want(session && QTest::qWaitFor([&] { return !session->recording(); }, 4000), "the recording goes on");
		want(session && session->state() == PhoneSession::Connected && session->mapName() == QLatin1String("Test board"), "not open, or the link gone");
		want(!asks(phone) && phone.object("screenRegisters") && phone.window && phone.window->property("registersShown").toBool(), "the Registers not shown");
		want(NoMapsKept::files() == QStringList{ QStringLiteral("board.json") } && session && session->mapNames().contains(QStringLiteral("Test board"))
						&& session->mapFiles().contains(session->mapFile()), "not kept, or not in the list");

		/* the very map that is open: said, nothing asked; the file seen as it comes, with no other sign */
		handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Test board")));
		want(QTest::qWaitFor([&] { return asks(phone); }, 4000) && phone.text("mapSheetTitle") == QLatin1String("This map is open already")
						&& !shown("mapSheetUse") && !shown("mapSheetConnected"), "the open map asked about, or nothing said");
		phone.tap(phone.item("mapSheetNo"));
		want(!asks(phone) && NoMapsKept::files() == QStringList{ QStringLiteral("board.json") }, "the open map kept twice");

		/* a newer copy; then another device's map with the same file name */
		handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Test board")) + "\n");
		comesBack(phone);
		want(shown("mapSheetReplaces"), "the older copy not said");
		phone.tap(phone.item("mapSheetUse"));
		want(phone.text("registerNoticeText").contains(QLatin1String("Map opened: ")), "the map opened not said"); /* it looks as before */
		handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Other board")));
		comesBack(phone);
		want(asks(phone) && !shown("mapSheetReplaces"), "another device's map replaced");
		phone.tap(phone.item("mapSheetUse"));
		want(NoMapsKept::files() == QStringList{ QStringLiteral("board.json"), QStringLiteral("board_2.json") } && session
						&& session->mapName() == QLatin1String("Other board"), "the two not both kept");
		if (session) session->disconnectLink();
	}
	{
		Phone phone(PORTRAIT);
		want(phone.session() && phone.session()->mapName() == QLatin1String("Other board") && !asks(phone), "not open at the next start");
		want(phone.session() && phone.session()->mapNames().contains(QStringLiteral("Test board")), "not in the next start's list");
	}
	/* the last device wants its token: the map first, no page, no field with the keyboard; and over a token being typed */
	{
		NoMapsKept::clear();
		const AsLeft left;
		OnThread<RefusingDevice> device;
		leaveRecent(recentTcp(device.stand->port, true));
		handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Test board")));
		Phone phone(PORTRAIT);
		phone.settle(900);
		const QQuickItem *field = phone.item("tokenField");
		want(asks(phone) && phone.drawerClosed() && field && !field->hasActiveFocus(), "a page for the token over the question");
		phone.tap(phone.item("mapSheetNo"));
		want(!asks(phone) && phone.drawerClosed(), "a page after the answer");
		phone.openDrawer();
		phone.type("tokenField", QStringLiteral("half a tok"));
		if (QQuickItem *typing = phone.item("tokenField")) typing->forceActiveFocus();
		handOver(QStringLiteral("board.json"), mapNamed(QStringLiteral("Test board")));
		comesBack(phone);
		want(asks(phone) && field && !field->hasActiveFocus() && phone.text("tokenField") == QLatin1String("half a tok"), "the field keeps the keyboard, or lost its text");
		phone.tap(phone.item("mapSheetNo"));
		want(!asks(phone) && phone.drawerOpen(), "the page gone with the question");
	}
	check(bad.isEmpty(), QStringLiteral("phone, a map from another app: asked about at the start and when the app comes back, nothing "
			"changed before Use this map; then kept, open, listed, open at the next start; a recording ends, the link stays; a newer copy "
			"replaces, another device's does not %1").arg(bad.join(QStringLiteral(" | "))));
}

/* What is no map says why, with one button, and changes nothing: no JSON, JSON without registers, a bus file, a file that
 * could not be read (empty) */
void checkMapHandedOverWrong() {
	const NoMapsKept none;
	QStringList bad, seen;
	Phone phone(PORTRAIT);
	PhoneSession *session = phone.session();
	const QString before = session ? session->mapFile() : QString();
	QFile bus(phone::mapsFolder() + QStringLiteral("/example_bus.json"));
	const QByteArray busBytes = bus.open(QIODevice::ReadOnly) ? bus.readAll() : QByteArray();
	const std::pair<const char *, QByteArray> files[] = { { "a text", QByteArrayLiteral("Hello, this is no map") },
		{ "another JSON", QByteArrayLiteral("{\"name\": \"settings\", \"version\": 3}") }, { "a bus", busBytes }, { "not read", QByteArray() } };
	for (const auto &[what, bytes] : files) {
		handOver(QStringLiteral("file.json"), bytes);
		emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
		phone.settle();
		const QQuickItem *use = phone.item("mapSheetUse"), *problem = phone.item("mapSheetProblem");
		seen << phone.text("mapSheetProblem");
		if (!problem || !problem->isVisible() || seen.last().size() < 20 || (use && use->isVisible())) bad << QLatin1String(what);
		phone.tap(phone.item("mapSheetNo"));
		const QObject *sheet = phone.object("mapSheet");
		if (!sheet || sheet->property("visible").toBool() || !session || session->mapFile() != before || !NoMapsKept::files().isEmpty())
			bad << QLatin1String(what) + QStringLiteral(": changed something");
	}
	if (!seen.last().contains(QLatin1String("could not be read"))) bad << QStringLiteral("not read: another reason");
	check(bad.isEmpty(), QStringLiteral("phone, a file from another app that is no map: it says why, one button, nothing changed (%1) %2")
			.arg(seen.join(QStringLiteral(" / ")), bad.join(QStringLiteral(" | "))));
}

/* The question on small and low windows, both languages, with a long device name and every line of what it does: no text
 * cut, both buttons in the window (scrolled to where it is low), 48 dp or more */
void checkMapSheetFits() {
	const NoMapsKept none;
	QStringList bad;
	for (const QString &code : { QStringLiteral("en"), QStringLiteral("ar") }) {
		language::apply(*qApp, code);
		for (QSize size : { QSize(384, 832), QSize(320, 568), QSize(760, 384), QSize(568, 320) }) {
			NoMapsKept::clear();
			const QString where = code + QLatin1Char(' ') + sizeText(size), name = QStringLiteral("Power distribution board (rev C), registers and settings");
			QDir().mkpath(PhoneSession::ownFolder() + QStringLiteral("/maps"));
			QFile old(PhoneSession::ownFolder() + QStringLiteral("/maps/power_distribution_board_rev_c_registers.json"));
			if (old.open(QIODevice::WriteOnly)) old.write(mapNamed(name));
			old.close();
			Phone phone(size);
			PhoneSession *session = connectFake(phone);
			if (session) session->startRecord();
			(void) QTest::qWaitFor([&] { return session && session->recording(); }, 4000);
			handOver(QStringLiteral("power_distribution_board_rev_c_registers.json"), mapNamed(name));
			emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
			phone.settle(600);
			QQuickItem *flick = phone.item("mapSheetFlick");
			const double most = flick ? std::max(0.0, flick->property("contentHeight").toDouble() - flick->height()) : 0;
			for (const char *text : { "mapSheetTitle", "mapSheetDevice", "mapSheetCount", "mapSheetFile" }) {
				const QQuickItem *item = phone.item(text);
				if (!item || !item->isVisible() || item->property("truncated").toBool() || item->property("contentWidth").toDouble() > item->width() + 0.5
						|| sceneRect(item).left() < 15.5 || sceneRect(item).right() > size.width() - 15.5)
					bad << where + QLatin1String(": ") + QLatin1String(text);
			}
			for (const char *line : { "mapSheetRecording", "mapSheetConnected", "mapSheetReplaces" })
				if (const QQuickItem *item = phone.item(line); !item || !item->isVisible()) bad << where + QLatin1String(": no ") + QLatin1String(line);
			if (flick) flick->setProperty("contentY", most);
			QTest::qWait(60);
			for (const char *button : { "mapSheetNo", "mapSheetUse" }) {
				const QQuickItem *item = phone.item(button);
				const QRectF at = sceneRect(item);
				if (item && item->width() < item->implicitWidth() - 0.5) bad << where + QLatin1String(": the words cut of ") + QLatin1String(button);
				if (at.height() < 48 || at.width() < 64 || at.left() < 0 || at.right() > size.width() || at.bottom() > size.height())
					bad << QStringLiteral("%1: %2 at %3,%4 %5 x %6").arg(where, QLatin1String(button)).arg(at.x()).arg(at.y()).arg(at.width()).arg(at.height());
			}
			if (const QString prefix = qEnvironmentVariable("EVRE_PHONE_SHOT"); !prefix.isEmpty())
				phone.grab().save(prefix + QStringLiteral("_map_sheet_%1_%2.png").arg(code).arg(size.width()));
			if (session) {
				session->stopRecord();
				session->disconnectLink();
			}
		}
	}
	language::apply(*qApp, QStringLiteral("en"));
	check(bad.isEmpty(), QStringLiteral("phone, the question about a map: whole on small and low windows, in both languages %1").arg(bad.join(QStringLiteral(" | "))));
}

/* Android's side: another app may open or share a .json to EvreOpen alone, by its type; Qt's activity keeps only the icon's
 * intent (an activity of Qt's in another app's task would be a second one in the process) */
void checkMapManifest() {
	QFile file(QStringLiteral(EVRE_ANDROID_DIR) + QStringLiteral("/AndroidManifest.xml")), java(QStringLiteral(EVRE_ANDROID_DIR)
			+ QStringLiteral("/src/com/teknile/evre/EvreOpen.java"));
	const QString manifest = file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
	const QString code = java.open(QIODevice::ReadOnly) ? QString::fromUtf8(java.readAll()) : QString();
	const auto activity = [&](const QString &name) {
		const qsizetype at = manifest.indexOf(QStringLiteral("android:name=\"%1\"").arg(name));
		return at < 0 ? QString() : manifest.mid(at, manifest.indexOf(QLatin1String("</activity>"), at) - at);
	};
	const QString qt = activity(QStringLiteral("org.qtproject.qt.android.bindings.QtActivity")), open = activity(QStringLiteral("com.teknile.evre.EvreOpen"));
	const bool filters = open.contains(QLatin1String("action.VIEW\"")) && open.contains(QLatin1String("action.SEND\""))
			&& open.count(QLatin1String("\"application/json\"")) == 2 && open.count(QLatin1String("category.DEFAULT")) == 2
			&& open.contains(QLatin1String("android:exported=\"true\""));
	const bool alone = !qt.isEmpty() && !qt.contains(QLatin1String("action.VIEW")) && !qt.contains(QLatin1String("action.SEND"));
	const bool folder = code.contains(QLatin1String("\"incoming\"")) && code.contains(QLatin1String("\"map.json\"")) && code.contains(QLatin1String("\"map.name\""))
			&& code.contains(QLatin1String("SCHEME_CONTENT"));
	check(filters && alone && folder, QStringLiteral("phone, Android's side of a map from another app: EvreOpen takes .json files to open and "
			"shared ones (%1), Qt's activity none (%2), the file where the app looks for it (%3)").arg(filters).arg(alone).arg(folder));
}

void checkThreadWarnings() {
	const int seen = threadWarnings.load();
	check(seen == 0, QStringLiteral("phone: no Qt warnings about objects used across threads (%1 seen)").arg(seen));
}

} // namespace

/* the check under way, for a crash's line (the Linux CI's phone test died twice with no word of where: once in the
 * cursors' panel, once after the trend's check) */
static const char *runningCheck = "(before the checks)";

/* a crash (Linux): "CRASH in <check>: signal N" and the stack with the functions' names (the test is linked with
 * -rdynamic), written with write(2) alone (safe in a signal handler), then the signal's own end, so the run still fails */
#if defined(__linux__)
static void crashed(int sig) {
	const auto say = [](const char *text) { (void) !write(2, text, strlen(text)); };
	say("CRASH in ");
	say(runningCheck);
	say(sig == SIGSEGV ? ": SIGSEGV\n" : sig == SIGABRT ? ": SIGABRT\n" : sig == SIGBUS ? ": SIGBUS\n" : ": a signal\n");
	void *frames[64];
	backtrace_symbols_fd(frames, backtrace(frames, 64), 2);
	std::signal(sig, SIG_DFL);
	std::raise(sig);
}
#endif

int main(int argc, char **argv) {
	previousHandler = qInstallMessageHandler(countThreadWarnings);
#if defined(__linux__)
	for (int sig : { SIGSEGV, SIGABRT, SIGBUS }) std::signal(sig, crashed);
#endif
	QGuiApplication app(argc, argv);
	QGuiApplication::setOrganizationName(QStringLiteral("teknile"));
	QGuiApplication::setApplicationName(QStringLiteral("EVReStudioPhoneTest")); /* not the user's settings */
	/* the settings and the recordings in a folder of this run's own: two runs at once (two agents, two builds) shared
	 * the registry's key before, and one's theme switch turned the other's pictures light */
	QTemporaryDir own;
	phone::useOwnFolder(own.path());
	QSettings().clear();
	language::apply(app, QStringLiteral("en"));
	PhoneTheme::setSystemDarkForTests(true); /* not this PC's day and night: dark unless a check chooses */
	PhoneSession::setFirstFoldsForTests(false); /* every group open, but for checkProtocolFolded */
	phone::setStyle();
	/* the pictures alone, without the checks (EVRE_PHONE_SHOT with EVRE_PHONE_ONLY=shots): for the eye, quickly */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("shots")) {
		savePictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		saveChartPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		saveToolsPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		savePartBPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		savePartCPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		savePartDPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}

	/* the menus' pictures alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("menus")) {
		saveMenuPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* the pictures of 1.8.0's five changes alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("chosen")) {
		saveChosenPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* part D's pictures alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("partd")) {
		savePartDPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* the screens' pictures alone (the header, Connect, Settings, the Registers) */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("screens")) {
		saveScreenPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		return 0;
	}
	/* the redesigned Chart's pictures alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("partr")) {
		saveChartRedesignPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* the seamless part's pictures alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("seam")) {
		saveSeamlessPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* part C's pictures alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("partc")) {
		savePartCPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* part B's pictures alone */
	if (qEnvironmentVariable("EVRE_PHONE_ONLY") == QLatin1String("partb")) {
		savePartBPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		QSettings().clear();
		return 0;
	}
	/* EVRE_PHONE_ONLY=<text>[,<text>...]: only the checks whose function's name holds one of them (a run of a few, by hand) */
	const QString only = qEnvironmentVariable("EVRE_PHONE_ONLY");
	const auto wanted = [&](const QString &name) {
		if (only.isEmpty()) return true;
		const QStringList parts = only.split(QLatin1Char(','), Qt::SkipEmptyParts);
		return std::any_of(parts.begin(), parts.end(), [&](const QString &part) { return name.contains(part); });
	};
#define RUN(f) if (wanted(QStringLiteral(#f))) (runningCheck = #f, f())
	RUN(checkLoads);
	RUN(checkTabs);
	RUN(checkDrawer);
	RUN(checkTheme);
	RUN(checkThemeSystem);
	RUN(checkScrim);
	RUN(checkArabic);
	RUN(checkTexts);
	RUN(checkP9);
	RUN(checkChartBins);
	RUN(checkChartDrawn);
	RUN(checkChartPinch);
	RUN(checkChartDragAndLive);
	RUN(checkChartTheme);
	RUN(checkChartArabic);
	RUN(checkChartDemo);
	RUN(checkChartPlotted);
	RUN(checkChartHide);
	RUN(checkChartUnplot);
	RUN(checkChartClear);
	RUN(checkChartYRange);
	RUN(checkChartFast);
	RUN(checkChartEmpty);
	RUN(checkChartLegendThemes);
	RUN(checkCursorButtons);
	RUN(checkCursorDrag);
	RUN(checkCursorReadouts);
	RUN(checkCursorLateData);
	RUN(checkCursorNoSamples);
	RUN(checkMeasureTable);
	RUN(checkLanes);
	RUN(checkLanesScroll);
	RUN(checkLaneRange);
	RUN(checkLaneHide);
	RUN(checkLaneHeaders);
	RUN(checkPlotSheet);
	RUN(checkCursorTags);
	RUN(checkChartRecord);
	RUN(checkCursorPanelScroll);
	RUN(checkCursorPairs);
	RUN(checkMonitorFrames);
	RUN(checkMonitorEmpty);
	RUN(checkMonitorUpright);
	RUN(checkMonitorMono);
	RUN(checkToolsTexts);
	RUN(checkChartInfinite);
	RUN(checkFastPlotLimit);
	RUN(checkChartButtonsStay);
	RUN(checkChartLandscapeRoom);
	RUN(checkChartFullScreen);
	RUN(checkMenuInside);
	RUN(checkLogScreen);
	RUN(checkTcpLink);
	RUN(checkRefusedLink);
	RUN(checkReconnect);
	RUN(checkChartLinkGap);
	RUN(checkTokenStops);
	RUN(checkLoginCutOff);
	RUN(checkUsbPorts);
	RUN(checkUsbPermission);
	RUN(checkUsbGone);
	RUN(checkDeviceIdRetry);
	RUN(checkRegisterRows);
	RUN(checkRegisterValues);
	RUN(checkRegisterWrite);
	RUN(checkRegisterLimit);
	RUN(checkRegisterRefused);
	RUN(checkGuardKeys);
	RUN(checkLoginRequired);
	RUN(checkWritesOff);
	RUN(checkRegisterGlow);
	RUN(checkRegisterStale);
	RUN(checkRegisterSearch);
	RUN(checkRegisterPlot);
	RUN(checkDrawnSymbols);
	RUN(checkRegisterTexts);
	RUN(checkRegisterThemes);
	RUN(checkPerfLine);
	RUN(checkKeyboard);
	RUN(checkSearchClear);
	RUN(checkOfflineButton);
	RUN(checkTabIcons);
	RUN(checkTouchTargets);
	RUN(checkSheetActions);
	RUN(checkEnumChoices);
	RUN(checkArabicStart);
	RUN(checkMutedContrast);
	RUN(checkConnectContrast);
	RUN(checkRecents);
	RUN(checkConnectCloses);
	RUN(checkRecentToken);
	RUN(checkTokenRemembered);
	RUN(checkRecentUsb);
	RUN(checkConnectAtStart);
	RUN(checkStartNotThere);
	RUN(checkStartUsb);
	RUN(checkStartToken);
	RUN(checkTokenHint);
	RUN(checkLastDevice);
	RUN(checkLeftOpen);
	RUN(checkLeftFast);
	RUN(checkLanguageAtOnce);
	RUN(checkLinkLost);
	RUN(checkLinkLostOpen);
	RUN(checkTurnKeeps);
	RUN(checkFirstFrame);
	RUN(checkNoticesClear);
	RUN(checkOneBack);
	RUN(checkGateway);
	RUN(checkOwnSettings);
	RUN(checkService);
	RUN(checkOrientation);
	RUN(checkStatusBar);
	RUN(checkRecordButton);
	RUN(checkBarsFit);
	RUN(checkHelpTopics);
	RUN(checkHelpPhoneList);
	RUN(checkBackOrder);
	RUN(checkBackOnChart);
	RUN(checkBackWhileOpening);
	RUN(checkBackToBackground);
	RUN(checkBackKeyboard);
	RUN(checkMenuFocus);
	RUN(checkUsbBack);
	RUN(checkDeviceLineAfterDisconnect);
	RUN(checkTypedNumbers);
	RUN(checkRowDensity);
	RUN(checkRowTrends);
	RUN(checkRowSeries);
	RUN(checkUnitColours);
	RUN(checkRowEnum);
	RUN(checkPins);
	RUN(checkPinsScroll);
	RUN(checkPinTiles);
	RUN(checkPinHint);
	RUN(checkRowSheet);
	RUN(checkWriteByEnter);
	RUN(checkTrendBounded);
	RUN(checkPill);
	RUN(checkHeaderSlim);
	RUN(checkLogEmpty);
	RUN(checkSearchEmpty);
	RUN(checkHeadersOverRows);
	RUN(checkLogLevels);
	RUN(checkLogBar);
	RUN(checkChartHintOnce);
	RUN(checkMonitorKinds);
	RUN(checkFrameSheet);
	RUN(checkMotion);
	RUN(checkHaptics);
	RUN(checkLandscapeRail);
	RUN(checkSheetAcross);
	RUN(checkArabicRuns);
	RUN(checkChartLegendOverPlot);
	RUN(checkChartLinesSheet);
	RUN(checkChartMeasure);
	RUN(checkChartMeasureRate);
	RUN(checkChartMeasureColumns);
	RUN(checkLinkHealth);
	RUN(checkLinkTrouble);
	RUN(checkChartClockTimes);
	RUN(checkShapes);
	RUN(checkPressShape);
	RUN(checkSwitchRowsWrap);
	RUN(checkDrawerOpensAtTop);
	RUN(checkPopupsMirrored);
	RUN(checkMenuLook);
	RUN(checkArabicFromTheRight);
	RUN(checkMonitorPausedWhole);
	RUN(checkRecordings);
	RUN(checkRecordingView);
	RUN(checkChartLinkNote);
	RUN(checkMathLines);
	RUN(checkAutoSend);
	RUN(checkMapHandedOver);
	RUN(checkMapHandedOverWrong);
	RUN(checkMapSheetFits);
	RUN(checkMapManifest);
	RUN(checkLinesSheetNamesAtStart);
	RUN(checkConnectInSight);
	RUN(checkChipsStill);
	RUN(checkMeasureUnderPlot);
	RUN(checkIntervalTyped);
	RUN(checkGroupFolds);
	RUN(checkFoldedFits);
	RUN(checkProtocolFolded);
	RUN(checkLongTexts);
	RUN(checkSmallPhones);
	RUN(checkWriteOnce);
	RUN(checkRecordMapChange);
	RUN(checkMapWithoutRegisters);
	RUN(checkUsbOtherBoard);
	RUN(checkUsbTokenNotAsked);
	RUN(checkServiceHeldAgain);
	RUN(checkRecordNames);
	RUN(checkRecordDiskFull);
	RUN(checkArabicPoint);
	RUN(checkEnumScaled);
#undef RUN
	runningCheck = "(the pictures and the end, after the checks)";
	if (!qEnvironmentVariableIsEmpty("EVRE_PHONE_SHOT")) {
		if (only.isEmpty()) savePictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		if (only.isEmpty() || only.contains(QLatin1String("Chart"))) saveChartPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		if (only.isEmpty() || only.contains(QLatin1String("Cursor")) || only.contains(QLatin1String("Monitor")))
			saveToolsPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		if (only.isEmpty()) savePartBPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		if (only.isEmpty()) savePartCPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		if (only.isEmpty()) savePartDPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
		if (only.isEmpty()) saveScreenPictures(qEnvironmentVariable("EVRE_PHONE_SHOT"));
	}
	QCoreApplication::processEvents();
	checkThreadWarnings();

	QSettings().clear();
	std::printf("\n%d passed, %d failed\n", passed, failed);
	return failed == 0 ? 0 : 1;
}
