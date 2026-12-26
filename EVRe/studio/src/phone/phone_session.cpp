/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's session: see phone_session.h. What it repeats of MainWindow is named at each place. */
#include "phone/phone_session.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

#include "evre/frame.h"
#include "evre/link_android.h"
#include "evre/registers.h"
#include "io/engine.h"
#include "model/register_model.h"
#include "phone/phone_app.h"

namespace {

/* the phone's own keys: the phone program on a desktop shares the desktop's settings, whose link keys it must not
 * change (the theme and the language are shared on purpose) */
const QString KEY_TCP = QStringLiteral("phone/tcp");
const QString KEY_HOST = QStringLiteral("phone/host");
const QString KEY_PORT = QStringLiteral("phone/port");
const QString KEY_USB = QStringLiteral("phone/usbDevice");
const QString KEY_BAUD = QStringLiteral("phone/baud");
const QString KEY_RECONNECT = QStringLiteral("phone/reconnect");
const QString KEY_CONNECT_START = QStringLiteral("phone/connectAtStart");
const QString KEY_DISCONNECTED = QStringLiteral("phone/disconnected"); /* the last thing done with the link was Disconnect */
const QString KEY_POLLING = QStringLiteral("phone/polling");
const QString KEY_INTERVAL = QStringLiteral("phone/interval");
const QString KEY_AUTO_SEND_HZ = QStringLiteral("phone/autoSendHz");
const QString KEY_RECENTS = QStringLiteral("phone/recents"); /* a JSON list, no token in it */
const QString KEY_MAP = QStringLiteral("phone/map");
const QString KEY_SCREEN_ON = QStringLiteral("android/keepScreenOn"); /* the plan's A-5 */
const QString KEY_HINT_SEEN = QStringLiteral("phone/chartHintSeen");
const QString KEY_PIN_HINT_SEEN = QStringLiteral("phone/pinHintSeen");
const QString KEY_CHART_LANES = QStringLiteral("phone/chartLanes");
const QString KEY_CHART_TURNED = QStringLiteral("phone/chartTurned");
const QString KEY_MONITOR_TURNED = QStringLiteral("phone/monitorTurned");
const QString KEY_CHART_WINDOW = QStringLiteral("phone/chartWindow"); /* seconds */
const QString KEY_TAB = QStringLiteral("phone/tab");
/* + the map's device name, its slashes made underscores (a key's "/" is a group of the settings) */
const QString KEY_FOLDS = QStringLiteral("phone/foldedGroups/");
const QString KEY_PINS = QStringLiteral("phone/pins/");
const QString KEY_PLOTTED = QStringLiteral("phone/plotted/"); /* a list: "<regKey>:<colour>", "<stream>.<channel>:<colour>" */

QString mapKey(const QString &key, const QString &device) {
	QString name = device;
	name.replace(QLatin1Char('/'), QLatin1Char('_')).replace(QLatin1Char('\\'), QLatin1Char('_'));
	return key + name;
}

QString foldsKey(const QString &device) { return mapKey(KEY_FOLDS, device); }

const QString FIRST_MAP = QStringLiteral("example_device.json");

evre::UsbBridge *testBridge = nullptr;
SystemBridge *testSystem = nullptr;
bool systemFromTest = false;
bool testFirstFolds = true;

SystemBridge *systemBridge() { return systemFromTest ? testSystem : SystemBridge::system(); }

} // namespace

PhoneSession::PhoneSession(QObject *parent)
	: QObject(parent), model_(new RegisterModel(this)), ports_(new PortList(this)), log_(new LogModel(this)) {
	const QSettings settings;
	tcp_ = settings.value(KEY_TCP, true).toBool();
	host_ = settings.value(KEY_HOST, QStringLiteral("127.0.0.1")).toString();
	port_ = settings.value(KEY_PORT, 1210).toInt();
	usbDevice_ = settings.value(KEY_USB).toString();
	baud_ = settings.value(KEY_BAUD, 115200).toInt();
	autoReconnect_ = settings.value(KEY_RECONNECT, true).toBool();
	connectAtStart_ = settings.value(KEY_CONNECT_START, true).toBool();
	polling_ = settings.value(KEY_POLLING, true).toBool();
	intervalMs_ = settings.value(KEY_INTERVAL, 100).toInt();
	autoSendChosen_ = settings.value(KEY_AUTO_SEND_HZ, 100).toInt();
	keepScreenOn_ = settings.value(KEY_SCREEN_ON, true).toBool();
	pinHintSeen_ = settings.value(KEY_PIN_HINT_SEEN, false).toBool();
	chartHintSeen_ = settings.value(KEY_HINT_SEEN, false).toBool();
	readRecents();
	/* a USB one plugged in or out: its row says so */
	connect(ports_, &PortList::countChanged, this, &PhoneSession::recentsChanged);
	chartLanes_ = settings.value(KEY_CHART_LANES, true).toBool();
	chartTurned_ = settings.value(KEY_CHART_TURNED, false).toBool();
	monitorTurned_ = settings.value(KEY_MONITOR_TURNED, false).toBool();
	tab_ = std::clamp(settings.value(KEY_TAB, 0).toInt(), 0, 3);
	windowTimer_.setSingleShot(true);
	windowTimer_.setInterval(SAVE_MS);
	connect(&windowTimer_, &QTimer::timeout, this, &PhoneSession::saveChartWindow);
	serviceTimer_.setInterval(1000);
	connect(&serviceTimer_, &QTimer::timeout, this, &PhoneSession::updateSystem);
	connect(this, &PhoneSession::linkChanged, this, &PhoneSession::updateSystem);
	connect(this, &PhoneSession::recordingChanged, this, &PhoneSession::updateSystem);
	recordTimer_.setInterval(RECORD_TIME_MS);
	connect(&recordTimer_, &QTimer::timeout, this, &PhoneSession::updateRecordTime);
	linkWords_ = [] { return tr("Not connected"); };
	linkText_ = say(linkWords_);
	deviceWords_ = [] { return tr("Device ID not read yet"); };
	deviceText_ = say(deviceWords_);
	list_ = new RegisterList(model_, this);
	plotList_ = new RegisterList(model_, this, RegisterList::Plottable);
	pins_ = new PinList(list_, this);
	frames_ = new FrameLog(this);
	inbox_ = new MapInbox(ownFolder(), this);
	recordings_ = new RecordingList(recordingsFolder(), this);
	recordings_->refresh();
	viewer_ = new RecordingView(this);
	math_ = new MathBook(this);
	math_->setOnChart([this] {
		QStringList names;
		for (const RegisterModel::Row &row : model_->rows())
			if (row.plot) names << row.def.name;
		return names;
	});
	connect(math_, &MathBook::changed, this, &PhoneSession::showMath);
	/* the Monitor's sheet names the registers a frame covers: the map's (one device: the link's slave) */
	frames_->setNamer([this](int slave, int addr, int count) {
		QStringList names;
		int more = 0;
		for (const RegisterModel::Row &row : model_->rows()) {
			const RegDef &def = row.def;
			if (requestSlave(def.slave, uint8_t(map_.slave)) != slave || def.addr + def.size <= addr || def.addr >= addr + count)
				continue;
			if (names.size() < 3) names << def.name;
			else ++more;
		}
		if (more > 0) names << tr("%n more", nullptr, more);
		return names.join(QStringLiteral(", "));
	});
	connect(frames_, &FrameLog::pausedChanged, this, &PhoneSession::pushMonitor);
	valuePacer_.setPerSecond(ValuePace::saved());
	valueClock_.start();
	sinceSync_.start();
	syncTimer_.setInterval(SYNC_IDLE_MS);
	connect(&syncTimer_, &QTimer::timeout, this, [this] {
		if (sinceSync_.elapsed() >= SYNC_IDLE_MS) sync();
	});
	idTimer_.setSingleShot(true);
	idTimer_.setInterval(ID_RETRY_MS);
	connect(&idTimer_, &QTimer::timeout, this, &PhoneSession::retryDeviceId);
	/* MainWindow's words for a refused Plot, and for lines a lower limit took off */
	connect(model_, &RegisterModel::plotLimitReached, this, [this] {
		if (restoring_) return;
		const long rate = std::lround(sampleRateHz()); /* 0: not polling, no rate to name */
		emit notice(rate > 0 ? tr("At most %1 registers on the chart at %2 samples a second: take one off first")
							.arg(model_->plotLimit()).arg(rate)
						: tr("At most %1 registers on the chart: take one off first").arg(model_->plotLimit()));
	});
	connect(model_, &RegisterModel::plotChanged, this, &PhoneSession::onPlotChanged);
	connect(model_, &RegisterModel::plotsTakenOff, this, [this](const QStringList &names) {
		addLog(LogModel::Warning, tr("%1 samples a second: at most %2 registers on the chart; taken off: %3")
				.arg(std::lround(sampleRateHz())).arg(model_->plotLimit()).arg(names.join(QStringLiteral(", "))));
	});

	readMotion();
	/* Remove animations may be switched while the app is in the background */
	connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
		if (state == Qt::ApplicationActive) {
			readMotion();
			inbox_->look(); /* a map handed over by the app that was in front */
			/* Android refuses a service started from the background (a link that came up there) and nothing says so:
			 * asked again in front; one that is up is told its text once more */
			if (SystemBridge *bridge = systemBridge(); bridge && !serviceText_.isEmpty())
				bridge->holdService(QStringLiteral("EVRe Studio"), serviceText_);
		} else if (windowTimer_.isActive()) saveChartWindow(); /* Android may end the app from here on */
	});
	startEngine();
	reconnectTimer_.setSingleShot(true);
	connect(&reconnectTimer_, &QTimer::timeout, this, &PhoneSession::retryConnect);
	tellTimer_.setSingleShot(true);
	connect(&tellTimer_, &QTimer::timeout, this, &PhoneSession::tellStale);
	answerTimer_.setInterval(ANSWER_MS);
	connect(&answerTimer_, &QTimer::timeout, this, &PhoneSession::lookForAnswer);
	awaitTimer_.setInterval(AWAIT_MS);
	connect(&awaitTimer_, &QTimer::timeout, this, &PhoneSession::lookForAwaited);
	statsTimer_.setInterval(STATS_MS);
	connect(&statsTimer_, &QTimer::timeout, this, &PhoneSession::refreshStats);
	statsTimer_.start();

	/* the map opened last; else (or when it is gone) the app's first */
	findMaps();
	const QString saved = settings.value(KEY_MAP).toString();
	if ((saved.isEmpty() || !loadMap(saved)) && !mapFiles_.isEmpty()) loadMap(mapFiles_.first());
	inbox_->look(); /* the app opened by a map: compared with the one open */
	pushPolling();
	refreshPorts();
}

/* the engine closes the link and a recording on its thread, then the thread ends (MainWindow::~MainWindow) */
PhoneSession::~PhoneSession() {
	reconnectTimer_.stop();
	if (windowTimer_.isActive()) saveChartWindow();
	if (SystemBridge *bridge = systemBridge()) {
		if (!serviceText_.isEmpty()) bridge->releaseService();
		if (screenKeptOn_) bridge->keepScreenOn(false);
	}
	if (chart_) chart_->setClock({}); /* its clock is the engine's, which goes now */
	if (thread_ && thread_->isRunning()) {
		QMetaObject::invokeMethod(engine_, [engine = engine_] { engine->shutdown(); }, Qt::BlockingQueuedConnection);
		thread_->quit();
		thread_->wait(3000);
	}
}

/* MainWindow::startEngine: the phone's part of it (no API, no auto send, no fast streams yet) */
void PhoneSession::startEngine() {
	thread_ = new QThread(this);
	thread_->setObjectName(QStringLiteral("evre-io"));
	engine_ = new IoEngine;
	/* a poll's samples timed at its requests: the answers through a port forward come in bunches (the chart's stairs) */
	engine_->setSampleAtRequest(true);
	engine_->moveToThread(thread_);
	connect(thread_, &QThread::finished, engine_, &QObject::deleteLater);
	thread_->start(QThread::HighPriority);
	connect(engine_, &IoEngine::opened, this, &PhoneSession::onOpened);
	connect(engine_, &IoEngine::closed, this, &PhoneSession::onClosed);
	connect(engine_, &IoEngine::linkWaiting, this, [this] {
		if (wantConnected_ && !tcp_)
			setState(Waiting, [] { return tr("Waiting for permission…"); }, [device = usbDevice_] {
				return tr("Android asks whether EVRe Studio may use %1: answer its dialog.").arg(device);
			});
	});
	connect(engine_, &IoEngine::deviceInfo, this, &PhoneSession::onDeviceInfo);
	connect(engine_, &IoEngine::loginRefused, this, [this](int, const QString &err, bool denied) {
		setDevice(-1, [err] { return tr("token refused: %1").arg(err); });
		addLog(LogModel::Error, tr("token refused: %1").arg(err));
		if (denied && tcp_ && tokenKept(host_, port_)) {
			forgetToken(host_, port_);
			addLog(LogModel::Warning, tr("the token kept for %1:%2 was refused and is forgotten").arg(host_).arg(port_));
		}
		noteTokenWanted();
		loginStop_ = [] { return tr("token refused: type the right token, then Connect"); };
	});
	connect(engine_, &IoEngine::loginUnanswered, this, [this](int) {
		addLog(LogModel::Warning, tr("the device did not answer the login: it may refuse what needs one"));
	});
	connect(engine_, &IoEngine::loginTaken, this, [this](int) {
		TokenVault *vault = TokenVault::current();
		if (!vault || !tcp_ || !remember_ || token_.isEmpty()) return;
		const QString place = TokenVault::place(host_, port_);
		if (vault->get(place) == token_) return;
		if (vault->put(place, token_)) addLog(LogModel::Info, tr("the token is remembered for %1:%2").arg(host_).arg(port_));
		else addLog(LogModel::Warning, tr("the token could not be remembered: the system did not take it"));
		emit tokensChanged();
	});
	connect(engine_, &IoEngine::loginNeeded, this, [this](int) {
		addLog(LogModel::Error, tr("the device wants a login: its map has a login register, and no token was given"));
		noteTokenWanted();
		loginStop_ = [] { return tr("the device wants a token: type it in the Token box, then Connect"); };
	});
	connect(engine_, &IoEngine::loginSkipped, this, [this] {
		addLog(LogModel::Warning, tr("the map declares no login register: the token was not sent"));
	});
	connect(engine_, &IoEngine::autoSendSet, this, &PhoneSession::onAutoSendSet);
	connect(engine_, &IoEngine::autoSendSlowed, this, [this](const QString &why) { addLog(LogModel::Warning, why); });
	connect(engine_, &IoEngine::autoSendStopped, this, [this] {
		autoSendAsked_ = false;
		autoSendTaken_ = autoSendComes_ = 0;
		addLog(LogModel::Warning, tr("the device stopped auto send (reset?)"));
		updatePlotLimit();
		emit autoSendChanged();
		emit autoSendTextChanged();
	});
	connect(engine_, &IoEngine::recordStarted, this, &PhoneSession::onRecordStarted);
	connect(engine_, &IoEngine::readDone, this,
			[this](quint64 id, bool ok, const QByteArray &data, const QString &err, double) { onReadDone(id, ok, data, err); });
	connect(engine_, &IoEngine::writeDone, this, &PhoneSession::onWriteDone);
	connect(engine_, &IoEngine::recordStopped, this, &PhoneSession::onRecordStopped);
	connect(engine_, &IoEngine::recordFailed, this, [this](const QString &, const QString &why) { recordFailure_ = why; });
	/* Fast EVRe: what a stream did, in the Log (MainWindow::onFastStreamSet's words, shorter) */
	connect(engine_, &IoEngine::fastStreamSet, this, [this](int stream, bool on, double rate, const QString &err) {
		if (stream < 0 || stream >= map_.streams.size()) return;
		const QString name = map_.streams[stream].name;
		if (!err.isEmpty() && on && stream < streamOn_.size()) {
			streamOn_[stream] = false; /* its lines wait: offered again */
			emit fastChanged();
		}
		if (!err.isEmpty())
			addLog(LogModel::Error, (on ? tr("fast stream %1 not switched on: %2") : tr("fast stream %1 not switched off: %2"))
					.arg(name, err));
		else if (on)
			addLog(LogModel::Info, tr("fast stream %1 on: %2 records a second").arg(name).arg(std::lround(rate)));
		else
			addLog(LogModel::Info, tr("fast stream %1 off").arg(name));
	});
	connect(engine_, &IoEngine::fastStreamNote, this, [this](int stream, const QString &text, bool stopped) {
		addLog(LogModel::Warning, text);
		if (!stopped || stream < 0 || stream >= streamOn_.size()) return;
		streamOn_[stream] = false;
		emit fastChanged();
	});
}

/* ------------------------------------------------------------------- the map */

/* the maps that come with the app, by their devices' names; example_device.json first; then the ones kept from other
 * apps. A file that is no map (a bus) is left out. */
void PhoneSession::findMaps() {
	const QDir folder(phone::mapsFolder());
	QStringList files = folder.entryList({ QStringLiteral("*.json") }, QDir::Files, QDir::Name);
	if (files.removeOne(FIRST_MAP)) files.prepend(FIRST_MAP);
	for (QString &file : files) file = folder.filePath(file);
	files += inbox_->kept();
	mapNames_.clear();
	mapFiles_.clear();
	for (const QString &file : files) {
		DeviceMap map;
		QString err;
		if (!map.load(file, err) || map.regs.isEmpty()) continue; /* a bus file opens as a map of nothing */
		mapNames_ << map.device;
		mapFiles_ << file;
	}
	emit mapsChanged();
}

bool PhoneSession::useOfferedMap() {
	/* a newer copy of the map open now has its path, and loadMap would take it for the same map: the recording's
	 * columns are the old one's all the same */
	if (recording_) stopRecord();
	const QString file = inbox_->accept();
	if (file.isEmpty()) return false;
	findMaps();
	if (!loadMap(file)) return false;
	/* a newer copy of the map open before looks the same: said */
	emit notice(tr("Map opened: %1").arg(map_.device));
	return true;
}

bool PhoneSession::loadMap(const QString &file) {
	readBackFrom_.clear(); /* another map's rows */
	const QUrl url(file);
	const QString path = url.isLocalFile() ? url.toLocalFile() : file;
	DeviceMap loaded;
	QString err;
	if (!loaded.load(path, err)) {
		mapErrorWords_ = [path, err] { return tr("map not loaded: %1: %2").arg(QDir::toNativeSeparators(path), err); };
		mapError_ = say(mapErrorWords_);
		addLog(LogModel::Error, mapError_);
		emit mapChanged();
		return false;
	}
	if (loaded.regs.isEmpty()) { /* a bus file, or no map at all: it opened as a map of nothing */
		mapErrorWords_ = [path] {
			return tr("map not loaded: %1: %2").arg(QDir::toNativeSeparators(path),
					tr("no registers in it; a bus file opens on the desktop only"));
		};
		mapError_ = say(mapErrorWords_);
		addLog(LogModel::Error, mapError_);
		emit mapChanged();
		return false;
	}
	/* the streams of the map before whose lines are on the chart: off (the engine keeps a wish for a stream of the same
	 * name in the next map) */
	for (int i = 0; chart_ && i < map_.streams.size(); ++i)
		for (int c = 0; c < map_.streams[i].channels.size(); ++c)
			if (chart_->hasLine(fastLineId(i, c))) {
				engine_->post([engine = engine_, i] { engine->setFastStream(i, false); });
				break;
			}
	/* a recording's columns are the map's before, known by their addresses: it would go on with this map's registers
	 * under their names */
	if (path != mapFile_) {
		stopRecord();
		setAutoSend(false); /* another device's block and rates */
	}
	valuesOf_.clear(); /* the rows are new, empty */
	mathShown_.clear(); /* another map's registers under the same formulas */
	restoring_ = true; /* the lines of the map before go from the chart, not from what is kept of them */
	map_ = loaded;
	mapFile_ = path;
	inbox_->setOpen(path);
	mapError_.clear();
	mapErrorWords_ = nullptr;
	QSettings().setValue(KEY_MAP, path);
	pins_->set({});
	model_->setDefinitions({}); /* another map: nothing of the one before stays */
	if (chart_) chart_->removeAll(); /* its fast lines too */
	chartLines_.clear();
	updatePlotLimit();
	model_->setDefinitions(map_.regs);
	/* as they were left; a map not folded or opened by hand yet: the protocol's own registers away */
	const QSettings kept;
	const QString folds = foldsKey(map_.device);
	foldedGroups_ = kept.contains(folds) ? kept.value(folds).toStringList() : firstFolds();
	emit foldsChanged();
	readPins();
	resetStreams();
	readPlotted();
	math_->setRegisters(map_.regs); /* drawn with it (showMath) */
	restoring_ = false;
	addLog(LogModel::Info, tr("map loaded: %1 (%2 registers)").arg(QDir::toNativeSeparators(path)).arg(map_.regs.size()));
	pushMap();
	emit autoSendChanged(); /* its rates */
	pushLinkOptions();
	refreshPorts(); /* the map's USB IDs name its device in the list */
	if (deviceId_ >= 0) setDevice(deviceId_, deviceWords_, [this, id = quint16(deviceId_)] { return mapWarning(id); });
	if (connected_ && deviceId_ >= 0) noteRecent(); /* the device's map from now on */
	emit mapChanged();
	return true;
}

QString PhoneSession::mapText() const { return tr("registers: %1").arg(map_.regs.size()); }

/* MainWindow::pushMap for one device: its login register and its map */
void PhoneSession::pushMap() {
	const QVector<RegDef> defs = model_->definitions();
	const quint64 generation = ++mapGeneration_;
	EngineDevice device;
	device.name = map_.device;
	device.loginAddr = map_.loginAddr;
	device.loginSize = map_.loginSize;
	device.map = std::make_shared<const DeviceMap>(map_);
	const QVector<EngineDevice> devices{ device };
	const QString name = map_.device;
	copiedVersions_.fill(quint64(-1), defs.size()); /* every row copied again from the new table */
	engine_->post([engine = engine_, defs, generation, name, devices] { engine->setMap(defs, generation, name, devices); });
	pushPlotted();
}

/* the map's slave, the desktop's answer time and In flight (4 on TCP, 1 on a serial line) */
void PhoneSession::pushLinkOptions() {
	const int slave = map_.slave, inFlight = tcp_ ? 4 : 1;
	engine_->post([engine = engine_, slave, inFlight] { engine->setLinkOptions(slave, TIMEOUT_MS, inFlight); });
}

void PhoneSession::pushPolling() {
	const bool on = polling_;
	const double interval = intervalMs_;
	engine_->post([engine = engine_, on, interval] { engine->setPolling(on, interval); });
	updatePlotLimit();
	updateStaleAfter();
	if (connected_ && !tellTimer_.isActive()) tellStale();
	rxAt_ = healthClock_.isValid() ? healthClock_.elapsed() : 0; /* its silence counts from here */
}

/* polling, a row is told of alone; with polling off every value grows old, and each row says so */
void PhoneSession::tellStale() { list_->setTelling(polling_ ? RegisterList::WithNewer : RegisterList::All); }

/* MainWindow::sampleRateHz: the rate the device sends at by itself, else the polls a second asked for, or measured at "as fast as possible" */
double PhoneSession::sampleRateHz() const {
	if (autoSendTaken_ > 0) return autoSendTaken_;
	if (!polling_) return 0;
	return intervalMs_ > 0 ? 1000.0 / intervalMs_ : pollHz_;
}

/* MainWindow::updatePlotLimit: the registers on the chart, as many as the rate allows, and the fast lines are lines
 * too: the registers get what is left of MAX_PLOTTED */
void PhoneSession::updatePlotLimit() {
	int fastLines = 0;
	if (chart_)
		for (const ChartLines::Entry &line : chart_->legend()->entries()) fastLines += line.id >= MathLines::FIRST_CHART_KEY; /* the math lines too */
	model_->setPlotLimit(std::min(RegisterModel::plotLimitFor(sampleRateHz()),
			std::max(0, RegisterModel::MAX_PLOTTED - fastLines)));
}

/* MainWindow::updateStaleAfter: two poll intervals, never less than a slow answer, plus the time between two copies */
void PhoneSession::updateStaleAfter() {
	const int perSecond = valuePacer_.perSecond();
	const qint64 copyGapMs = perSecond > 0 ? 1000 / perSecond : 0;
	model_->setStaleAfterMs(copyGapMs + std::max<qint64>(qint64(2 * intervalMs_), qint64(intervalMs_) + TIMEOUT_MS));
	if (chart_) chart_->setGapSeconds(lineGapSeconds());
}

/* a polled line on the chart breaks where no sample came for as long as a value takes to go stale (without the copies'
 * pace): two poll intervals, never less than one and a slow answer */
double PhoneSession::lineGapSeconds() const {
	return std::max(2.0 * intervalMs_, double(intervalMs_) + TIMEOUT_MS) / 1000.0;
}

/* ------------------------------------------------------------------ settings */

void PhoneSession::setTcp(bool tcp) {
	if (tcp == tcp_) return;
	tcp_ = tcp;
	QSettings().setValue(KEY_TCP, tcp);
	if (!tcp) refreshPorts();
	emit settingsChanged();
}

QVariantList PhoneSession::baudRates() const {
	return { 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600, 1000000, 2000000 };
}

void PhoneSession::setAutoReconnect(bool on) {
	if (on == autoReconnect_) return;
	autoReconnect_ = on;
	QSettings().setValue(KEY_RECONNECT, on);
	/* off while a try waits: no try comes, the link says why it is down. A try under way ends by itself */
	if (!on && state_ == Reconnecting && reconnectTimer_.isActive()) {
		reconnectTimer_.stop();
		wantConnected_ = false;
		setState(Closed, linkDetail_.isEmpty() ? Words([] { return tr("Not connected"); }) : detailWords_);
	}
	emit settingsChanged();
}

void PhoneSession::setConnectAtStart(bool on) {
	if (on == connectAtStart_) return;
	connectAtStart_ = on;
	QSettings().setValue(KEY_CONNECT_START, on);
	if (!on) stopAwaiting();
	emit settingsChanged();
}

void PhoneSession::setPolling(bool on) {
	if (on == polling_) return;
	polling_ = on;
	QSettings().setValue(KEY_POLLING, on);
	pushPolling();
	if (!on) pollHz_ = 0;
	emit settingsChanged();
	emit statsChanged();
}

/* 0: as fast as possible, the next poll when one ends (the desktop's max) */
void PhoneSession::setIntervalMs(int ms) {
	ms = std::clamp(ms, 0, 60000);
	if (ms == intervalMs_) return;
	intervalMs_ = ms;
	QSettings().setValue(KEY_INTERVAL, ms);
	pushPolling();
	emit settingsChanged();
}

/* ------------------------------------------------------------------- Auto send */

QVariantList PhoneSession::autoSendRates() const {
	QVariantList list;
	for (const int hz : evre::autoSendRatesFor(map_.protocol.autoSendMaxHz, map_.protocol.autoSendTickHz)) list << hz;
	return list;
}

/* the one chosen, else the nearest under it, never a faster one than was chosen; the lowest when none is */
int PhoneSession::autoSendHz() const {
	const std::vector<int> rates = evre::autoSendRatesFor(map_.protocol.autoSendMaxHz, map_.protocol.autoSendTickHz);
	for (const int hz : rates)
		if (hz <= autoSendChosen_) return hz;
	return rates.empty() ? 100 : rates.back();
}

void PhoneSession::setAutoSendHz(int hz) {
	if (hz <= 0) return;
	autoSendChosen_ = hz;
	QSettings().setValue(KEY_AUTO_SEND_HZ, hz);
	emit autoSendChanged();
	emit autoSendTextChanged();
	if (autoSendAsked_) pushAutoSend(); /* written to the device at once, as on the desktop */
}

void PhoneSession::setAutoSend(bool on) {
	if (on && !autoSendOffered()) {
		emit autoSendChanged(); /* the switch goes back */
		return;
	}
	if (on == autoSendAsked_) return;
	autoSendAsked_ = on;
	autoSendTaken_ = autoSendComes_ = 0;
	pushAutoSend();
	updatePlotLimit();
	emit autoSendChanged();
	emit autoSendTextChanged();
	emit statsChanged();
}

void PhoneSession::pushAutoSend() {
	if (!engine_) return;
	const bool on = autoSendAsked_;
	const int prescaler = evre::AUTO_SEND_BASE_HZ / std::max(1, autoSendHz()) - 1;
	engine_->post([engine = engine_, on, prescaler] { engine->setAutoSend(on, prescaler); });
}

/* MainWindow::onAutoSendSet */
void PhoneSession::onAutoSendSet(bool on, int hz, const QString &err) {
	autoSendTaken_ = on && err.isEmpty() && autoSendAsked_ ? hz : 0;
	autoSendComes_ = 0;
	autoSendSince_.start();
	if (err.isEmpty()) {
		addLog(LogModel::Info, on ? tr("auto send on: the device sends its read-only block %1 times a second").arg(hz) : tr("auto send off"));
	} else if (!on) {
		addLog(LogModel::Warning, tr("auto send not switched off: %1").arg(err));
	} else {
		autoSendAsked_ = false;
		addLog(LogModel::Error, tr("auto send not switched on: %1").arg(err));
		emit notice(tr("auto send not switched on: %1").arg(err));
	}
	updatePlotLimit();
	emit autoSendChanged();
	emit autoSendTextChanged();
	emit statsChanged();
}

/* the first three seconds do not count: the frames start late, and the measured second is not whole */
bool PhoneSession::autoSendShort() const {
	return autoSendTaken_ > 0 && autoSendSince_.isValid() && autoSendSince_.elapsed() > 3000 && autoSendComes_ < 0.9 * autoSendTaken_;
}

QString PhoneSession::autoSendText() const {
	if (!connected_) return tr("Connected, the device says whether it can.");
	if (autoSendCap_ < 0) return tr("The device has not said yet whether it can.");
	if (autoSendCap_ == 0) return tr("This device does not offer it.");
	if (!autoSendAsked_) return tr("The device then sends its values by itself, without being asked. It writes the device's CONFIG; Disconnect switches it off.");
	if (autoSendTaken_ <= 0) return tr("Switching it on…");
	if (autoSendShort()) return tr("Only %1 of %2 a second come: the device, the link or the phone is too slow").arg(std::lround(autoSendComes_)).arg(std::lround(autoSendTaken_));
	return tr("The device sends %1 times a second").arg(std::lround(autoSendTaken_));
}

QString PhoneSession::pollText() const {
	if (!connected_ || !polling_) return QString();
	return tr("polls a second: %1").arg(pollHz_, 0, 'f', 1);
}

bool PhoneSession::writesEnabled() const { return model_->writesEnabled(); }

void PhoneSession::setWritesEnabled(bool on) {
	if (on == model_->writesEnabled()) return;
	model_->setWritesEnabled(on);
	addLog(LogModel::Info, on ? tr("writes allowed") : tr("writes off"));
	emit settingsChanged();
}

/* ------------------------------------------------------------------- the link */

evre::UsbBridge *PhoneSession::usbBridge() {
	if (testBridge) return testBridge;
#ifdef Q_OS_ANDROID
	return evre::UsbBridge::system();
#else
	return nullptr;
#endif
}

void PhoneSession::setUsbBridgeForTests(evre::UsbBridge *bridge) { testBridge = bridge; }

void PhoneSession::setSystemBridgeForTests(SystemBridge *bridge) {
	testSystem = bridge;
	systemFromTest = bridge != nullptr;
}

void PhoneSession::setGroupFolded(const QString &group, bool folded) {
	if (folded == foldedGroups_.contains(group)) return;
	if (folded) foldedGroups_ << group;
	else foldedGroups_.removeAll(group);
	QSettings().setValue(foldsKey(map_.device), foldedGroups_); /* none folded too: that was chosen */
	emit foldsChanged();
}

void PhoneSession::failRecordForTests(const QString &why) {
	engine_->post([engine = engine_, file = recordFile_, why] {
		emit engine->recordFailed(file, why);
		engine->stopRecord();
	});
}

void PhoneSession::setFirstFoldsForTests(bool on) { testFirstFolds = on; }

/* The groups that hold registers of the protocol's bank alone (DEVICE_ID, STATUS ...: the same in every device, a third of
 * the first screen), known by the addresses, whatever the map calls them; none when the map has no other group */
QStringList PhoneSession::firstFolds() const {
	QStringList groups;
	bool others = false;
	if (!testFirstFolds) return groups;
	for (const RegDef &def : map_.regs)
		if (!groups.contains(def.group)) groups << def.group;
	for (const RegDef &def : map_.regs) {
		if (def.addr >= evre::RESERVED_FIRST && def.addr < evre::RESERVED_END) continue;
		groups.removeAll(def.group);
		others = true;
	}
	groups.removeAll(QString()); /* no name, no header to open it by */
	return others ? groups : QStringList();
}

int PhoneSession::groupSize(const QString &group) const {
	return int(std::count_if(map_.regs.cbegin(), map_.regs.cend(), [&](const RegDef &def) { return def.group == group; }));
}

void PhoneSession::setKeepScreenOn(bool on) {
	if (on == keepScreenOn_) return;
	keepScreenOn_ = on;
	QSettings().setValue(KEY_SCREEN_ON, on);
	updateSystem();
	emit settingsChanged();
}

void PhoneSession::setChartHintSeen(bool seen) {
	if (seen == chartHintSeen_) return;
	chartHintSeen_ = seen;
	QSettings().setValue(KEY_HINT_SEEN, seen);
	emit settingsChanged();
}

void PhoneSession::setPinHintSeen(bool seen) {
	if (seen == pinHintSeen_) return;
	pinHintSeen_ = seen;
	QSettings().setValue(KEY_PIN_HINT_SEEN, seen);
	emit settingsChanged();
}

/* the map's pins, by their keys: one the map no longer has is left out */
void PhoneSession::readPins() {
	QVector<int> sources;
	const QVector<RegisterModel::Row> &rows = model_->rows();
	for (const QString &key : QSettings().value(mapKey(KEY_PINS, map_.device)).toStringList())
		for (int row = 0; row < rows.size() && sources.size() < PinList::MAX_PINS; ++row)
			if (QString::number(regKey(rows[row].def)) == key && !sources.contains(row)) {
				sources << row;
				break;
			}
	pins_->set(sources);
}

bool PhoneSession::setPin(int row, bool on) {
	if (row < 0 || row >= model_->rows().size()) return false;
	if (on == pins_->contains(row)) return true;
	if (on && pins_->count() >= PinList::MAX_PINS) {
		emit notice(tr("At most %1 registers pinned: unpin one first").arg(PinList::MAX_PINS));
		return false;
	}
	if (on) pins_->add(row);
	else pins_->remove(row);
	QStringList keys;
	for (int source : pins_->sources()) keys << QString::number(regKey(model_->rows()[source].def));
	QSettings settings;
	if (keys.isEmpty()) settings.remove(mapKey(KEY_PINS, map_.device));
	else settings.setValue(mapKey(KEY_PINS, map_.device), keys);
	buzz(); /* the long press taken, felt before the finger lifts */
	return true;
}

void PhoneSession::setChartLanes(bool on) {
	if (on == chartLanes_) return;
	chartLanes_ = on;
	QSettings().setValue(KEY_CHART_LANES, on);
	emit settingsChanged();
}

void PhoneSession::setTab(int tab) {
	if (tab == tab_ || tab < 0 || tab > 3) return;
	tab_ = tab;
	QSettings().setValue(KEY_TAB, tab);
	emit settingsChanged();
}

void PhoneSession::setChartTurned(bool on) {
	if (on == chartTurned_) return;
	chartTurned_ = on;
	QSettings().setValue(KEY_CHART_TURNED, on);
	emit settingsChanged();
}

void PhoneSession::setMonitorTurned(bool on) {
	if (on == monitorTurned_) return;
	monitorTurned_ = on;
	QSettings().setValue(KEY_MONITOR_TURNED, on);
	emit settingsChanged();
}

void PhoneSession::setOrientation(const QString &orientation) {
	if (orientation == orientation_) return;
	orientation_ = orientation;
	if (SystemBridge *bridge = systemBridge())
		bridge->requestOrientation(orientation == QLatin1String("portrait") ? SystemBridge::Portrait
				: orientation == QLatin1String("landscape") ? SystemBridge::Landscape : SystemBridge::Any);
	emit systemChanged();
}

void PhoneSession::setStatusBarColor(const QColor &color) {
	if (color == statusBarColor_) return;
	statusBarColor_ = color;
	if (SystemBridge *bridge = systemBridge()) bridge->statusBar(color, color.lightnessF() > 0.5);
	emit systemChanged();
}

/* the service up while a link is wanted (its text the link's state and the recording's time), the screen kept on
 * while connected; each told to the system only when it changes */
void PhoneSession::updateSystem() {
	QString text;
	if (heldOn()) {
		text = linkText_;
		if (recording_) {
			const qint64 s = recordClock_.isValid() ? recordClock_.elapsed() / 1000 : 0;
			text += tr(" · recording %1").arg(QStringLiteral("%1:%2:%3").arg(s / 3600, 2, 10, QLatin1Char('0'))
					.arg(s / 60 % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0')));
		}
	}
	const bool screen = keepScreenOn_ && state_ == Connected;
	SystemBridge *bridge = systemBridge();
	bool changed = false;
	if (text != serviceText_) {
		serviceText_ = text;
		if (bridge) {
			if (text.isEmpty()) bridge->releaseService();
			else bridge->holdService(QStringLiteral("EVRe Studio"), text);
		}
		changed = true;
	}
	if (screen != screenKeptOn_) {
		screenKeptOn_ = screen;
		if (bridge) bridge->keepScreenOn(screen);
		changed = true;
	}
	if (recording_ && !text.isEmpty()) {
		if (!serviceTimer_.isActive()) serviceTimer_.start();
	} else {
		serviceTimer_.stop();
	}
	if (changed) emit systemChanged();
}

void PhoneSession::readMotion() {
	SystemBridge *bridge = systemBridge();
	const bool on = !bridge || bridge->animationScale() > 0;
	if (on == motion_) return;
	motion_ = on;
	emit systemChanged();
}

void PhoneSession::buzz() {
	if (SystemBridge *bridge = systemBridge()) bridge->haptic();
}

/* a back that finished the activity ended the process with it (Android 16): the link, the service and a recording
 * cut. While they run the task only goes to the background; without a system to ask (the desktop) Android's default */
bool PhoneSession::backToBackground() {
	if (!heldOn() && !recording_) return false;
	SystemBridge *bridge = systemBridge();
	if (!bridge) return false;
	bridge->moveToBack();
	return true;
}

void PhoneSession::refreshPorts() { ports_->refresh(usbBridge(), map_); }

void PhoneSession::connectUsb(const QString &device, int baud) {
	if (device.isEmpty()) {
		setState(Closed, [] { return tr("No USB device: plug the board in, then choose it"); });
		return;
	}
	askedByHand();
	openUsb(device, baud);
}

void PhoneSession::openUsb(const QString &device, int baud) {
	tcp_ = false;
	usbDevice_ = device;
	baud_ = baud > 0 ? baud : 115200;
	/* its USB IDs: a retry finds the board by them when it comes back under another name (reset, plugged again) */
	usbVid_ = usbPid_ = 0;
	usbOthers_.clear();
	if (evre::UsbBridge *bridge = usbBridge()) {
		const QVector<evre::UsbBridge::Device> devices = bridge->devices();
		for (const evre::UsbBridge::Device &each : devices)
			if (each.name == device) {
				usbVid_ = each.vid;
				usbPid_ = each.pid;
			}
		for (const evre::UsbBridge::Device &each : devices)
			if (each.name != device && each.vid == usbVid_ && each.pid == usbPid_) usbOthers_ << each.name;
	}
	QSettings settings;
	settings.setValue(KEY_TCP, false);
	settings.setValue(KEY_USB, usbDevice_);
	settings.setValue(KEY_BAUD, baud_);
	emit settingsChanged();
	wantConnected_ = true;
	connectLink();
}

void PhoneSession::connectTcp(const QString &host, int port, const QString &token, bool remember) {
	const QString name = host.trimmed();
	if (name.isEmpty() || port < 1 || port > 65535) {
		setState(Closed, [] { return tr("Type the device's host and a port from 1 to 65535"); });
		return;
	}
	askedByHand();
	remember_ = remember;
	openTcp(name, port, token.isEmpty() && remember ? keptToken(name, port) : token);
}

bool PhoneSession::tokenKept(const QString &host, int port) const {
	TokenVault *vault = TokenVault::current();
	return vault && vault->has(TokenVault::place(host, port));
}

QString PhoneSession::keptToken(const QString &host, int port) const {
	TokenVault *vault = TokenVault::current();
	return vault ? vault->get(TokenVault::place(host, port)) : QString();
}

void PhoneSession::forgetToken(const QString &host, int port) {
	if (host.trimmed().toLower() == host_.toLower() && port == port_) remember_ = false; /* nor again at a reconnect */
	if (!tokenKept(host, port)) return;
	TokenVault::current()->drop(TokenVault::place(host, port));
	emit tokensChanged();
}

void PhoneSession::openTcp(const QString &host, int port, const QString &token) {
	tcp_ = true;
	host_ = host;
	port_ = port;
	token_ = token; /* saved by the vault alone, when it was asked to (loginTaken) */
	QSettings settings;
	settings.setValue(KEY_TCP, true);
	settings.setValue(KEY_HOST, host_);
	settings.setValue(KEY_PORT, port_);
	emit settingsChanged();
	wantConnected_ = true;
	connectLink();
}

/* Connect: what the start did gives way, and the next start connects again */
void PhoneSession::askedByHand() {
	startTry_ = wasUp_ = false;
	lastFailure_.clear();
	stopAwaiting();
	QSettings().setValue(KEY_DISCONNECTED, false);
}

/* ------------------------------------------------- the last device, at the start */

/* The map stays the one opened last (Recent's row would bring the device's own): it is what the person looked at, and its
 * pins and lines are on the screens already. A device of another map says so by its ID, as always */
bool PhoneSession::startLink() {
	if (std::exchange(started_, true)) return false;
	if (!connectAtStart_ || recents_.isEmpty() || QSettings().value(KEY_DISCONNECTED, false).toBool()) return false;
	const Recent last = recents_.first();
	/* a token goes with a TCP link alone */
	const QString token = last.token && !last.usb ? keptToken(last.host, last.port) : QString();
	if (last.token && token.isEmpty()) return !last.usb;
	remember_ = !token.isEmpty();
	startTry_ = true;
	if (last.usb) {
		awaited_ = last;
		if (awaited_.name.isEmpty()) awaited_.name = PortList::idsText(last.vid, last.pid);
		awaitTimer_.start();
		lookForAwaited();
		if (!awaited_.name.isEmpty()) emit linkChanged(); /* waitingFor */
	} else {
		openTcp(last.host, last.port, token);
	}
	return false;
}

/* the device waited for, plugged in now: opened. Not while the app is in the background: Android would show its
 * permission's dialog over another app */
void PhoneSession::lookForAwaited() {
	if (QGuiApplication::applicationState() == Qt::ApplicationSuspended) return;
	refreshPorts();
	const QString device = ports_->nameOf(awaited_.vid, awaited_.pid);
	if (device.isEmpty()) return;
	const int baud = awaited_.baud;
	stopAwaiting();
	openUsb(device, baud);
}

void PhoneSession::stopAwaiting() {
	awaitTimer_.stop();
	if (awaited_.name.isEmpty()) return;
	awaited_ = Recent();
	emit linkChanged();
}

/* ------------------------------------------------- the devices connected to before */

void PhoneSession::readRecents() {
	const QJsonArray list = QJsonDocument::fromJson(QSettings().value(KEY_RECENTS).toString().toUtf8()).array();
	for (const QJsonValue &value : list) {
		const QJsonObject o = value.toObject();
		Recent recent;
		recent.usb = o.value(QLatin1String("usb")).toBool();
		recent.token = !recent.usb && o.value(QLatin1String("token")).toBool();
		recent.name = o.value(QLatin1String("name")).toString();
		recent.map = o.value(QLatin1String("map")).toString();
		recent.host = o.value(QLatin1String("host")).toString();
		recent.port = o.value(QLatin1String("port")).toInt();
		recent.vid = o.value(QLatin1String("vid")).toInt();
		recent.pid = o.value(QLatin1String("pid")).toInt();
		recent.baud = o.value(QLatin1String("baud")).toInt();
		if ((recent.usb || !recent.host.isEmpty()) && recents_.size() < RECENTS) recents_ << recent;
	}
}

/* "token" is whether one is wanted, never the token */
void PhoneSession::saveRecents() {
	QJsonArray list;
	for (const Recent &recent : std::as_const(recents_)) {
		QJsonObject o{ { QStringLiteral("usb"), recent.usb }, { QStringLiteral("token"), recent.token },
			{ QStringLiteral("name"), recent.name }, { QStringLiteral("map"), recent.map } };
		if (recent.usb) {
			o.insert(QStringLiteral("vid"), recent.vid);
			o.insert(QStringLiteral("pid"), recent.pid);
			o.insert(QStringLiteral("baud"), recent.baud);
		} else {
			o.insert(QStringLiteral("host"), recent.host);
			o.insert(QStringLiteral("port"), recent.port);
		}
		list << o;
	}
	QSettings().setValue(KEY_RECENTS, QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));
	emit recentsChanged();
}

/* the link's own place in the list, -1: not there. A USB device is known by its IDs: its name on the bus changes each
 * time it is plugged in */
int PhoneSession::recentOfLink() const {
	for (int i = 0; i < recents_.size(); ++i) {
		const Recent &recent = recents_[i];
		if (recent.usb == !tcp_
				&& (tcp_ ? recent.host == host_ && recent.port == port_ : recent.vid == usbVid_ && recent.pid == usbPid_))
			return i;
	}
	return -1;
}

/* the device answered: to the head of the list, under the map it has now */
void PhoneSession::noteRecent() {
	if (!tcp_ && usbVid_ == 0 && usbPid_ == 0) return; /* nothing to know it by the next time */
	const int had = recentOfLink();
	if (had >= 0) recents_.removeAt(had);
	Recent recent;
	recent.usb = !tcp_;
	recent.token = tcp_ && !token_.isEmpty();
	recent.name = map_.device;
	recent.map = mapFile_;
	recent.host = tcp_ ? host_ : QString();
	recent.port = tcp_ ? port_ : 0;
	recent.vid = tcp_ ? 0 : usbVid_;
	recent.pid = tcp_ ? 0 : usbPid_;
	recent.baud = baud_;
	recents_.prepend(recent);
	while (recents_.size() > RECENTS) {
		if (!recents_.last().usb) forgetToken(recents_.last().host, recents_.last().port); /* its row was where to forget it */
		recents_.removeLast();
	}
	saveRecents();
}

/* the device refused the link for its token: asked for before the next try. Over TCP alone: a USB link takes none, and
 * the token typed for its row went to the host in the fields */
void PhoneSession::noteTokenWanted() {
	if (!tcp_) return;
	const int at = recentOfLink();
	if (at < 0 || recents_[at].token) return;
	recents_[at].token = true;
	saveRecents();
}

QVariantList PhoneSession::recents() const {
	QVariantList list;
	for (const Recent &recent : recents_)
		list << QVariantMap{ { QStringLiteral("usb"), recent.usb }, { QStringLiteral("name"), recent.name },
			{ QStringLiteral("host"), recent.host }, { QStringLiteral("port"), recent.port },
			{ QStringLiteral("ids"), PortList::idsText(recent.vid, recent.pid) },
			{ QStringLiteral("plugged"), recent.usb && !ports_->nameOf(recent.vid, recent.pid).isEmpty() },
			{ QStringLiteral("token"), recent.token } };
	return list;
}

bool PhoneSession::connectRecent(int index) {
	if (index < 0 || index >= recents_.size()) return false;
	const Recent recent = recents_[index];
	const QString device = recent.usb ? ports_->nameOf(recent.vid, recent.pid) : QString();
	if (recent.usb && device.isEmpty()) return false;
	if (!recent.map.isEmpty() && recent.map != mapFile_) loadMap(recent.map); /* gone since: the map stays, the drawer says so */
	const bool kept = recent.token && !keptToken(recent.host, recent.port).isEmpty();
	if (recent.token && !kept) return false;
	if (recent.usb) connectUsb(device, recent.baud);
	else connectTcp(recent.host, recent.port, QString(), kept);
	return true;
}

bool PhoneSession::connectLast() {
	if (recents_.isEmpty()) return false;
	refreshPorts();
	const Recent last = recents_.first();
	const bool kept = last.token && !keptToken(last.host, last.port).isEmpty();
	if (last.token && !kept) return false;
	if (!last.usb) {
		connectTcp(last.host, last.port, QString(), kept);
		return true;
	}
	const QString device = ports_->nameOf(last.vid, last.pid);
	if (device.isEmpty()) return false;
	connectUsb(device, last.baud);
	return true;
}

void PhoneSession::forgetRecent(int index) {
	if (index < 0 || index >= recents_.size()) return;
	if (!recents_[index].usb) forgetToken(recents_[index].host, recents_[index].port);
	recents_.removeAt(index);
	/* the last one: the next start does not go to the one before it by itself */
	if (index == 0) {
		stopAwaiting();
		QSettings().setValue(KEY_DISCONNECTED, true);
	}
	saveRecents();
}

/* MainWindow::connectLink for TCP and the phone's USB; a try by itself is not said again in the Log */
void PhoneSession::connectLink() {
	reconnectTimer_.stop();
	loginStop_ = nullptr; /* a new try: its own login */
	loginRequiredLogged_ = false;
	connected_ = opened_ = false;
	answerTimer_.stop();
	clearHealth();
	pushLinkOptions();
	pushPolling();
	if (tcp_) {
		const QString host = host_, token = token_;
		const quint16 port = quint16(port_);
		if (!retrying_)
			addLog(LogModel::Info, tr("connecting to %1:%2%3").arg(host).arg(port)
					.arg(token.isEmpty() ? QString() : tr(" (with a token)")));
		engine_->post([engine = engine_, host, port, token] { engine->connectTcp(host, port, token); });
		/* a try by itself keeps the state's words: they went to and fro every 2 s */
		if (!retrying_) setState(Connecting, [host, port] { return tr("Connecting to %1:%2…").arg(host).arg(port); });
	} else {
		const QString device = usbDevice_;
		const qint32 baud = baud_;
		evre::UsbBridge *bridge = usbBridge();
		if (!retrying_) addLog(LogModel::Info, tr("opening %1 at %2").arg(device).arg(baud));
		if (!retrying_) setState(Connecting, [device] { return tr("Connecting to %1…").arg(device); });
		engine_->post([engine = engine_, device, baud, bridge] { engine->connectUsb(device, baud, bridge); });
	}
}

void PhoneSession::retryConnect() {
	if (!wantConnected_ || connected_) return;
	if (!tcp_) findUsbAgain();
	retrying_ = true;
	connectLink();
	retrying_ = false;
}

/* a USB board reset or plugged in again comes back under another name (/dev/bus/usb/001/002 becomes .../003): the
 * device with the IDs it had at Connect, when its old name is gone; Android asks its permission again. Another board of the
 * same kind that was there at Connect too is not it: the writes would go to that one */
void PhoneSession::findUsbAgain() {
	evre::UsbBridge *bridge = usbBridge();
	if (!bridge || (usbVid_ == 0 && usbPid_ == 0)) return;
	const QVector<evre::UsbBridge::Device> devices = bridge->devices();
	for (const evre::UsbBridge::Device &each : devices)
		if (each.name == usbDevice_) return; /* still there */
	for (const evre::UsbBridge::Device &each : devices) {
		if (each.vid != usbVid_ || each.pid != usbPid_ || usbOthers_.contains(each.name)) continue;
		addLog(LogModel::Info, tr("%1 is back as %2").arg(usbDevice_, each.name));
		usbDevice_ = each.name;
		QSettings().setValue(KEY_USB, usbDevice_);
		refreshPorts();
		emit settingsChanged();
		return;
	}
}

void PhoneSession::disconnectLink() {
	const bool wasUp = connected_;
	wantConnected_ = false;
	startTry_ = false;
	stopAwaiting();
	QSettings().setValue(KEY_DISCONNECTED, true); /* the next start does not connect by itself */
	reconnectTimer_.stop();
	engine_->post([engine = engine_] { engine->disconnectLink(); }); /* it clears AUTO_SEND in the device first */
	setAutoSend(false); /* nor again at the next connect; a lost link keeps it */
	connected_ = opened_ = false;
	answerTimer_.stop();
	clearHealth();
	linkDown();
	markDeviceLost();
	if (wasUp) addLog(LogModel::Info, tr("disconnected"));
	setState(Off, [] { return tr("Not connected"); });
	emit statsChanged();
}

void PhoneSession::onOpened(const QString &link) {
	if (!wantConnected_) return; /* stopped meanwhile */
	opened_ = true;
	openedAs_ = link;
	idTries_ = 0;
	rxAtOpen_ = engine_->stats().master.rx;
	silenceSaid_ = false;
	sinceOpen_.start();
	answerTimer_.start();
	/* Android's dialog answered */
	if (state_ == Waiting) {
		if (wasUp_) setState(Reconnecting, [this] { return triesText(); });
		else setState(Connecting, [device = usbDevice_] { return tr("Connecting to %1…").arg(device); });
	}
}

/* open, nothing heard yet: a frame received, or a value read (the engine empties the table as a link opens) */
void PhoneSession::lookForAnswer() {
	if (!opened_ || connected_) {
		answerTimer_.stop();
		return;
	}
	bool heard = engine_->stats().master.rx > rxAtOpen_;
	if (!heard) {
		QVector<RegValue> values;
		quint64 generation = 0;
		qint64 nowMs = 0;
		engine_->table().snapshot(values, generation, nowMs);
		heard = generation == mapGeneration_
				&& std::any_of(values.cbegin(), values.cend(), [](const RegValue &value) { return value.valid; });
	}
	if (heard) {
		answered();
		return;
	}
	if (silenceSaid_ || sinceOpen_.elapsed() < SILENT_MS) return;
	silenceSaid_ = true;
	const Words words = linkWords_;
	setState(state_, words, [] { return tr("The link is open, but the device does not answer."); });
	if (lastFailure_ != QLatin1String("silent"))
		addLog(LogModel::Warning, tr("the link to %1 is open, but the device does not answer").arg(openedAs_));
	lastFailure_ = QStringLiteral("silent");
}

/* the device's first answer on this link: it is up */
void PhoneSession::answered() {
	answerTimer_.stop();
	const QString link = openedAs_;
	connected_ = wasUp_ = true;
	startTry_ = silent_ = false;
	lastFailure_.clear();
	clearHealth();
	if (engine_) updateHealth(engine_->stats().master); /* the counters so far: a rise counts from here */
	/* another device: its rows start empty, not with the last one's values */
	const QString device = tcp_ ? QStringLiteral("%1:%2").arg(host_).arg(port_) : PortList::idsText(usbVid_, usbPid_);
	for (int row = 0; device != valuesOf_ && row < model_->rows().size(); ++row)
		model_->applyValue(row, QByteArray(), false, QString(), false, 0);
	valuesOf_ = device;
	model_->setLinkUp(true);
	tellTimer_.start(int(lineGapSeconds() * 1000) + TELL_MS);
	if (chart_) chart_->runClock();
	syncTimer_.start();
	addLog(LogModel::Info, tr("connected: %1").arg(link));
	buzz();
	setDevice(-1, [] { return tr("Device ID not read yet"); });
	setState(Connected, [link] { return tr("Connected: %1").arg(link); });
	emit statsChanged(); /* the polls' line shows from now */
}

/* MainWindow::onClosed: said in the Log, then tried again, or not. A refused token, a device that wants one and a
 * refused USB permission stop the tries: the same try would be refused again (and the permission asked again every
 * 2 s) */
void PhoneSession::onClosed(const QString &why, const QString &detail) {
	const bool wasUp = connected_;
	connected_ = opened_ = false;
	answerTimer_.stop();
	clearHealth();
	linkDown();
	if (!why.isEmpty()) {
		const QString both = detail.isEmpty() ? why : QStringLiteral("%1 (%2)").arg(why, detail);
		if (wasUp || both != lastFailure_) /* a device away for an hour: not a line every 2 s */
			addLog(wasUp ? LogModel::Error : LogModel::Warning,
					(wasUp ? tr("connection lost: %1") : tr("not connected: %1")).arg(both));
		lastFailure_ = wasUp ? QString() : both;
	} else if (wasUp) {
		addLog(LogModel::Info, tr("disconnected"));
	}
	markDeviceLost();
	emit statsChanged();
	const Words loginStop = std::exchange(loginStop_, Words());
	const auto asGiven = [](const QString &text) { return Words([text] { return text; }); }; /* the link's own words */
	const bool permissionRefused = !tcp_ && why == evre::AndroidUsbLink::refusedText(usbDevice_);
	if (loginStop && !why.isEmpty()) {
		wantConnected_ = false;
		setState(Closed, loginStop, asGiven(why));
		addLog(LogModel::Info, tr("not reconnecting: %1").arg(loginStop()));
	} else if (permissionRefused) {
		wantConnected_ = false;
		setState(Closed, [device = usbDevice_] { return evre::AndroidUsbLink::refusedText(device); },
				[] { return tr("Connect asks again"); });
		addLog(LogModel::Info, tr("not reconnecting: %1").arg(why));
	} else if (wantConnected_ && autoReconnect_) {
		reconnectTimer_.start(wasUp ? RECONNECT_LOST_MS : RECONNECT_FAILED_MS);
		setState(Reconnecting, [this] { return triesText(); }, asGiven(why));
	} else {
		wantConnected_ = false;
		if (why.isEmpty()) setState(Off, [] { return tr("Not connected"); });
		else setState(Closed, asGiven(why), asGiven(detail));
	}
}

/* MainWindow::onDeviceInfo for one device: the drawer's line, and the Log */
void PhoneSession::onDeviceInfo(int, bool ok, quint16 id, quint16 status, const QString &err) {
	idRead_ = 0;
	/* the link is gone: the read was cancelled with it (Master::clear), which is no error of the device's */
	if (!opened_) return;
	if (!connected_) {
		if (ok) answered();
		else lookForAnswer(); /* a refusal is an answer too */
	}
	/* nothing at all yet: asked until it answers */
	if (!connected_) {
		setDevice(-1, [] { return tr("reading the device ID…"); });
		idTimer_.start();
		return;
	}
	/* no answer (a board still booting when the link came back): asked again, a refusal is the token's (loginNeeded) */
	if (!ok && connected_ && idTries_ < ID_RETRIES && !err.contains(evre::errorName(3))) {
		setDevice(-1, [] { return tr("reading the device ID…"); });
		idTimer_.start();
		return;
	}
	if (!ok) {
		setDevice(-1, [err] { return tr("DEVICE_ID not read: %1").arg(err); });
		addLog(LogModel::Error, tr("DEVICE_ID not read: %1").arg(err));
		return;
	}
	revision_ = status & 0xFF;
	autoSendCap_ = status & evre::CAP_AUTO_SEND ? 1 : 0;
	emit autoSendChanged();
	emit autoSendTextChanged();
	setDevice(id, [id, revision = revision_] { return tr("Device ID %1 · protocol rev %2").arg(addrText(id)).arg(revision); },
			[this, id] { return mapWarning(id); });
	noteRecent();
	addLog(LogModel::Info, tr("device ID %1, protocol revision %2").arg(addrText(id)).arg(revision_));
	if (map_.deviceId && id != map_.deviceId)
		addLog(LogModel::Warning, tr("the map is for device %1, this is %2").arg(addrText(map_.deviceId), addrText(id)));
}

/* the map's own device ID against the device's, so another map chosen shows at once */
QString PhoneSession::mapWarning(quint16 id) const {
	return map_.deviceId && id != map_.deviceId ? tr("the map is for %1").arg(addrText(map_.deviceId)) : QString();
}

/* a DEVICE_ID read again, as the engine reads it when the link opens; not once a token stopped the link */
void PhoneSession::retryDeviceId() {
	if (!opened_ || loginStop_) return;
	if (connected_) ++idTries_; /* a silent link is asked as long as it takes */
	idRead_ = nextRequest_++;
	const quint64 id = idRead_;
	const uint8_t slave = requestSlave(0, uint8_t(map_.slave));
	engine_->post([engine = engine_, id, slave] { engine->read(id, slave, evre::DEVICE_ID, 4, false); });
}

void PhoneSession::onReadDone(quint64 id, bool ok, const QByteArray &data, const QString &err) {
	if (id == 0 || id != idRead_) return;
	if (ok && data.size() >= 4) onDeviceInfo(0, true, evre::littleEndian16(data, 0), evre::littleEndian16(data, 2), QString());
	else onDeviceInfo(0, false, 0, 0, ok ? tr("a short answer") : err);
}

/* the link went down: no value is new from here (RegisterModel greys them as time passes), no ID read is to come */
void PhoneSession::linkDown() {
	/* the chart's polled lines are not drawn across the time the link was away (a quick reconnect too): the samples
	 * the engine still holds from before go on the chart first, the break after them */
	syncChart();
	if (chart_) {
		chart_->breakLines();
		chart_->stopClock();
	}
	tellTimer_.stop();
	list_->setTelling(RegisterList::Nothing);
	idTimer_.stop();
	idRead_ = 0;
	syncTimer_.stop();
	silent_ = false;
	autoSendCap_ = -1; /* until STATUS is read again */
	autoSendTaken_ = autoSendComes_ = 0;
	updatePlotLimit();
	emit autoSendChanged();
	emit autoSendTextChanged();
	list_->breakTrends();
	model_->setLinkUp(false);
}

/* the link down: the ID read is kept, said to be old (MainWindow::markDeviceInfoLost) */
void PhoneSession::markDeviceLost() {
	if (deviceId_ < 0) {
		/* none was read: "reading the device ID…" would stay after the link */
		setDevice(-1, [] { return tr("Device ID not read yet"); });
		return;
	}
	setDevice(-1, [id = quint16(deviceId_), revision = revision_] {
		return tr("last seen: Device ID %1 · protocol rev %2").arg(addrText(id)).arg(revision);
	});
}

void PhoneSession::setState(State state, const Words &words, const Words &detailWords) {
	linkWords_ = words;
	detailWords_ = detailWords;
	const QString text = say(words), detail = say(detailWords);
	if (state == state_ && text == linkText_ && detail == linkDetail_) return;
	state_ = state;
	linkText_ = text;
	linkDetail_ = detail;
	emit linkChanged();
}

void PhoneSession::setDevice(int id, const Words &words, const Words &warningWords) {
	deviceWords_ = words;
	warningWords_ = warningWords;
	const QString text = say(words), warning = say(warningWords);
	if (id == deviceId_ && text == deviceText_ && warning == deviceWarning_) return;
	deviceId_ = id;
	deviceText_ = text;
	deviceWarning_ = warning;
	emit deviceChanged();
}

/* The texts made in C++, each said again; the notification with them (updateSystem). QML's own come with the engine's
 * retranslate (PhoneLanguage), after this */
void PhoneSession::retranslate() {
	linkText_ = say(linkWords_);
	linkDetail_ = say(detailWords_);
	deviceText_ = say(deviceWords_);
	deviceWarning_ = say(warningWords_);
	mapError_ = say(mapErrorWords_);
	recordText_ = say(recordWords_);
	emit linkChanged();
	emit deviceChanged();
	emit mapChanged();
	emit recordingChanged();
	emit statsChanged();
	if (connected_) updateHealth(engine_->stats().master);
	list_->retranslate();
	plotList_->retranslate();
	inbox_->retranslate();
	recordings_->retranslate();
	viewer_->retranslate();
	math_->retranslate();
	emit autoSendTextChanged();
}

QString PhoneSession::pillText() const {
	switch (state_) {
	case Waiting: return tr("Waiting for permission…");
	case Connecting: return tr("Connecting…");
	case Connected: return silent_ ? tr("No answer") : tr("Connected");
	case Reconnecting: return triesText();
	case Off:
	case Closed: break;
	}
	return tr("Not connected");
}

/* a link that was up is reconnected to; one that never was (the start's try, a device switched off) is not there yet */
QString PhoneSession::triesText() const { return wasUp_ ? tr("Reconnecting…") : tr("Not reached, trying again…"); }

QString PhoneSession::connectText() const {
	switch (state_) {
	case Connected: return tr("Disconnect");
	case Waiting:
	case Connecting: return tr("Cancel");
	case Reconnecting: return tr("Stop reconnecting");
	case Off:
	case Closed: break;
	}
	return tr("Connect");
}

void PhoneSession::refreshStats() {
	if (!connected_) return;
	const IoEngine::Stats stats = engine_->stats();
	updateHealth(stats.master);
	if (autoSendTaken_ > 0) {
		autoSendComes_ = stats.autoSendHz;
		emit autoSendTextChanged();
		emit statsChanged(); /* shownHz */
	}
	const double hz = polling_ ? stats.pollHz : 0.0;
	if (hz == pollHz_) return;
	pollHz_ = hz;
	if (intervalMs_ == 0) updatePlotLimit(); /* as fast as possible: the measured rate sets the limit */
	emit statsChanged();
}

/* the desktop's status bar in one line (MainWindow::refreshStatus), and whether the link is in trouble: a timeout, an
 * error answer or a bad frame in the last QUIET_MS (counted from the rises seen at each look) */
void PhoneSession::updateHealth(const evre::Master::Stats &link) {
	if (!healthClock_.isValid()) healthClock_.start();
	const qint64 now = healthClock_.elapsed();
	if (countsSeen_) {
		Trouble rise;
		rise.at = now;
		rise.timeouts = link.timeouts > lastCounts_.timeouts ? link.timeouts - lastCounts_.timeouts : 0;
		rise.errors = link.errors > lastCounts_.errors ? link.errors - lastCounts_.errors : 0;
		rise.badFrames = link.badFrames > lastCounts_.badFrames ? link.badFrames - lastCounts_.badFrames : 0;
		if (rise.timeouts + rise.errors + rise.badFrames > 0) troubles_ << rise;
	}
	if (link.rx != rxSeen_ || !connected_) rxAt_ = now;
	rxSeen_ = link.rx;
	const bool silent = connected_ && polling_ && now - rxAt_ >= SILENT_MS;
	if (silent != silent_) {
		silent_ = silent;
		/* a quiet link is no time passing on the chart: it stands on the last values, as when the link is lost */
		if (chart_ && silent) chart_->stopClock();
		else if (chart_ && connected_) chart_->runClock();
		emit linkChanged();
	}
	lastCounts_.timeouts = link.timeouts;
	lastCounts_.errors = link.errors;
	lastCounts_.badFrames = link.badFrames;
	countsSeen_ = true;
	while (!troubles_.isEmpty() && troubles_.first().at <= now - QUIET_MS) troubles_.removeFirst();
	Trouble sum;
	for (const Trouble &rise : std::as_const(troubles_)) {
		sum.timeouts += rise.timeouts;
		sum.errors += rise.errors;
		sum.badFrames += rise.badFrames;
	}
	QStringList parts;
	if (sum.timeouts > 0) parts << tr("Timeouts +%1").arg(sum.timeouts);
	if (sum.errors > 0) parts << tr("Errors +%1").arg(sum.errors);
	if (sum.badFrames > 0) parts << tr("Bad frames +%1").arg(sum.badFrames);
	const QString trouble = parts.isEmpty() ? QString()
			: tr("The link is struggling: %1 in the last %2 s").arg(parts.join(QStringLiteral(" · "))).arg(QUIET_MS / 1000);
	const QString text = tr("Latency %1 ms · TX %2 · RX %3 · Timeouts %4 · Errors %5 · Bad frames %6")
			.arg(link.avgLatencyMs, 0, 'f', 1).arg(link.tx).arg(link.rx).arg(link.timeouts).arg(link.errors)
			.arg(link.badFrames);
	if (text == healthText_ && trouble == troubleText_) return;
	healthText_ = text;
	troubleText_ = trouble;
	emit healthChanged();
}

/* a new link: its counters' rises from now on; none while not connected */
void PhoneSession::clearHealth() {
	countsSeen_ = false;
	troubles_.clear();
	if (healthText_.isEmpty() && troubleText_.isEmpty()) return;
	healthText_.clear();
	troubleText_.clear();
	emit healthChanged();
}

void PhoneSession::addLog(LogModel::Level level, const QString &text) {
	log_->add(level, text);
	emit message(int(level), text);
}

/* ---------------------------------------------------------------- recording */

namespace {
QString ownDataFolder; /* setDataFolder's */
}

void PhoneSession::setDataFolder(const QString &folder) { ownDataFolder = folder; }

QString PhoneSession::ownFolder() {
	return ownDataFolder.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : ownDataFolder;
}

QString PhoneSession::recordingsFolder() {
	if (!ownDataFolder.isEmpty()) return ownDataFolder + QStringLiteral("/recordings");
	QString base;
#ifdef Q_OS_ANDROID
	const QJniObject context = QNativeInterface::QAndroidApplication::context();
	const QJniObject dir = context.callObjectMethod("getExternalFilesDir", "(Ljava/lang/String;)Ljava/io/File;",
			static_cast<jstring>(nullptr));
	if (dir.isValid()) base = dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;").toString();
#endif
	if (base.isEmpty()) base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
	return base + QStringLiteral("/recordings");
}

/* MainWindow::startRecord: every register ticked Log that a poll reads, into a new file named by the time */
void PhoneSession::startRecord() {
	if (recording_) return;
	const QString folder = recordingsFolder();
	QDir().mkpath(folder);
	const QString name = folder + QStringLiteral("/evre_")
			+ QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
	/* one there already (two in a second, a clock set back) is not written over */
	QString file = name + QStringLiteral(".csv");
	for (int i = 2; QFileInfo::exists(file); ++i) file = name + QStringLiteral("_%1.csv").arg(i);
	QVector<RegKey> columns;
	for (const RegisterModel::Row &row : model_->rows()) {
		if (!row.log || row.unavailable || !isPollable(row.def)) continue;
		columns << regKey(row.def);
	}
	recordFile_ = file;
	engine_->post([engine = engine_, file, columns] { engine->startRecord(file, columns); });
}

void PhoneSession::stopRecord() {
	engine_->post([engine = engine_] { engine->stopRecord(); });
}

bool PhoneSession::canShare() const { return systemBridge() != nullptr; }

void PhoneSession::shareRecording(const QString &path) {
	SystemBridge *bridge = systemBridge();
	if (bridge && bridge->shareFile(path, QStringLiteral("text/csv"))) return;
	emit notice(tr("Not shared: %1 is not there any more").arg(QFileInfo(path).fileName()));
	recordings_->refresh();
}

void PhoneSession::openRecording(const QString &path) {
	QStringList names;
	for (const RegisterModel::Row &row : model_->rows())
		if (row.plot) names << row.def.name;
	viewer_->open(path, names);
}

void PhoneSession::onRecordStarted(bool ok, const QString &err) {
	if (!ok) {
		addLog(LogModel::Error, tr("CSV recording not started: %1").arg(err));
		setRecordText([err] { return tr("Not recording: %1").arg(err); });
		emit recordingChanged();
		emit notice(recordText_);
		return;
	}
	recording_ = true;
	recordClock_.start();
	updateRecordTime();
	recordTimer_.start();
	addLog(LogModel::Info, tr("CSV recording started: %1").arg(QDir::toNativeSeparators(recordFile_)));
	setRecordText([name = QFileInfo(recordFile_).fileName()] { return tr("Recording to %1").arg(name); });
	recordings_->setRunning(recordFile_);
	emit recordingChanged();
}

void PhoneSession::onRecordStopped(const QString &file, quint64 rows) {
	recording_ = false;
	const QString length = RecordingList::lengthText(double(recordClock_.elapsed()) / 1000);
	recordings_->setRunning(QString());
	recordTimer_.stop();
	updateRecordTime();
	const QString name = QFileInfo(file).fileName();
	const bool whole = recordFailure_.isEmpty();
	if (const QString why = std::exchange(recordFailure_, QString()); !why.isEmpty()) { /* its rows may not all be in it */
		setRecordText([name, why] { return tr("Recording ended: %1 takes no more: %2").arg(name, why); });
		addLog(LogModel::Error, recordText_);
	} else {
		setRecordText([name, rows] { return tr("Saved %1 · rows: %2").arg(name).arg(rows); });
		addLog(LogModel::Info, tr("CSV recording stopped: %1 rows in %2").arg(rows).arg(QDir::toNativeSeparators(file)));
	}
	emit recordingChanged();
	/* the header's Record has no line of its own for it: said at the window's foot, with Share */
	if (whole) emit recordingSaved(file, name, length);
	else emit notice(recordText_);
}

void PhoneSession::setRecordText(const Words &words) {
	recordWords_ = words;
	recordText_ = say(words);
}

void PhoneSession::updateRecordTime() {
	QString text;
	if (recording_) {
		const qint64 s = recordClock_.elapsed() / 1000;
		const QLatin1Char zero('0');
		text = s < 3600 ? QStringLiteral("%1:%2").arg(s / 60, 2, 10, zero).arg(s % 60, 2, 10, zero)
				: QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, zero).arg(s % 60, 2, 10, zero);
	}
	if (text == recordTime_) return;
	recordTime_ = text;
	emit recordTimeChanged();
}

/* ------------------------------------------------------------ the registers */

void PhoneSession::attachWindow(QQuickWindow *window) {
	if (window_) disconnect(window_, nullptr, this, nullptr);
	window_ = window;
	/* on the window's thread, before each frame's scene is synced: the values the frame will show */
	if (window_) connect(window_, &QQuickWindow::afterAnimating, this, &PhoneSession::sync);
}

/* MainWindow::sync: the values, only the rows that moved since the last copy, and only at their pace (a number that
 * changes at every frame cannot be read); the chart's samples and fast blocks at every frame. The Monitor's frames
 * come with its screen. */
void PhoneSession::sync() {
	sinceSync_.restart();
	if (!connected_) return;
	syncChart();
	int dropped = 0;
	const QStringList frames = engine_->takeFrames(dropped);
	frames_->add(frames, dropped);
	if (!valuePacer_.due(valueClock_.elapsed())) return;
	const qint64 copiedAt = std::exchange(copiedAtMs_, valueClock_.elapsed());
	list_->beginSamples(copiedAtMs_ - copiedAt);
	QVector<RegValue> values;
	quint64 generation = 0;
	qint64 nowMs = 0;
	engine_->table().snapshot(values, generation, nowMs);
	if (generation != mapGeneration_ || values.size() != model_->rows().size()) return;
	if (copiedVersions_.size() != values.size()) copiedVersions_.fill(quint64(-1), values.size());
	for (int row = 0; row < values.size(); row++) {
		const RegValue &value = values[row];
		if (copiedVersions_[row] == value.version) continue;
		copiedVersions_[row] = value.version;
		/* emptied for a new link, not read on it yet: the last value stays (greyed) until then */
		if (!value.valid && value.error.isEmpty() && !value.unavailable) continue;
		logLoginRequired(value.error);
		model_->applyValue(row, value.raw, value.valid, value.error, value.unavailable,
				value.valid ? nowMs - value.updatedMs : 0);
		const auto due = readBackFrom_.constFind(row);
		if (due != readBackFrom_.constEnd() && value.valid && value.updatedMs >= *due) {
			readBackFrom_.erase(due);
			emit readBack(row, model_->data(model_->index(row, RegisterModel::ColValue), Qt::DisplayRole).toString());
		}
		/* the row's and the sheet's small lines: what was read, when */
		const RegDef &def = model_->rows()[row].def;
		if (value.valid && def.canPlot() && value.raw.size() == def.size)
			list_->sample(row, value.updatedMs, decodeNumber(def, value.raw));
	}
	list_->endSamples();
}

/* MainWindow::logReadStateChange's word for a device with EVRe Guard and no session: it refuses every register with 13,
 * told of once a connection, with the way out; the app does not log in again by itself */
void PhoneSession::logLoginRequired(const QString &error) {
	if (loginRequiredLogged_ || error != evre::errorName(LOGIN_REQUIRED_CODE)) return;
	loginRequiredLogged_ = true;
	addLog(LogModel::Error, tr("login required: the device takes no request without a session. Give its token in the "
							   "Connect drawer and connect again"));
}

uint8_t PhoneSession::slaveOf(const RegDef &def) const { return requestSlave(def.slave, uint8_t(map_.slave)); }

/* An enum's raw number as write() takes it: a plain number is the value as shown, so the scale and the offset are put on
 * it (raw 3 at a scale of 0.1 is 0.3; written as "3" it went out as 30). Where a name of the register reads like that
 * number (a gain of "1", "2", "4"), the raw bits in hex, which no name takes */
static QString rawAsTyped(const RegDef &def, qint64 raw) {
	const QString shown = QString::number(double(raw) * def.scale + def.offset, 'g', 12);
	const auto same = [&shown](const QString &name) { return name.compare(shown, Qt::CaseInsensitive) == 0; };
	const bool named = std::any_of(def.enumValues.cbegin(), def.enumValues.cend(), same)
			|| std::any_of(def.special.cbegin(), def.special.cend(), [&](const SpecialValue &special) { return same(special.name); });
	return named && raw >= 0 ? QStringLiteral("0x") + QString::number(raw, 16) : shown;
}

/* an enum's as its choices() have it, so the list finds the one chosen now */
QString PhoneSession::editText(int row) const {
	if (row < 0 || row >= model_->rows().size()) return QString();
	const RegisterModel::Row &now = model_->rows()[row];
	if (!now.def.enumValues.isEmpty() && now.def.type != RegType::F32 && now.valid && now.raw.size() >= now.def.size)
		return rawAsTyped(now.def, decodeRaw(now.def, now.raw));
	return model_->data(model_->index(row, RegisterModel::ColValue), Qt::EditRole).toString();
}

QVariantList PhoneSession::choices(int row) const {
	QVariantList list;
	if (row < 0 || row >= model_->rows().size()) return list;
	const RegDef &def = model_->rows()[row].def;
	for (auto it = def.enumValues.constBegin(); it != def.enumValues.constEnd(); ++it)
		list << QVariantMap{ { QStringLiteral("text"), QStringLiteral("%1 (%2)").arg(it.value()).arg(it.key()) },
			{ QStringLiteral("value"), rawAsTyped(def, it.key()) } };
	return list;
}

QString PhoneSession::limitsText(int row) const {
	if (row < 0 || row >= model_->rows().size()) return QString();
	const RegDef &def = model_->rows()[row].def;
	const QString unit = def.unit.isEmpty() ? QString() : QStringLiteral(" ") + def.unit;
	auto number = [&](double limit) { return formatNumber(def, limit) + unit; };
	if (def.hasMin() && def.hasMax()) return tr("from %1 to %2").arg(formatNumber(def, def.min), number(def.max));
	if (def.hasMin()) return tr("at least %1").arg(number(def.min));
	if (def.hasMax()) return tr("at most %1").arg(number(def.max));
	return QString();
}

/* a text register's bytes as typed */
QString PhoneSession::typedNumber(const RegDef &def, const QString &text) { return def.isNumeric() ? plainNumber(text) : text; }

/* a number as a phone's keypad may type it, as the engine reads it: Arabic-Indic and Eastern Arabic digits as 0-9, their
 * decimal separator and a decimal comma (a comma locale's keypad) as a point; hex and binary (0x, 0b) as typed */
QString PhoneSession::plainNumber(const QString &text) {
	QString out = text;
	for (QChar &c : out) {
		const ushort u = c.unicode();
		if (u >= 0x0660 && u <= 0x0669) c = QChar(u'0' + (u - 0x0660));
		else if (u >= 0x06F0 && u <= 0x06F9) c = QChar(u'0' + (u - 0x06F0));
		else if (u == 0x066B) c = QLatin1Char('.');
	}
	const QString plain = out.trimmed().toLower();
	if (!plain.startsWith(QLatin1String("0x")) && !plain.startsWith(QLatin1String("0b")) && out.count(QLatin1Char(',')) == 1
			&& !out.contains(QLatin1Char('.')))
		out.replace(QLatin1Char(','), QLatin1Char('.'));
	return out;
}

/* MainWindow::onWriteRequested's questions, in words for the sheet: past the map's min or max (a special value is
 * always allowed, and any value of a register the device clamps), outside a closed set, a reserved bit set, then a
 * danger register */
QString PhoneSession::writeQuestion(int row, const QString &typed) const {
	if (row < 0 || row >= model_->rows().size()) return QString();
	const RegDef &def = model_->rows()[row].def;
	const QString text = typedNumber(def, typed);
	QByteArray bytes;
	QString err;
	if (!encodeValue(def, text, bytes, err)) return QString(); /* write() says why */
	QStringList asked;
	const QString outside = writeProblem(def, bytes);
	if (!outside.isEmpty())
		asked << tr("%1 = %2 is %3 the map gives it. The map may be stricter than the device, or the device may not take "
					"it.").arg(def.name, text.trimmed(), outside);
	if (def.danger) asked << tr("%1 moves, powers or changes something on the device.").arg(def.name);
	if (asked.isEmpty()) return QString();
	return asked.join(QLatin1Char(' ')) + QLatin1Char(' ') + tr("Write it anyway?");
}

/* MainWindow::onWriteRequested: the text into the register's bytes, written; the engine reads it back */
void PhoneSession::write(int row, const QString &typed) {
	if (row < 0 || row >= model_->rows().size()) return;
	const RegDef def = model_->rows()[row].def;
	const QString text = typedNumber(def, typed);
	if (!model_->writesEnabled()) {
		emit writeAnswered(row, false, tr("Writes are off: turn on Allow writes in Settings"));
		return;
	}
	if (!connected_) {
		emit writeAnswered(row, false, tr("Not connected: connect first"));
		return;
	}
	QByteArray bytes;
	QString err;
	if (!encodeValue(def, text, bytes, err)) {
		const QString line = tr("%1: %2 not written: %3").arg(def.name, text, err);
		addLog(LogModel::Error, line);
		emit writeAnswered(row, false, line);
		return;
	}
	const quint64 id = nextRequest_++;
	writes_.insert(id, { row, def.name, tr("%1 = %2 (%3 at %4)").arg(def.name, text.trimmed(), evre::hex(bytes), addrText(def.addr)) });
	const uint8_t slave = slaveOf(def);
	const uint16_t addr = def.addr;
	engine_->post([engine = engine_, id, slave, addr, bytes] { engine->write(id, slave, addr, bytes, true); });
}

void PhoneSession::onWriteDone(quint64 id, bool ok, const QString &err) {
	const auto it = writes_.constFind(id);
	if (it == writes_.constEnd()) return;
	const PendingWrite done = *it;
	writes_.erase(it);
	if (ok) {
		addLog(LogModel::Info, tr("written: %1").arg(done.what));
		/* the engine reads it back after the acknowledge: from the table's time now on */
		QVector<RegValue> values;
		quint64 generation = 0;
		qint64 nowMs = 0;
		engine_->table().snapshot(values, generation, nowMs);
		readBackFrom_.insert(done.row, nowMs);
		buzz();
		emit writeAnswered(done.row, true, tr("%1 written").arg(done.name));
	} else {
		const QString line = tr("write refused: %1: %2").arg(done.what, err);
		addLog(LogModel::Error, line);
		emit writeAnswered(done.row, false, line);
	}
}

bool PhoneSession::setPlot(int row, bool on) {
	if (row < 0 || row >= model_->rows().size()) return false;
	return model_->setPlot(row, on);
}

/* ------------------------------------------------------------------ the Monitor */

void PhoneSession::setMonitorShown(bool shown) {
	if (shown == monitorShown_) return;
	monitorShown_ = shown;
	pushMonitor();
	emit monitorChanged();
}

/* MonitorTab's Log frames: the engine writes the frames while the screen shows them and they are not paused */
void PhoneSession::pushMonitor() {
	const bool on = monitorShown_ && !frames_->paused();
	if (on == monitoring_) return;
	monitoring_ = on;
	engine_->post([engine = engine_, on] { engine->setMonitor(on); });
	emit monitorChanged();
}

/* ------------------------------------------------------------------ the chart */

void PhoneSession::setChart(ChartItem *chart) {
	if (chart == chart_) return;
	if (chart_) {
		chart_->removeAll();
		disconnect(chart_, &ChartItem::windowSecondsChanged, this, nullptr);
	}
	chart_ = chart;
	if (chart_) {
		/* the samples' time base, as MainWindow gives ChartTab the engine's clock */
		chart_->setClock([engine = engine_] { return engine->now(); });
		chart_->setGapSeconds(lineGapSeconds());
		chart_->setWindowSeconds(QSettings().value(KEY_CHART_WINDOW, chart_->windowSeconds()).toDouble());
		connect(chart_, &ChartItem::windowSecondsChanged, this, [this] {
			chartWindow_ = chart_->windowSeconds();
			windowTimer_.start();
		});
		showLines();
		showMath();
	}
	emit chartChanged();
	emit fastChanged();
}

void PhoneSession::saveChartWindow() {
	windowTimer_.stop();
	QSettings().setValue(KEY_CHART_WINDOW, chartWindow_);
}

/* every line of chartLines_ that the chart does not have yet, in their order and colours */
void PhoneSession::showLines() {
	if (!chart_) return;
	for (const ChartLine &line : std::as_const(chartLines_)) {
		if (chart_->hasLine(line.id)) continue;
		if (line.id >= FAST_LINE) {
			const int stream = (line.id - FAST_LINE) / 256, channel = (line.id - FAST_LINE) % 256;
			const StreamDef &def = map_.streams[stream];
			chart_->addThemedLine(line.id, line.colour, def.name + QLatin1Char('.') + def.channels[channel].name,
					def.channels[channel].unit, stores_[stream], channel);
			continue;
		}
		for (const RegisterModel::Row &row : model_->rows())
			if (row.plot && int(regKey(row.def)) == line.id) {
				chart_->addThemedLine(line.id, line.colour, row.def.name, row.def.unit);
				break;
			}
	}
}

/* the map's lines as they were left; one the map no longer has, or past the limit of lines now, is left out. The
 * streams stay off in the device: a start alone switches nothing on */
void PhoneSession::readPlotted() {
	const QStringList kept = QSettings().value(mapKey(KEY_PLOTTED, map_.device)).toStringList();
	int next = 0;
	for (const QString &entry : kept) {
		const qsizetype at = entry.lastIndexOf(QLatin1Char(':'));
		const QString name = entry.left(at);
		const int colour = std::max(0, entry.mid(at + 1).toInt());
		if (at <= 0 || chartLines_.size() >= RegisterModel::MAX_PLOTTED) continue;
		bool found = false;
		for (int row = 0; row < model_->rows().size() && !found; ++row) {
			const RegKey key = regKey(model_->rows()[row].def);
			if (QString::number(key) != name || model_->rows()[row].plot) continue;
			found = true;
			chartLines_ << ChartLine{ int(key), colour }; /* its colour, before the model says it is plotted */
			if (!model_->setPlot(row, true)) chartLines_.removeLast();
		}
		for (int i = 0; i < map_.streams.size() && !found; ++i)
			for (int c = 0; c < map_.streams[i].channels.size() && !found; ++c) {
				if (map_.streams[i].name + QLatin1Char('.') + map_.streams[i].channels[c].name != name) continue;
				found = true;
				chartLines_ << ChartLine{ fastLineId(i, c), colour };
			}
		if (found) next = std::max(next, colour + 1);
	}
	if (next > 0) nextColour_ = next;
	showLines();
	updatePlotLimit();
	emit fastChanged();
}

void PhoneSession::savePlotted() const {
	if (restoring_) return;
	QStringList list;
	for (const ChartLine &line : chartLines_) {
		QString name = QString::number(line.id);
		if (line.id >= FAST_LINE) {
			const StreamDef &def = map_.streams[(line.id - FAST_LINE) / 256];
			name = def.name + QLatin1Char('.') + def.channels[(line.id - FAST_LINE) % 256].name;
		}
		list << name + QLatin1Char(':') + QString::number(line.colour);
	}
	QSettings settings;
	if (list.isEmpty()) settings.remove(mapKey(KEY_PLOTTED, map_.device));
	else settings.setValue(mapKey(KEY_PLOTTED, map_.device), list);
}

/* MainWindow::onPlotChanged and ChartTab::plotRegister: the register's line on or off, keyed by regKey */
void PhoneSession::onPlotChanged(int row, bool on) {
	if (row >= 0 && row < model_->rows().size()) {
		const int id = int(regKey(model_->rows()[row].def));
		const auto at = std::find_if(chartLines_.begin(), chartLines_.end(), [id](const ChartLine &line) { return line.id == id; });
		int colour = -1;
		if (!on) {
			if (at != chartLines_.end()) chartLines_.erase(at);
			if (chart_) chart_->removeLine(id);
		} else {
			colour = at != chartLines_.end() ? at->colour : nextColour_++; /* a line that comes back has its own */
			if (at == chartLines_.end()) chartLines_ << ChartLine{ id, colour };
			showLines();
		}
		list_->setSeries(row, colour); /* the row in its line's colour */
		plotList_->setSeries(row, colour);
		savePlotted();
	}
	pushPlotted();
}

/* MainWindow::pushPlotted: the engine keeps the samples of these registers for takeSamples */
void PhoneSession::pushPlotted() {
	QVector<RegKey> keys;
	for (const RegisterModel::Row &row : model_->rows())
		if (row.plot) keys << regKey(row.def);
	for (const RegKey key : math_->lines().registersRead()) /* a formula's, on the chart or not */
		if (!keys.contains(key)) keys << key;
	engine_->post([engine = engine_, keys] { engine->setPlotted(keys); });
}

/* The math lines on the chart anew (their ids are their places in the list): each with its past where the registers it reads
 * are on the chart, so a line just made does not begin empty */
void PhoneSession::showMath() {
	pushPlotted();
	if (!chart_) return;
	/* what a formula has drawn so far is kept: the registers it reads may be on no line */
	QHash<QString, std::pair<QVector<double>, QVector<double>>> drawn;
	for (auto it = mathShown_.cbegin(); it != mathShown_.cend(); ++it) {
		if (const ChartData::Series *series = chart_->series(it.key())) drawn[it.value()] = { series->times, series->values };
		chart_->removeLine(it.key());
	}
	mathShown_.clear();
	const QVector<MathLine> &lines = math_->lines().lines();
	for (int i = 0; i < lines.size() && i < MathLines::MAX_DRAWN; ++i) {
		if (!lines[i].active()) continue;
		const int id = MathLines::chartKey(i);
		mathShown_[id] = lines[i].formula;
		chart_->addThemedLine(id, MathBook::series(i), QStringLiteral("ƒ ") + lines[i].name, lines[i].unit);
		if (const auto had = drawn.constFind(lines[i].formula); had != drawn.constEnd()) chart_->appendSamples(id, had->first, had->second);
	}
	MathLines::Samples past;
	for (const RegKey key : math_->lines().registersRead())
		if (const ChartData::Series *series = chart_->series(int(key))) {
			QVector<QPointF> &points = past[key];
			points.reserve(series->times.size());
			for (qsizetype i = 0; i < series->times.size(); ++i) points << QPointF(series->times[i], series->values[i]);
		}
	appendMath(past); /* older than what a line has already is left out */
	updatePlotLimit();
}

void PhoneSession::appendMath(const MathLines::Samples &samples) {
	if (!chart_ || math_->lines().isEmpty()) return;
	QHash<int, std::pair<QVector<double>, QVector<double>>> made;
	math_->lines().evaluate(samples, [&made](int key, double time, double value) {
		made[key].first << time;
		made[key].second << value;
	});
	for (auto it = made.cbegin(); it != made.cend(); ++it) chart_->appendSamples(it.key(), it->first, it->second);
}

/* a store per stream of the map, empty (ChartView::setFastStream) */
void PhoneSession::resetStreams() {
	stores_.clear();
	streamOn_.fill(false, map_.streams.size());
	for (const StreamDef &def : std::as_const(map_.streams)) stores_ << std::make_shared<fast::Store>(def);
	emit fastChanged();
}

QVariantList PhoneSession::fastChannels() const {
	QVariantList list;
	for (int i = 0; i < map_.streams.size(); ++i)
		for (int c = 0; c < map_.streams[i].channels.size(); ++c) {
			const StreamChannel &channel = map_.streams[i].channels[c];
			list << QVariantMap{ { QStringLiteral("stream"), i }, { QStringLiteral("channel"), c },
				{ QStringLiteral("name"), map_.streams[i].name + QLatin1Char('.') + channel.name },
				{ QStringLiteral("unit"), channel.unit },
				{ QStringLiteral("colour"), chart_ ? chart_->lineColour(fastLineId(i, c)) : QColor() },
				{ QStringLiteral("plotted"), streamOn_.value(i) && chart_ && chart_->hasLine(fastLineId(i, c)) } };
		}
	return list;
}

bool PhoneSession::streamPlotted(int stream) const {
	return std::any_of(chartLines_.cbegin(), chartLines_.cend(),
			[stream](const ChartLine &line) { return line.id >= FAST_LINE && (line.id - FAST_LINE) / 256 == stream; });
}

QString PhoneSession::fastOff() const {
	QStringList names;
	for (int i = 0; i < map_.streams.size(); ++i)
		if (!streamOn_.value(i) && streamPlotted(i)) names << map_.streams[i].name;
	return names.join(QStringLiteral(", "));
}

void PhoneSession::turnFastOn() {
	for (int i = 0; i < map_.streams.size(); ++i)
		if (!streamOn_.value(i) && streamPlotted(i)) setStream(i, true);
	emit fastChanged();
}

void PhoneSession::setStream(int stream, bool on) {
	streamOn_[stream] = on;
	engine_->post([engine = engine_, stream, on] { engine->setFastStream(stream, on); });
}

/* ChartTab::plotFastChannel and the sidebar's stream button in one: the first channel of a stream on the chart switches
 * the stream on (one that came back at the start too, when it is asked for again), the last one off switches it off (its
 * records kept, as the desktop keeps a stream's store) */
bool PhoneSession::setFastPlot(int stream, int channel, bool on) {
	if (!chart_ || stream < 0 || stream >= map_.streams.size() || stream >= stores_.size() || channel < 0
			|| channel >= map_.streams[stream].channels.size())
		return false;
	const int id = fastLineId(stream, channel);
	if (on == chart_->hasLine(id)) {
		if (on && !streamOn_[stream]) {
			setStream(stream, true);
			emit fastChanged();
		}
		return true;
	}
	if (on) {
		if (chart_->lineCount() >= RegisterModel::MAX_PLOTTED) {
			emit notice(tr("At most %1 lines on the chart, registers and fast lines together: take one off first")
					.arg(RegisterModel::MAX_PLOTTED));
			return false;
		}
		chartLines_ << ChartLine{ id, nextColour_++ };
		showLines();
		if (!streamOn_[stream]) setStream(stream, true);
	} else {
		chartLines_.removeIf([id](const ChartLine &line) { return line.id == id; });
		chart_->removeLine(id);
		if (!streamPlotted(stream)) setStream(stream, false);
	}
	savePlotted();
	updatePlotLimit();
	emit fastChanged();
	return true;
}

void PhoneSession::unplotLine(int id) {
	if (const int line = mathIndex(id); line >= 0) {
		math_->setOn(line, false); /* it stays in the list of math lines */
		return;
	}
	if (id >= FAST_LINE) {
		setFastPlot((id - FAST_LINE) / 256, (id - FAST_LINE) % 256, false);
		return;
	}
	for (int row = 0; row < model_->rows().size(); ++row)
		if (int(regKey(model_->rows()[row].def)) == id) model_->setPlot(row, false);
}

/* each poll's samples of the plotted registers (MainWindow::sync, ChartTab::frame), and the streams' blocks into their
 * stores (ChartView::appendFast and markFast), then what is older than the chart's memory goes (trimFast without the
 * RAM's share: a phone's chart keeps 5 min) */
void PhoneSession::syncChart() {
	const QHash<RegKey, QVector<QPointF>> samples = engine_->takeSamples();
	const QVector<IoEngine::FastBlock> blocks = engine_->takeFastBlocks();
	if (!chart_) return;
	QVector<double> times, values;
	for (auto it = samples.constBegin(); it != samples.constEnd(); ++it) {
		times.resize(it->size());
		values.resize(it->size());
		for (qsizetype i = 0; i < it->size(); ++i) {
			times[i] = it->at(i).x();
			values[i] = it->at(i).y();
		}
		chart_->appendSamples(int(it.key()), times, values);
	}
	appendMath(samples);
	QVector<bool> fed(stores_.size(), false);
	for (const IoEngine::FastBlock &block : blocks) {
		if (block.stream < 0 || block.stream >= stores_.size() || block.count <= 0) continue;
		fast::Store &store = *stores_[block.stream];
		if (block.records.size() < qsizetype(block.count) * store.recordSize()) continue;
		store.append(block.first, block.count, block.records.constData(), block.newStart, block.lost);
		if (block.marked) store.mark(block.markRecord, block.markTime, block.markPeriod);
		fed[block.stream] = true;
	}
	for (int i = 0; i < stores_.size(); ++i) {
		if (!fed[i]) continue;
		fast::Store &store = *stores_[i];
		if (store.size() > 0 && store.hasTime()) {
			const double newest = store.timeAt(store.size() - 1), memory = chart_->memorySeconds();
			if (newest - store.timeAt(0) > memory * 1.05 + 0.5) store.dropFront(store.lowerBound(newest - memory));
		}
		chart_->storeChanged();
	}
}
