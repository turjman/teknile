/* SPDX-License-Identifier: Apache-2.0 */
/* The Registers tab: see registers_tab.h. */
#include "ui/registers_tab.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <algorithm>
#include <functional>
#include <initializer_list>

#include "model/map_document.h"
#include "model/register_model.h"
#include "ui/elided_combo.h"
#include "ui/quick_write_panel.h"
#include "ui/theme.h"
#include "ui/ui_helpers.h"
#include "ui/value_delegate.h"

namespace {

const QString GLOW_KEY = QStringLiteral("registers/glow"); /* the Glow box: a changed value glows (and the Dump's bytes) */

/* the Decoded column: a selected row keeps its grey (a stale value), as the Value cell does */
class DecodedCells : public QStyledItemDelegate {
public:
	using QStyledItemDelegate::QStyledItemDelegate;

protected:
	void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override {
		QStyledItemDelegate::initStyleOption(option, index);
		ValueDelegate::keepColourWhenSelected(option, index);
	}
};

} // namespace

RegistersTab::RegistersTab(RegisterModel *model, MapDocument *doc, QWidget *parent)
	: QWidget(parent), model_(model), doc_(doc) {
	filter_ = new RegisterFilter(this);
	filter_->setSourceModel(model_);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 12, 0, 0);
	layout->setSpacing(10);
	layout->addLayout(buildToolbar());
	onResized(this, [this] { fitGroupButton(); });
	layout->addWidget(buildTable(), 1);
	layout->addWidget(buildDetail());
	quickWrite_ = new QuickWritePanel(model_);
	layout->addWidget(quickWrite_);

	connectModel();
	updateDetail();
}

void RegistersTab::changeEvent(QEvent *event) {
	QWidget::changeEvent(event);
	if (Theme::switched(event, drawnDark_)) setHighlighted(allowWrites_, allowWrites_->isChecked(), Theme::colors().warn);
}

void RegistersTab::setConnected(bool connected) {
	connected_ = connected;
	model_->setLinkUp(connected); /* no editor in the table without a link, as the panel's controls */
	quickWrite_->setConnected(connected);
}

void RegistersTab::setListening(bool on) {
	if (on) allowWrites_->setChecked(false);
	allowWrites_->setEnabled(!on);
	allowWrites_->setToolTip(on ? listeningText() : allowWritesHelp_);
	quickWrite_->setConnected(connected_); /* the panel reads the model again */
}

void RegistersTab::setDevice(int slave) { filter_->setDevice(slave); }

void RegistersTab::setDevices(const QVector<PickerDevice> &devices, int shown) {
	device_->setVisible(!devices.isEmpty());
	QTimer::singleShot(0, this, [this] { fitGroupButton(); }); /* beside the picker, or without it */
	if (devices.isEmpty()) return;
	const QVector<PickerDevice> rows = QVector<PickerDevice> { { tr("All devices"), -1, QColor(),
			tr("Every device's registers") } } + devices;
	fillDevicePicker(device_, rows, shown);
}

void RegistersTab::setBroadcastRule(std::function<QString(const RegDef &)> rule) {
	quickWrite_->setBroadcastRule(std::move(rule));
}

void RegistersTab::setShown(bool shown) {
	shown_ = shown;
	/* values grew wider while another tab was shown (the columns are fitted only while this one is):
	 * the room now, before the first paint, not half a second later as a visible stretch */
	if (shown) fitColumns(false);
}

void RegistersTab::refreshStatus() {
	if (!shown_) return;
	fitColumns(false); /* values grew wider: make room */
	if (!model_->rows().isEmpty()) table_->viewport()->update(); /* let a value that changed stop glowing */
}

bool RegistersTab::selectRow(int row) {
	if (row < 0 || row >= model_->rows().size()) return false;
	const QModelIndex index = filter_->mapFromSource(model_->index(row, RegisterModel::ColName));
	if (!index.isValid()) return false;
	table_->setCurrentIndex(index);
	table_->scrollTo(index);
	return true;
}

void RegistersTab::clearSelection() { table_->selectionModel()->clear(); }

bool RegistersTab::editValue(int row) {
	if (!selectRow(row)) return false;
	const QModelIndex value = filter_->mapFromSource(model_->index(row, RegisterModel::ColValue));
	if (!(value.flags() & Qt::ItemIsEditable)) return false;
	table_->setCurrentIndex(value);
	table_->edit(value);
	return true;
}

/* ----------------------------------------------------------------- building */

QHBoxLayout *RegistersTab::buildToolbar() {
	search_ = new QLineEdit;
	search_->setObjectName(QStringLiteral("registersSearch"));
	search_->setMinimumWidth(120); /* enough to type in, whatever the font takes for the rest */
	search_->setPlaceholderText(tr("Search name, address, unit, description…"));
	search_->setClearButtonEnabled(true);
	connect(search_, &QLineEdit::textChanged, filter_, &RegisterFilter::setText);

	device_ = new ElidedComboBox;
	device_->setObjectName(QStringLiteral("registersDevice"));
	device_->setToolTip(tr("The device whose registers the table shows. All devices: every device's, so a search "
			"finds a register on each of them (D1_SPEED, D2_SPEED, …)"));
	device_->hide();
	connect(device_, &QComboBox::activated, this, [this] { emit deviceChosen(device_->currentData().toInt()); });

	groupButton_ = new QPushButton;
	groupButton_->setObjectName(QStringLiteral("groups"));
	groupButton_->setFixedWidth(240);
	groupButton_->setToolTip(tr("The groups shown: tick one or several"));
	groupMenu_ = new QMenu(groupButton_);
	setButtonMenu(groupButton_, groupMenu_);

	plotShownButton_ = new QPushButton(tr("Plot shown"));
	plotShownButton_->setObjectName(QStringLiteral("plotShown"));
	plotShownButton_->setToolTip(
			tr("Chart every numeric register the table shows now (after the search and the groups).\n"
			   "Right-click the table to remove them again."));
	connect(plotShownButton_, &QPushButton::clicked, this,
			[this] { plotShown(plotShownButton_->property("plot").toBool()); });
	/* its label follows what is shown and plotted */
	for (auto signal : { &QAbstractItemModel::rowsInserted, &QAbstractItemModel::rowsRemoved })
		connect(filter_, signal, this, &RegistersTab::updatePlotButton);
	connect(filter_, &QAbstractItemModel::modelReset, this, &RegistersTab::updatePlotButton);
	connect(filter_, &QAbstractItemModel::layoutChanged, this, &RegistersTab::updatePlotButton);
	connect(model_, &RegisterModel::plotChanged, this, &RegistersTab::updatePlotButton);

	allowWrites_ = new QCheckBox(tr("Allow writes"));
	setHighlighted(allowWrites_, false, Theme::colors().warn); /* its bold width from the start: no jump at the first tick */
	allowWritesHelp_ = tr("Off: values cannot be edited. On: double-click an rw value to write it. ⚠ registers ask first.");
	allowWrites_->setToolTip(allowWritesHelp_);
	connect(allowWrites_, &QCheckBox::toggled, this, [this](bool on) {
		model_->setWritesEnabled(on);
		setHighlighted(allowWrites_, on, Theme::colors().warn);
		emit writesAllowedChanged(on);
	});
	drawnDark_ = Theme::isDark();
	/* the glow of a changed value, here and in the Dump: a view option beside the others of the bar, saved */
	glow_ = new QCheckBox(tr("Glow"));
	glow_->setObjectName(QStringLiteral("registersGlow"));
	glow_->setCursor(Qt::PointingHandCursor);
	glow_->setToolTip(tr("A value that changes after holding still for 2 s glows for 1.5 s, with ▲ or ▼ for the way a "
			"number moved; one that keeps changing stays plain. The Dump's bytes too. Off: nothing glows."));
	glow_->setChecked(QSettings().value(GLOW_KEY, true).toBool());
	model_->setGlowOn(glow_->isChecked());
	connect(glow_, &QCheckBox::toggled, this, [this](bool on) {
		model_->setGlowOn(on);
		QSettings().setValue(GLOW_KEY, on);
	});
	auto *addButton = new QPushButton(tr("+ Register"));
	connect(addButton, &QPushButton::clicked, this, &RegistersTab::addRegister);

	auto *bar = bar_ = new QHBoxLayout;
	bar->addWidget(search_, 1);
	bar->addWidget(device_);
	bar->addWidget(groupButton_);
	bar->addWidget(plotShownButton_);
	bar->addWidget(glow_);
	bar->addSpacing(8);
	bar->addWidget(allowWrites_);
	bar->addWidget(addButton);
	return bar;
}

QTableView *RegistersTab::buildTable() {
	table_ = new QTableView;
	table_->setObjectName(QStringLiteral("registers"));
	table_->setModel(filter_);
	table_->setItemDelegateForColumn(RegisterModel::ColValue, new ValueDelegate(table_));
	table_->setItemDelegateForColumn(RegisterModel::ColUnit, ltrCells(table_)); /* "°C" in Arabic too, not "C°" */
	table_->setItemDelegateForColumn(RegisterModel::ColDecoded, new DecodedCells(table_));
	/* F2 on any cell of a row edits its value (Qt's edit key opens the current cell only, and only Value is editable);
	 * the selection stays, so several rows selected get one value (6.6) */
	table_->installEventFilter(this);
	table_->setAlternatingRowColors(true);
	table_->setSelectionBehavior(QAbstractItemView::SelectRows);
	table_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
	table_->verticalHeader()->hide();
	table_->verticalHeader()->setDefaultSectionSize(30);
	table_->setShowGrid(false);
	table_->setWordWrap(false);
	QHeaderView *header = table_->horizontalHeader();
	header->setHighlightSections(false);
	header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
	header->setSectionResizeMode(QHeaderView::Interactive);
	/* the widths to start from: fitColumns() makes them fit the map's content */
	/* as wide as their titles at least: in Arabic with a wide font the second was cut through a letter */
	const QHeaderView *titles = table_->horizontalHeader();
	table_->setColumnWidth(RegisterModel::ColPlot, std::max(46, titles->sectionSizeHint(RegisterModel::ColPlot)));
	table_->setColumnWidth(RegisterModel::ColLog, std::max(42, titles->sectionSizeHint(RegisterModel::ColLog)));
	table_->setColumnWidth(RegisterModel::ColAddr, 80);
	table_->setColumnWidth(RegisterModel::ColName, 170);
	table_->setColumnWidth(RegisterModel::ColValue, 120);
	table_->setColumnWidth(RegisterModel::ColUnit, 60);
	table_->setColumnWidth(RegisterModel::ColType, 80);
	table_->setColumnWidth(RegisterModel::ColAccess, 64);
	table_->setColumnWidth(RegisterModel::ColGroup, 130);
	/* Decoded as wide as its longest text (a scroll bar if the window is
	 * narrower: nothing is cut off); Group, the last, takes the rest */
	header->setStretchLastSection(true);
	/* Decoded: off by default (most registers have none; the (i) beside a value
	 * and the line under the table show it); right-click to show it */
	table_->setColumnHidden(RegisterModel::ColDecoded,
			!QSettings().value(QStringLiteral("ui/decodedColumn"), false).toBool());
	header->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(header, &QHeaderView::customContextMenuRequested, this, &RegistersTab::showHeaderMenu);
	table_->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
	table_->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(table_, &QTableView::customContextMenuRequested, this, &RegistersTab::showTableMenu);
	/* a click below the rows or Escape: no register selected, the detail line, the panel and the Dump follow */
	clearSelectionOnEmpty(table_);
	keepCurrentInView(table_); /* the quick-write panel opening under the table keeps the row just selected in view */
	return table_;
}

QLabel *RegistersTab::buildDetail() {
	/* the selected register in full: nothing is cut off here */
	detail_ = new QLabel;
	detail_->setObjectName(QStringLiteral("detail"));
	detail_->setWordWrap(true);
	detail_->setTextFormat(Qt::RichText);
	detail_->setTextInteractionFlags(Qt::TextSelectableByMouse);
	detail_->setMinimumHeight(44);
	detail_->setContentsMargins(10, 6, 10, 6);
	return detail_;
}

void RegistersTab::connectModel() {
	/* writes from the table and from the panel leave the same way; an edit of one of several rows selected (F2 keeps
	 * the selection, a double-click does not) is one value for all of them */
	connect(model_, &RegisterModel::writeRequested, this, [this](int row, const QString &text, const QByteArray &base) {
		const BulkTargets targets = bulkTargets();
		if (targets.rows.size() >= 2 && targets.problem.isEmpty() && targets.rows.contains(row))
			requestBulkWrite(targets, text, row, base);
		else
			emit writeRequested(row, text, base);
	});
	connect(quickWrite_, &QuickWritePanel::writeRequested, this, &RegistersTab::writeRequested);
	connect(quickWrite_, &QuickWritePanel::broadcastRequested, this, &RegistersTab::broadcastRequested);
	/* the panel on several selected: the same bulk write as the menu's entry, from the values now */
	connect(quickWrite_, &QuickWritePanel::bulkWriteRequested, this, [this](const QString &text) {
		const BulkTargets targets = bulkTargets();
		if (targets.rows.size() >= 2 && targets.problem.isEmpty()) requestBulkWrite(targets, text, -1, {});
	});
	/* the register selected, under the table */
	connect(table_->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
			[this](const QModelIndex &current) {
				detailRow_ = current.isValid() ? filter_->mapToSource(current).row() : -1;
				updateDetail();
				updatePanel(true);
				emit currentRegisterChanged(detailRow_);
			});
	/* several rows selected: the detail line says how one value goes to all, the panel writes to all of them */
	connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
		updateDetail();
		updatePanel(false);
	});
	connect(model_, &QAbstractItemModel::dataChanged, this, [this](const QModelIndex &first, const QModelIndex &last,
			const QList<int> &roles) {
		if (roles == QList<int> { RegisterModel::GlowRole }) return; /* a glow fading: no value changed */
		if (detailRow_ >= first.row() && detailRow_ <= last.row()) updateDetail();
	});
	connect(model_, &QAbstractItemModel::modelReset, this, [this] {
		detailRow_ = -1;
		updateDetail();
	});
	/* another map, or registers added or removed: its groups, and the columns once the table shows the rows */
	connect(model_, &RegisterModel::structureChanged, this, [this] {
		refreshGroups();
		updatePanel(false); /* several selected whose types changed */
		QTimer::singleShot(0, this, [this] { fitColumns(true); });
	});
}

/* ---------------------------------------------------------------- the menus */

void RegistersTab::showTableMenu(const QPoint &pos) {
	const QModelIndex clicked = table_->indexAt(pos);
	/* a row outside the selection: selected alone first (as a file manager does), so the menu acts on what is lit */
	if (clicked.isValid() && !table_->selectionModel()->isRowSelected(clicked.row(), QModelIndex()))
		table_->selectionModel()->setCurrentIndex(clicked, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
	const int row = clicked.isValid() ? filter_->mapToSource(clicked).row() : -1;
	QMenu menu(this);
	if (row >= 0) addRowActions(menu, row);
	/* what the table shows, and the table itself */
	menu.addAction(tr("Plot all shown (%1)").arg(filter_->rowCount()), this, [this] { plotShown(true); });
	menu.addAction(tr("Remove shown from the chart"), this, [this] { plotShown(false); });
	menu.addAction(tr("Remove all from the chart"), this, &RegistersTab::unplotAllRequested);
	menu.addSeparator();
	menu.addAction(tr("Fit columns"), this, [this] { fitColumns(true); });
	addDecodedColumnAction(menu);
	menu.addSeparator();
	menu.addAction(tr("Log all"), this, [this] { model_->setAllLog(true); });
	menu.addAction(tr("Log none"), this, [this] { model_->setAllLog(false); });
	menu.addAction(tr("Add register…"), this, &RegistersTab::addRegister);
	menu.setToolTipsVisible(true); /* why the bulk write is not offered */
	menu.exec(table_->viewport()->mapToGlobal(pos));
}

/* The register under the mouse, or every row selected: Plot, Read now, Copy value and Remove act on all of them and
 * say how many; Plot a field, Show in dump and Edit definition are about one register, the one under the mouse, and
 * name it when several are selected */
void RegistersTab::addRowActions(QMenu &menu, int row) {
	const RegisterModel::Row &reg = model_->rows()[row];
	const QVector<int> rows = selectedRows();
	const int count = int(rows.size());
	const bool several = count >= 2 && rows.contains(row);
	const QString name = noMnemonic(reg.def.name);
	if (!several) {
		if (reg.def.canPlot()) {
			menu.addAction(reg.plot ? tr("Remove from chart") : tr("Plot"), this,
					[this, row] { model_->setPlot(row, !model_->rows()[row].plot); });
		}
	} else {
		/* those that can be plotted: off the chart when all of them are on it, else on it (those not yet) */
		QVector<int> plottable;
		int plotted = 0;
		for (const int r : rows) {
			if (!model_->rows()[r].def.canPlot()) continue;
			plottable << r;
			plotted += model_->rows()[r].plot ? 1 : 0;
		}
		const int n = int(plottable.size());
		if (n > 0) {
			const bool all = plotted == n;
			QAction *plot = menu.addAction(all ? tr("Remove %n from chart", nullptr, n) : tr("Plot %n registers", nullptr, n),
					this, [this, plottable, all] { plotRows(plottable, !all); });
			plot->setObjectName(QStringLiteral("plotRows"));
		}
	}
	/* a field alone, as a line of its own: a register shown raw only (scaled, its bits are not the value) */
	if (!reg.def.fields.isEmpty() && !reg.def.isFloat()) {
		QMenu *fields = menu.addMenu(several ? tr("Plot a field of %1").arg(name) : tr("Plot a field"));
		for (int i = 0; i < reg.def.fields.size(); i++)
			fields->addAction(noMnemonic(reg.def.fields[i].name), this, [this, row, i] { emit plotFieldRequested(row, i); });
	}
	const QVector<int> reads = several ? rows : QVector<int>{ row };
	QAction *read = menu.addAction(several ? tr("Read %n registers now", nullptr, count) : tr("Read now"), this,
			[this, reads] {
				for (const int r : reads) emit readRequested(r); /* the table follows through the engine */
			});
	read->setObjectName(QStringLiteral("readRows"));
	if (model_->listening()) { /* a read is a request: the other program's reads fill the table */
		read->setEnabled(false);
		read->setToolTip(listeningText());
	}
	addBulkWriteAction(menu);
	/* the values when the menu opened; several: a line each, the name and the value apart by a tab */
	QString copied;
	if (!several) {
		copied = reg.valid ? wholeValue(reg.def, reg.raw) : QString();
	} else {
		QStringList lines;
		for (const int r : rows) {
			const RegisterModel::Row &each = model_->rows()[r];
			lines << each.def.name + QLatin1Char('\t') + (each.valid ? wholeValue(each.def, each.raw) : QString());
		}
		copied = lines.join(QLatin1Char('\n'));
	}
	QAction *copy = menu.addAction(several ? tr("Copy %n values", nullptr, count) : tr("Copy value"), this,
			[copied] { QGuiApplication::clipboard()->setText(copied); });
	copy->setObjectName(QStringLiteral("copyRows"));
	/* its bytes as read, with the map's chips and the reply they came in */
	QAction *dump = menu.addAction(several ? tr("Show %1 in dump").arg(name) : tr("Show in dump"), this,
			[this, row] { emit showInDumpRequested(row); });
	dump->setEnabled(reg.def.readable);
	menu.addSeparator();
	menu.addAction(several ? tr("Edit %1's definition…").arg(name) : tr("Edit definition…"), this, [this, row] {
		emit editDefinitionRequested(model_->rows()[row].def.uid, model_->rows()[row].def.slave);
	});
	QAction *remove = several ? menu.addAction(tr("Remove %n registers…", nullptr, count), this, &RegistersTab::askRemoveRegisters)
			: menu.addAction(tr("Remove"), this, &RegistersTab::removeRegisters);
	remove->setObjectName(QStringLiteral("removeRows"));
	menu.addSeparator();
}

QVector<int> RegistersTab::selectedRows() const {
	QModelIndexList selected = table_->selectionModel()->selectedRows();
	std::sort(selected.begin(), selected.end(), [](const QModelIndex &a, const QModelIndex &b) { return a.row() < b.row(); });
	QVector<int> rows;
	for (const QModelIndex &index : selected) rows << filter_->mapToSource(index).row();
	return rows;
}

/* ------------------------------------------------------------ a bulk write */

RegistersTab::BulkTargets RegistersTab::bulkTargets() const {
	BulkTargets targets;
	QStringList types;
	for (const int row : selectedRows()) { /* in the table's order, as they are seen */
		const RegDef &def = model_->rows()[row].def;
		if (!def.rw) {
			targets.readOnly << def.name;
			continue;
		}
		targets.rows << row;
		/* one type: the text typed means one thing to all of them (bytes: of one size too) */
		const QString type = def.type == RegType::Bytes ? QStringLiteral("bytes (%1)").arg(def.size) : typeName(def.type);
		if (!types.contains(type)) types << type;
	}
	if (types.size() > 1) targets.problem = types.join(QStringLiteral(", "));
	return targets;
}

void RegistersTab::addBulkWriteAction(QMenu &menu) {
	const BulkTargets targets = bulkTargets();
	const int count = int(targets.rows.size());
	QAction *action = menu.addAction(count >= 2 ? tr("Write to %n selected registers…", nullptr, count)
			: tr("Write to several registers…"));
	action->setObjectName(QStringLiteral("bulkWriteAction"));
	/* not offered: why, as its tooltip (the menu shows tooltips) */
	QString why;
	if (model_->listening()) why = listeningText();
	else if (!model_->writesEnabled()) why = tr("Tick Allow writes first");
	else if (!connected_) why = tr("Not connected: connect to the device first");
	else if (count < 2) why = tr("Select two or more rw registers of one type (Ctrl-click, Shift-click) to write one value "
				"to all of them");
	else if (!targets.problem.isEmpty()) why = tr("The selected registers are of different types: %1").arg(targets.problem);
	action->setEnabled(why.isEmpty());
	QString tip = why.isEmpty() ? tr("One value to all of them, after a list of what each one gets") : why;
	if (targets.readOnly.size() == 1) tip += QLatin1Char('\n') + tr("%1 is read-only: left out.").arg(targets.readOnly.first());
	else if (targets.readOnly.size() > 1) tip += QLatin1Char('\n') + tr("%1 are read-only: left out.")
			.arg(targets.readOnly.join(QStringLiteral(", ")));
	action->setToolTip(tip);
	connect(action, &QAction::triggered, this, [this] {
		const BulkTargets now = bulkTargets();
		if (now.rows.size() >= 2 && now.problem.isEmpty()) requestBulkWrite(now, QString(), -1, {});
	});
}

/* several targets: the panel writes to all of them (or says their types differ); else the current register's panel.
 * The current row moving among the targets changes nothing, so what is typed in the box stays */
void RegistersTab::updatePanel(bool currentChanged) {
	const BulkTargets targets = bulkTargets();
	if (targets.rows.size() >= 2) quickWrite_->showRegisters(targets.rows, targets.problem);
	else if (currentChanged || quickWrite_->isBulk()) quickWrite_->showRegister(detailRow_);
}

/* each row starts from its value now; the row edited in the table from the value its editor started from */
void RegistersTab::requestBulkWrite(const BulkTargets &targets, const QString &text, int editedRow,
		const QByteArray &editedBase) {
	QVector<QByteArray> bases;
	for (const int row : targets.rows) {
		const RegisterModel::Row &reg = model_->rows()[row];
		bases << (row == editedRow ? editedBase : reg.valid ? reg.raw : QByteArray());
	}
	emit bulkWriteRequested(targets.rows, text, bases, targets.readOnly);
}

void RegistersTab::showHeaderMenu(const QPoint &pos) {
	QMenu menu(this);
	addDecodedColumnAction(menu);
	menu.addAction(tr("Fit columns"), this, [this] { fitColumns(true); });
	menu.exec(table_->horizontalHeader()->mapToGlobal(pos));
}

void RegistersTab::addDecodedColumnAction(QMenu &menu) {
	QAction *action = menu.addAction(tr("Decoded column"));
	action->setCheckable(true);
	action->setChecked(!table_->isColumnHidden(RegisterModel::ColDecoded));
	connect(action, &QAction::toggled, this, &RegistersTab::showDecodedColumn);
}

void RegistersTab::showDecodedColumn(bool shown) {
	table_->setColumnHidden(RegisterModel::ColDecoded, !shown);
	QSettings().setValue(QStringLiteral("ui/decodedColumn"), shown);
	if (shown) fitDecoded(false);
}

/* --------------------------------------------------------- the groups shown */

QStringList RegistersTab::groupNames() const {
	QStringList groups;
	for (const RegisterModel::Row &row : model_->rows())
		if (!groups.contains(row.def.group)) groups << row.def.group;
	return groups;
}

void RegistersTab::refreshGroups() {
	const QStringList groups = groupNames();
	/* the groups ticked stay ticked, when the map still has them */
	QStringList kept;
	for (const QString &group : groupsShown_)
		if (groups.contains(group)) kept << group;
	groupsShown_ = kept;
	groupMenu_->clear();
	QAction *all = groupMenu_->addAction(tr("All groups"));
	connect(all, &QAction::triggered, this, [this] {
		groupsShown_.clear();
		for (QCheckBox *box : groupMenu_->findChildren<QCheckBox *>()) {
			const QSignalBlocker blocker(box);
			box->setChecked(false);
		}
		updateGroupButton();
	});
	groupMenu_->addSeparator();
	for (const QString &group : groups) {
		/* a check box in the menu: ticking it does not close the menu */
		auto *box = new QCheckBox(group.isEmpty() ? tr("(no group)") : noMnemonic(group));
		box->setChecked(groupsShown_.contains(group));
		box->setContentsMargins(10, 3, 10, 3);
		connect(box, &QCheckBox::toggled, this, [this, group](bool on) {
			if (on && !groupsShown_.contains(group)) groupsShown_ << group;
			if (!on) groupsShown_.removeAll(group);
			updateGroupButton();
		});
		auto *action = new QWidgetAction(groupMenu_);
		action->setDefaultWidget(box);
		groupMenu_->addAction(action);
	}
	updateGroupButton();
}

/* 240 px, less in a small window: the search keeps 200 (beside a bus's device picker it had 70, "Search…") */
void RegistersTab::fitGroupButton() {
	int others = 0;
	for (int i = 0; i < bar_->count(); i++) {
		const QWidget *widget = bar_->itemAt(i)->widget();
		if (widget == search_ || widget == groupButton_ || (widget && widget->isHidden())) continue;
		others += (widget ? std::max(widget->sizeHint().width(), widget->minimumWidth()) + bar_->spacing()
				: bar_->itemAt(i)->sizeHint().width());
	}
	const int width = std::clamp(bar_->geometry().width() - others - 2 * bar_->spacing() - 200, 120, 240);
	if (width == groupButton_->width()) return;
	groupButton_->setFixedWidth(width);
	groupButton_->resize(width, groupButton_->height()); /* its text cut to it at once */
	updateGroupButton();
}

void RegistersTab::updateGroupButton() {
	filter_->setGroups(groupsShown_);
	/* the names themselves, shortened only when they do not fit (a fixed
	 * width: the search box does not move); all of them in the tooltip */
	const QString names = groupsShown_.join(QStringLiteral(", "));
	QString text = groupsShown_.isEmpty() ? tr("All groups") : names;
	const int room = groupButton_->width() - 44; /* the padding and the menu arrow */
	const QFontMetrics metrics(groupButton_->font());
	if (metrics.horizontalAdvance(text) > room && groupsShown_.size() > 1) {
		const QString count = tr(" (%1)").arg(groupsShown_.size());
		text = cutText(metrics, text, room - metrics.horizontalAdvance(count)) + count;
	} else {
		text = cutText(metrics, text, room);
	}
	groupButton_->setText(noMnemonic(text));
	groupButton_->setToolTip(groupsShown_.isEmpty() ? tr("All groups shown: tick one or several")
			: tr("Shown: %1").arg(names));
}

/* ---------------------------------------------------------------- the chart */

void RegistersTab::updatePlotButton() {
	int numeric = 0, plotted = 0;
	for (int i = 0; i < filter_->rowCount(); i++) {
		const RegisterModel::Row &row = model_->rows()[filter_->mapToSource(filter_->index(i, 0)).row()];
		if (!row.def.canPlot()) continue;
		numeric++;
		plotted += row.plot ? 1 : 0;
	}
	/* Plot shown while none of them is on the chart, or some are not and there is room; Unplot shown once all are on
	 * it, or the chart is full (more shown than it may hold: Plot shown could never become Unplot shown) */
	const bool full = model_->plottedCount() >= model_->plotLimit();
	const bool plot = numeric == 0 || plotted == 0 || (plotted < numeric && !full);
	plotShownButton_->setProperty("plot", plot);
	plotShownButton_->setText(plot ? tr("Plot shown") : tr("Unplot shown"));
	plotShownButton_->setToolTip(!plot ? tr("Remove the %1 registers shown from the chart").arg(plotted)
			: full ? tr("The chart is full: %1 registers at this rate. Untick some first").arg(model_->plotLimit())
			: tr("Chart every plottable register the table shows now (%1, after the search and the groups); at most %2 "
					"at this rate").arg(numeric).arg(model_->plotLimit()));
}

void RegistersTab::plotShown(bool on) {
	QVector<int> rows;
	for (int i = 0; i < filter_->rowCount(); i++) rows << filter_->mapToSource(filter_->index(i, 0)).row();
	plotRows(rows, on);
}

void RegistersTab::plotRows(const QVector<int> &all, bool on) {
	QVector<int> rows;
	for (const int row : all)
		if (model_->rows()[row].def.canPlot() && model_->rows()[row].plot != on) rows << row;
	/* no question: as many as there is room for (RegisterModel::MAX_PLOTTED), in the table's order; the rest are
	 * left off and the status bar says how many */
	const int room = on ? std::max(0, model_->plotLimit() - model_->plottedCount()) : int(rows.size());
	const int done = std::min(room, int(rows.size()));
	for (int i = 0; i < done; i++) model_->setPlot(rows[i], on);
	updatePlotButton();
	const int left = int(rows.size()) - done;
	emit statusMessage(!on ? tr("%1 registers removed from the chart").arg(rows.size())
			: left == 0 ? tr("%1 registers added to the chart").arg(done)
			: tr("%1 registers added to the chart, %2 left off: %3 at most at this rate").arg(done).arg(left)
					.arg(model_->plotLimit()), left == 0 ? 3000 : 8000);
}

/* ---------------------------------------------------------- editing the map */

void RegistersTab::addRegister() {
	const QModelIndex current = table_->currentIndex();
	const int row = current.isValid() ? filter_->mapToSource(current).row() : -1;
	/* after the current register when it is of the map edited (all devices shown: perhaps another's) */
	const bool ofMap = row >= 0 && model_->rows()[row].def.slave == model_->selectedDevice();
	emit addRegisterRequested(ofMap ? model_->rows()[row].def.uid : 0);
}

void RegistersTab::askRemoveRegisters() {
	QStringList names;
	for (const int row : selectedRows()) names << model_->rows()[row].def.name.toHtmlEscaped();
	if (names.size() < 2) {
		removeRegisters();
		return;
	}
	if (!confirmed(this, tr("Remove registers"),
			tr("Remove these %n registers from the map?<br><br>%1<br><br>Undo on the Map editor tab brings them back.",
					nullptr, int(names.size())).arg(ltrPiece(names.join(QStringLiteral(", ")))),
			tr("Remove")))
		return;
	removeRegisters();
}

void RegistersTab::removeRegisters() {
	/* from the map edited: the selected device's (all devices shown: the others' rows are left alone) */
	QVector<quint32> uids;
	int others = 0;
	for (const QModelIndex &index : table_->selectionModel()->selectedRows()) {
		const RegDef &def = model_->rows()[filter_->mapToSource(index).row()].def;
		if (def.slave == model_->selectedDevice()) uids << def.uid;
		else others++;
	}
	if (others > 0)
		emit statusMessage(tr("%n register(s) of other devices left: select a device to edit its map", nullptr, others), 5000);
	if (uids.isEmpty()) return;
	doc_->edit(tr("Remove %n register(s)", nullptr, int(uids.size())), [uids](DeviceMap &map) {
		map.regs.removeIf([&uids](const RegDef &def) { return uids.contains(def.uid); });
	});
	emit statusMessage(tr("%n register(s) removed (Undo on the Map editor tab brings them back)", nullptr,
			int(uids.size())), 4000);
}

/* -------------------------------------------------------------- the columns */

/* the widest the Value column is fitted to, px: "-1.234568e+30" and "0xFFFFFFFF" fit well */
static constexpr int VALUE_FIT_MAX = 200;

void RegistersTab::fitColumns(bool shrink) {
	QHeaderView *header = table_->horizontalHeader();
	for (int column : { RegisterModel::ColAddr, RegisterModel::ColName, RegisterModel::ColValue, RegisterModel::ColUnit,
			RegisterModel::ColType, RegisterModel::ColAccess }) {
		/* sizeHintForColumn: public in QAbstractItemView, protected in QTableView */
		const int need = std::max(static_cast<QAbstractItemView *>(table_)->sizeHintForColumn(column),
				header->sectionSizeHint(column)) + 4;
		/* values grow: room from the start; and no wider than any number takes: one register of bytes ("C0 C1 …", its whole
		 * text in the panel below) made the column so wide that every value was out of a small window */
		const int min = column == RegisterModel::ColValue ? 110 : 0;
		const int most = column == RegisterModel::ColValue ? VALUE_FIT_MAX : need;
		const int width = std::max(std::min(need, most), min);
		if (shrink ? width != header->sectionSize(column) : width > header->sectionSize(column))
			header->resizeSection(column, width);
	}
	/* the longest decoded text, every row's (sizeHintForColumn sees the rows in view only), with the room a cell
	 * takes around its text: the style sheet's padding (6 px each side) and the style's text margin */
	const QFontMetrics metrics(table_->font());
	const int margin = 2 * 6 + 2 * (table_->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, table_) + 1) + 4;
	int need = std::max(header->sectionSizeHint(RegisterModel::ColDecoded),
			static_cast<QAbstractItemView *>(table_)->sizeHintForColumn(RegisterModel::ColDecoded));
	for (int i = 0; i < model_->rowCount(); i++) {
		const QString decoded = model_->data(model_->index(i, RegisterModel::ColDecoded), Qt::DisplayRole).toString();
		need = std::max(need, metrics.horizontalAdvance(decoded) + margin);
	}
	decodedWidth_ = shrink ? need : std::max(decodedWidth_, need);
	fitDecoded(shrink);
}

/* Decoded as wide as its longest text; only Fit columns makes it narrower, so a width dragged wider stays */
void RegistersTab::fitDecoded(bool shrink) {
	QHeaderView *header = table_->horizontalHeader();
	const int width = std::max(decodedWidth_, 60);
	if (shrink ? width != header->sectionSize(RegisterModel::ColDecoded)
			   : width > header->sectionSize(RegisterModel::ColDecoded))
		header->resizeSection(RegisterModel::ColDecoded, width);
}

bool RegistersTab::eventFilter(QObject *watched, QEvent *event) {
	if (watched == table_ && event->type() == QEvent::KeyPress
			&& static_cast<QKeyEvent *>(event)->key() == Qt::Key_F2) { /* an editor open has the keys: not the table */
		const QModelIndex current = table_->currentIndex();
		const QModelIndex value = current.siblingAtColumn(RegisterModel::ColValue);
		if (current.isValid() && current.column() != RegisterModel::ColValue && (value.flags() & Qt::ItemIsEditable)) {
			table_->selectionModel()->setCurrentIndex(value, QItemSelectionModel::NoUpdate);
			table_->edit(value);
			return true;
		}
	}
	return QWidget::eventFilter(watched, event);
}

/* ---------------------------------------------------------- the detail line */

void RegistersTab::updateDetail() {
	const ThemeColors &colors = Theme::colors();
	if (detailRow_ < 0 || detailRow_ >= model_->rows().size()) {
		detail_->setText(coloredSpan(
				tr("Select a register to see it here in full: value, decoded, raw bytes, description."), colors.muted));
		return;
	}
	const RegisterModel::Row &row = model_->rows()[detailRow_];
	const RegDef &def = row.def;
	const auto cellText = [&](int column) {
		return model_->data(model_->index(detailRow_, column), Qt::DisplayRole).toString();
	};
	/* the name and what it is; its value, raw and decoded; then what is wrong, and what it is for */
	const QString what = QStringLiteral("%1 · %2 · %3 · %4")
			.arg(addrText(def.addr), cellText(RegisterModel::ColType), cellText(RegisterModel::ColAccess),
					def.group.toHtmlEscaped());
	QString text = QStringLiteral("<b>%1</b> &nbsp;").arg(def.name.toHtmlEscaped()) + coloredSpan(what, colors.muted);
	/* the value and its unit one piece in Arabic: "-1500 rpm", not "1500-" with the unit apart */
	text += QStringLiteral("<br>%1 ").arg(tr("Value"))
			+ ltrPiece(QStringLiteral("<b>%1</b> %2").arg(cellText(RegisterModel::ColValue).toHtmlEscaped(),
					def.unit.toHtmlEscaped()));
	if (row.valid) {
		const QString raw = QString::fromLatin1(row.raw.toHex(' ').toUpper());
		text += QStringLiteral(" &nbsp;") + coloredSpan(QStringLiteral("raw %1").arg(raw), colors.muted);
	}
	const QString decoded = row.valid ? formatDecoded(def, row.raw) : QString();
	if (!decoded.isEmpty()) {
		text += QStringLiteral("<br>%1 %2").arg(tr("Decoded"),
				decoded.toHtmlEscaped().replace(QLatin1String("  "), QStringLiteral(" &nbsp;·&nbsp; ")));
	}
	if (!row.error.isEmpty()) text += QStringLiteral("<br>") + coloredSpan(row.error.toHtmlEscaped(), colors.bad);
	if (!def.desc.isEmpty()) text += QStringLiteral("<br>") + coloredSpan(def.desc.toHtmlEscaped(), colors.muted);
	/* several selected: the rule, readable without hovering (a double-click selects one row alone first) */
	const BulkTargets targets = bulkTargets();
	if (targets.rows.size() >= 2) {
		const int count = int(targets.rows.size());
		text += QStringLiteral("<br>") + coloredSpan((targets.problem.isEmpty()
				? tr("%n registers selected: one value to all with F2 and Enter, the panel below or the right-click menu",
						nullptr, count)
				: tr("%n registers selected, of different types (%1): no one value for all", nullptr, count)
						.arg(targets.problem))
						.toHtmlEscaped(), colors.muted);
	}
	/* right to left as a whole in Arabic: the text starts with the register's name, Latin, and a paragraph takes its
	 * direction from its first letter, so the Arabic lines read in a left-to-right order ("القيمة" after its value,
	 * the hint's sentence split around "F2") */
	if (QGuiApplication::isRightToLeft()) text = QStringLiteral("<div dir='rtl'>%1</div>").arg(text);
	if (detail_->text() != text) detail_->setText(text);
}
