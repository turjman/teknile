/* SPDX-License-Identifier: Apache-2.0 */
/* The phone's math lines: see math_book.h. */
#include "phone/math_book.h"

#include <algorithm>

namespace {

bool nameChar(QChar c) { return c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('.'); }

/* a part of `name` after a "_" or "." starts with `word` ("I" finds SUPPLY_I) */
bool partStartsWith(const QString &name, const QString &word) {
	for (qsizetype i = 1; i < name.size(); ++i)
		if ((name[i - 1] == QLatin1Char('_') || name[i - 1] == QLatin1Char('.'))
				&& QStringView(name).mid(i).startsWith(word, Qt::CaseInsensitive))
			return true;
	return false;
}

} // namespace

MathBook::MathBook(QObject *parent) : QAbstractListModel(parent) { lines_.load(); }

int MathBook::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : count(); }

QHash<int, QByteArray> MathBook::roleNames() const {
	return { { NameRole, "name" }, { UnitRole, "unit" }, { FormulaRole, "formula" }, { OnRole, "on" }, { ErrorRole, "error" },
		{ SeriesRole, "series" } };
}

QVariant MathBook::data(const QModelIndex &index, int role) const {
	if (!checkIndex(index, CheckIndexOption::IndexIsValid)) return {};
	const MathLine &line = lines_.lines()[index.row()];
	switch (role) {
	case NameRole: return line.name;
	case UnitRole: return line.unit;
	case FormulaRole: return line.formula;
	case OnRole: return line.on;
	case ErrorRole: return line.error;
	case SeriesRole: return series(index.row());
	default: return {};
	}
}

void MathBook::renew(const std::function<void()> &change) {
	beginResetModel();
	change();
	lines_.compile(registers_);
	endResetModel();
	emit changed();
}

void MathBook::setRegisters(const QVector<RegDef> &registers) {
	const QVector<RegDef> now = registers; /* may be registers_ itself */
	renew([&] { registers_ = now; });
}

QVariantMap MathBook::check(const QString &formula) const {
	MathLine trial;
	trial.formula = formula;
	if (!trial.compile(registers_)) return { { QStringLiteral("ok"), false }, { QStringLiteral("text"), trial.error } };
	if (trial.inputs.isEmpty()) return { { QStringLiteral("ok"), false }, { QStringLiteral("text"), tr("Name a register in it") } };
	return { { QStringLiteral("ok"), true }, { QStringLiteral("text"), tr("OK: reads %1").arg(trial.expr.names().join(QStringLiteral(", "))) } };
}

/* where the name typed at the cursor starts; the cursor itself: none (nothing, or a number) */
int MathBook::wordStart(const QString &text, int cursor) {
	cursor = std::clamp(cursor, 0, int(text.size()));
	int start = cursor;
	while (start > 0 && nameChar(text[start - 1])) --start;
	return start < cursor && text[start].isDigit() ? cursor : start;
}

QVariantList MathBook::suggest(const QString &formula, int cursor) const {
	struct Candidate {
		QString name, detail;
		int rank = 0;
	};
	const int start = wordStart(formula, cursor);
	const QString word = formula.mid(start, std::clamp(cursor, start, int(formula.size())) - start);
	QVector<Candidate> found;
	const QStringList onChart = onChart_ ? onChart_() : QStringList();
	/* 0: starts with it, 1: a part of it does, 2: holds it; -1: not */
	const auto rankOf = [&](const QString &name) {
		if (word.isEmpty()) return onChart.contains(name) ? 0 : -1;
		return name.startsWith(word, Qt::CaseInsensitive) ? 0 : partStartsWith(name, word) ? 1 : name.contains(word, Qt::CaseInsensitive) ? 2 : -1;
	};
	for (const RegDef &def : registers_)
		if (const int rank = def.isNumeric() ? rankOf(def.name) : -1; rank >= 0) found << Candidate{ def.name, def.unit, rank };
	if (!word.isEmpty())
		for (const Expr::Builtin &builtin : Expr::builtins())
			if (const int rank = rankOf(builtin.name); rank >= 0)
				found << Candidate{ builtin.name, builtin.params.isEmpty() ? QString() : QStringLiteral("(%1)").arg(builtin.params), rank };
	std::stable_sort(found.begin(), found.end(), [](const Candidate &a, const Candidate &b) {
		return a.rank != b.rank ? a.rank < b.rank : a.name.size() < b.name.size();
	});
	QVariantList list;
	for (const Candidate &one : std::as_const(found)) {
		if (list.size() >= SUGGESTIONS) break;
		if (one.name.compare(word, Qt::CaseInsensitive) == 0 && found.size() == 1) break; /* whole already */
		list << QVariantMap{ { QStringLiteral("name"), one.name }, { QStringLiteral("detail"), one.detail } };
	}
	return list;
}

QVariantMap MathBook::take(const QString &formula, int cursor, const QString &name) const {
	const int start = wordStart(formula, cursor);
	int end = std::clamp(cursor, start, int(formula.size()));
	while (end < formula.size() && end > start && nameChar(formula[end])) ++end; /* the rest of the word goes too */
	const QVector<Expr::Builtin> builtins = Expr::builtins();
	const bool function = std::any_of(builtins.begin(), builtins.end(), [&](const Expr::Builtin &b) { return b.name == name && !b.params.isEmpty(); })
			&& std::none_of(registers_.begin(), registers_.end(), [&](const RegDef &def) { return def.name == name; });
	const bool brackets = function && !(end < formula.size() && formula[end] == QLatin1Char('('));
	const QString put = brackets ? name + QStringLiteral("()") : name;
	return { { QStringLiteral("text"), formula.left(start) + put + formula.mid(end) },
		{ QStringLiteral("cursor"), start + int(name.size()) + (function ? 1 : 0) } };
}

QString MathBook::freeName() const {
	const auto taken = [this](const QString &name) {
		return std::any_of(lines_.lines().begin(), lines_.lines().end(), [&](const MathLine &line) { return line.name == name; });
	};
	QString name = QStringLiteral("P");
	for (int i = 2; taken(name); ++i) name = QStringLiteral("P%1").arg(i);
	return name;
}

bool MathBook::save(int index, const QString &name, const QString &unit, const QString &formula) {
	const auto field = [](QString text) { return text.replace(QLatin1Char('\t'), QLatin1Char(' ')).simplified(); }; /* a tab parts the fields */
	if (index >= count() || field(name).isEmpty() || !check(formula).value(QStringLiteral("ok")).toBool()) return false;
	MathLine line;
	line.name = field(name);
	line.unit = field(unit);
	line.formula = field(formula);
	line.on = true;
	renew([&] {
		if (index < 0) lines_.add(line);
		else lines_.replace(index, line);
	});
	return true;
}

void MathBook::remove(int index) {
	if (index < 0 || index >= count()) return;
	renew([&] { lines_.remove(index); });
}

void MathBook::setOn(int index, bool on) {
	if (index < 0 || index >= count() || lines_.lines()[index].on == on) return;
	renew([&] { lines_.setOn(index, on); });
}
